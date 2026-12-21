#include "R2Dpch.h"
#include "NavMesh3DSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Assets/ResourceManager.h"

#include <Recast.h>
#include <DetourAlloc.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <random>

namespace Runic2D {

	namespace {

		std::atomic<uint64_t> s_NextNavMeshInstanceID{ 1 };

		struct ThreadQueryCache
		{
			dtNavMeshQuery* Query = nullptr;
			uint64_t BoundInstanceID = 0;

			~ThreadQueryCache()
			{
				if (Query)
				{
					dtFreeNavMeshQuery(Query);
					Query = nullptr;
				}
			}
		};

		dtNavMeshQuery* GetThreadNavQuery(const dtNavMesh* navMesh, uint64_t instanceID)
		{
			if (!navMesh || instanceID == 0)
				return nullptr;

			thread_local ThreadQueryCache t_Cache;
			if (!t_Cache.Query)
				t_Cache.Query = dtAllocNavMeshQuery();

			if (!t_Cache.Query)
				return nullptr;

			if (t_Cache.BoundInstanceID != instanceID)
			{
				if (dtStatusFailed(t_Cache.Query->init(navMesh, 2048)))
				{
					t_Cache.BoundInstanceID = 0;
					return nullptr;
				}
				t_Cache.BoundInstanceID = instanceID;
			}

			return t_Cache.Query;
		}

		float RandomFloat01()
		{
			thread_local std::mt19937 t_Rng{ std::random_device{}() };
			thread_local std::uniform_real_distribution<float> t_Dist(0.0f, 1.0f);
			return t_Dist(t_Rng);
		}

		void DecomposeWorldTRS(const glm::mat4& world, glm::vec3& outPos, glm::quat& outRot, glm::vec3& outScale)
		{
			glm::vec3 skew;
			glm::vec4 perspective;
			glm::decompose(world, outScale, outRot, outPos, skew, perspective);
			outRot = glm::normalize(outRot);
			outScale = glm::max(glm::abs(outScale), glm::vec3(0.001f));
		}

		void AppendBoxTriangles(
			const glm::vec3& center,
			const glm::quat& rotation,
			const glm::vec3& halfExtents,
			std::vector<float>& outVerts,
			std::vector<int>& outTris)
		{
			const glm::vec3 localCorners[8] = {
				{ -halfExtents.x, -halfExtents.y, -halfExtents.z },
				{  halfExtents.x, -halfExtents.y, -halfExtents.z },
				{  halfExtents.x,  halfExtents.y, -halfExtents.z },
				{ -halfExtents.x,  halfExtents.y, -halfExtents.z },
				{ -halfExtents.x, -halfExtents.y,  halfExtents.z },
				{  halfExtents.x, -halfExtents.y,  halfExtents.z },
				{  halfExtents.x,  halfExtents.y,  halfExtents.z },
				{ -halfExtents.x,  halfExtents.y,  halfExtents.z }
			};

			const int baseVert = (int)(outVerts.size() / 3);
			for (int i = 0; i < 8; ++i)
			{
				glm::vec3 p = center + rotation * localCorners[i];
				outVerts.push_back(p.x);
				outVerts.push_back(p.y);
				outVerts.push_back(p.z);
			}

			// Cares CCW mirant des de fora
			static const int kBoxIndices[36] = {
				4, 5, 6,  4, 6, 7, // +Z
				1, 0, 3,  1, 3, 2, // -Z
				7, 6, 2,  7, 2, 3, // +Y
				0, 1, 5,  0, 5, 4, // -Y
				5, 1, 2,  5, 2, 6, // +X
				0, 4, 7,  0, 7, 3  // -X
			};

			for (int idx : kBoxIndices)
				outTris.push_back(baseVert + idx);
		}

