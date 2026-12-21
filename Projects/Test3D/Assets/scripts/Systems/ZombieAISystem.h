#pragma once

#include "Runic2D/Systems/System.h"
#include <entt.hpp>
#include <vector>

namespace Test3D
{
	class ZombieAISystem : public Runic2D::System
	{
	public:
		virtual ~ZombieAISystem() override = default;

		virtual void OnStart(Runic2D::Scene* scene) override;
		virtual void OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;
		virtual void OnFixedUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;

	private:
		std::vector<entt::entity> m_RepathEntities;
	};
}