#include "R2Dpch.h"
#include "Physics2DSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/ScriptingComponents.h"

#include "Runic2D/Core/App/Application.h"
#include "Runic2D/Core/Threading/JobSystem.h"

#include <box2d/box2d.h>

namespace Runic2D {

	struct Physics2DWorldData
	{
		b2WorldId WorldId = b2_nullWorldId;
		Scene* ScenePtr = nullptr;
	};

	static void* Box2D_EnqueueTask(b2TaskCallback* task, int itemCount, int minRange, void* taskContext, void* userContext)
	{
		JobSystem::Dispatch(
			(uint32_t)itemCount, (uint32_t)minRange, [task, taskContext](uint32_t start, uint32_t end)
			{
				R2D_PROFILE_SCOPE("Box2D Task");
				task((int)start, (int)end, JobSystem::GetThreadIndex(), taskContext);
			}
		);
		return (void*)1;
	}

	static void Box2D_FinishTask(void* userTask, void* userContext)
	{
		JobSystem::Wait();
	}

	static b2BodyType Rigidbody2DTypeToBox2D(Rigidbody2DComponent::BodyType bodyType)
	{
		switch (bodyType)
		{
		case Rigidbody2DComponent::BodyType::Static:    return b2_staticBody;
		case Rigidbody2DComponent::BodyType::Dynamic:   return b2_dynamicBody;
		case Rigidbody2DComponent::BodyType::Kinematic: return b2_kinematicBody;
		}
		return b2_staticBody;
	}

	Physics2DSystem::Physics2DSystem() = default;

	Physics2DSystem::~Physics2DSystem()
	{
		if (m_World)
			CleanupWorld(m_World->ScenePtr);
	}

	bool Physics2DSystem::HasActiveWorld() const
	{
		return m_World && B2_IS_NON_NULL(m_World->WorldId);
	}

	void Physics2DSystem::OnRigidbodyDestroyed(entt::registry& registry, entt::entity entity)
	{
		auto& rb2d = registry.get<Rigidbody2DComponent>(entity);
		b2BodyId bodyId = b2LoadBodyId(rb2d.RuntimeBodyID);
		if (B2_IS_NON_NULL(bodyId))
		{
			b2DestroyBody(bodyId);
			rb2d.RuntimeBodyID = 0;
		}
	}

	void Physics2DSystem::InstantiatePhysics(Entity entity, Scene* scene)
	{
		if (!HasActiveWorld() || !entity.HasComponent<Rigidbody2DComponent>())
			return;

		auto& transform = entity.GetComponent<TransformComponent>();
		auto& rb2d = entity.GetComponent<Rigidbody2DComponent>();

		glm::mat4 worldTransform = entity.GetWorldTransform();

		b2BodyDef bodyDef = b2DefaultBodyDef();
		bodyDef.type = Rigidbody2DTypeToBox2D(rb2d.Type);
		bodyDef.position = { worldTransform[3].x, worldTransform[3].y };
		bodyDef.rotation = b2MakeRot(transform.GetRotation().z);
		bodyDef.enableSleep = true;
		bodyDef.motionLocks.angularZ = rb2d.FixedRotation;
		bodyDef.gravityScale = rb2d.GravityScale;

		b2BodyId bodyId = b2CreateBody(m_World->WorldId, &bodyDef);
		rb2d.RuntimeBodyID = b2StoreBodyId(bodyId);

		b2Vec2 spawnPos = b2Body_GetPosition(bodyId);
		rb2d.PreviousTranslation = { spawnPos.x, spawnPos.y };
		rb2d.PreviousRotation = b2Rot_GetAngle(b2Body_GetRotation(bodyId));
		rb2d.InterpolationInitialized = true;

		if (entity.HasComponent<BoxCollider2DComponent>())
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();

			b2ShapeDef shapeDef = b2DefaultShapeDef();
			shapeDef.density = bc2d.Density;
			shapeDef.userData = (void*)(uintptr_t)entity.GetUUID();
			shapeDef.isSensor = bc2d.IsSensor;
			shapeDef.filter.categoryBits = bc2d.CategoryBits;
			shapeDef.filter.maskBits = bc2d.MaskBits;
			shapeDef.filter.groupIndex = bc2d.GroupIndex;
			shapeDef.enableSensorEvents = bc2d.EnableSensorEvents;
			shapeDef.enableContactEvents = bc2d.EnableContactEvents;

			float hx = std::abs(bc2d.Size.x * transform.GetScale().x) * 0.5f;
			float hy = std::abs(bc2d.Size.y * transform.GetScale().y) * 0.5f;

			b2Polygon boxPolygon = b2MakeOffsetBox(hx, hy, { bc2d.Offset.x * transform.GetScale().x, bc2d.Offset.y * transform.GetScale().y }, b2MakeRot(0.0f));

			b2ShapeId shapeId = b2CreatePolygonShape(bodyId, &shapeDef, &boxPolygon);
			b2Shape_SetFriction(shapeId, bc2d.Friction);
			b2Shape_SetRestitution(shapeId, bc2d.Restitution);
			bc2d.RuntimeShapeID = b2StoreShapeId(shapeId);
		}

