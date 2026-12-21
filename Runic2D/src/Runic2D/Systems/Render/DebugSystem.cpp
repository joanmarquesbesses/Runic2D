#include "R2Dpch.h"
#include "DebugSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/ScriptingComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"
#include "Runic2D/Scene/Components/MotionComponents.h"

#include "Runic2D/Assets/ResourceManager.h"

#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"
#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"

#include "Runic2D/Systems/Render/Render2DSystem.h"
#include "Runic2D/Systems/Render/Particle2DSystem.h"
#include "Runic2D/Systems/AI/FlockingSystem.h"
#include "Runic2D/Systems/AI/PathfindingSystem.h"
#include "Runic2D/Systems/AI/NavMesh3DSystem.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"

#include "Runic2D/Core/App/Application.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtc/constants.hpp>

namespace Runic2D {

	DebugStats DebugSystem::GetStats(Scene* scene) const
	{
		DebugStats stats;
		stats.TotalEntities = (uint32_t)scene->GetSizeOfAllEntities();
		stats.ScriptUpdates = (uint32_t)scene->GetEntityRegistry().view<NativeScriptComponent>().size();

		if (auto particlesSystem = scene->GetSystem<Particle2DSystem>()) {
			stats.ActiveParticles = (uint32_t)particlesSystem->GetActiveParticleCount();
		}
		return stats;
	}

	void DebugSystem::OnRender(Scene* scene)
	{
		auto beginDebugScene = [&]() -> bool
			{
				if (m_UseCustomCamera)
				{
					Renderer2D::BeginScene(m_CustomViewProj);
					return true;
				}

				Entity cam = scene->GetPrimaryCameraEntity();
				if (!cam)
					return false;

				auto& camera = cam.GetComponent<CameraComponent>().Camera;
				Renderer2D::BeginScene(camera, cam.GetWorldTransform());
				return true;
			};

		if (m_ShowColliders && beginDebugScene())
		{

			auto& registry = scene->GetEntityRegistry();

			auto viewbc = registry.view<TransformComponent, BoxCollider2DComponent>();
			viewbc.each([&](auto entityID, auto& tc, auto& bc2d)
				{
					Entity e{ entityID, scene };

					glm::mat4 worldTransform = e.GetWorldTransform();

					glm::mat4 colliderTransform = worldTransform
						* glm::translate(glm::mat4(1.0f), glm::vec3(bc2d.Offset, 0.001f))
						* glm::scale(glm::mat4(1.0f), glm::vec3(bc2d.Size, 1.0f));
					Renderer2D::DrawRect(colliderTransform, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f));
				});

			auto viewcc = registry.view<TransformComponent, CircleCollider2DComponent>();
			viewcc.each([&](auto entityID, auto& tc, auto& cc2d)
				{
					Entity e{ entityID, scene };

					glm::mat4 worldTransform = e.GetWorldTransform();

					glm::mat4 colliderTransform = worldTransform
						* glm::translate(glm::mat4(1.0f), glm::vec3(cc2d.Offset, 0.001f))
						* glm::scale(glm::mat4(1.0f), glm::vec3(cc2d.Radius * 2.0f));
					Renderer2D::DrawCircle(colliderTransform, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), 0.05f, 0.01f, (int)entityID);
				});

			auto viewpc = registry.view<TransformComponent, PolygonCollider2DComponent>();
			viewpc.each([&](auto entityID, auto& tc, auto& pc2d)
				{
					if (pc2d.Vertices.size() < 2) return; 
					Entity e{ entityID, scene };
					glm::mat4 worldTransform = e.GetWorldTransform();

					glm::mat4 colliderTransform = worldTransform
						* glm::translate(glm::mat4(1.0f), glm::vec3(pc2d.Offset, 0.001f));
					glm::vec4 greenColor = { 0.0f, 1.0f, 0.0f, 1.0f }; 
					for (size_t i = 0; i < pc2d.Vertices.size(); i++)
					{
						glm::vec3 p0 = colliderTransform * glm::vec4(pc2d.Vertices[i], 0.0f, 1.0f);
						glm::vec3 p1 = colliderTransform * glm::vec4(pc2d.Vertices[(i + 1) % pc2d.Vertices.size()], 0.0f, 1.0f);
						Renderer2D::DrawLine(p0, p1, greenColor);
					}
				});

			// =================================================================
			// 3D Physics Colliders (Wireframe)
			// =================================================================
			auto decomposeWorldTRS = [](const glm::mat4& world, glm::vec3& outPos, glm::quat& outRot, glm::vec3& outScale)
				{
					glm::vec3 skew;
					glm::vec4 perspective;
					glm::decompose(world, outScale, outRot, outPos, skew, perspective);
					outRot = glm::normalize(outRot);
					outScale = glm::max(glm::abs(outScale), glm::vec3(0.001f));
				};

