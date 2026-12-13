#pragma once

#include "Runic2D/Scene/ScriptableEntity.h"
#include "Systems/PlayerInputSystem.h"
#include "Systems/PlayerMovementSystem.h"
#include "Systems/WeaponSystem.h"
#include "Systems/ZombieAISystem.h"
#include "Systems/HUDSystem.h"
#include "Systems/RoundSystem.h"
#include "Systems/InteractionSystem.h"
#include "Systems/FloatingTextSystem.h"

namespace Test3D
{
	class Test3DLevelManager : public Runic2D::ScriptableEntity
	{
	public:
		void OnCreate() override
		{
			auto scene = GetScene();
			scene->AddSystem(Runic2D::CreateRef<PlayerInputSystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(Runic2D::CreateRef<PlayerMovementSystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(Runic2D::CreateRef<WeaponSystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(Runic2D::CreateRef<ZombieAISystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(Runic2D::CreateRef<InteractionSystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(Runic2D::CreateRef<HUDSystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(Runic2D::CreateRef<RoundSystem>(), { Runic2D::SystemPhase::Logic });
			scene->AddSystem(Runic2D::CreateRef<FloatingTextSystem>(), { Runic2D::SystemPhase::Logic });
		}
	};
}