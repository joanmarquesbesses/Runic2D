#pragma once

#include "Runic2D/Systems/System.h"

namespace Test3D
{
	class InteractionSystem : public Runic2D::System
	{
	public:
		virtual ~InteractionSystem() override = default;

		virtual void OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;
	};
}