		Ref<Mesh> ResolveColliderMesh(Entity entity, MeshCollider3DComponent& mc)
		{
			if (!mc.MeshAsset && mc.MeshHandle != 0)
				mc.MeshAsset = ResourceManager::Get<Mesh>(mc.MeshHandle);

			if (mc.MeshAsset)
				return mc.MeshAsset;

			if (entity.HasComponent<MeshComponent>())
			{
				auto& meshComp = entity.GetComponent<MeshComponent>();
				if (!meshComp.MeshAsset && meshComp.MeshHandle != 0)
					meshComp.MeshAsset = ResourceManager::Get<Mesh>(meshComp.MeshHandle);
				return meshComp.MeshAsset;
			}

			return nullptr;
		}

		bool CollectStaticGeometry(
			Scene* scene,
			std::vector<float>& outVerts,
			std::vector<int>& outTris,
			bool& outAnyPendingAsyncMesh)
		{
			outVerts.clear();
			outTris.clear();
			outAnyPendingAsyncMesh = false;

			if (!scene)
				return false;

			auto& registry = scene->GetEntityRegistry();
			auto rbView = registry.view<TransformComponent, Rigidbody3DComponent>();

			for (auto entityID : rbView)
			{
				const auto& rb3d = rbView.get<Rigidbody3DComponent>(entityID);
				if (rb3d.Type != Rigidbody3DComponent::BodyType::Static)
					continue;

				Entity entity{ entityID, scene };
				glm::vec3 worldPos, absScale;
				glm::quat worldRot;
				DecomposeWorldTRS(entity.GetWorldTransform(), worldPos, worldRot, absScale);

				if (entity.HasComponent<BoxCollider3DComponent>())
				{
					const auto& bc = entity.GetComponent<BoxCollider3DComponent>();
					if (!bc.IsTrigger)
					{
						glm::vec3 halfExtents = glm::max(glm::abs(bc.Size) * absScale * 0.5f, glm::vec3(0.01f));
						glm::vec3 center = worldPos + worldRot * (bc.Offset * absScale);
						AppendBoxTriangles(center, worldRot, halfExtents, outVerts, outTris);
					}
				}

				if (entity.HasComponent<SphereCollider3DComponent>())
				{
					const auto& sc = entity.GetComponent<SphereCollider3DComponent>();
					if (!sc.IsTrigger)
					{
						float maxScale = std::max({ absScale.x, absScale.y, absScale.z });
						float radius = std::max(std::abs(sc.Radius) * maxScale, 0.01f);
						glm::vec3 center = worldPos + worldRot * (sc.Offset * absScale);
						AppendBoxTriangles(center, worldRot, glm::vec3(radius), outVerts, outTris);
					}
				}

				if (entity.HasComponent<CapsuleCollider3DComponent>())
				{
					const auto& cc = entity.GetComponent<CapsuleCollider3DComponent>();
					if (!cc.IsTrigger)
					{
						float rScale = std::max(absScale.x, absScale.z);
						float radius = std::max(std::abs(cc.Radius) * rScale, 0.01f);
						float halfHeight = std::max(std::abs(cc.Height) * absScale.y * 0.5f, radius);
						glm::vec3 center = worldPos + worldRot * (cc.Offset * absScale);
						AppendBoxTriangles(center, worldRot, glm::vec3(radius, halfHeight, radius), outVerts, outTris);
					}
				}

				if (entity.HasComponent<MeshCollider3DComponent>())
				{
					auto& mc = entity.GetComponent<MeshCollider3DComponent>();
					if (!mc.IsTrigger)
					{
						Ref<Mesh> meshAsset = ResolveColliderMesh(entity, mc);
						if (meshAsset)
						{
							if (meshAsset->IsLoading())
							{
								outAnyPendingAsyncMesh = true;
							}
							else if (meshAsset->IsLoaded())
							{
								glm::mat4 baseTx = glm::translate(glm::mat4(1.0f), worldPos)
									* glm::toMat4(worldRot)
									* glm::translate(glm::mat4(1.0f), mc.Offset * absScale)
									* glm::scale(glm::mat4(1.0f), absScale);

								const auto& submeshes = meshAsset->GetSubmeshes();
								for (size_t s = 0; s < submeshes.size(); ++s)
								{
									if (mc.SubmeshIndex >= 0 && (int)s != mc.SubmeshIndex)
										continue;

									const auto& sub = submeshes[s];
									if (sub.IsSkinned || sub.CollisionPositions.empty() || sub.CollisionIndices.size() < 3)
										continue;

									glm::mat4 fullTx = baseTx * sub.LocalTransform;
									bool flipWinding = (glm::determinant(glm::mat3(fullTx)) < 0.0f);
									int baseVert = (int)(outVerts.size() / 3);

									outVerts.reserve(outVerts.size() + sub.CollisionPositions.size() * 3);
									for (const glm::vec3& pos : sub.CollisionPositions)
									{
										glm::vec3 wp = glm::vec3(fullTx * glm::vec4(pos, 1.0f));
										outVerts.push_back(wp.x);
										outVerts.push_back(wp.y);
										outVerts.push_back(wp.z);
									}

									outTris.reserve(outTris.size() + sub.CollisionIndices.size());
									for (size_t idx = 0; idx + 2 < sub.CollisionIndices.size(); idx += 3)
									{
										int i0 = baseVert + (int)sub.CollisionIndices[idx + 0];
										int i1 = baseVert + (int)sub.CollisionIndices[idx + 1];
										int i2 = baseVert + (int)sub.CollisionIndices[idx + 2];
										if (flipWinding)
											std::swap(i1, i2);
										outTris.push_back(i0);
										outTris.push_back(i1);
										outTris.push_back(i2);
									}
								}
							}
						}
					}
				}
			}

			return !outVerts.empty() && !outTris.empty();
		}

	} // namespace