		if (entity.HasComponent<CircleCollider2DComponent>())
		{
			auto& cc2d = entity.GetComponent<CircleCollider2DComponent>();

			b2ShapeDef shapeDef = b2DefaultShapeDef();
			shapeDef.density = cc2d.Density;
			shapeDef.userData = (void*)(uintptr_t)entity.GetUUID();
			shapeDef.isSensor = cc2d.IsSensor;
			shapeDef.filter.categoryBits = cc2d.CategoryBits;
			shapeDef.filter.maskBits = cc2d.MaskBits;
			shapeDef.filter.groupIndex = cc2d.GroupIndex;
			shapeDef.enableSensorEvents = cc2d.EnableSensorEvents;
			shapeDef.enableContactEvents = cc2d.EnableContactEvents;

			float maxScale = std::max(std::abs(transform.GetScale().x), std::abs(transform.GetScale().y));
			float radius = cc2d.Radius * maxScale;

			b2Circle circle;
			circle.center = { cc2d.Offset.x * transform.GetScale().x, cc2d.Offset.y * transform.GetScale().y };
			circle.radius = radius;

			b2ShapeId shapeId = b2CreateCircleShape(bodyId, &shapeDef, &circle);
			b2Shape_SetFriction(shapeId, cc2d.Friction);
			b2Shape_SetRestitution(shapeId, cc2d.Restitution);
			cc2d.RuntimeShapeID = b2StoreShapeId(shapeId);
		}

		if (entity.HasComponent<PolygonCollider2DComponent>())
		{
			auto& pc2d = entity.GetComponent<PolygonCollider2DComponent>();
			if (pc2d.Vertices.size() >= 3)
			{
				b2ShapeDef shapeDef = b2DefaultShapeDef();
				shapeDef.density = pc2d.Density;
				shapeDef.userData = (void*)(uintptr_t)entity.GetUUID();
				shapeDef.isSensor = pc2d.IsSensor;
				shapeDef.filter.categoryBits = pc2d.CategoryBits;
				shapeDef.filter.maskBits = pc2d.MaskBits;
				shapeDef.filter.groupIndex = pc2d.GroupIndex;
				shapeDef.enableSensorEvents = pc2d.EnableSensorEvents;
				shapeDef.enableContactEvents = pc2d.EnableContactEvents;

				glm::vec3 scale = transform.GetScale();
				std::vector<b2Vec2> b2Points(pc2d.Vertices.size());
				for (size_t i = 0; i < pc2d.Vertices.size(); i++)
				{
					b2Points[i] = { (pc2d.Vertices[i].x + pc2d.Offset.x) * scale.x,
									(pc2d.Vertices[i].y + pc2d.Offset.y) * scale.y };
				}

				b2Hull hull = b2ComputeHull(b2Points.data(), (int)b2Points.size());
				b2Polygon polygon = b2MakePolygon(&hull, 0.0f);
				b2ShapeId shapeId = b2CreatePolygonShape(bodyId, &shapeDef, &polygon);
				b2Shape_SetFriction(shapeId, pc2d.Friction);
				b2Shape_SetRestitution(shapeId, pc2d.Restitution);
				pc2d.RuntimeShapeID = b2StoreShapeId(shapeId);
			}
		}

