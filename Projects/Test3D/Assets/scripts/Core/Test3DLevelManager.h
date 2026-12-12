#pragma once

#include "Runic2D/Scene/ScriptableEntity.h"
#include "Systems/PlayerInputSystem.h"
#include "Systems/PlayerMovementSystem.h"

namespace Test3D
{
	class Test3DLevelManager : public Runic2D::ScriptableEntity
	{
	public:
		void OnCreate() override
		{
			auto scene = GetScene();
			scene->AddSystem(std::make_shared<PlayerInputSystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(std::make_shared<PlayerMovementSystem>(), { Runic2D::SystemPhase::Logic });
		}
	};
}