#pragma once

#include "Runic2D/Systems/System.h"

namespace Test3D
{
	class RoundSystem : public Runic2D::System
	{
	public:
		virtual ~RoundSystem() override = default;

		virtual void OnStart(Runic2D::Scene* scene) override;
		virtual void OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;
	};
}