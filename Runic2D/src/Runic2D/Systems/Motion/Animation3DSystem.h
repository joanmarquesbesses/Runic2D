#pragma once

#include "Runic2D/Systems/System.h"
#include <entt.hpp>
#include <vector>

namespace Runic2D {

	class RUNIC_API Animation3DSystem : public System
	{
	public:
		Animation3DSystem() = default;
		virtual ~Animation3DSystem() override = default;

		virtual void OnUpdate(Timestep ts, Scene* scene) override;

	private:
		std::vector<entt::entity> m_AnimatedEntities;
	};

}