#include "R2Dpch.h"
#include "Physics3DSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/ScriptingComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Assets/ResourceManager.h"

#include "Runic2D/Core/App/Application.h"
#include "Runic2D/Core/Threading/JobSystem.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/quaternion.hpp>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

// Sempre incloure Jolt.h abans de qualsevol altra capçalera de Jolt
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/SimShapeFilter.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/CollideShape.h>

#include <bit>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <thread>

namespace Runic2D {

	namespace {

		static bool s_JoltInitialized = false;

		static void JoltTraceImpl(const char* inFMT, ...)
		{
			va_list list;
			va_start(list, inFMT);
			char buffer[1024];
			vsnprintf(buffer, sizeof(buffer), inFMT, list);
			va_end(list);
			R2D_CORE_TRACE("[Jolt] {0}", buffer);
		}

#ifdef JPH_ENABLE_ASSERTS
		static bool JoltAssertFailedImpl(const char* inExpression, const char* inMessage, const char* inFile, uint32_t inLine)
		{
			R2D_CORE_ERROR("[Jolt Assert] {0}:{1}: ({2}) {3}", inFile, inLine, inExpression, inMessage ? inMessage : "");
			return true; // Trenca al debugger
		}
#endif

		namespace BroadPhaseLayers
		{
			static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
			static constexpr JPH::BroadPhaseLayer MOVING(1);
			static constexpr uint32_t NUM_LAYERS = 2;
		}

		// Codifiquem ObjectLayer: bit 5 (32) = isStatic, bits 0..4 (0..31) = índex de capa
		static inline JPH::ObjectLayer MakeObjectLayer(Rigidbody3DComponent::BodyType type, uint32_t categoryBits)
		{
			uint32_t layerIdx = (categoryBits != 0) ? (uint32_t)std::countr_zero(categoryBits) : 0u;
			if (layerIdx >= 32u) layerIdx = 0u;
			uint16_t staticFlag = (type == Rigidbody3DComponent::BodyType::Static) ? 32u : 0u;
			return static_cast<JPH::ObjectLayer>(staticFlag | layerIdx);
		}

		static inline uint32_t GetLayerIndexFromObjectLayer(JPH::ObjectLayer layer)
		{
			return static_cast<uint32_t>(layer & 31u);
		}

		static inline uint64_t PackBodyUserData(entt::entity entity, uint32_t maskBits)
		{
			return (static_cast<uint64_t>(maskBits) << 32) | static_cast<uint64_t>(static_cast<uint32_t>(entity));
		}

		static inline entt::entity UnpackEntity(uint64_t userData)
		{
			return static_cast<entt::entity>(static_cast<uint32_t>(userData & 0xFFFFFFFFull));
		}

		static inline uint32_t UnpackMaskBits(uint64_t userData)
		{
			return static_cast<uint32_t>(userData >> 32);
		}

		class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface
		{
		public:
			virtual JPH::uint GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::NUM_LAYERS; }

			virtual JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override
			{
				return (inLayer >= 32) ? BroadPhaseLayers::NON_MOVING : BroadPhaseLayers::MOVING;
			}

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
			virtual const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override
			{
				switch ((JPH::BroadPhaseLayer::Type)inLayer)
				{
				case 0: return "NON_MOVING";
				case 1: return "MOVING";
				default: return "INVALID";
				}
			}
#endif
		};

		class ObjectVsBroadPhaseLayerFilterImpl final : public JPH::ObjectVsBroadPhaseLayerFilter
		{
		public:
			virtual bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override
			{
				if (inLayer1 >= 32)
					return inLayer2 == BroadPhaseLayers::MOVING;
				return true;
			}
		};

		class ObjectLayerPairFilterImpl final : public JPH::ObjectLayerPairFilter
		{
		public:
			virtual bool ShouldCollide(JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2) const override
			{
				// Dos cossos estàtics no col·lisionen entre si
				if (inObject1 >= 32 && inObject2 >= 32)
					return false;
				return true;
			}
		};

		class BitmaskSimShapeFilter final : public JPH::SimShapeFilter
		{
		public:
			virtual bool ShouldCollide(const JPH::Body& inBody1, const JPH::Shape*, const JPH::SubShapeID&,
				const JPH::Body& inBody2, const JPH::Shape*, const JPH::SubShapeID&) const override
			{
				uint32_t layer1 = GetLayerIndexFromObjectLayer(inBody1.GetObjectLayer());
				uint32_t layer2 = GetLayerIndexFromObjectLayer(inBody2.GetObjectLayer());
				uint32_t mask1 = UnpackMaskBits(inBody1.GetUserData());
				uint32_t mask2 = UnpackMaskBits(inBody2.GetUserData());
				return ((mask1 & (1u << layer2)) != 0u) && ((mask2 & (1u << layer1)) != 0u);
			}
		};

		struct PendingContactEvent
		{
			entt::entity EntityA = entt::null;
			entt::entity EntityB = entt::null;
			bool IsSensor = false;
		};

		class ContactListenerImpl final : public JPH::ContactListener
		{
		public:
			std::mutex Mutex;
			std::vector<PendingContactEvent> PendingEvents;

			virtual void OnContactAdded(const JPH::Body& inBody1, const JPH::Body& inBody2,
				const JPH::ContactManifold&, JPH::ContactSettings&) override
			{
				PendingContactEvent ev;
				ev.EntityA = UnpackEntity(inBody1.GetUserData());
				ev.EntityB = UnpackEntity(inBody2.GetUserData());
				ev.IsSensor = inBody1.IsSensor() || inBody2.IsSensor();

				std::lock_guard<std::mutex> lock(Mutex);
				PendingEvents.push_back(ev);
			}
		};

		class LayerMaskObjectLayerFilter final : public JPH::ObjectLayerFilter
		{
		public:
			explicit LayerMaskObjectLayerFilter(uint32_t mask) : m_Mask(mask) {}

			virtual bool ShouldCollide(JPH::ObjectLayer inLayer) const override
			{
				uint32_t layerIdx = GetLayerIndexFromObjectLayer(inLayer);
				return (m_Mask & (1u << layerIdx)) != 0u;
			}

		private:
			uint32_t m_Mask;
		};

		class QueryBodyFilter final : public JPH::BodyFilter
		{
		public:
			QueryBodyFilter(JPH::BodyID ignoreBodyID, bool hitTriggers)
				: m_IgnoreBodyID(ignoreBodyID), m_HitTriggers(hitTriggers) {
			}

			virtual bool ShouldCollide(const JPH::BodyID& inBodyID) const override
			{
				return inBodyID != m_IgnoreBodyID;
			}

			virtual bool ShouldCollideLocked(const JPH::Body& inBody) const override
			{
				if (!m_HitTriggers && inBody.IsSensor())
					return false;
				if (UnpackMaskBits(inBody.GetUserData()) == 0u)
					return false;
				return true;
			}

		private:
			JPH::BodyID m_IgnoreBodyID;
			bool m_HitTriggers;
		};

		static glm::mat4 ComputeWorldMatrix(Entity entity)
		{
			glm::mat4 world = entity.GetComponent<TransformComponent>().GetTransform();
			if (entity.HasComponent<RelationshipComponent>())
			{
				entt::entity parentID = entity.GetComponent<RelationshipComponent>().Parent;
				while (parentID != entt::null)
				{
					Entity parent{ parentID, entity.GetScene() };
					world = parent.GetComponent<TransformComponent>().GetTransform() * world;
					if (!parent.HasComponent<RelationshipComponent>())
						break;
					parentID = parent.GetComponent<RelationshipComponent>().Parent;
				}
			}
			return world;
		}

		static void DecomposeWorldTRS(const glm::mat4& world, glm::vec3& outPos, glm::quat& outRot, glm::vec3& outScale)
		{
			glm::vec3 skew;
			glm::vec4 perspective;
			glm::decompose(world, outScale, outRot, outPos, skew, perspective);
			outRot = glm::normalize(outRot);
		}

