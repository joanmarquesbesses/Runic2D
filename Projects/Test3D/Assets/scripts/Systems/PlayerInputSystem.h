#pragma once

#include "Runic2D/Systems/System.h"

namespace Test3D
{
	class PlayerInputSystem : public Runic2D::System
	{
	public:
		virtual ~PlayerInputSystem() override = default;

		virtual void OnStart(Runic2D::Scene* scene) override;
		virtual void OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;
	};
}