		if (rb2d.Type == Rigidbody2DComponent::BodyType::Dynamic)
		{
			b2Body_ApplyMassFromShapes(bodyId);
			b2Body_SetAwake(bodyId, true);
		}
	}

	void Physics2DSystem::SetCollisionEnabled(Entity entity, bool enabled)
	{
		SetFilterMaskBits(entity, enabled ? 0xFFFFFFFFu : 0x00000000u);
	}

	void Physics2DSystem::UpdateEntityColliders(Entity entity)
	{
		if (!entity.HasComponent<Rigidbody2DComponent>()) return;

		auto& rb2d = entity.GetComponent<Rigidbody2DComponent>();
		auto& transform = entity.GetComponent<TransformComponent>();

		b2BodyId bodyId = b2LoadBodyId(rb2d.RuntimeBodyID);
		if (B2_IS_NULL(bodyId)) return;

		if (entity.HasComponent<BoxCollider2DComponent>())
		{
			auto& bc2d = entity.GetComponent<BoxCollider2DComponent>();
			b2ShapeId oldShape = b2LoadShapeId(bc2d.RuntimeShapeID);
			if (B2_IS_NON_NULL(oldShape))
				b2DestroyShape(oldShape, false);

			b2ShapeDef shapeDef = b2DefaultShapeDef();
			shapeDef.density = bc2d.Density;
			shapeDef.userData = (void*)(uintptr_t)entity.GetUUID();
			shapeDef.filter.categoryBits = bc2d.CategoryBits;
			shapeDef.filter.maskBits = bc2d.MaskBits;
			shapeDef.filter.groupIndex = bc2d.GroupIndex;
			shapeDef.isSensor = bc2d.IsSensor;
			shapeDef.enableSensorEvents = bc2d.EnableSensorEvents;
			shapeDef.enableContactEvents = bc2d.EnableContactEvents;

			float hx = std::abs(bc2d.Size.x * transform.GetScale().x) * 0.5f;
			float hy = std::abs(bc2d.Size.y * transform.GetScale().y) * 0.5f;

			b2Polygon boxPolygon = b2MakeOffsetBox(hx, hy, { bc2d.Offset.x * transform.GetScale().x, bc2d.Offset.y * transform.GetScale().y }, b2MakeRot(0.0f));

			b2ShapeId shapeId = b2CreatePolygonShape(bodyId, &shapeDef, &boxPolygon);
			b2Shape_SetFriction(shapeId, bc2d.Friction);
			b2Shape_SetRestitution(shapeId, bc2d.Restitution);
			bc2d.RuntimeShapeID = b2StoreShapeId(shapeId);
		}

		if (entity.HasComponent<CircleCollider2DComponent>())
		{
			auto& cc2d = entity.GetComponent<CircleCollider2DComponent>();
			b2ShapeId oldShape = b2LoadShapeId(cc2d.RuntimeShapeID);
			if (B2_IS_NON_NULL(oldShape))
				b2DestroyShape(oldShape, false);

			b2ShapeDef shapeDef = b2DefaultShapeDef();
			shapeDef.density = cc2d.Density;
			shapeDef.userData = (void*)(uintptr_t)entity.GetUUID();
			shapeDef.filter.categoryBits = cc2d.CategoryBits;
			shapeDef.filter.maskBits = cc2d.MaskBits;
			shapeDef.filter.groupIndex = cc2d.GroupIndex;
			shapeDef.isSensor = cc2d.IsSensor;
			shapeDef.enableSensorEvents = cc2d.EnableSensorEvents;
			shapeDef.enableContactEvents = cc2d.EnableContactEvents;

			float maxScale = std::max(std::abs(transform.GetScale().x), std::abs(transform.GetScale().y));
			float radius = cc2d.Radius * maxScale;

			b2Circle circle;
			circle.center = { cc2d.Offset.x * transform.GetScale().x, cc2d.Offset.y * transform.GetScale().y };
			circle.radius = radius;

			b2ShapeId shapeId = b2CreateCircleShape(bodyId, &shapeDef, &circle);
			b2Shape_SetFriction(shapeId, cc2d.Friction);
			b2Shape_SetRestitution(shapeId, cc2d.Restitution);
			cc2d.RuntimeShapeID = b2StoreShapeId(shapeId);
		}

		if (entity.HasComponent<PolygonCollider2DComponent>())
		{
			auto& pc2d = entity.GetComponent<PolygonCollider2DComponent>();
			b2ShapeId oldShape = b2LoadShapeId(pc2d.RuntimeShapeID);
			if (B2_IS_NON_NULL(oldShape))
				b2DestroyShape(oldShape, false);

			if (pc2d.Vertices.size() >= 3)
			{
				b2ShapeDef shapeDef = b2DefaultShapeDef();
				shapeDef.density = pc2d.Density;
				shapeDef.userData = (void*)(uintptr_t)entity.GetUUID();
				shapeDef.filter.categoryBits = pc2d.CategoryBits;
				shapeDef.filter.maskBits = pc2d.MaskBits;
				shapeDef.filter.groupIndex = pc2d.GroupIndex;
				shapeDef.isSensor = pc2d.IsSensor;
				shapeDef.enableSensorEvents = pc2d.EnableSensorEvents;
				shapeDef.enableContactEvents = pc2d.EnableContactEvents;

				glm::vec3 scale = transform.GetScale();
				std::vector<b2Vec2> b2Points(pc2d.Vertices.size());
				for (size_t i = 0; i < pc2d.Vertices.size(); i++)
				{
					b2Points[i] = { (pc2d.Vertices[i].x + pc2d.Offset.x) * scale.x,
									(pc2d.Vertices[i].y + pc2d.Offset.y) * scale.y };
				}
				b2Hull hull = b2ComputeHull(b2Points.data(), (int)b2Points.size());
				b2Polygon polygon = b2MakePolygon(&hull, 0.0f);
				b2ShapeId shapeId = b2CreatePolygonShape(bodyId, &shapeDef, &polygon);
				b2Shape_SetFriction(shapeId, pc2d.Friction);
				b2Shape_SetRestitution(shapeId, pc2d.Restitution);
				pc2d.RuntimeShapeID = b2StoreShapeId(shapeId);
			}
			else
			{
				pc2d.RuntimeShapeID = 0;
			}
		}

		if (rb2d.Type == Rigidbody2DComponent::BodyType::Dynamic)
		{
			b2Body_ApplyMassFromShapes(bodyId);
		}
	}

	void Physics2DSystem::OnStart(Scene* scene)
	{
		CleanupWorld(scene);

		m_World = CreateScope<Physics2DWorldData>();
		m_World->ScenePtr = scene;

		b2WorldDef worldDef = b2DefaultWorldDef();
		worldDef.gravity = { 0.0f, -9.8f };
		worldDef.workerCount = JobSystem::GetThreadCount();
		worldDef.enqueueTask = Box2D_EnqueueTask;
		worldDef.finishTask = Box2D_FinishTask;
		worldDef.userTaskContext = scene;

		m_World->WorldId = b2CreateWorld(&worldDef);

		auto view = scene->GetEntityRegistry().view<Rigidbody2DComponent>();
		for (auto e : view)
		{
			Entity entity = { e, scene };
			InstantiatePhysics(entity, scene);
		}

		scene->GetEntityRegistry().on_destroy<Rigidbody2DComponent>().connect<&Physics2DSystem::OnRigidbodyDestroyed>(this);
	}

	void Physics2DSystem::CleanupWorld(Scene* scene)
	{
		if (scene)
		{
			scene->GetEntityRegistry().on_destroy<Rigidbody2DComponent>().disconnect<&Physics2DSystem::OnRigidbodyDestroyed>(this);

			auto view = scene->GetEntityRegistry().view<Rigidbody2DComponent>();
			for (auto e : view)
			{
				Entity entity = { e, scene };
				auto& rb2d = entity.GetComponent<Rigidbody2DComponent>();
				rb2d.RuntimeBodyID = 0;
				rb2d.InterpolationInitialized = false;

				if (entity.HasComponent<BoxCollider2DComponent>())
					entity.GetComponent<BoxCollider2DComponent>().RuntimeShapeID = 0;
				if (entity.HasComponent<CircleCollider2DComponent>())
					entity.GetComponent<CircleCollider2DComponent>().RuntimeShapeID = 0;
				if (entity.HasComponent<PolygonCollider2DComponent>())
					entity.GetComponent<PolygonCollider2DComponent>().RuntimeShapeID = 0;
			}
		}

		if (m_World && B2_IS_NON_NULL(m_World->WorldId))
		{
			b2DestroyWorld(m_World->WorldId);
			m_World->WorldId = b2_nullWorldId;
		}
		m_World.reset();
	}

	void Physics2DSystem::OnStop(Scene* scene)
	{
		CleanupWorld(scene);
	}

	void Physics2DSystem::OnUpdate(Timestep ts, Scene* scene)
	{
		R2D_PROFILE_SCOPE("Physics2D System: OnUpdate");

		if (!scene->IsPaused() && HasActiveWorld())
		{
			float alpha = Application::Get().GetFixedUpdateAlpha();
			auto& registry = scene->GetEntityRegistry();

			auto view = registry.view<TransformComponent, Rigidbody2DComponent>();
			std::vector<entt::entity> entities(view.begin(), view.end());
			uint32_t count = (uint32_t)entities.size();
			if (count == 0) return;

			uint32_t groupSize = 64;

			auto stats = JobSystem::Dispatch(count, groupSize, [&registry, &entities, alpha](uint32_t start, uint32_t end)
				{
					R2D_PROFILE_SCOPE("Physics Job");

					for (uint32_t i = start; i < end; i++)
					{
						entt::entity entity = entities[i];
						auto& transform = registry.get<TransformComponent>(entity);
						auto& rb = registry.get<Rigidbody2DComponent>(entity);
						b2BodyId bodyId = b2LoadBodyId(rb.RuntimeBodyID);
						if (B2_IS_NON_NULL(bodyId) && rb.Type != Rigidbody2DComponent::BodyType::Static)
						{
							b2Vec2 currentPos = b2Body_GetPosition(bodyId);
							float currentRot = b2Rot_GetAngle(b2Body_GetRotation(bodyId));

							float newX = glm::mix(rb.PreviousTranslation.x, currentPos.x, alpha);
							float newY = glm::mix(rb.PreviousTranslation.y, currentPos.y, alpha);
							transform.SetTranslation({ newX, newY, transform.GetTranslation().z });

							float newRotZ = glm::mix(rb.PreviousRotation, currentRot, alpha);
							transform.SetRotation({ transform.GetRotation().x, transform.GetRotation().y, newRotZ });
						}
					}
				});

			if (stats.GroupsDispatched > 0)
			{
				JobSystem::Wait();
			}
		}
	}

	void Physics2DSystem::OnFixedUpdate(Timestep ts, Scene* scene)
	{
		R2D_PROFILE_SCOPE("Physics2D System: OnFixedUpdate");

		if (!HasActiveWorld())
			return;

		b2WorldId physicsWorld = m_World->WorldId;

		auto rbView = scene->GetEntityRegistry().view<Rigidbody2DComponent>();
		for (auto e : rbView)
		{
			auto& rb2d = rbView.get<Rigidbody2DComponent>(e);
			b2BodyId bodyId = b2LoadBodyId(rb2d.RuntimeBodyID);
			if (B2_IS_NON_NULL(bodyId) && rb2d.InterpolationInitialized)
			{
				b2Vec2 pos = b2Body_GetPosition(bodyId);
				rb2d.PreviousTranslation = { pos.x, pos.y };
				rb2d.PreviousRotation = b2Rot_GetAngle(b2Body_GetRotation(bodyId));
			}
		}

		b2World_Step(physicsWorld, ts, 4);

		b2ContactEvents events = b2World_GetContactEvents(physicsWorld);
		for (int i = 0; i < events.beginCount; ++i)
		{
			b2ContactBeginTouchEvent* event = events.beginEvents + i;

			uint64_t uuidA = (uintptr_t)b2Shape_GetUserData(event->shapeIdA);
			uint64_t uuidB = (uintptr_t)b2Shape_GetUserData(event->shapeIdB);

			Entity entityA = scene->GetEntityByUUID(uuidA);
			Entity entityB = scene->GetEntityByUUID(uuidB);

			if (entityA && entityA.HasComponent<NativeScriptComponent>())
			{
				auto& script = entityA.GetComponent<NativeScriptComponent>();
				if (script.Instance) script.Instance->OnCollision(entityB);
			}
			if (entityB && entityB.HasComponent<NativeScriptComponent>())
			{
				auto& script = entityB.GetComponent<NativeScriptComponent>();
				if (script.Instance) script.Instance->OnCollision(entityA);
			}
		}

		b2SensorEvents sensorEvents = b2World_GetSensorEvents(physicsWorld);
		for (int i = 0; i < sensorEvents.beginCount; ++i)
		{
			b2SensorBeginTouchEvent* event = sensorEvents.beginEvents + i;

			uint64_t uuidA = (uintptr_t)b2Shape_GetUserData(event->sensorShapeId);
			uint64_t uuidB = (uintptr_t)b2Shape_GetUserData(event->visitorShapeId);

			Entity entityA = scene->GetEntityByUUID(uuidA);
			Entity entityB = scene->GetEntityByUUID(uuidB);

			if (entityA && entityA.HasComponent<NativeScriptComponent>())
			{
				auto& script = entityA.GetComponent<NativeScriptComponent>();
				if (script.Instance) script.Instance->OnSensor(entityB);
			}
			if (entityB && entityB.HasComponent<NativeScriptComponent>())
			{
				auto& script = entityB.GetComponent<NativeScriptComponent>();
				if (script.Instance) script.Instance->OnSensor(entityA);
			}
		}
	}

	// =========================================================================
	// API pública encapsulada
	// =========================================================================

	static b2BodyId GetValidBody2D(Entity entity)
	{
		if (!entity || !entity.HasComponent<Rigidbody2DComponent>())
			return b2_nullBodyId;
		b2BodyId id = b2LoadBodyId(entity.GetComponent<Rigidbody2DComponent>().RuntimeBodyID);
		return b2Body_IsValid(id) ? id : b2_nullBodyId;
	}

	void Physics2DSystem::SetLinearVelocity(Entity entity, const glm::vec2& velocity, bool wake)
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return;
		b2Body_SetLinearVelocity(bodyId, { velocity.x, velocity.y });
		if (wake) b2Body_SetAwake(bodyId, true);
	}

	glm::vec2 Physics2DSystem::GetLinearVelocity(Entity entity) const
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return { 0.0f, 0.0f };
		b2Vec2 vel = b2Body_GetLinearVelocity(bodyId);
		return { vel.x, vel.y };
	}

	void Physics2DSystem::ApplyLinearImpulse(Entity entity, const glm::vec2& impulse, const glm::vec2& point, bool wake)
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return;
		b2Body_ApplyLinearImpulse(bodyId, { impulse.x, impulse.y }, { point.x, point.y }, wake);
	}

	void Physics2DSystem::SetTransform(Entity entity, const glm::vec2& position, float angleRadians)
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return;
		b2Body_SetTransform(bodyId, { position.x, position.y }, b2MakeRot(angleRadians));
	}

	float Physics2DSystem::GetRotationAngle(Entity entity) const
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return 0.0f;
		return b2Rot_GetAngle(b2Body_GetRotation(bodyId));
	}

	template<typename Fn>
	static void ForEachBodyShape(b2BodyId bodyId, Fn&& fn)
	{
		int shapeCount = b2Body_GetShapeCount(bodyId);
		if (shapeCount <= 0) return;
		std::vector<b2ShapeId> shapes(shapeCount);
		b2Body_GetShapes(bodyId, shapes.data(), shapeCount);
		for (b2ShapeId shapeId : shapes)
		{
			if (b2Shape_IsValid(shapeId))
				fn(shapeId);
		}
	}

	void Physics2DSystem::SetFilterMaskBits(Entity entity, uint32_t maskBits)
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return;
		ForEachBodyShape(bodyId, [maskBits](b2ShapeId shapeId) {
			b2Filter filter = b2Shape_GetFilter(shapeId);
			filter.maskBits = maskBits;
			b2Shape_SetFilter(shapeId, filter);
			});
	}

	void Physics2DSystem::AddFilterMaskBits(Entity entity, uint32_t bits)
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return;
		ForEachBodyShape(bodyId, [bits](b2ShapeId shapeId) {
			b2Filter filter = b2Shape_GetFilter(shapeId);
			filter.maskBits |= bits;
			b2Shape_SetFilter(shapeId, filter);
			});
	}

	void Physics2DSystem::RemoveFilterMaskBits(Entity entity, uint32_t bits)
	{
		b2BodyId bodyId = GetValidBody2D(entity);
		if (B2_IS_NULL(bodyId)) return;
		ForEachBodyShape(bodyId, [bits](b2ShapeId shapeId) {
			b2Filter filter = b2Shape_GetFilter(shapeId);
			filter.maskBits &= ~bits;
			b2Shape_SetFilter(shapeId, filter);
			});
	}

}