		static inline JPH::Vec3 ToJolt(const glm::vec3& v) { return JPH::Vec3(v.x, v.y, v.z); }
		static inline JPH::Quat ToJolt(const glm::quat& q) { return JPH::Quat(q.x, q.y, q.z, q.w); }
		static inline glm::vec3 ToGlm(const JPH::Vec3& v) { return glm::vec3(v.GetX(), v.GetY(), v.GetZ()); }
		static inline glm::quat ToGlm(const JPH::Quat& q) { return glm::quat(q.GetW(), q.GetX(), q.GetY(), q.GetZ()); }

		static JPH::ShapeRefC WrapOffsetShape(const JPH::ShapeRefC& innerShape, const glm::vec3& scaledOffset)
		{
			if (glm::length2(scaledOffset) <= 1e-8f)
				return innerShape;

			JPH::RotatedTranslatedShapeSettings rtSettings(ToJolt(scaledOffset), JPH::Quat::sIdentity(), innerShape);
			JPH::Shape::ShapeResult res = rtSettings.Create();
			return res.IsValid() ? res.Get() : innerShape;
		}

		struct BuiltColliderInfo
		{
			JPH::ShapeRefC Shape;
			float Friction = 0.5f;
			float Restitution = 0.0f;
			bool IsTrigger = false;
		};

		static Ref<Mesh> ResolveColliderMesh(Entity entity, MeshCollider3DComponent& mc)
		{
			if (mc.MeshHandle != 0)
			{
				if (!mc.MeshAsset)
					mc.MeshAsset = ResourceManager::Get<Mesh>(mc.MeshHandle);
				return mc.MeshAsset;
			}

			if (entity.HasComponent<MeshComponent>())
			{
				auto& meshComp = entity.GetComponent<MeshComponent>();
				if (!meshComp.MeshAsset && meshComp.MeshHandle != 0)
					meshComp.MeshAsset = ResourceManager::Get<Mesh>(meshComp.MeshHandle);
				return meshComp.MeshAsset;
			}

			return nullptr;
		}

		static JPH::ShapeRefC CreateConvexHullFromMesh(
			const Mesh& meshAsset,
			int submeshIndex,
			const glm::vec3& absScale,
			std::string* outError = nullptr)
		{
			const auto& submeshes = meshAsset.GetSubmeshes();
			glm::mat4 scaleMat = glm::scale(glm::mat4(1.0f), absScale);

			JPH::Array<JPH::Vec3> points;
			for (size_t s = 0; s < submeshes.size(); ++s)
			{
				if (submeshIndex >= 0 && (int)s != submeshIndex) continue;
				const auto& sub = submeshes[s];
				if (sub.IsSkinned || sub.CollisionPositions.empty()) continue;

				glm::mat4 tx = scaleMat * sub.LocalTransform;
				points.reserve(points.size() + sub.CollisionPositions.size());
				for (const glm::vec3& pos : sub.CollisionPositions)
				{
					glm::vec3 p = glm::vec3(tx * glm::vec4(pos, 1.0f));
					points.push_back(JPH::Vec3(p.x, p.y, p.z));
				}
			}

			if (points.empty())
				return nullptr;

			JPH::ConvexHullShapeSettings settings(points, JPH::cDefaultConvexRadius);
			JPH::Shape::ShapeResult res = settings.Create();

			if (!res.IsValid() && points.size() > (size_t)JPH::ConvexHullShape::cMaxPointsInHull)
			{
				JPH::Array<JPH::Vec3> sampled;
				sampled.reserve(JPH::ConvexHullShape::cMaxPointsInHull);
				size_t step = std::max<size_t>(1, points.size() / JPH::ConvexHullShape::cMaxPointsInHull);
				for (size_t i = 0; i < points.size() && sampled.size() < (size_t)JPH::ConvexHullShape::cMaxPointsInHull; i += step)
					sampled.push_back(points[i]);

				JPH::ConvexHullShapeSettings fallbackSettings(sampled, JPH::cDefaultConvexRadius);
				res = fallbackSettings.Create();
			}

			if (!res.IsValid())
			{
				if (outError)
					*outError = res.GetError().c_str();
				return nullptr;
			}

			return res.Get();
		}

		static JPH::ShapeRefC CreateCapsuleShape(float radius, float height, const glm::vec3& absScale, const glm::vec3& offset, std::string* outError = nullptr)
		{
			float radialScale = std::max(absScale.x, absScale.z);
			float r = std::max(std::abs(radius) * radialScale, 0.01f);
			float totalHeight = std::max(std::abs(height) * absScale.y, r * 2.0f + 0.002f);
			float halfCylinderHeight = std::max((totalHeight * 0.5f) - r, 0.001f);

			JPH::CapsuleShapeSettings settings(halfCylinderHeight, r);
			JPH::Shape::ShapeResult res = settings.Create();
			if (!res.IsValid())
			{
				if (outError)
					*outError = res.GetError().c_str();
				return nullptr;
			}
			return WrapOffsetShape(res.Get(), offset * absScale);
		}

