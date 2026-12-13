#include "Test3DPCH.h"
#include "Systems/PlayerInputSystem.h"
#include "Core/GameComponents.h"
#include "Core/GameSettings.h"

#include "Runic2D/Core/Input/Input.h"
#include "Runic2D/Core/Input/InputManager.h"
#include "Runic2D/Scene/Scene.h"

#include <algorithm>
#include <glm/glm.hpp>

namespace Test3D
{
	void PlayerInputSystem::OnStart(Runic2D::Scene* scene)
	{
		Runic2D::Input::SetCursorMode(Runic2D::CursorMode::Locked);
	}

	void PlayerInputSystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		bool relockedThisFrame = false;

		// Si el cursor s'ha alliberat (p. ex. amb ESC a l'editor), el tornem a bloquejar en clicar al viewport
		if (Runic2D::Input::GetCursorMode() == Runic2D::CursorMode::Normal)
		{
			bool canLock = true;
#ifndef R2D_DIST
			canLock = Runic2D::InputManager::IsViewportFocused();
#endif
			if (canLock && Runic2D::Input::IsMouseButtonPressed(Runic2D::MouseButton::Left))
			{
				Runic2D::Input::SetCursorMode(Runic2D::CursorMode::Locked);
				relockedThisFrame = true;
			}
		}

		const bool cursorLocked = (Runic2D::Input::GetCursorMode() == Runic2D::CursorMode::Locked);
		const auto& settings = GameSettings::Get();

		auto view = scene->GetEntityRegistry().view<PlayerInputComponent>();
		for (auto entityID : view)
		{
			auto& input = view.get<PlayerInputComponent>(entityID);
			if (!input.IsLocalPlayer)
				continue;

			if (!cursorLocked)
			{
				input.MoveAxis = { 0.0f, 0.0f };
				input.SprintHeld = false;
				input.JumpWasDown = false;
				input.FireHeld = false;
				input.FirePressed = false;
				input.FireWasDown = false;
				input.ReloadPressed = false;
				input.ReloadWasDown = false;
				input.InteractPressed = false;
				input.InteractWasDown = false;
				continue;
			}

			// 1. Mirada amb ratolí
			glm::vec2 delta = Runic2D::Input::GetMouseDelta();
			float ySign = settings.InvertY ? 1.0f : -1.0f;

			input.LookYaw -= delta.x * settings.MouseSensitivity;
			input.LookPitch += delta.y * settings.MouseSensitivity * ySign;

			float maxPitch = glm::radians(89.0f);
			if (scene->GetEntityRegistry().any_of<PlayerMovementComponent>(entityID))
			{
				const auto& move = scene->GetEntityRegistry().get<PlayerMovementComponent>(entityID);
				maxPitch = glm::radians(std::clamp(move.MaxPitchDeg, 10.0f, 89.5f));
			}
			input.LookPitch = std::clamp(input.LookPitch, -maxPitch, maxPitch);

			// 2. Moviment WASD
			float moveX = 0.0f;
			float moveY = 0.0f;
			if (Runic2D::InputManager::IsActionPressed("MoveRight"))    moveX += 1.0f;
			if (Runic2D::InputManager::IsActionPressed("MoveLeft"))     moveX -= 1.0f;
			if (Runic2D::InputManager::IsActionPressed("MoveForward"))  moveY += 1.0f;
			if (Runic2D::InputManager::IsActionPressed("MoveBackward")) moveY -= 1.0f;
			input.MoveAxis = { moveX, moveY };

			input.SprintHeld = Runic2D::InputManager::IsActionPressed("Sprint");

			// 3. Salt per flanc de pujada
			bool jumpDown = Runic2D::InputManager::IsActionPressed("Jump");
			if (jumpDown && !input.JumpWasDown)
				input.JumpQueued = true;
			input.JumpWasDown = jumpDown;

			// 4. Tret (ignorant el clic que només ha servit per re-bloquejar el cursor)
			if (relockedThisFrame)
			{
				input.FireHeld = false;
				input.FirePressed = false;
				input.FireWasDown = true;
			}
			else
			{
				bool fireDown = Runic2D::InputManager::IsActionPressed("Fire");
				if (fireDown && !input.FireWasDown)
					input.FirePressed = true;
				input.FireHeld = fireDown;
				input.FireWasDown = fireDown;
			}

			// 5. Recàrrega
			bool reloadDown = Runic2D::InputManager::IsActionPressed("Reload");
			if (reloadDown && !input.ReloadWasDown)
				input.ReloadPressed = true;
			input.ReloadWasDown = reloadDown;

			// 6. Interacció (E)
			bool interactDown = Runic2D::InputManager::IsActionPressed("Interact");
			if (interactDown && !input.InteractWasDown)
				input.InteractPressed = true;
			input.InteractWasDown = interactDown;
		}
	}
}