			auto drawArc = [](const glm::vec3& center, const glm::vec3& axisU, const glm::vec3& axisV,
				float radius, float startAngle, float endAngle, int segments, const glm::vec4& color)
				{
					float step = (endAngle - startAngle) / (float)segments;
					glm::vec3 prev = center + (axisU * std::cos(startAngle) + axisV * std::sin(startAngle)) * radius;
					for (int i = 1; i <= segments; i++)
					{
						float angle = startAngle + step * (float)i;
						glm::vec3 next = center + (axisU * std::cos(angle) + axisV * std::sin(angle)) * radius;
						Renderer2D::DrawLine(prev, next, color);
						prev = next;
					}
				};

			auto getColliderColor = [](bool isTrigger) -> glm::vec4
				{
					return isTrigger ? glm::vec4(0.2f, 1.0f, 0.8f, 1.0f) : glm::vec4(0.0f, 1.0f, 0.0f, 1.0f);
				};

			auto viewBox3D = registry.view<TransformComponent, BoxCollider3DComponent>();
			viewBox3D.each([&](auto entityID, auto&, auto& bc3d)
				{
					Entity e{ entityID, scene };
					glm::vec3 worldPos, absScale;
					glm::quat worldRot;
					decomposeWorldTRS(e.GetWorldTransform(), worldPos, worldRot, absScale);

					glm::vec3 halfExtents = glm::max(glm::abs(bc3d.Size) * absScale * 0.5f, glm::vec3(0.01f));
					glm::vec3 scaledOffset = bc3d.Offset * absScale;
					glm::mat4 rotMat = glm::toMat4(worldRot);
					glm::mat4 colliderMat = glm::translate(glm::mat4(1.0f), worldPos)
						* rotMat
						* glm::translate(glm::mat4(1.0f), scaledOffset);

					glm::vec3 corners[8] = {
						{ -halfExtents.x, -halfExtents.y, -halfExtents.z },
						{  halfExtents.x, -halfExtents.y, -halfExtents.z },
						{  halfExtents.x,  halfExtents.y, -halfExtents.z },
						{ -halfExtents.x,  halfExtents.y, -halfExtents.z },
						{ -halfExtents.x, -halfExtents.y,  halfExtents.z },
						{  halfExtents.x, -halfExtents.y,  halfExtents.z },
						{  halfExtents.x,  halfExtents.y,  halfExtents.z },
						{ -halfExtents.x,  halfExtents.y,  halfExtents.z }
					};
					for (int i = 0; i < 8; i++)
						corners[i] = glm::vec3(colliderMat * glm::vec4(corners[i], 1.0f));

					glm::vec4 color = getColliderColor(bc3d.IsTrigger);
					Renderer2D::DrawLine(corners[0], corners[1], color); Renderer2D::DrawLine(corners[1], corners[2], color);
					Renderer2D::DrawLine(corners[2], corners[3], color); Renderer2D::DrawLine(corners[3], corners[0], color);

					Renderer2D::DrawLine(corners[4], corners[5], color); Renderer2D::DrawLine(corners[5], corners[6], color);
					Renderer2D::DrawLine(corners[6], corners[7], color); Renderer2D::DrawLine(corners[7], corners[4], color);

					Renderer2D::DrawLine(corners[0], corners[4], color); Renderer2D::DrawLine(corners[1], corners[5], color);
					Renderer2D::DrawLine(corners[2], corners[6], color); Renderer2D::DrawLine(corners[3], corners[7], color);
				}
			);

			auto viewSphere3D = registry.view<TransformComponent, SphereCollider3DComponent>();
			viewSphere3D.each([&](auto entityID, auto&, auto& sc3d)
				{
					Entity e{ entityID, scene };
					glm::vec3 worldPos, absScale;
					glm::quat worldRot;
					decomposeWorldTRS(e.GetWorldTransform(), worldPos, worldRot, absScale);

					float maxScale = std::max({ absScale.x, absScale.y, absScale.z });
					float radius = std::max(std::abs(sc3d.Radius) * maxScale, 0.01f);
					glm::vec3 center = worldPos + worldRot * (sc3d.Offset * absScale);

					glm::vec3 axisX = worldRot * glm::vec3(1.0f, 0.0f, 0.0f);
					glm::vec3 axisY = worldRot * glm::vec3(0.0f, 1.0f, 0.0f);
					glm::vec3 axisZ = worldRot * glm::vec3(0.0f, 0.0f, 1.0f);

					glm::vec4 color = getColliderColor(sc3d.IsTrigger);
					constexpr int kSegments = 24;
					const float twoPi = glm::two_pi<float>();
					drawArc(center, axisX, axisY, radius, 0.0f, twoPi, kSegments, color);
					drawArc(center, axisX, axisZ, radius, 0.0f, twoPi, kSegments, color);
					drawArc(center, axisY, axisZ, radius, 0.0f, twoPi, kSegments, color);
				}
			);