		static BuiltColliderInfo BuildEntityShape(Entity entity, const glm::vec3& worldScale, bool allowConcaveMesh, bool& outPendingAsyncMesh)
		{
			outPendingAsyncMesh = false;
			BuiltColliderInfo info;
			glm::vec3 absScale = glm::max(glm::abs(worldScale), glm::vec3(0.001f));

			struct SubShapeEntry
			{
				JPH::ShapeRefC Shape;
				glm::vec3 ScaledOffset;
			};
			std::vector<SubShapeEntry> shapes;
			bool materialCaptured = false;

			auto captureMaterial = [&](float friction, float restitution, bool isTrigger)
				{
					if (!materialCaptured)
					{
						info.Friction = friction;
						info.Restitution = restitution;
						info.IsTrigger = isTrigger;
						materialCaptured = true;
					}
					else if (isTrigger)
					{
						info.IsTrigger = true;
					}
				};

			if (entity.HasComponent<BoxCollider3DComponent>())
			{
				const auto& bc = entity.GetComponent<BoxCollider3DComponent>();
				glm::vec3 halfExtents = glm::max(glm::abs(bc.Size) * absScale * 0.5f, glm::vec3(0.01f));
				float minExtent = std::min({ halfExtents.x, halfExtents.y, halfExtents.z });
				float convexRadius = std::min(JPH::cDefaultConvexRadius, minExtent * 0.5f);

				JPH::BoxShapeSettings settings(ToJolt(halfExtents), convexRadius);
				JPH::Shape::ShapeResult res = settings.Create();
				if (res.IsValid())
				{
					shapes.push_back({ res.Get(), bc.Offset * absScale });
					captureMaterial(bc.Friction, bc.Restitution, bc.IsTrigger);
				}
				else
				{
					R2D_CORE_WARN("Physics3DSystem: BoxCollider3D invàlid a '{0}': {1}", entity.GetComponent<TagComponent>().Tag, res.GetError().c_str());
				}
			}

			if (entity.HasComponent<SphereCollider3DComponent>())
			{
				const auto& sc = entity.GetComponent<SphereCollider3DComponent>();
				float maxScale = std::max({ absScale.x, absScale.y, absScale.z });
				float radius = std::max(std::abs(sc.Radius) * maxScale, 0.01f);

				JPH::SphereShapeSettings settings(radius);
				JPH::Shape::ShapeResult res = settings.Create();
				if (res.IsValid())
				{
					shapes.push_back({ res.Get(), sc.Offset * absScale });
					captureMaterial(sc.Friction, sc.Restitution, sc.IsTrigger);
				}
				else
				{
					R2D_CORE_WARN("Physics3DSystem: SphereCollider3D invàlid a '{0}': {1}", entity.GetComponent<TagComponent>().Tag, res.GetError().c_str());
				}
			}

			if (entity.HasComponent<CapsuleCollider3DComponent>())
			{
				const auto& cc = entity.GetComponent<CapsuleCollider3DComponent>();
				std::string capError;
				if (JPH::ShapeRefC capShape = CreateCapsuleShape(cc.Radius, cc.Height, absScale, glm::vec3(0.0f), &capError))
				{
					shapes.push_back({ capShape, cc.Offset * absScale });
					captureMaterial(cc.Friction, cc.Restitution, cc.IsTrigger);
				}
				else if (!capError.empty())
				{
					R2D_CORE_WARN("Physics3DSystem: CapsuleCollider3D invàlid a '{0}': {1}", entity.GetComponent<TagComponent>().Tag, capError);
				}
			}

			if (entity.HasComponent<MeshCollider3DComponent>())
			{
				auto& mc = entity.GetComponent<MeshCollider3DComponent>();
				Ref<Mesh> meshAsset = ResolveColliderMesh(entity, mc);

				if (!meshAsset)
				{
					R2D_CORE_WARN("Physics3DSystem: MeshCollider3D sense Mesh a '{0}'.", entity.GetComponent<TagComponent>().Tag);
				}
				else if (meshAsset->IsLoading())
				{
					outPendingAsyncMesh = true;
				}
				else if (meshAsset->IsLoaded())
				{
					bool useConvex = mc.Convex || !allowConcaveMesh;
					if (!mc.Convex && !allowConcaveMesh)
						R2D_CORE_WARN("Physics3DSystem: MeshCollider3D no-convex a '{0}' requereix BodyType::Static; usant ConvexHull.", entity.GetComponent<TagComponent>().Tag);

					const auto& submeshes = meshAsset->GetSubmeshes();
					glm::mat4 scaleMat = glm::scale(glm::mat4(1.0f), absScale);

					if (useConvex)
					{
						std::string hullError;
						if (JPH::ShapeRefC hullShape = CreateConvexHullFromMesh(*meshAsset, mc.SubmeshIndex, absScale, &hullError))
						{
							shapes.push_back({ hullShape, mc.Offset * absScale });
							captureMaterial(mc.Friction, mc.Restitution, mc.IsTrigger);
						}
						else if (!hullError.empty())
						{
							R2D_CORE_WARN("Physics3DSystem: ConvexHull invàlid a '{0}': {1}", entity.GetComponent<TagComponent>().Tag, hullError);
						}
					}
					else
					{
						JPH::VertexList joltVerts;
						JPH::IndexedTriangleList joltTris;

						for (size_t s = 0; s < submeshes.size(); ++s)
						{
							if (mc.SubmeshIndex >= 0 && (int)s != mc.SubmeshIndex) continue;
							const auto& sub = submeshes[s];
							if (sub.IsSkinned || sub.CollisionPositions.empty() || sub.CollisionIndices.size() < 3) continue;

							glm::mat4 tx = scaleMat * sub.LocalTransform;
							bool flipWinding = (glm::determinant(glm::mat3(tx)) < 0.0f);
							JPH::uint32 baseVertex = (JPH::uint32)joltVerts.size();

							joltVerts.reserve(joltVerts.size() + sub.CollisionPositions.size());
							for (const glm::vec3& pos : sub.CollisionPositions)
							{
								glm::vec3 p = glm::vec3(tx * glm::vec4(pos, 1.0f));
								joltVerts.push_back(JPH::Float3(p.x, p.y, p.z));
							}

							joltTris.reserve(joltTris.size() + sub.CollisionIndices.size() / 3);
							for (size_t idx = 0; idx + 2 < sub.CollisionIndices.size(); idx += 3)
							{
								JPH::uint32 i0 = baseVertex + sub.CollisionIndices[idx + 0];
								JPH::uint32 i1 = baseVertex + sub.CollisionIndices[idx + 1];
								JPH::uint32 i2 = baseVertex + sub.CollisionIndices[idx + 2];
								if (flipWinding)
									std::swap(i1, i2);
								joltTris.push_back(JPH::IndexedTriangle(i0, i1, i2, 0));
							}
						}

						if (!joltVerts.empty() && !joltTris.empty())
						{
							JPH::MeshShapeSettings settings(std::move(joltVerts), std::move(joltTris));
							JPH::Shape::ShapeResult res = settings.Create();
							if (res.IsValid())
							{
								shapes.push_back({ res.Get(), mc.Offset * absScale });
								captureMaterial(mc.Friction, mc.Restitution, mc.IsTrigger);
							}
							else
							{
								R2D_CORE_WARN("Physics3DSystem: MeshShape invàlid a '{0}': {1}", entity.GetComponent<TagComponent>().Tag, res.GetError().c_str());
							}
						}
					}
				}
			}

			if (shapes.empty())
				return info;

			if (shapes.size() == 1)
			{
				info.Shape = WrapOffsetShape(shapes[0].Shape, shapes[0].ScaledOffset);
			}
			else
			{
				JPH::StaticCompoundShapeSettings compound;
				for (const auto& entry : shapes)
					compound.AddShape(ToJolt(entry.ScaledOffset), JPH::Quat::sIdentity(), entry.Shape);

				JPH::Shape::ShapeResult res = compound.Create();
				if (res.IsValid())
					info.Shape = res.Get();
			}

			return info;
		}

		static JPH::EMotionType ToJoltMotionType(Rigidbody3DComponent::BodyType type)
		{
			switch (type)
			{
			case Rigidbody3DComponent::BodyType::Static:    return JPH::EMotionType::Static;
			case Rigidbody3DComponent::BodyType::Dynamic:   return JPH::EMotionType::Dynamic;
			case Rigidbody3DComponent::BodyType::Kinematic: return JPH::EMotionType::Kinematic;
			}
			return JPH::EMotionType::Static;
		}

