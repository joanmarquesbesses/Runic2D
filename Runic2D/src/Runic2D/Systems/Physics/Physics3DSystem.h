#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Systems/System.h"
#include "Runic2D/Scene/Entity.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>
#include <string>

namespace Runic2D {

	struct RUNIC_API RaycastHit3D
	{
		Entity HitEntity;
		glm::vec3 Point = { 0.0f, 0.0f, 0.0f };
		glm::vec3 Normal = { 0.0f, 1.0f, 0.0f };
		float Distance = 0.0f;
		bool Hit = false;
	};

	class Mesh;
	struct Physics3DWorldData;

	class RUNIC_API Physics3DSystem : public System
	{
	public:
		Physics3DSystem();
		virtual ~Physics3DSystem() override;

		static void Init();
		static void Shutdown();

		virtual void OnStart(Scene* scene) override;
		virtual void OnStop(Scene* scene) override;
		virtual void OnUpdate(Timestep ts, Scene* scene) override;
		virtual void OnFixedUpdate(Timestep ts, Scene* scene) override;
		
		bool HasActiveWorld() const;

		void InstantiatePhysics(Entity entity, Scene* scene);
		void UpdateEntityColliders(Entity entity);
		void SetCollisionEnabled(Entity entity, bool enabled);

		void SetGravity(const glm::vec3& gravity);
		glm::vec3 GetGravity() const { return m_Gravity; }

		// Forces, velocitats i teletransport
		void AddForce(Entity entity, const glm::vec3& force);
		void AddImpulse(Entity entity, const glm::vec3& impulse);
		void AddTorque(Entity entity, const glm::vec3& torque);
		void AddAngularImpulse(Entity entity, const glm::vec3& angularImpulse);

		void SetLinearVelocity(Entity entity, const glm::vec3& velocity);
		glm::vec3 GetLinearVelocity(Entity entity) const;
		void SetAngularVelocity(Entity entity, const glm::vec3& angularVelocity);
		glm::vec3 GetAngularVelocity(Entity entity) const;

		bool IsCharacterGrounded(Entity entity) const;
		glm::vec3 GetCharacterGroundNormal(Entity entity) const;

		void SetPositionAndRotation(Entity entity, const glm::vec3& worldPosition, const glm::quat& worldRotation);

		// Consultes espacials
		bool Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance,
			RaycastHit3D& outHit, uint32_t layerMask = 0xFFFFFFFFu,
			bool hitTriggers = false, Entity ignoreEntity = {}) const;

		std::vector<Entity> OverlapSphere(const glm::vec3& center, float radius,
			uint32_t layerMask = 0xFFFFFFFFu,
			bool hitTriggers = false, Entity ignoreEntity = {}) const;

		static void SetLayerNames(const std::vector<std::string>& names);
		static void SetLayerName(uint32_t index, const std::string& name);
		static const std::vector<std::string>& GetLayerNames();
		static bool BuildConvexHullDebugEdges(const Mesh& mesh, int submeshIndex, std::vector<glm::vec3>& outLinePoints);

	private:
		void OnRigidbodyDestroyed(entt::registry& registry, entt::entity entity);
		void CleanupWorld(Scene* scene);
		void QueuePendingMeshCollider(entt::entity entity);
		void OnCharacterDestroyed(entt::registry& registry, entt::entity entity);
		void InstantiateCharacter(Entity entity, Scene* scene);

	private:
		Scope<Physics3DWorldData> m_World;
		glm::vec3 m_Gravity = { 0.0f, -9.81f, 0.0f };
		std::vector<entt::entity> m_SyncEntities;
		std::vector<entt::entity> m_PendingMeshColliders;
		std::vector<entt::entity> m_SyncCharacterEntities;

		inline static std::vector<std::string> s_LayerNames;
	};

}