	struct NavMesh3DData
	{
		dtNavMesh* NavMesh = nullptr;
		std::vector<uint8_t> RawTileData;
		uint64_t InstanceID = 0;

		~NavMesh3DData()
		{
			Reset();
		}

		void Reset()
		{
			if (NavMesh)
			{
				dtFreeNavMesh(NavMesh);
				NavMesh = nullptr;
			}
			RawTileData.clear();
			InstanceID = 0;
		}
	};

	NavMesh3DSystem::NavMesh3DSystem()
		: m_Data(CreateScope<NavMesh3DData>())
	{
	}

	NavMesh3DSystem::~NavMesh3DSystem() = default;

	void NavMesh3DSystem::OnStart(Scene* scene)
	{
		if (!IsBaked() && m_Settings.AutoBakeOnPlay)
			Bake(scene);
	}

	void NavMesh3DSystem::OnUpdate(Timestep ts, Scene* scene)
	{
		if (m_PendingAutoBake && m_Settings.AutoBakeOnPlay)
			Bake(scene);
	}

	void NavMesh3DSystem::Clear()
	{
		if (m_Data)
			m_Data->Reset();
		m_PolygonCount = 0;
		m_VertexCount = 0;
		m_LastBakeTimeMs = 0.0f;
		m_PendingAutoBake = false;
		m_DebugEdges.clear();
	}

	bool NavMesh3DSystem::IsBaked() const
	{
		return m_Data && m_Data->NavMesh != nullptr;
	}

