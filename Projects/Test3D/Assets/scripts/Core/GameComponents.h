#pragma once

#include <glm/glm.hpp>
#include <entt.hpp>
#include <cstdint>

namespace Test3D
{
	namespace PhysicsLayers
	{
		enum Layer : uint32_t
		{
			None = 0,
			Default = 1 << 0,
			Static = 1 << 1,
			Player = 1 << 2,
			Enemy = 1 << 3,
			Projectile = 1 << 4,
			Trigger = 1 << 5,
			Environment = 1 << 6,
			Item = 1 << 7
		};
	}

	struct PlayerInputComponent
	{
		bool IsLocalPlayer = true;

		glm::vec2 MoveAxis = { 0.0f, 0.0f }; // x = dreta/esquerra, y = davant/darrere
		float LookYaw = 0.0f;
		float LookPitch = 0.0f;

		bool SprintHeld = false;
		bool JumpQueued = false;
		bool JumpWasDown = false;
	};

	struct PlayerMovementComponent
	{
		float WalkSpeed = 6.0f;
		float SprintSpeed = 9.0f;
		float JumpSpeed = 6.5f;
		float GroundAcceleration = 45.0f;
		float GroundDeceleration = 35.0f;
		float AirControl = 0.35f;
		float MaxPitchDeg = 89.0f;
		float GroundCheckMargin = 0.12f;

		// Estat de runtime (no serialitzat)
		bool IsGrounded = false;
		entt::entity CameraEntityHandle = entt::null;
	};
}