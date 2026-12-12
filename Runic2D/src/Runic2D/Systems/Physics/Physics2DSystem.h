#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Systems/System.h"
#include "Runic2D/Scene/Entity.h"

#include <glm/glm.hpp>
#include <vector>
#include <string>

namespace Runic2D {

	struct Physics2DWorldData;

	class RUNIC_API Physics2DSystem : public System
	{
	public:
		Physics2DSystem();
		virtual ~Physics2DSystem() override;

		virtual void OnStart(Scene* scene) override;
		virtual void OnStop(Scene* scene) override;
		virtual void OnUpdate(Timestep ts, Scene* scene) override;
		virtual void OnFixedUpdate(Timestep ts, Scene* scene) override;

		bool HasActiveWorld() const;

		void InstantiatePhysics(Entity entity, Scene* scene);
		void SetCollisionEnabled(Entity entity, bool enabled);
		void UpdateEntityColliders(Entity entity);

		// API per a sistemes i scripts (sense exposar Box2D)
		void SetLinearVelocity(Entity entity, const glm::vec2& velocity, bool wake = true);
		glm::vec2 GetLinearVelocity(Entity entity) const;
		void ApplyLinearImpulse(Entity entity, const glm::vec2& impulse, const glm::vec2& point = { 0.0f, 0.0f }, bool wake = true);
		void SetTransform(Entity entity, const glm::vec2& position, float angleRadians);
		float GetRotationAngle(Entity entity) const;

		void SetFilterMaskBits(Entity entity, uint32_t maskBits);
		void AddFilterMaskBits(Entity entity, uint32_t bits);
		void RemoveFilterMaskBits(Entity entity, uint32_t bits);

		static void SetLayerNames(const std::vector<std::string>& names) { s_LayerNames = names; }
		static const std::vector<std::string>& GetLayerNames() { return s_LayerNames; }

	private:
		void OnRigidbodyDestroyed(entt::registry& registry, entt::entity entity);
		void CleanupWorld(Scene* scene);

	private:
		Scope<Physics2DWorldData> m_World;
		inline static std::vector<std::string> s_LayerNames;
	};

}