		static JPH::EAllowedDOFs ComputeAllowedDOFs(const Rigidbody3DComponent& rb)
		{
			JPH::EAllowedDOFs dofs = JPH::EAllowedDOFs::None;
			if (!rb.LockPositionX) dofs |= JPH::EAllowedDOFs::TranslationX;
			if (!rb.LockPositionY) dofs |= JPH::EAllowedDOFs::TranslationY;
			if (!rb.LockPositionZ) dofs |= JPH::EAllowedDOFs::TranslationZ;
			if (!rb.LockRotationX) dofs |= JPH::EAllowedDOFs::RotationX;
			if (!rb.LockRotationY) dofs |= JPH::EAllowedDOFs::RotationY;
			if (!rb.LockRotationZ) dofs |= JPH::EAllowedDOFs::RotationZ;
			return dofs;
		}

	} // namespace

	struct Physics3DWorldData
	{
		Scope<JPH::TempAllocatorImpl> TempAllocator;
		Scope<JPH::JobSystemThreadPool> JobSystem;
		BPLayerInterfaceImpl BroadPhaseLayerInterface;
		ObjectVsBroadPhaseLayerFilterImpl ObjectVsBroadPhaseFilter;
		ObjectLayerPairFilterImpl ObjectLayerPairFilter;
		BitmaskSimShapeFilter SimShapeFilter;
		ContactListenerImpl ContactListener;
		JPH::PhysicsSystem PhysicsSystem;
		JPH::CharacterVsCharacterCollisionSimple CharacterVsCharacter;
		std::unordered_map<uint32_t, JPH::Ref<JPH::CharacterVirtual>> Characters;
		uint32_t NextCharacterID = 1;
		Scene* ScenePtr = nullptr;
	};

	Physics3DSystem::Physics3DSystem() = default;

	Physics3DSystem::~Physics3DSystem()
	{
		if (m_World)
			CleanupWorld(m_World->ScenePtr);
	}

	void Physics3DSystem::Init()
	{
		if (s_LayerNames.empty())
		{
			s_LayerNames = {
				"Default",
				"Static",
				"Player",
				"Enemy",
				"Projectile",
				"Trigger",
				"Environment",
				"Item"
			};
		}

		if (s_JoltInitialized)
			return;

		JPH::RegisterDefaultAllocator();
		JPH::Trace = JoltTraceImpl;
		JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = JoltAssertFailedImpl;)

			JPH::Factory::sInstance = new JPH::Factory();
		JPH::RegisterTypes();

		s_JoltInitialized = true;
		R2D_CORE_INFO("Physics3DSystem: Jolt Physics inicialitzat (v{0}.{1}.{2})", JPH_VERSION_MAJOR, JPH_VERSION_MINOR, JPH_VERSION_PATCH);
	}

	bool Physics3DSystem::HasActiveWorld() const
	{
		return m_World != nullptr;
	}

	void Physics3DSystem::Shutdown()
	{
		if (!s_JoltInitialized)
			return;

		JPH::UnregisterTypes();
		delete JPH::Factory::sInstance;
		JPH::Factory::sInstance = nullptr;

		s_JoltInitialized = false;
	}

	void Physics3DSystem::SetLayerNames(const std::vector<std::string>& names)
	{
		s_LayerNames = names;
		if (s_LayerNames.size() > 32)
			s_LayerNames.resize(32);
	}

	void Physics3DSystem::SetLayerName(uint32_t index, const std::string& name)
	{
		if (index >= 32) return;
		if (index >= s_LayerNames.size())
			s_LayerNames.resize(index + 1, "Layer");
		s_LayerNames[index] = name;
	}

	const std::vector<std::string>& Physics3DSystem::GetLayerNames()
	{
		return s_LayerNames;
	}

	void Physics3DSystem::SetGravity(const glm::vec3& gravity)
	{
		m_Gravity = gravity;
		if (m_World)
			m_World->PhysicsSystem.SetGravity(ToJolt(m_Gravity));
	}

	bool Physics3DSystem::BuildConvexHullDebugEdges(const Mesh& mesh, int submeshIndex, std::vector<glm::vec3>& outLinePoints)
	{
		outLinePoints.clear();
		if (!mesh.IsLoaded())
			return false;

		if (!s_JoltInitialized)
			Init();

		JPH::ShapeRefC shape = CreateConvexHullFromMesh(mesh, submeshIndex, glm::vec3(1.0f));
		if (!shape || shape->GetSubType() != JPH::EShapeSubType::ConvexHull)
			return false;

		const auto* hull = static_cast<const JPH::ConvexHullShape*>(shape.GetPtr());
		const JPH::Vec3 com = hull->GetCenterOfMass();
		const JPH::uint faceCount = hull->GetNumFaces();

		std::unordered_set<uint64_t> seenEdges;
		std::vector<JPH::uint> faceVerts;

		for (JPH::uint f = 0; f < faceCount; ++f)
		{
			JPH::uint numVerts = hull->GetNumVerticesInFace(f);
			if (numVerts < 2)
				continue;

			faceVerts.resize(numVerts);
			JPH::uint retrieved = hull->GetFaceVertices(f, numVerts, faceVerts.data());
			JPH::uint count = std::min(numVerts, retrieved);
			if (count < 2)
				continue;

			for (JPH::uint k = 0; k < count; ++k)
			{
				JPH::uint a = faceVerts[k];
				JPH::uint b = faceVerts[(k + 1) % count];
				uint64_t edgeKey = (uint64_t(std::min(a, b)) << 32) | uint64_t(std::max(a, b));
				if (seenEdges.insert(edgeKey).second)
				{
					outLinePoints.push_back(ToGlm(com + hull->GetPoint(a)));
					outLinePoints.push_back(ToGlm(com + hull->GetPoint(b)));
				}
			}
		}

		return !outLinePoints.empty();
	}

	void Physics3DSystem::OnRigidbodyDestroyed(entt::registry& registry, entt::entity entity)
	{
		if (!m_World) return;

		auto& rb3d = registry.get<Rigidbody3DComponent>(entity);
		if (rb3d.RuntimeBodyID != INVALID_BODY_3D_ID)
		{
			JPH::BodyID bodyID(rb3d.RuntimeBodyID);
			auto& bodyInterface = m_World->PhysicsSystem.GetBodyInterface();
			if (bodyInterface.IsAdded(bodyID))
				bodyInterface.RemoveBody(bodyID);
			bodyInterface.DestroyBody(bodyID);
			rb3d.RuntimeBodyID = INVALID_BODY_3D_ID;
		}
	}

	void Physics3DSystem::OnCharacterDestroyed(entt::registry& registry, entt::entity entity)
	{
		if (!m_World) return;

		auto& cc = registry.get<CharacterController3DComponent>(entity);
		if (cc.RuntimeCharacterID != INVALID_BODY_3D_ID)
		{
			auto it = m_World->Characters.find(cc.RuntimeCharacterID);
			if (it != m_World->Characters.end())
			{
				if (it->second)
					m_World->CharacterVsCharacter.Remove(it->second.GetPtr());
				m_World->Characters.erase(it);
			}
			cc.RuntimeCharacterID = INVALID_BODY_3D_ID;
		}
		cc.IsGrounded = false;
		cc.InterpolationInitialized = false;
	}

	void Physics3DSystem::InstantiateCharacter(Entity entity, Scene* scene)
	{
		if (!m_World || !entity.HasComponent<CharacterController3DComponent>())
			return;

		if (entity.HasComponent<Rigidbody3DComponent>())
		{
			R2D_CORE_WARN("Physics3DSystem: '{0}' té tant Rigidbody3DComponent com CharacterController3DComponent; s'ignora CharacterController3D.", entity.GetComponent<TagComponent>().Tag);
			return;
		}

		auto& cc = entity.GetComponent<CharacterController3DComponent>();

		if (cc.RuntimeCharacterID != INVALID_BODY_3D_ID)
			OnCharacterDestroyed(scene->GetEntityRegistry(), (entt::entity)entity);

		glm::vec3 worldPos, worldScale;
		glm::quat worldRot;
		DecomposeWorldTRS(ComputeWorldMatrix(entity), worldPos, worldRot, worldScale);
		glm::vec3 absScale = glm::max(glm::abs(worldScale), glm::vec3(0.001f));

		std::string capError;
		JPH::ShapeRefC charShape = CreateCapsuleShape(cc.Radius, cc.Height, absScale, cc.Offset, &capError);
		if (!charShape)
		{
			R2D_CORE_WARN("Physics3DSystem: CharacterController3D invàlid a '{0}': {1}", entity.GetComponent<TagComponent>().Tag, capError);
			return;
		}

		JPH::CharacterVirtualSettings settings;
		settings.mShape = charShape;
		settings.mInnerBodyShape = charShape;
		settings.mInnerBodyLayer = MakeObjectLayer(Rigidbody3DComponent::BodyType::Kinematic, cc.CategoryBits);
		settings.mMass = std::max(cc.Mass, 1.0f);
		settings.mMaxStrength = std::max(cc.MaxStrength, 0.0f);
		settings.mMaxSlopeAngle = glm::radians(std::clamp(cc.MaxSlopeAngle, 0.0f, 89.0f));
		settings.mEnhancedInternalEdgeRemoval = true;

		uint64_t userData = PackBodyUserData((entt::entity)entity, cc.MaskBits);
		JPH::Ref<JPH::CharacterVirtual> character = new JPH::CharacterVirtual(
			&settings,
			ToJolt(worldPos),
			ToJolt(worldRot),
			userData,
			&m_World->PhysicsSystem
		);

		character->SetCharacterVsCharacterCollision(&m_World->CharacterVsCharacter);
		m_World->CharacterVsCharacter.Add(character.GetPtr());

		uint32_t charID = m_World->NextCharacterID++;
		m_World->Characters[charID] = character;

		cc.RuntimeCharacterID = charID;
		cc.IsGrounded = false;
		cc.GroundNormal = { 0.0f, 1.0f, 0.0f };
		cc.LinearVelocity = { 0.0f, 0.0f, 0.0f };
		cc.PreviousTranslation = worldPos;
		cc.InterpolationInitialized = true;
	}

	void Physics3DSystem::QueuePendingMeshCollider(entt::entity entity)
	{
		if (std::find(m_PendingMeshColliders.begin(), m_PendingMeshColliders.end(), entity) == m_PendingMeshColliders.end())
			m_PendingMeshColliders.push_back(entity);
	}

	void Physics3DSystem::InstantiatePhysics(Entity entity, Scene* scene)
	{
		if (!m_World)
			return;

		if (!entity.HasComponent<Rigidbody3DComponent>())
		{
			if (entity.HasComponent<CharacterController3DComponent>())
				InstantiateCharacter(entity, scene);
			return;
		}

		auto& rb3d = entity.GetComponent<Rigidbody3DComponent>();
		// Si ja tenia un cos previ, el netegem primer
		if (rb3d.RuntimeBodyID != INVALID_BODY_3D_ID)
		{
			JPH::BodyID oldID(rb3d.RuntimeBodyID);
			auto& bi = m_World->PhysicsSystem.GetBodyInterface();
			if (bi.IsAdded(oldID))
				bi.RemoveBody(oldID);
			bi.DestroyBody(oldID);
			rb3d.RuntimeBodyID = INVALID_BODY_3D_ID;
		}

		glm::vec3 worldPos, worldScale;
		glm::quat worldRot;
		DecomposeWorldTRS(ComputeWorldMatrix(entity), worldPos, worldRot, worldScale);

		bool pendingAsyncMesh = false;
		BuiltColliderInfo collider = BuildEntityShape(entity, worldScale, rb3d.Type == Rigidbody3DComponent::BodyType::Static, pendingAsyncMesh);
		if (pendingAsyncMesh)
			QueuePendingMeshCollider((entt::entity)entity);

		if (!collider.Shape)
		{
			if (!pendingAsyncMesh)
				R2D_CORE_WARN("Physics3DSystem: L'entitat '{0}' té Rigidbody3DComponent però cap Collider3D vàlid.", entity.GetComponent<TagComponent>().Tag);
			return;
		}

		JPH::EMotionType motionType = ToJoltMotionType(rb3d.Type);
		JPH::EAllowedDOFs allowedDOFs = ComputeAllowedDOFs(rb3d);
		if (motionType != JPH::EMotionType::Static && allowedDOFs == JPH::EAllowedDOFs::None)
			motionType = JPH::EMotionType::Static;

		JPH::ObjectLayer objLayer = MakeObjectLayer(rb3d.Type, rb3d.CategoryBits);
		JPH::BodyCreationSettings settings(collider.Shape, ToJolt(worldPos), ToJolt(worldRot), motionType, objLayer);

		settings.mFriction = collider.Friction;
		settings.mRestitution = collider.Restitution;
		settings.mIsSensor = collider.IsTrigger;
		settings.mAllowSleeping = rb3d.AllowSleeping;
		settings.mGravityFactor = rb3d.GravityFactor;
		settings.mLinearDamping = rb3d.LinearDamping;
		settings.mAngularDamping = rb3d.AngularDamping;
		settings.mMotionQuality = rb3d.IsContinuous ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;
		settings.mAllowedDOFs = allowedDOFs;
		settings.mUserData = PackBodyUserData((entt::entity)entity, rb3d.MaskBits);

		if (motionType == JPH::EMotionType::Dynamic && rb3d.Mass > 0.0f)
		{
			settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
			settings.mMassPropertiesOverride.mMass = rb3d.Mass;
		}

		auto& bodyInterface = m_World->PhysicsSystem.GetBodyInterface();
		JPH::EActivation activation = (motionType == JPH::EMotionType::Static)
			? JPH::EActivation::DontActivate
			: JPH::EActivation::Activate;

		JPH::BodyID bodyID = bodyInterface.CreateAndAddBody(settings, activation);
		if (bodyID.IsInvalid())
		{
			R2D_CORE_ERROR("Physics3DSystem: No s'ha pogut crear el cos Jolt per '{0}'.", entity.GetComponent<TagComponent>().Tag);
			return;
		}

		rb3d.RuntimeBodyID = bodyID.GetIndexAndSequenceNumber();
		rb3d.PreviousTranslation = worldPos;
		rb3d.PreviousRotation = worldRot;
		rb3d.InterpolationInitialized = true;
	}

	void Physics3DSystem::UpdateEntityColliders(Entity entity)
	{
		if (!m_World || !entity.HasComponent<Rigidbody3DComponent>())
			return;

		auto& rb3d = entity.GetComponent<Rigidbody3DComponent>();
		if (rb3d.RuntimeBodyID == INVALID_BODY_3D_ID)
		{
			InstantiatePhysics(entity, m_World->ScenePtr);
			return;
		}

		glm::vec3 worldPos, worldScale;
		glm::quat worldRot;
		DecomposeWorldTRS(ComputeWorldMatrix(entity), worldPos, worldRot, worldScale);

		bool pendingAsyncMesh = false;
		BuiltColliderInfo collider = BuildEntityShape(entity, worldScale, rb3d.Type == Rigidbody3DComponent::BodyType::Static, pendingAsyncMesh);
		if (pendingAsyncMesh)
			QueuePendingMeshCollider((entt::entity)entity);

		if (!collider.Shape)
			return;

		JPH::BodyID bodyID(rb3d.RuntimeBodyID);
		auto& bodyInterface = m_World->PhysicsSystem.GetBodyInterface();

		bool updateMass = (rb3d.Type == Rigidbody3DComponent::BodyType::Dynamic);
		bodyInterface.SetShape(bodyID, collider.Shape, updateMass, JPH::EActivation::Activate);
		bodyInterface.SetFriction(bodyID, collider.Friction);
		bodyInterface.SetRestitution(bodyID, collider.Restitution);

		JPH::BodyLockWrite lock(m_World->PhysicsSystem.GetBodyLockInterface(), bodyID);
		if (lock.Succeeded())
		{
			JPH::Body& body = lock.GetBody();
			body.SetIsSensor(collider.IsTrigger);
			if (updateMass && rb3d.Mass > 0.0f && body.GetMotionProperties())
				body.GetMotionProperties()->ScaleToMass(rb3d.Mass);
		}
	}

	void Physics3DSystem::SetCollisionEnabled(Entity entity, bool enabled)
	{
		if (!m_World)
			return;

		if (entity.HasComponent<CharacterController3DComponent>())
		{
			auto& cc = entity.GetComponent<CharacterController3DComponent>();
			auto it = m_World->Characters.find(cc.RuntimeCharacterID);
			if (it != m_World->Characters.end() && it->second)
			{
				uint32_t mask = enabled ? cc.MaskBits : 0u;
				uint64_t userData = PackBodyUserData((entt::entity)entity, mask);
				it->second->SetUserData(userData);
				if (!it->second->GetInnerBodyID().IsInvalid())
					m_World->PhysicsSystem.GetBodyInterface().SetUserData(it->second->GetInnerBodyID(), userData);
			}
			return;
		}

		if (!entity.HasComponent<Rigidbody3DComponent>())
			return;

		auto& rb3d = entity.GetComponent<Rigidbody3DComponent>();
		if (rb3d.RuntimeBodyID == INVALID_BODY_3D_ID)
			return;

		JPH::BodyID bodyID(rb3d.RuntimeBodyID);
		auto& bodyInterface = m_World->PhysicsSystem.GetBodyInterface();
		uint32_t mask = enabled ? rb3d.MaskBits : 0u;
		bodyInterface.SetUserData(bodyID, PackBodyUserData((entt::entity)entity, mask));
		bodyInterface.ActivateBody(bodyID);
	}

	void Physics3DSystem::OnStart(Scene* scene)
	{
		if (!s_JoltInitialized)
			Init();

		CleanupWorld(scene);

		m_World = CreateScope<Physics3DWorldData>();
		m_World->ScenePtr = scene;
		m_World->TempAllocator = CreateScope<JPH::TempAllocatorImpl>(10 * 1024 * 1024);

		int threadCount = std::max(1, (int)std::thread::hardware_concurrency() - 1);
		m_World->JobSystem = CreateScope<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, threadCount);

		const JPH::uint cMaxBodies = 10240;
		const JPH::uint cNumBodyMutexes = 0;
		const JPH::uint cMaxBodyPairs = 65536;
		const JPH::uint cMaxContactConstraints = 10240;

		m_World->PhysicsSystem.Init(
			cMaxBodies,
			cNumBodyMutexes,
			cMaxBodyPairs,
			cMaxContactConstraints,
			m_World->BroadPhaseLayerInterface,
			m_World->ObjectVsBroadPhaseFilter,
			m_World->ObjectLayerPairFilter
		);

		m_World->PhysicsSystem.SetGravity(ToJolt(m_Gravity));
		m_World->PhysicsSystem.SetSimShapeFilter(&m_World->SimShapeFilter);
		m_World->PhysicsSystem.SetContactListener(&m_World->ContactListener);

		auto view = scene->GetEntityRegistry().view<Rigidbody3DComponent>();
		for (auto e : view)
		{
			Entity entity{ e, scene };
			InstantiatePhysics(entity, scene);
		}

		auto charView = scene->GetEntityRegistry().view<CharacterController3DComponent>();
		for (auto e : charView)
		{
			Entity entity{ e, scene };
			InstantiateCharacter(entity, scene);
		}

		m_World->PhysicsSystem.OptimizeBroadPhase();
		scene->GetEntityRegistry().on_destroy<Rigidbody3DComponent>().connect<&Physics3DSystem::OnRigidbodyDestroyed>(this);
		scene->GetEntityRegistry().on_destroy<CharacterController3DComponent>().connect<&Physics3DSystem::OnCharacterDestroyed>(this);
	}

	void Physics3DSystem::CleanupWorld(Scene* scene)
	{
		if (scene)
		{
			scene->GetEntityRegistry().on_destroy<Rigidbody3DComponent>().disconnect<&Physics3DSystem::OnRigidbodyDestroyed>(this);
			scene->GetEntityRegistry().on_destroy<CharacterController3DComponent>().disconnect<&Physics3DSystem::OnCharacterDestroyed>(this);

			auto view = scene->GetEntityRegistry().view<Rigidbody3DComponent>();
			for (auto e : view)
			{
				auto& rb3d = view.get<Rigidbody3DComponent>(e);
				rb3d.RuntimeBodyID = INVALID_BODY_3D_ID;
				rb3d.InterpolationInitialized = false;
			}

			auto charView = scene->GetEntityRegistry().view<CharacterController3DComponent>();
			for (auto e : charView)
			{
				auto& cc = charView.get<CharacterController3DComponent>(e);
				cc.RuntimeCharacterID = INVALID_BODY_3D_ID;
				cc.IsGrounded = false;
				cc.InterpolationInitialized = false;
			}
		}

		if (m_World)
		{
			m_World->CharacterVsCharacter.mCharacters.clear();
			m_World->Characters.clear();
		}
		m_PendingMeshColliders.clear();
		m_World.reset();
	}

	void Physics3DSystem::OnStop(Scene* scene)
	{
		CleanupWorld(scene);
	}

	void Physics3DSystem::OnFixedUpdate(Timestep ts, Scene* scene)
	{
		R2D_PROFILE_SCOPE("Physics3D System: OnFixedUpdate");

		if (!m_World) return;

		auto& registry = scene->GetEntityRegistry();
		const auto& bodyInterface = m_World->PhysicsSystem.GetBodyInterfaceNoLock();
		auto& bodyInterfaceMut = m_World->PhysicsSystem.GetBodyInterface();

		if (!m_PendingMeshColliders.empty())
		{
			bool anyBuilt = false;
			for (size_t i = 0; i < m_PendingMeshColliders.size(); )
			{
				entt::entity pendingID = m_PendingMeshColliders[i];
				if (!registry.valid(pendingID) || !registry.all_of<Rigidbody3DComponent, MeshCollider3DComponent>(pendingID))
				{
					m_PendingMeshColliders.erase(m_PendingMeshColliders.begin() + i);
					continue;
				}

				Entity pendingEntity{ pendingID, scene };
				Ref<Mesh> meshAsset = ResolveColliderMesh(pendingEntity, pendingEntity.GetComponent<MeshCollider3DComponent>());
				if (!meshAsset || meshAsset->HasFailed())
				{
					m_PendingMeshColliders.erase(m_PendingMeshColliders.begin() + i);
					continue;
				}

				if (meshAsset->IsLoaded())
				{
					m_PendingMeshColliders.erase(m_PendingMeshColliders.begin() + i);
					UpdateEntityColliders(pendingEntity);
					anyBuilt = true;
					continue;
				}

				++i;
			}

			if (anyBuilt)
				m_World->PhysicsSystem.OptimizeBroadPhase();
		}

		auto rbView = registry.view<TransformComponent, Rigidbody3DComponent>();
		for (auto e : rbView)
		{
			auto& rb3d = rbView.get<Rigidbody3DComponent>(e);
			if (rb3d.RuntimeBodyID == INVALID_BODY_3D_ID)
				continue;

			JPH::BodyID bodyID(rb3d.RuntimeBodyID);

			if (rb3d.InterpolationInitialized)
			{
				JPH::RVec3 pos;
				JPH::Quat rot;
				bodyInterface.GetPositionAndRotation(bodyID, pos, rot);
				rb3d.PreviousTranslation = ToGlm(pos);
				rb3d.PreviousRotation = ToGlm(rot);
			}

			if (rb3d.Type == Rigidbody3DComponent::BodyType::Kinematic)
			{
				Entity entity{ e, scene };
				glm::vec3 worldPos, worldScale;
				glm::quat worldRot;
				DecomposeWorldTRS(ComputeWorldMatrix(entity), worldPos, worldRot, worldScale);
				bodyInterfaceMut.MoveKinematic(bodyID, ToJolt(worldPos), ToJolt(worldRot), (float)ts);
			}
		}

		auto charView = registry.view<TransformComponent, CharacterController3DComponent>();
		for (auto e : charView)
		{
			auto& cc = charView.get<CharacterController3DComponent>(e);
			auto it = m_World->Characters.find(cc.RuntimeCharacterID);
			if (it == m_World->Characters.end() || !it->second)
				continue;

			JPH::CharacterVirtual* character = it->second.GetPtr();
			cc.PreviousTranslation = ToGlm(character->GetPosition());
			cc.InterpolationInitialized = true;

			JPH::Vec3 gravity = ToJolt(m_Gravity) * cc.GravityFactor;
			JPH::Vec3 vel = character->GetLinearVelocity();

			if (character->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround)
			{
				if (vel.GetY() < 0.0f)
					vel.SetY(0.0f);
			}
			else
			{
				vel += gravity * (float)ts;
			}

			character->SetLinearVelocity(vel);

			JPH::CharacterVirtual::ExtendedUpdateSettings updateSettings;
			updateSettings.mStickToFloorStepDown = JPH::Vec3(0.0f, -std::max(0.0f, cc.StepDownHeight), 0.0f);
			updateSettings.mWalkStairsStepUp = JPH::Vec3(0.0f, std::max(0.0f, cc.StepUpHeight), 0.0f);

			JPH::ObjectLayer objLayer = MakeObjectLayer(Rigidbody3DComponent::BodyType::Kinematic, cc.CategoryBits);
			LayerMaskObjectLayerFilter layerFilter(cc.MaskBits);
			QueryBodyFilter bodyFilter(character->GetInnerBodyID(), false);

			character->ExtendedUpdate(
				(float)ts,
				gravity,
				updateSettings,
				m_World->PhysicsSystem.GetDefaultBroadPhaseLayerFilter(objLayer),
				layerFilter,
				bodyFilter,
				{},
				*m_World->TempAllocator
			);

			cc.LinearVelocity = ToGlm(character->GetLinearVelocity());
			cc.IsGrounded = (character->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround);
			cc.GroundNormal = ToGlm(character->GetGroundNormal());
		}

		const int collisionSteps = 1;
		m_World->PhysicsSystem.Update((float)ts, collisionSteps, m_World->TempAllocator.get(), m_World->JobSystem.get());

		// Despatxem els esdeveniments de col·lisió/trigger al fil principal
		std::vector<PendingContactEvent> events;
		{
			std::lock_guard<std::mutex> lock(m_World->ContactListener.Mutex);
			events.swap(m_World->ContactListener.PendingEvents);
		}

		for (const auto& ev : events)
		{
			if (!registry.valid(ev.EntityA) || !registry.valid(ev.EntityB))
				continue;

			Entity entityA{ ev.EntityA, scene };
			Entity entityB{ ev.EntityB, scene };

			auto allowsSensor = [](Entity ent) {
				if (ent.HasComponent<Rigidbody3DComponent>()) return ent.GetComponent<Rigidbody3DComponent>().EnableSensorEvents;
				if (ent.HasComponent<CharacterController3DComponent>()) return ent.GetComponent<CharacterController3DComponent>().EnableSensorEvents;
				return false;
				};
			auto allowsContact = [](Entity ent) {
				if (ent.HasComponent<Rigidbody3DComponent>()) return ent.GetComponent<Rigidbody3DComponent>().EnableContactEvents;
				if (ent.HasComponent<CharacterController3DComponent>()) return ent.GetComponent<CharacterController3DComponent>().EnableContactEvents;
				return false;
				};

			if (ev.IsSensor)
			{
				bool allowA = allowsSensor(entityA);
				bool allowB = allowsSensor(entityB);

				if (allowA && entityA.HasComponent<NativeScriptComponent>())
				{
					auto& script = entityA.GetComponent<NativeScriptComponent>();
					if (script.Instance) script.Instance->OnSensor(entityB);
				}
				if (allowB && entityB.HasComponent<NativeScriptComponent>())
				{
					auto& script = entityB.GetComponent<NativeScriptComponent>();
					if (script.Instance) script.Instance->OnSensor(entityA);
				}
			}
			else
			{
				bool allowA = allowsContact(entityA);
				bool allowB = allowsContact(entityB);

				if (allowA && entityA.HasComponent<NativeScriptComponent>())
				{
					auto& script = entityA.GetComponent<NativeScriptComponent>();
					if (script.Instance) script.Instance->OnCollision(entityB);
				}
				if (allowB && entityB.HasComponent<NativeScriptComponent>())
				{
					auto& script = entityB.GetComponent<NativeScriptComponent>();
					if (script.Instance) script.Instance->OnCollision(entityA);
				}
			}
		}
	}

	static void WriteWorldPoseToTransform(entt::registry& registry, entt::entity e, const glm::vec3& worldPos, const glm::quat* optWorldRot)
	{
		auto& transform = registry.get<TransformComponent>(e);

		if (registry.all_of<RelationshipComponent>(e))
		{
			entt::entity parentID = registry.get<RelationshipComponent>(e).Parent;
			if (parentID != entt::null && registry.valid(parentID))
			{
				const glm::mat4& parentWorld = registry.get<TransformComponent>(parentID).GetWorldTransform();
				glm::mat4 parentInv = glm::inverse(parentWorld);
				transform.SetTranslation(glm::vec3(parentInv * glm::vec4(worldPos, 1.0f)));
				if (optWorldRot)
				{
					glm::quat parentRot = glm::quat_cast(glm::mat3(parentWorld));
					glm::quat localRot = glm::normalize(glm::inverse(parentRot) * (*optWorldRot));
					transform.SetRotation(glm::eulerAngles(localRot));
				}
				return;
			}
		}

		transform.SetTranslation(worldPos);
		if (optWorldRot)
			transform.SetRotation(glm::eulerAngles(*optWorldRot));
	}

	void Physics3DSystem::OnUpdate(Timestep ts, Scene* scene)
	{
		R2D_PROFILE_SCOPE("Physics3D System: OnUpdate");

		if (scene->IsPaused() || !m_World)
			return;

		float alpha = Application::Get().GetFixedUpdateAlpha();
		auto& registry = scene->GetEntityRegistry();

		auto view = registry.view<TransformComponent, Rigidbody3DComponent>();
		m_SyncEntities.clear();
		for (auto e : view)
			m_SyncEntities.push_back(e);

		uint32_t count = (uint32_t)m_SyncEntities.size();
		if (count > 0)
		{
			const auto& bodyInterface = m_World->PhysicsSystem.GetBodyInterface();
			const uint32_t groupSize = 64;

			auto stats = JobSystem::Dispatch(count, groupSize, [&registry, this, &bodyInterface, alpha](uint32_t start, uint32_t end)
				{
					R2D_PROFILE_SCOPE("Physics3D Sync Job");

					for (uint32_t i = start; i < end; i++)
					{
						entt::entity e = m_SyncEntities[i];
						auto& rb = registry.get<Rigidbody3DComponent>(e);
						if (rb.RuntimeBodyID == INVALID_BODY_3D_ID || rb.Type != Rigidbody3DComponent::BodyType::Dynamic)
							continue;

						JPH::BodyID bodyID(rb.RuntimeBodyID);
						JPH::RVec3 pos;
						JPH::Quat rot;
						bodyInterface.GetPositionAndRotation(bodyID, pos, rot);

						glm::vec3 worldPos = glm::mix(rb.PreviousTranslation, ToGlm(pos), alpha);
						glm::quat worldRot = glm::slerp(rb.PreviousRotation, ToGlm(rot), alpha);
						WriteWorldPoseToTransform(registry, e, worldPos, &worldRot);
					}
				});

			if (stats.GroupsDispatched > 0)
				JobSystem::Wait();
		}

		auto charView = registry.view<TransformComponent, CharacterController3DComponent>();
		m_SyncCharacterEntities.clear();
		for (auto e : charView)
			m_SyncCharacterEntities.push_back(e);

		for (entt::entity e : m_SyncCharacterEntities)
		{
			auto& cc = registry.get<CharacterController3DComponent>(e);
			auto it = m_World->Characters.find(cc.RuntimeCharacterID);
			if (it == m_World->Characters.end() || !it->second)
				continue;

			glm::vec3 currentPos = ToGlm(it->second->GetPosition());
			glm::vec3 worldPos = cc.InterpolationInitialized ? glm::mix(cc.PreviousTranslation, currentPos, alpha) : currentPos;
			WriteWorldPoseToTransform(registry, e, worldPos, nullptr);
		}
	}

	static bool TryGetValidBodyID(const Physics3DWorldData* world, Entity entity, JPH::BodyID& outBodyID)
	{
		if (!world || !entity)
			return false;

		if (entity.HasComponent<Rigidbody3DComponent>())
		{
			uint32_t rawID = entity.GetComponent<Rigidbody3DComponent>().RuntimeBodyID;
			if (rawID != INVALID_BODY_3D_ID)
			{
				outBodyID = JPH::BodyID(rawID);
				return true;
			}
		}

		if (entity.HasComponent<CharacterController3DComponent>())
		{
			uint32_t charID = entity.GetComponent<CharacterController3DComponent>().RuntimeCharacterID;
			auto it = world->Characters.find(charID);
			if (it != world->Characters.end() && it->second && !it->second->GetInnerBodyID().IsInvalid())
			{
				outBodyID = it->second->GetInnerBodyID();
				return true;
			}
		}

		return false;
	}

	void Physics3DSystem::AddForce(Entity entity, const glm::vec3& force)
	{
		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return;
		m_World->PhysicsSystem.GetBodyInterface().AddForce(bodyID, ToJolt(force), JPH::EActivation::Activate);
	}

	void Physics3DSystem::AddImpulse(Entity entity, const glm::vec3& impulse)
	{
		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return;
		m_World->PhysicsSystem.GetBodyInterface().AddImpulse(bodyID, ToJolt(impulse));
	}

	void Physics3DSystem::AddTorque(Entity entity, const glm::vec3& torque)
	{
		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return;
		m_World->PhysicsSystem.GetBodyInterface().AddTorque(bodyID, ToJolt(torque), JPH::EActivation::Activate);
	}

	void Physics3DSystem::AddAngularImpulse(Entity entity, const glm::vec3& angularImpulse)
	{
		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return;
		m_World->PhysicsSystem.GetBodyInterface().AddAngularImpulse(bodyID, ToJolt(angularImpulse));
	}

	void Physics3DSystem::SetLinearVelocity(Entity entity, const glm::vec3& velocity)
	{
		if (m_World && entity && entity.HasComponent<CharacterController3DComponent>())
		{
			auto& cc = entity.GetComponent<CharacterController3DComponent>();
			auto it = m_World->Characters.find(cc.RuntimeCharacterID);
			if (it != m_World->Characters.end() && it->second)
			{
				it->second->SetLinearVelocity(ToJolt(velocity));
				cc.LinearVelocity = velocity;
			}
			return;
		}

		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return;
		m_World->PhysicsSystem.GetBodyInterface().SetLinearVelocity(bodyID, ToJolt(velocity));
	}

	glm::vec3 Physics3DSystem::GetLinearVelocity(Entity entity) const
	{
		if (m_World && entity && entity.HasComponent<CharacterController3DComponent>())
		{
			const auto& cc = entity.GetComponent<CharacterController3DComponent>();
			auto it = m_World->Characters.find(cc.RuntimeCharacterID);
			if (it != m_World->Characters.end() && it->second)
				return ToGlm(it->second->GetLinearVelocity());
			return glm::vec3(0.0f);
		}

		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return glm::vec3(0.0f);
		return ToGlm(m_World->PhysicsSystem.GetBodyInterface().GetLinearVelocity(bodyID));
	}

	bool Physics3DSystem::IsCharacterGrounded(Entity entity) const
	{
		if (!m_World || !entity || !entity.HasComponent<CharacterController3DComponent>())
			return false;

		const auto& cc = entity.GetComponent<CharacterController3DComponent>();
		auto it = m_World->Characters.find(cc.RuntimeCharacterID);
		if (it != m_World->Characters.end() && it->second)
			return it->second->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround;
		return false;
	}

	glm::vec3 Physics3DSystem::GetCharacterGroundNormal(Entity entity) const
	{
		if (!m_World || !entity || !entity.HasComponent<CharacterController3DComponent>())
			return { 0.0f, 1.0f, 0.0f };

		const auto& cc = entity.GetComponent<CharacterController3DComponent>();
		auto it = m_World->Characters.find(cc.RuntimeCharacterID);
		if (it != m_World->Characters.end() && it->second)
			return ToGlm(it->second->GetGroundNormal());
		return { 0.0f, 1.0f, 0.0f };
	}

	void Physics3DSystem::SetAngularVelocity(Entity entity, const glm::vec3& angularVelocity)
	{
		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return;
		m_World->PhysicsSystem.GetBodyInterface().SetAngularVelocity(bodyID, ToJolt(angularVelocity));
	}

	glm::vec3 Physics3DSystem::GetAngularVelocity(Entity entity) const
	{
		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return glm::vec3(0.0f);
		return ToGlm(m_World->PhysicsSystem.GetBodyInterface().GetAngularVelocity(bodyID));
	}

	void Physics3DSystem::SetPositionAndRotation(Entity entity, const glm::vec3& worldPosition, const glm::quat& worldRotation)
	{
		glm::quat normRot = glm::normalize(worldRotation);

		if (m_World && entity && entity.HasComponent<CharacterController3DComponent>())
		{
			auto& cc = entity.GetComponent<CharacterController3DComponent>();
			auto it = m_World->Characters.find(cc.RuntimeCharacterID);
			if (it != m_World->Characters.end() && it->second)
			{
				JPH::CharacterVirtual* character = it->second.GetPtr();
				character->SetPosition(ToJolt(worldPosition));
				character->SetRotation(ToJolt(normRot));

				JPH::ObjectLayer objLayer = MakeObjectLayer(Rigidbody3DComponent::BodyType::Kinematic, cc.CategoryBits);
				LayerMaskObjectLayerFilter layerFilter(cc.MaskBits);
				QueryBodyFilter bodyFilter(character->GetInnerBodyID(), false);
				character->RefreshContacts(
					m_World->PhysicsSystem.GetDefaultBroadPhaseLayerFilter(objLayer),
					layerFilter,
					bodyFilter,
					{},
					*m_World->TempAllocator
				);

				cc.PreviousTranslation = worldPosition;
				cc.InterpolationInitialized = true;
			}
			return;
		}

		JPH::BodyID bodyID;
		if (!TryGetValidBodyID(m_World.get(), entity, bodyID)) return;

		m_World->PhysicsSystem.GetBodyInterface().SetPositionAndRotation(
			bodyID, ToJolt(worldPosition), ToJolt(normRot), JPH::EActivation::Activate);

		auto& rb3d = entity.GetComponent<Rigidbody3DComponent>();
		rb3d.PreviousTranslation = worldPosition;
		rb3d.PreviousRotation = normRot;
		rb3d.InterpolationInitialized = true;
	}

	bool Physics3DSystem::Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance,
		RaycastHit3D& outHit, uint32_t layerMask,
		bool hitTriggers, Entity ignoreEntity) const
	{
		outHit = RaycastHit3D{};
		if (!m_World || maxDistance <= 0.0f || glm::length2(direction) <= 1e-8f)
			return false;

		glm::vec3 dirNorm = glm::normalize(direction);
		JPH::RRayCast ray(ToJolt(origin), ToJolt(dirNorm * maxDistance));

		JPH::BodyID ignoreID;
		TryGetValidBodyID(m_World.get(), ignoreEntity, ignoreID);

		LayerMaskObjectLayerFilter layerFilter(layerMask);
		QueryBodyFilter bodyFilter(ignoreID, hitTriggers);

		JPH::RayCastResult hitResult;
		if (!m_World->PhysicsSystem.GetNarrowPhaseQuery().CastRay(
			ray, hitResult, JPH::BroadPhaseLayerFilter(), layerFilter, bodyFilter))
		{
			return false;
		}

		JPH::BodyLockRead lock(m_World->PhysicsSystem.GetBodyLockInterface(), hitResult.mBodyID);
		if (!lock.Succeeded())
			return false;

		const JPH::Body& body = lock.GetBody();
		JPH::RVec3 hitPoint = ray.GetPointOnRay(hitResult.mFraction);

		outHit.HitEntity = Entity{ UnpackEntity(body.GetUserData()), m_World->ScenePtr };
		outHit.Point = ToGlm(hitPoint);
		outHit.Normal = ToGlm(body.GetWorldSpaceSurfaceNormal(hitResult.mSubShapeID2, hitPoint));
		outHit.Distance = hitResult.mFraction * maxDistance;
		outHit.Hit = true;
		return true;
	}

	std::vector<Entity> Physics3DSystem::OverlapSphere(const glm::vec3& center, float radius,
		uint32_t layerMask, bool hitTriggers,
		Entity ignoreEntity) const
	{
		std::vector<Entity> results;
		if (!m_World || radius <= 0.0f)
			return results;

		JPH::SphereShape sphere(radius);
		JPH::RMat44 transform = JPH::RMat44::sTranslation(ToJolt(center));
		JPH::CollideShapeSettings settings;

		JPH::BodyID ignoreID;
		TryGetValidBodyID(m_World.get(), ignoreEntity, ignoreID);

		LayerMaskObjectLayerFilter layerFilter(layerMask);
		QueryBodyFilter bodyFilter(ignoreID, hitTriggers);

		JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collector;
		m_World->PhysicsSystem.GetNarrowPhaseQuery().CollideShape(
			&sphere, JPH::Vec3::sReplicate(1.0f), transform, settings,
			JPH::RVec3::sZero(), collector, JPH::BroadPhaseLayerFilter(), layerFilter, bodyFilter);

		std::vector<uint32_t> seenBodyIDs;
		seenBodyIDs.reserve(collector.mHits.size());

		for (const auto& hit : collector.mHits)
		{
			uint32_t rawID = hit.mBodyID2.GetIndexAndSequenceNumber();
			if (std::find(seenBodyIDs.begin(), seenBodyIDs.end(), rawID) != seenBodyIDs.end())
				continue;
			seenBodyIDs.push_back(rawID);

			JPH::BodyLockRead lock(m_World->PhysicsSystem.GetBodyLockInterface(), hit.mBodyID2);
			if (!lock.Succeeded())
				continue;

			Entity hitEntity{ UnpackEntity(lock.GetBody().GetUserData()), m_World->ScenePtr };
			if (hitEntity)
				results.push_back(hitEntity);
		}

		return results;
	}

}