			auto drawWireCapsule = [&](const glm::mat4& worldTransform, const glm::vec3& offset, float capRadius, float capHeight, const glm::vec4& color)
				{
					glm::vec3 worldPos, absScale;
					glm::quat worldRot;
					decomposeWorldTRS(worldTransform, worldPos, worldRot, absScale);

					float radialScale = std::max(absScale.x, absScale.z);
					float radius = std::max(std::abs(capRadius) * radialScale, 0.01f);
					float totalHeight = std::max(std::abs(capHeight) * absScale.y, radius * 2.0f + 0.002f);
					float halfCyl = std::max((totalHeight * 0.5f) - radius, 0.001f);

					glm::vec3 center = worldPos + worldRot * (offset * absScale);
					glm::vec3 axisX = worldRot * glm::vec3(1.0f, 0.0f, 0.0f);
					glm::vec3 axisY = worldRot * glm::vec3(0.0f, 1.0f, 0.0f);
					glm::vec3 axisZ = worldRot * glm::vec3(0.0f, 0.0f, 1.0f);

					glm::vec3 topCenter = center + axisY * halfCyl;
					glm::vec3 bottomCenter = center - axisY * halfCyl;

					constexpr int kRingSegments = 20;
					constexpr int kArcSegments = 10;
					const float pi = glm::pi<float>();
					const float twoPi = glm::two_pi<float>();

					drawArc(topCenter, axisX, axisZ, radius, 0.0f, twoPi, kRingSegments, color);
					drawArc(bottomCenter, axisX, axisZ, radius, 0.0f, twoPi, kRingSegments, color);

					Renderer2D::DrawLine(bottomCenter + axisX * radius, topCenter + axisX * radius, color);
					Renderer2D::DrawLine(bottomCenter - axisX * radius, topCenter - axisX * radius, color);
					Renderer2D::DrawLine(bottomCenter + axisZ * radius, topCenter + axisZ * radius, color);
					Renderer2D::DrawLine(bottomCenter - axisZ * radius, topCenter - axisZ * radius, color);

					drawArc(topCenter, axisX, axisY, radius, 0.0f, pi, kArcSegments, color);
					drawArc(topCenter, axisZ, axisY, radius, 0.0f, pi, kArcSegments, color);
					drawArc(bottomCenter, axisX, axisY, radius, pi, twoPi, kArcSegments, color);
					drawArc(bottomCenter, axisZ, axisY, radius, pi, twoPi, kArcSegments, color);
				};

			auto viewCapsule3D = registry.view<TransformComponent, CapsuleCollider3DComponent>();
			viewCapsule3D.each([&](auto entityID, auto&, auto& cc3d)
				{
					Entity e{ entityID, scene };
					drawWireCapsule(e.GetWorldTransform(), cc3d.Offset, cc3d.Radius, cc3d.Height, getColliderColor(cc3d.IsTrigger));
				}
			);

			auto viewCharacter3D = registry.view<TransformComponent, CharacterController3DComponent>();
			viewCharacter3D.each([&](auto entityID, auto&, auto& cc)
				{
					Entity e{ entityID, scene };
					drawWireCapsule(e.GetWorldTransform(), cc.Offset, cc.Radius, cc.Height, { 0.0f, 1.0f, 0.5f, 1.0f });
				}
			);