	bool NavMesh3DSystem::CopyFrom(const NavMesh3DSystem& other)
	{
		Clear();
		m_Settings = other.m_Settings;

		if (!other.IsBaked() || other.m_Data->RawTileData.empty())
			return true;

		int dataSize = (int)other.m_Data->RawTileData.size();
		unsigned char* navData = (unsigned char*)dtAlloc(dataSize, DT_ALLOC_PERM);
		if (!navData)
			return false;
		std::memcpy(navData, other.m_Data->RawTileData.data(), (size_t)dataSize);

		dtNavMesh* navMesh = dtAllocNavMesh();
		if (!navMesh)
		{
			dtFree(navData);
			return false;
		}

		if (dtStatusFailed(navMesh->init(navData, dataSize, DT_TILE_FREE_DATA)))
		{
			dtFree(navData);
			dtFreeNavMesh(navMesh);
			return false;
		}

		m_Data->NavMesh = navMesh;
		m_Data->RawTileData = other.m_Data->RawTileData;
		m_Data->InstanceID = s_NextNavMeshInstanceID.fetch_add(1, std::memory_order_relaxed);
		m_PolygonCount = other.m_PolygonCount;
		m_VertexCount = other.m_VertexCount;
		m_LastBakeTimeMs = other.m_LastBakeTimeMs;
		m_DebugEdges = other.m_DebugEdges;
		return true;
	}

	bool NavMesh3DSystem::Bake(Scene* scene)
	{
		auto startClock = std::chrono::steady_clock::now();

		std::vector<float> verts;
		std::vector<int> tris;
		bool anyPendingAsyncMesh = false;
		bool hasGeo = CollectStaticGeometry(scene, verts, tris, anyPendingAsyncMesh);

		if (anyPendingAsyncMesh)
		{
			m_PendingAutoBake = true;
			if (!hasGeo)
				return false;
		}
		else
		{
			m_PendingAutoBake = false;
		}

		if (!hasGeo)
		{
			Clear();
			R2D_CORE_WARN("NavMesh3DSystem: No s'ha trobat cap collider 3D estàtic per fer Bake.");
			return false;
		}

		const int nverts = (int)(verts.size() / 3);
		const int ntris = (int)(tris.size() / 3);

		float bmin[3]{}, bmax[3]{};
		rcCalcBounds(verts.data(), nverts, bmin, bmax);

		rcConfig cfg{};
		cfg.cs = std::max(m_Settings.CellSize, 0.05f);
		cfg.ch = std::max(m_Settings.CellHeight, 0.05f);
		cfg.walkableSlopeAngle = std::clamp(m_Settings.MaxSlopeDeg, 1.0f, 89.0f);
		cfg.walkableHeight = std::max(1, (int)std::ceil(m_Settings.AgentHeight / cfg.ch));
		cfg.walkableClimb = std::max(0, (int)std::floor(m_Settings.MaxClimb / cfg.ch));
		cfg.walkableRadius = std::max(0, (int)std::ceil(m_Settings.AgentRadius / cfg.cs));
		cfg.maxEdgeLen = std::max(1, (int)(12.0f / cfg.cs));
		cfg.maxSimplificationError = 1.3f;
		cfg.minRegionArea = (int)rcSqr(8);
		cfg.mergeRegionArea = (int)rcSqr(20);
		cfg.maxVertsPerPoly = DT_VERTS_PER_POLYGON;
		cfg.detailSampleDist = 6.0f * cfg.cs;
		cfg.detailSampleMaxError = 1.0f * cfg.ch;
		rcVcopy(cfg.bmin, bmin);
		rcVcopy(cfg.bmax, bmax);
		rcCalcGridSize(cfg.bmin, cfg.bmax, cfg.cs, &cfg.width, &cfg.height);

		if (cfg.width <= 0 || cfg.height <= 0)
		{
			R2D_CORE_ERROR("NavMesh3DSystem: Grid invàlid ({0}x{1}). Revisa CellSize.", cfg.width, cfg.height);
			return false;
		}

		rcContext ctx(false);

		rcHeightfield* solid = rcAllocHeightfield();
		rcCompactHeightfield* chf = nullptr;
		rcContourSet* cset = nullptr;
		rcPolyMesh* pmesh = nullptr;
		rcPolyMeshDetail* dmesh = nullptr;

		auto cleanupRecast = [&]()
			{
				rcFreePolyMeshDetail(dmesh);
				rcFreePolyMesh(pmesh);
				rcFreeContourSet(cset);
				rcFreeCompactHeightfield(chf);
				rcFreeHeightField(solid);
			};

		if (!solid || !rcCreateHeightfield(&ctx, *solid, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error creant rcHeightfield.");
			return false;
		}

		std::vector<unsigned char> triAreas(ntris, 0);
		rcMarkWalkableTriangles(&ctx, cfg.walkableSlopeAngle, verts.data(), nverts, tris.data(), ntris, triAreas.data());
		if (!rcRasterizeTriangles(&ctx, verts.data(), nverts, tris.data(), triAreas.data(), ntris, *solid, cfg.walkableClimb))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error rasteritzant triangles.");
			return false;
		}

		rcFilterLowHangingWalkableObstacles(&ctx, cfg.walkableClimb, *solid);
		rcFilterLedgeSpans(&ctx, cfg.walkableHeight, cfg.walkableClimb, *solid);
		rcFilterWalkableLowHeightSpans(&ctx, cfg.walkableHeight, *solid);

		chf = rcAllocCompactHeightfield();
		if (!chf || !rcBuildCompactHeightfield(&ctx, cfg.walkableHeight, cfg.walkableClimb, *solid, *chf))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error creant rcCompactHeightfield.");
			return false;
		}

