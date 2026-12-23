#pragma once

#include "Runic2D/Systems/System.h"
#include <entt.hpp>

namespace Test3D
{
	class WeaponSystem : public Runic2D::System
	{
	public:
		virtual ~WeaponSystem() override = default;

		virtual void OnStart(Runic2D::Scene* scene) override;
		virtual void OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;

	private:
		entt::entity m_ImpactEmitterHandle = entt::null;
		entt::entity m_BloodEmitterHandle = entt::null;
	};
}