			auto viewMesh3D = registry.view<TransformComponent, MeshCollider3DComponent>();
			viewMesh3D.each([&](auto entityID, auto&, auto& mc3d)
				{
					Entity e{ entityID, scene };
					Ref<Mesh> meshAsset = nullptr;
					if (mc3d.MeshHandle != 0)
					{
						if (!mc3d.MeshAsset)
							mc3d.MeshAsset = ResourceManager::Get<Mesh>(mc3d.MeshHandle);
						meshAsset = mc3d.MeshAsset;
					}
					else if (e.HasComponent<MeshComponent>())
					{
						auto& meshComp = e.GetComponent<MeshComponent>();
						if (!meshComp.MeshAsset && meshComp.MeshHandle != 0)
							meshComp.MeshAsset = ResourceManager::Get<Mesh>(meshComp.MeshHandle);
						meshAsset = meshComp.MeshAsset;
					}

					if (!meshAsset || !meshAsset->IsLoaded())
						return;

					glm::vec3 worldPos, absScale;
					glm::quat worldRot;
					decomposeWorldTRS(e.GetWorldTransform(), worldPos, worldRot, absScale);

					glm::mat4 baseMat = glm::translate(glm::mat4(1.0f), worldPos)
						* glm::toMat4(worldRot)
						* glm::translate(glm::mat4(1.0f), mc3d.Offset * absScale)
						* glm::scale(glm::mat4(1.0f), absScale);

					glm::vec4 color = getColliderColor(mc3d.IsTrigger);

					if (mc3d.Convex)
					{
						if (mc3d.DebugHullSourceMesh != meshAsset.get() || mc3d.DebugHullSubmeshIndex != mc3d.SubmeshIndex)
						{
							Physics3DSystem::BuildConvexHullDebugEdges(*meshAsset, mc3d.SubmeshIndex, mc3d.DebugHullEdges);
							mc3d.DebugHullSourceMesh = meshAsset.get();
							mc3d.DebugHullSubmeshIndex = mc3d.SubmeshIndex;
						}

						for (size_t i = 0; i + 1 < mc3d.DebugHullEdges.size(); i += 2)
						{
							glm::vec3 p0 = glm::vec3(baseMat * glm::vec4(mc3d.DebugHullEdges[i + 0], 1.0f));
							glm::vec3 p1 = glm::vec3(baseMat * glm::vec4(mc3d.DebugHullEdges[i + 1], 1.0f));
							Renderer2D::DrawLine(p0, p1, color);
						}
						return;
					}

					const auto& submeshes = meshAsset->GetSubmeshes();

					size_t totalTris = 0;
					for (size_t s = 0; s < submeshes.size(); ++s)
					{
						if (mc3d.SubmeshIndex >= 0 && (int)s != mc3d.SubmeshIndex) continue;
						if (submeshes[s].IsSkinned) continue;
						totalTris += submeshes[s].CollisionIndices.size() / 3;
					}

					constexpr size_t kMaxDebugTriangles = 1500;
					size_t step = (totalTris > kMaxDebugTriangles) ? std::max<size_t>(1, totalTris / kMaxDebugTriangles) : 1;
					size_t triCounter = 0;

					for (size_t s = 0; s < submeshes.size(); ++s)
					{
						if (mc3d.SubmeshIndex >= 0 && (int)s != mc3d.SubmeshIndex) continue;
						const auto& sub = submeshes[s];
						if (sub.IsSkinned || sub.CollisionPositions.empty() || sub.CollisionIndices.size() < 3) continue;

						glm::mat4 subMat = baseMat * sub.LocalTransform;
						for (size_t idx = 0; idx + 2 < sub.CollisionIndices.size(); idx += 3)
						{
							if ((triCounter++ % step) != 0)
								continue;

							uint32_t i0 = sub.CollisionIndices[idx + 0];
							uint32_t i1 = sub.CollisionIndices[idx + 1];
							uint32_t i2 = sub.CollisionIndices[idx + 2];
							if (i0 >= sub.CollisionPositions.size() || i1 >= sub.CollisionPositions.size() || i2 >= sub.CollisionPositions.size())
								continue;

							glm::vec3 p0 = glm::vec3(subMat * glm::vec4(sub.CollisionPositions[i0], 1.0f));
							glm::vec3 p1 = glm::vec3(subMat * glm::vec4(sub.CollisionPositions[i1], 1.0f));
							glm::vec3 p2 = glm::vec3(subMat * glm::vec4(sub.CollisionPositions[i2], 1.0f));
							Renderer2D::DrawLine(p0, p1, color);
							Renderer2D::DrawLine(p1, p2, color);
							Renderer2D::DrawLine(p2, p0, color);
						}
					}
				});