		rcFreeHeightField(solid);
		solid = nullptr;

		if (!rcErodeWalkableArea(&ctx, cfg.walkableRadius, *chf))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error a rcErodeWalkableArea.");
			return false;
		}

		if (!rcBuildDistanceField(&ctx, *chf) || !rcBuildRegions(&ctx, *chf, 0, cfg.minRegionArea, cfg.mergeRegionArea))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error construint regions de Recast.");
			return false;
		}

		cset = rcAllocContourSet();
		if (!cset || !rcBuildContours(&ctx, *chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *cset))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error construint contorns.");
			return false;
		}

		pmesh = rcAllocPolyMesh();
		if (!pmesh || !rcBuildPolyMesh(&ctx, *cset, cfg.maxVertsPerPoly, *pmesh))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error construint rcPolyMesh.");
			return false;
		}

		dmesh = rcAllocPolyMeshDetail();
		if (!dmesh || !rcBuildPolyMeshDetail(&ctx, *pmesh, *chf, cfg.detailSampleDist, cfg.detailSampleMaxError, *dmesh))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: Error construint rcPolyMeshDetail.");
			return false;
		}

		rcFreeCompactHeightfield(chf);
		chf = nullptr;
		rcFreeContourSet(cset);
		cset = nullptr;

		if (pmesh->npolys == 0)
		{
			cleanupRecast();
			Clear();
			R2D_CORE_WARN("NavMesh3DSystem: No s'ha generat cap polígon caminable (revisa AgentHeight / AgentRadius / MaxSlope).");
			return false;
		}

		for (int i = 0; i < pmesh->npolys; ++i)
		{
			if (pmesh->areas[i] == RC_WALKABLE_AREA)
			{
				pmesh->areas[i] = 0;
				pmesh->flags[i] = 1;
			}
			else if (pmesh->areas[i] != 0)
			{
				pmesh->flags[i] = 1;
			}
		}

		dtNavMeshCreateParams params{};
		params.verts = pmesh->verts;
		params.vertCount = pmesh->nverts;
		params.polys = pmesh->polys;
		params.polyAreas = pmesh->areas;
		params.polyFlags = pmesh->flags;
		params.polyCount = pmesh->npolys;
		params.nvp = pmesh->nvp;
		params.detailMeshes = dmesh->meshes;
		params.detailVerts = dmesh->verts;
		params.detailVertsCount = dmesh->nverts;
		params.detailTris = dmesh->tris;
		params.detailTriCount = dmesh->ntris;
		params.walkableHeight = m_Settings.AgentHeight;
		params.walkableRadius = m_Settings.AgentRadius;
		params.walkableClimb = m_Settings.MaxClimb;
		rcVcopy(params.bmin, pmesh->bmin);
		rcVcopy(params.bmax, pmesh->bmax);
		params.cs = cfg.cs;
		params.ch = cfg.ch;
		params.buildBvTree = true;

		unsigned char* navData = nullptr;
		int navDataSize = 0;
		if (!dtCreateNavMeshData(&params, &navData, &navDataSize))
		{
			cleanupRecast();
			R2D_CORE_ERROR("NavMesh3DSystem: dtCreateNavMeshData ha fallat.");
			return false;
		}

		cleanupRecast();

		dtNavMesh* navMesh = dtAllocNavMesh();
		if (!navMesh || dtStatusFailed(navMesh->init(navData, navDataSize, DT_TILE_FREE_DATA)))
		{
			if (!navMesh)
				dtFree(navData);
			else
				dtFreeNavMesh(navMesh);
			R2D_CORE_ERROR("NavMesh3DSystem: Error inicialitzant dtNavMesh.");
			return false;
		}

		m_Data->Reset();
		m_Data->NavMesh = navMesh;
		m_Data->RawTileData.assign(navData, navData + navDataSize);
		m_Data->InstanceID = s_NextNavMeshInstanceID.fetch_add(1, std::memory_order_relaxed);

		m_PolygonCount = (uint32_t)params.polyCount;
		m_VertexCount = (uint32_t)params.vertCount;
		RebuildDebugEdges();

		auto endClock = std::chrono::steady_clock::now();
		m_LastBakeTimeMs = std::chrono::duration<float, std::milli>(endClock - startClock).count();

		R2D_CORE_INFO("NavMesh3DSystem: Bake completat ({0} polígons, {1} vèrtexs, {2:.1f} ms).",
			m_PolygonCount, m_VertexCount, m_LastBakeTimeMs);
		return true;
	}

	void NavMesh3DSystem::RebuildDebugEdges()
	{
		m_DebugEdges.clear();
		if (!m_Data || !m_Data->NavMesh)
			return;

		const dtNavMesh* nav = m_Data->NavMesh;
		const float yBias = 0.04f;

		for (int t = 0; t < nav->getMaxTiles(); ++t)
		{
			const dtMeshTile* tile = nav->getTile(t);
			if (!tile || !tile->header)
				continue;

			for (int p = 0; p < tile->header->polyCount; ++p)
			{
				const dtPoly* poly = &tile->polys[p];
				if (poly->getType() == DT_POLYTYPE_OFFMESH_CONNECTION)
					continue;

				for (int j = 0; j < (int)poly->vertCount; ++j)
				{
					unsigned short v0Idx = poly->verts[j];
					unsigned short v1Idx = poly->verts[(j + 1) % poly->vertCount];
					bool isBoundary = (poly->neis[j] == 0);

					// Les arestes internes les afegim un sol cop (v0 < v1) per evitar duplicats
					if (!isBoundary && v0Idx > v1Idx)
						continue;

					const float* va = &tile->verts[v0Idx * 3];
					const float* vb = &tile->verts[v1Idx * 3];

					m_DebugEdges.push_back({
						{ va[0], va[1] + yBias, va[2] },
						{ vb[0], vb[1] + yBias, vb[2] },
						isBoundary
						});
				}
			}
		}
	}

	bool NavMesh3DSystem::FindNearestPoint(const glm::vec3& pos, glm::vec3& outPoint, const glm::vec3& searchExtents) const
	{
		if (!IsBaked())
			return false;

		dtNavMeshQuery* query = GetThreadNavQuery(m_Data->NavMesh, m_Data->InstanceID);
		if (!query)
			return false;

		dtQueryFilter filter;
		dtPolyRef nearestRef = 0;
		float nearestPt[3]{};

		dtStatus status = query->findNearestPoly(&pos.x, &searchExtents.x, &filter, &nearestRef, nearestPt);
		if (dtStatusFailed(status) || nearestRef == 0)
			return false;

		outPoint = { nearestPt[0], nearestPt[1], nearestPt[2] };
		return true;
	}

	bool NavMesh3DSystem::FindPath(
		const glm::vec3& startPos,
		const glm::vec3& endPos,
		std::vector<glm::vec3>& outPath,
		const glm::vec3& searchExtents) const
	{
		outPath.clear();
		if (!IsBaked())
			return false;

		dtNavMeshQuery* query = GetThreadNavQuery(m_Data->NavMesh, m_Data->InstanceID);
		if (!query)
			return false;

		dtQueryFilter filter;
		dtPolyRef startRef = 0;
		dtPolyRef endRef = 0;
		float startPt[3]{};
		float endPt[3]{};

		if (dtStatusFailed(query->findNearestPoly(&startPos.x, &searchExtents.x, &filter, &startRef, startPt)) || startRef == 0)
			return false;

		if (dtStatusFailed(query->findNearestPoly(&endPos.x, &searchExtents.x, &filter, &endRef, endPt)) || endRef == 0)
			return false;

		static constexpr int MAX_POLYS = 256;
		dtPolyRef polys[MAX_POLYS]{};
		int polyCount = 0;

		if (dtStatusFailed(query->findPath(startRef, endRef, startPt, endPt, &filter, polys, &polyCount, MAX_POLYS)) || polyCount <= 0)
			return false;

		float actualEndPt[3]{ endPt[0], endPt[1], endPt[2] };
		if (polys[polyCount - 1] != endRef)
		{
			bool posOver = false;
			query->closestPointOnPoly(polys[polyCount - 1], endPt, actualEndPt, &posOver);
		}

		float straightPath[MAX_POLYS * 3]{};
		int straightCount = 0;

		if (dtStatusFailed(query->findStraightPath(
			startPt, actualEndPt, polys, polyCount,
			straightPath, nullptr, nullptr, &straightCount, MAX_POLYS)) || straightCount <= 0)
		{
			return false;
		}

		outPath.reserve((size_t)straightCount);
		for (int i = 0; i < straightCount; ++i)
		{
			outPath.emplace_back(
				straightPath[i * 3 + 0],
				straightPath[i * 3 + 1],
				straightPath[i * 3 + 2]
			);
		}

		return true;
	}

	bool NavMesh3DSystem::GetRandomPoint(glm::vec3& outPoint) const
	{
		if (!IsBaked())
			return false;

		dtNavMeshQuery* query = GetThreadNavQuery(m_Data->NavMesh, m_Data->InstanceID);
		if (!query)
			return false;

		dtQueryFilter filter;
		dtPolyRef randomRef = 0;
		float pt[3]{};
		if (dtStatusFailed(query->findRandomPoint(&filter, &RandomFloat01, &randomRef, pt)) || randomRef == 0)
			return false;

		outPoint = { pt[0], pt[1], pt[2] };
		return true;
	}

	bool NavMesh3DSystem::Raycast(const glm::vec3& startPos, const glm::vec3& endPos, glm::vec3& outHitPos) const
	{
		outHitPos = endPos;
		if (!IsBaked())
			return false;

		dtNavMeshQuery* query = GetThreadNavQuery(m_Data->NavMesh, m_Data->InstanceID);
		if (!query)
			return false;

		dtQueryFilter filter;
		const float extents[3] = { 1.0f, 3.0f, 1.0f };
		dtPolyRef startRef = 0;
		float startPt[3]{};

		if (dtStatusFailed(query->findNearestPoly(&startPos.x, extents, &filter, &startRef, startPt)) || startRef == 0)
			return false;

		dtRaycastHit hit{};
		if (dtStatusFailed(query->raycast(startRef, startPt, &endPos.x, &filter, 0, &hit)))
			return false;

		if (hit.t < 1.0f)
		{
			outHitPos = glm::mix(
				glm::vec3(startPt[0], startPt[1], startPt[2]),
				endPos,
				std::clamp(hit.t, 0.0f, 1.0f)
			);
			return true;
		}

		outHitPos = endPos;
		return false;
	}

}