			Renderer2D::EndScene();
        }

        if (m_ShowStats)
        {
			Renderer2D::SetRecordStats(false);

			auto sceneStats = GetStats(scene);
			auto renderStats = Renderer2D::GetStats();
			
			// Overlay virtual viewport (1080p height)
			float aspectRatio = static_cast<float>(scene->GetViewportWidth()) / static_cast<float>(scene->GetViewportHeight());
			float refHeight = 1080.0f;
			float refWidth = refHeight * aspectRatio;

			glm::mat4 projection = glm::ortho(0.0f, refWidth, 0.0f, refHeight, -1.0f, 1.0f);
			Renderer2D::BeginScene(projection);

			std::string debugStr = "FPS: " + std::to_string((int)Application::Get().GetAverageFPS()) + "\n";
			debugStr += "Renderer Stats:\n";
			debugStr += "  Draw Calls: " + std::to_string(renderStats.DrawCalls) + "\n";
			debugStr += "  Quads: " + std::to_string(renderStats.QuadCount) + "\n";

			if (auto renderSystem = scene->GetSystem<Render2DSystem>())
			{
				debugStr += "\nRender Settings:\n";
				debugStr += "  Lighting: " + std::string(renderSystem->IsLightingEnabled() ? "ON" : "OFF") + "\n";
				debugStr += "  Shadows:  " + std::string(renderSystem->IsShadowsEnabled() ? "ON" : "OFF") +
					" (" + std::to_string(renderSystem->GetShadowBlurIterations()) + " blur)\n";
			}
			if (auto sceneRenderer = scene->GetSceneRenderer())
			{
				const auto& pp = sceneRenderer->GetPostProcessSettings();
				debugStr += "  Bloom:    " + std::string(pp.BloomEnabled ? "ON" : "OFF") +
					" (" + std::to_string(pp.BloomIterations) + " iters)\n";
			}

			debugStr += "\nScene Stats:\n";
			debugStr += "  Entities: " + std::to_string(sceneStats.TotalEntities) + "\n";
			debugStr += "  Scripts: " + std::to_string(sceneStats.ScriptUpdates) + "\n";
			debugStr += "  Particles: " + std::to_string(sceneStats.ActiveParticles);

			float fontSize = 32.0f;
			glm::mat4 transform = glm::translate(glm::mat4(1.0f), { 20.0f, refHeight - 100.0f, 0.0f });
			transform = glm::scale(transform, { fontSize, fontSize, 1.0f });

			Renderer2D::DrawString(debugStr, Font::GetDefault(), transform, { 1.0f, 1.0f, 1.0f, 1.0f }, 0.0f, 0.0f, -1, 0);

			Renderer2D::EndScene();
			Renderer2D::SetRecordStats(true);
        }

		if (m_ShowCustomShadowCaster && beginDebugScene())
		{
			auto& registry = scene->GetEntityRegistry();

			auto viewShadow = registry.view<TransformComponent, ShadowCaster2DComponent>();
			viewShadow.each([&](auto entity, auto& tc, auto& caster)
				{
					if (caster.CustomShape.empty()) return;
					Entity e{ entity, scene };
					glm::mat4 worldTransform = e.GetWorldTransform();
					glm::vec4 magentaColor = { 1.0f, 0.0f, 1.0f, 1.0f };
					for (size_t i = 0; i < caster.CustomShape.size(); i++)
					{
						glm::vec3 p0 = worldTransform * glm::vec4(caster.CustomShape[i], 0.0f, 1.0f);
						glm::vec3 p1 = worldTransform * glm::vec4(caster.CustomShape[(i + 1) % caster.CustomShape.size()], 0.0f, 1.0f);
						Renderer2D::DrawLine(p0, p1, magentaColor);
					}
				});

			Renderer2D::EndScene();
		}

		if (s_ShowFlockingGrid && beginDebugScene())
		{
			auto flockingSystem = scene->GetSystem<FlockingSystem>();
			if (flockingSystem)
			{
				const auto& spatialHash = flockingSystem->GetSpatialHash();
				float cellSize = spatialHash.GetCellSize();
				for (const auto& [key, entities] : spatialHash.GetGrid())
				{
					if (entities.empty()) continue; 
					int cellX, cellY;
					spatialHash.GetCellCoordinates(key, cellX, cellY);

					glm::vec2 center = { (cellX * cellSize) + (cellSize * 0.5f),
										 (cellY * cellSize) + (cellSize * 0.5f) };

					glm::vec3 pos = { center.x, center.y, 0.5f };

					glm::mat4 transform = glm::translate(glm::mat4(1.0f), pos) * glm::scale(glm::mat4(1.0f), { cellSize, cellSize, 1.0f });
					Renderer2D::DrawRect(transform, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f));
				}
			}

			Renderer2D::EndScene();
		}

		if (m_ShowNavGrid && beginDebugScene())
		{
			Ref<NavGrid> navGrid = nullptr;
			if (auto pfSystem = scene->GetSystem<PathfindingSystem>()) {
				navGrid = pfSystem->GetNavGrid();
			}

			if (navGrid)
			{
				float cellSize = navGrid->GetCellSize();
				int width = navGrid->GetWidth();
				int height = navGrid->GetHeight();
				
				glm::vec4 redColor = { 1.0f, 0.0f, 0.0f, 0.5f }; 

				for (int y = 0; y < height; y++)
				{
					for (int x = 0; x < width; x++)
					{
						if (!navGrid->IsWalkable(x, y))
						{
							glm::vec2 worldPos = navGrid->GetWorldPosition(x, y);
							glm::mat4 transform = glm::translate(glm::mat4(1.0f), glm::vec3(worldPos, 0.01f)) 
												* glm::scale(glm::mat4(1.0f), glm::vec3(cellSize * 0.9f, cellSize * 0.9f, 1.0f));
							Renderer2D::DrawRect(transform, redColor);
						}
					}
				}
			}

			Renderer2D::EndScene();
		}

		if (m_ShowNavMesh3D && beginDebugScene())
		{
			if (auto nav3D = scene->GetSystem<NavMesh3DSystem>())
			{
				const auto& edges = nav3D->GetDebugEdges();
				const glm::vec4 boundaryColor = { 0.1f, 0.95f, 1.0f, 0.95f };
				const glm::vec4 internalColor = { 0.2f, 0.6f, 1.0f, 0.45f };

				for (const auto& edge : edges)
					Renderer2D::DrawLine(edge.A, edge.B, edge.IsBoundary ? boundaryColor : internalColor);
			}

			Renderer2D::EndScene();
		}

		if (m_Show3DBounds && beginDebugScene())
		{
			auto drawWireAABB = [](const glm::mat4& modelMatrix, const AABB& localBounds, const glm::vec4& color)
				{
					if (!localBounds.IsValid()) return;

					glm::vec3 localCenter = (localBounds.Min + localBounds.Max) * 0.5f;
					glm::vec3 localExtents = (localBounds.Max - localBounds.Min) * 0.5f;
					glm::vec3 worldCenter = glm::vec3(modelMatrix * glm::vec4(localCenter, 1.0f));

					glm::vec3 right = glm::abs(glm::vec3(modelMatrix[0])) * localExtents.x;
					glm::vec3 up = glm::abs(glm::vec3(modelMatrix[1])) * localExtents.y;
					glm::vec3 forward = glm::abs(glm::vec3(modelMatrix[2])) * localExtents.z;
					glm::vec3 e = right + up + forward;

					glm::vec3 mn = worldCenter - e;
					glm::vec3 mx = worldCenter + e;

					glm::vec3 c[8] = {
						{ mn.x, mn.y, mn.z }, { mx.x, mn.y, mn.z },
						{ mx.x, mx.y, mn.z }, { mn.x, mx.y, mn.z },
						{ mn.x, mn.y, mx.z }, { mx.x, mn.y, mx.z },
						{ mx.x, mx.y, mx.z }, { mn.x, mx.y, mx.z }
					};

					Renderer2D::DrawLine(c[0], c[1], color); Renderer2D::DrawLine(c[1], c[2], color);
					Renderer2D::DrawLine(c[2], c[3], color); Renderer2D::DrawLine(c[3], c[0], color);

					Renderer2D::DrawLine(c[4], c[5], color); Renderer2D::DrawLine(c[5], c[6], color);
					Renderer2D::DrawLine(c[6], c[7], color); Renderer2D::DrawLine(c[7], c[4], color);

					Renderer2D::DrawLine(c[0], c[4], color); Renderer2D::DrawLine(c[1], c[5], color);
					Renderer2D::DrawLine(c[2], c[6], color); Renderer2D::DrawLine(c[3], c[7], color);
				};

			static const AABB s_CubeBounds = { glm::vec3(-0.5f), glm::vec3(0.5f) };
			glm::vec4 boundsColor = { 0.2f, 0.9f, 1.0f, 1.0f };

			auto& registry = scene->GetEntityRegistry();
			auto meshView = registry.view<TransformComponent, MeshComponent>(entt::exclude<RectTransformComponent>);
			meshView.each([&](auto entityID, auto& tc, auto& mesh)
				{
					if (!mesh.Visible) return;
					Entity e{ entityID, scene };
					glm::mat4 worldTx = e.GetWorldTransform();

					if (mesh.Type == MeshComponent::PrimitiveType::Cube)
					{
						drawWireAABB(worldTx, s_CubeBounds, boundsColor);
					}
					else if (mesh.Type == MeshComponent::PrimitiveType::Model && mesh.MeshAsset && mesh.MeshAsset->IsLoaded())
					{
						const auto* animComp = registry.try_get<Animator3DComponent>(entityID);
						bool hasAnimPose = (animComp && !animComp->BoneMatrices.empty());
						bool drewSkinnedBounds = false;

						for (const auto& sub : mesh.MeshAsset->GetSubmeshes())
						{
							if (sub.IsSkinned)
							{
								if (!drewSkinnedBounds)
								{
									const AABB& skinnedBounds = (hasAnimPose && animComp->DynamicBounds.IsValid())
										? animComp->DynamicBounds
										: mesh.MeshAsset->GetSkeleton().BindPoseBounds;
									drawWireAABB(worldTx, skinnedBounds, boundsColor);
									drewSkinnedBounds = true;
								}
							}
							else
							{
								glm::mat4 subLocalTx = sub.LocalTransform;
								if (animComp && sub.NodeIndex >= 0 && sub.NodeIndex < (int)animComp->NodeGlobalTransforms.size())
									subLocalTx = animComp->NodeGlobalTransforms[sub.NodeIndex];
								drawWireAABB(worldTx * subLocalTx, sub.BoundingBox, boundsColor);
							}
						}
					}
				});

			Renderer2D::EndScene();
		}
	}

	void DebugSystem::DrawCameraBounds(Scene* scene)
	{
		if (!m_UseCustomCamera) return;

		Entity cam = scene->GetPrimaryCameraEntity();
		if (!cam) return;

		auto& camera = cam.GetComponent<CameraComponent>().Camera;
		glm::mat4 worldTx = cam.GetWorldTransform();

		glm::vec3 worldPos, scale, skew;
		glm::quat worldRot;
		glm::vec4 perspective;
		glm::decompose(worldTx, scale, worldRot, worldPos, skew, perspective);
		worldRot = glm::normalize(worldRot);

		glm::mat4 camPose = glm::translate(glm::mat4(1.0f), worldPos) * glm::toMat4(worldRot);
		glm::vec4 color = { 0.0f, 1.0f, 0.0f, 1.0f };

		Renderer2D::BeginScene(m_CustomViewProj);

		float aspectRatio = camera.GetAspectRatio();
		if (aspectRatio <= 0.0f) aspectRatio = 16.0f / 9.0f;

		if (camera.GetProjectionType() == SceneCamera::ProjectionType::Orthographic)
		{
			float height = camera.GetOrthographicSize();
			float width = height * aspectRatio;
			glm::mat4 debugTransform = camPose * glm::scale(glm::mat4(1.0f), { width, height, 1.0f });
			Renderer2D::DrawRect(debugTransform, color);
		}
		else
		{
			float fov = camera.GetPerspectiveVerticalFOV();
			float nearD = std::max(camera.GetPerspectiveNearClip(), 0.01f);
			const bool isCameraSelected = (m_SelectedEntityID == (uint32_t)(entt::entity)cam);
			float farD = isCameraSelected
				? camera.GetPerspectiveFarClip()
				: std::min(camera.GetPerspectiveFarClip(), 5.0f);
			if (farD <= nearD) farD = nearD + 1.0f;

			float tanHalfFov = std::tan(fov * 0.5f);
			float nh = nearD * tanHalfFov;
			float nw = nh * aspectRatio;
			float fh = farD * tanHalfFov;
			float fw = fh * aspectRatio;

			glm::vec3 n[4] = {
				glm::vec3(camPose * glm::vec4(-nw, -nh, -nearD, 1.0f)),
				glm::vec3(camPose * glm::vec4(nw, -nh, -nearD, 1.0f)),
				glm::vec3(camPose * glm::vec4(nw,  nh, -nearD, 1.0f)),
				glm::vec3(camPose * glm::vec4(-nw,  nh, -nearD, 1.0f))
			};
			glm::vec3 f[4] = {
				glm::vec3(camPose * glm::vec4(-fw, -fh, -farD, 1.0f)),
				glm::vec3(camPose * glm::vec4(fw, -fh, -farD, 1.0f)),
				glm::vec3(camPose * glm::vec4(fw,  fh, -farD, 1.0f)),
				glm::vec3(camPose * glm::vec4(-fw,  fh, -farD, 1.0f))
			};

			for (int i = 0; i < 4; i++)
			{
				int next = (i + 1) % 4;
				Renderer2D::DrawLine(n[i], n[next], color);
				Renderer2D::DrawLine(f[i], f[next], color);
				Renderer2D::DrawLine(n[i], f[i], color);
			}
		}

		Renderer2D::EndScene();
	}

	void DebugSystem::DrawEditorGizmos(Scene* scene, const glm::vec3& cameraPos, const glm::quat& cameraOrientation, bool isOrtho)
	{
		if (!m_UseCustomCamera || !m_ShowEditorGizmos || !scene)
			return;

		RenderCommand::SetDepthTest(false);
		RenderCommand::SetCullMode(CullMode::None);
		RenderCommand::EnableEntityIDWriting(true);
		Renderer2D::BeginScene(m_CustomViewProj);

		glm::mat4 billboardRot = glm::toMat4(cameraOrientation);
		auto& registry = scene->GetEntityRegistry();

		auto computeIconSize = [&](const glm::vec3& worldPos) -> float
			{
				if (isOrtho)
					return 0.45f;
				float dist = glm::length(worldPos - cameraPos);
				if (dist < 0.35f)
					return 0.0f;
				return std::clamp(dist * 0.045f, 0.25f, 1.4f);
			};

		auto drawSelectableIcon = [&](const glm::vec3& pos, float size, const glm::vec4& color, int entityID)
			{
				if (size <= 0.0f)
					return;

				glm::mat4 tx = glm::translate(glm::mat4(1.0f), pos) * billboardRot * glm::scale(glm::mat4(1.0f), glm::vec3(size));
				Renderer2D::DrawCircle(tx, glm::vec4(color.r, color.g, color.b, 0.35f), 1.0f, 0.08f, entityID);
				Renderer2D::DrawCircle(tx, glm::vec4(color.r, color.g, color.b, 0.95f), 0.18f, 0.03f, entityID);

				glm::mat4 coreTx = glm::translate(glm::mat4(1.0f), pos) * billboardRot * glm::scale(glm::mat4(1.0f), glm::vec3(size * 0.4f));
				Renderer2D::DrawCircle(coreTx, glm::vec4(1.0f, 1.0f, 1.0f, 0.95f), 1.0f, 0.1f, entityID);
			};

		auto drawWireRing = [](const glm::vec3& center, const glm::vec3& axisU, const glm::vec3& axisV, float radius, int segments, const glm::vec4& color)
			{
				float step = glm::two_pi<float>() / (float)segments;
				glm::vec3 prev = center + axisU * radius;
				for (int i = 1; i <= segments; ++i)
				{
					float a = step * (float)i;
					glm::vec3 next = center + (axisU * std::cos(a) + axisV * std::sin(a)) * radius;
					Renderer2D::DrawLine(prev, next, color, -1);
					prev = next;
				}
			};

		// 1. Directional Lights
		registry.view<TransformComponent, DirectionalLightComponent>().each([&](auto entityID, auto&, auto& dl)
			{
				Entity e{ entityID, scene };
				glm::mat4 worldTx = e.GetWorldTransform();
				glm::vec3 pos = glm::vec3(worldTx[3]);
				glm::vec3 forward = -glm::normalize(glm::vec3(worldTx[2]));
				glm::vec3 right = glm::normalize(glm::vec3(worldTx[0]));
				glm::vec3 up = glm::normalize(glm::vec3(worldTx[1]));

				float size = computeIconSize(pos);
				glm::vec4 col = dl.Enabled ? glm::vec4(dl.Color, 1.0f) : glm::vec4(0.35f, 0.35f, 0.35f, 0.45f);
				drawSelectableIcon(pos, size, col, (int)(uint32_t)entityID);

				bool selected = ((uint32_t)entityID == m_SelectedEntityID);
				float rayLen = selected ? 2.5f : std::max(size * 1.6f, 0.75f);
				Renderer2D::DrawLine(pos, pos + forward * rayLen, col, -1);
				if (selected)
				{
					float r = 0.25f;
					Renderer2D::DrawLine(pos + right * r, pos + right * r + forward * rayLen, col, -1);
					Renderer2D::DrawLine(pos - right * r, pos - right * r + forward * rayLen, col, -1);
					Renderer2D::DrawLine(pos + up * r, pos + up * r + forward * rayLen, col, -1);
					Renderer2D::DrawLine(pos - up * r, pos - up * r + forward * rayLen, col, -1);
				}
			});

		// 2. Point Lights 3D
		registry.view<TransformComponent, PointLight3DComponent>().each([&](auto entityID, auto&, auto& pl)
			{
				Entity e{ entityID, scene };
				glm::vec3 pos = glm::vec3(e.GetWorldTransform()[3]);
				float size = computeIconSize(pos);
				glm::vec4 col = pl.Enabled ? glm::vec4(pl.Color, 1.0f) : glm::vec4(0.35f, 0.35f, 0.35f, 0.45f);
				drawSelectableIcon(pos, size, col, (int)(uint32_t)entityID);

				if ((uint32_t)entityID == m_SelectedEntityID && pl.Radius > 0.01f)
				{
					glm::vec4 rangeCol(pl.Color, 0.55f);
					drawWireRing(pos, { 1,0,0 }, { 0,1,0 }, pl.Radius, 28, rangeCol);
					drawWireRing(pos, { 1,0,0 }, { 0,0,1 }, pl.Radius, 28, rangeCol);
					drawWireRing(pos, { 0,1,0 }, { 0,0,1 }, pl.Radius, 28, rangeCol);
				}
			});

		// 3. Spot Lights 3D
		registry.view<TransformComponent, SpotLight3DComponent>().each([&](auto entityID, auto&, auto& sl)
			{
				Entity e{ entityID, scene };
				glm::mat4 worldTx = e.GetWorldTransform();
				glm::vec3 pos = glm::vec3(worldTx[3]);
				glm::vec3 forward = -glm::normalize(glm::vec3(worldTx[2]));
				glm::vec3 right = glm::normalize(glm::vec3(worldTx[0]));
				glm::vec3 up = glm::normalize(glm::vec3(worldTx[1]));

				float size = computeIconSize(pos);
				glm::vec4 col = sl.Enabled ? glm::vec4(sl.Color, 1.0f) : glm::vec4(0.35f, 0.35f, 0.35f, 0.45f);
				drawSelectableIcon(pos, size, col, (int)(uint32_t)entityID);

				bool selected = ((uint32_t)entityID == m_SelectedEntityID);
				float coneLen = selected ? std::min(sl.Range, 25.0f) : std::max(size * 1.5f, 0.65f);
				float outerRad = coneLen * std::tan(glm::radians(std::clamp(sl.OuterConeAngle, 1.0f, 89.0f)));
				glm::vec3 endCenter = pos + forward * coneLen;

				if (selected)
				{
					drawWireRing(endCenter, right, up, outerRad, 24, col);
					Renderer2D::DrawLine(pos, endCenter + right * outerRad, col, -1);
					Renderer2D::DrawLine(pos, endCenter - right * outerRad, col, -1);
					Renderer2D::DrawLine(pos, endCenter + up * outerRad, col, -1);
					Renderer2D::DrawLine(pos, endCenter - up * outerRad, col, -1);

					float innerRad = coneLen * std::tan(glm::radians(std::clamp(sl.InnerConeAngle, 0.5f, sl.OuterConeAngle)));
					drawWireRing(endCenter, right, up, innerRad, 20, glm::vec4(1.0f, 1.0f, 1.0f, 0.6f));
				}
				else
				{
					Renderer2D::DrawLine(pos, endCenter, col, -1);
				}
			});

		// 4. Point Lights 2D
		registry.view<TransformComponent, PointLight2DComponent>().each([&](auto entityID, auto&, auto& pl2d)
			{
				Entity e{ entityID, scene };
				glm::vec3 pos = glm::vec3(e.GetWorldTransform()[3]);
				float size = computeIconSize(pos);
				glm::vec4 col(pl2d.Color, 1.0f);
				drawSelectableIcon(pos, size, col, (int)(uint32_t)entityID);

				if ((uint32_t)entityID == m_SelectedEntityID && pl2d.Radius > 0.01f)
					drawWireRing(pos, { 1,0,0 }, { 0,1,0 }, pl2d.Radius, 28, glm::vec4(pl2d.Color, 0.6f));
			});

		// 5. Cameras (icona seleccionable per a totes les càmeres)
		registry.view<TransformComponent, CameraComponent>().each([&](auto entityID, auto&, auto&)
			{
				Entity e{ entityID, scene };
				glm::vec3 pos = glm::vec3(e.GetWorldTransform()[3]);
				float size = computeIconSize(pos);
				drawSelectableIcon(pos, size, { 0.35f, 0.85f, 1.0f, 1.0f }, (int)(uint32_t)entityID);
			});

		Renderer2D::EndScene();
		RenderCommand::SetDepthTest(true);
	}
}
