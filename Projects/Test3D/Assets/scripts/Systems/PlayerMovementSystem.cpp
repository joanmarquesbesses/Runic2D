#include "Test3DPCH.h"
#include "Systems/PlayerMovementSystem.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"

#include <algorithm>
#include <cmath>

namespace Test3D
{
	namespace
	{
		Runic2D::Entity FindChildCamera(Runic2D::Entity parent)
		{
			if (!parent || !parent.HasComponent<Runic2D::RelationshipComponent>())
				return {};

			Runic2D::Scene* scene = parent.GetScene();
			entt::entity childID = parent.GetComponent<Runic2D::RelationshipComponent>().FirstChild;
			while (childID != entt::null)
			{
				Runic2D::Entity child{ childID, scene };
				if (child.HasComponent<Runic2D::CameraComponent>())
					return child;

				if (Runic2D::Entity nested = FindChildCamera(child))
					return nested;

				childID = child.GetComponent<Runic2D::RelationshipComponent>().NextSibling;
			}
			return {};
		}

		Runic2D::Entity ResolvePlayerCamera(Runic2D::Scene* scene, Runic2D::Entity player, PlayerMovementComponent& move)
		{
			auto& registry = scene->GetEntityRegistry();
			if (move.CameraEntityHandle != entt::null && registry.valid(move.CameraEntityHandle))
				return { move.CameraEntityHandle, scene };

			Runic2D::Entity cam = FindChildCamera(player);
			move.CameraEntityHandle = cam ? (entt::entity)cam : entt::null;
			return cam;
		}

		glm::vec3 MoveTowards(const glm::vec3& current, const glm::vec3& target, float maxDelta)
		{
			glm::vec3 diff = target - current;
			float distSq = glm::dot(diff, diff);
			if (distSq <= maxDelta * maxDelta || distSq < 1e-10f)
				return target;
			return current + (diff / std::sqrt(distSq)) * maxDelta;
		}
	}

	void PlayerMovementSystem::OnStart(Runic2D::Scene* scene)
	{
		if (!scene)
			return;

		auto view = scene->GetEntityRegistry().view<PlayerMovementComponent>();
		for (auto entityID : view)
		{
			Runic2D::Entity player{ entityID, scene };
			auto& move = view.get<PlayerMovementComponent>(entityID);
			auto& input = player.GetOrAddComponent<PlayerInputComponent>();

			if (Runic2D::Entity cam = ResolvePlayerCamera(scene, player, move))
			{
				const glm::vec3& rot = cam.GetComponent<Runic2D::TransformComponent>().GetRotation();
				input.LookPitch = rot.x;
				input.LookYaw = rot.y;
			}
		}
	}

	void PlayerMovementSystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		auto view = scene->GetEntityRegistry().view<PlayerInputComponent, PlayerMovementComponent>();
		for (auto entityID : view)
		{
			Runic2D::Entity player{ entityID, scene };
			const auto& input = view.get<PlayerInputComponent>(entityID);
			auto& move = view.get<PlayerMovementComponent>(entityID);

			if (Runic2D::Entity cam = ResolvePlayerCamera(scene, player, move))
			{
				auto& camTc = cam.GetComponent<Runic2D::TransformComponent>();
				camTc.SetRotation({ input.LookPitch, input.LookYaw, 0.0f });
			}
		}
	}

	void PlayerMovementSystem::OnFixedUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		auto physics = scene->GetSystem<Runic2D::Physics3DSystem>();
		if (!physics || !physics->HasActiveWorld())
			return;

		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<Runic2D::TransformComponent, PlayerInputComponent, PlayerMovementComponent>();

		for (auto entityID : view)
		{
			Runic2D::Entity player{ entityID, scene };
			const bool hasCharacter = player.HasComponent<Runic2D::CharacterController3DComponent>();
			const bool hasRigidbody = player.HasComponent<Runic2D::Rigidbody3DComponent>();
			if (!hasCharacter && !hasRigidbody)
				continue;

			auto& tc = view.get<Runic2D::TransformComponent>(entityID);
			auto& input = view.get<PlayerInputComponent>(entityID);
			auto& move = view.get<PlayerMovementComponent>(entityID);

			// 1. Comprovació de terra
			if (hasCharacter)
			{
				move.IsGrounded = physics->IsCharacterGrounded(player);
			}
			else
			{
				float halfHeight = 0.9f;
				glm::vec3 colliderOffset = { 0.0f, 0.0f, 0.0f };
				if (player.HasComponent<Runic2D::CapsuleCollider3DComponent>())
				{
					const auto& cc = player.GetComponent<Runic2D::CapsuleCollider3DComponent>();
					glm::vec3 absScale = glm::max(glm::abs(tc.GetScale()), glm::vec3(0.001f));
					halfHeight = std::max(cc.Height * 0.5f * absScale.y, cc.Radius * std::max(absScale.x, absScale.z));
					colliderOffset = cc.Offset * absScale;
				}

				glm::vec3 rayOrigin = tc.GetTranslation() + colliderOffset;
				Runic2D::RaycastHit3D hit;
				const uint32_t groundMask = PhysicsLayers::Default | PhysicsLayers::Static | PhysicsLayers::Environment;
				bool hitGround = physics->Raycast(
					rayOrigin,
					{ 0.0f, -1.0f, 0.0f },
					halfHeight + move.GroundCheckMargin,
					hit,
					groundMask,
					false,
					player
				);
				move.IsGrounded = hitGround && (hit.Normal.y > 0.5f);
			}

			// 2. Direcció horitzontal segons el Yaw de la càmera
			glm::vec3 forward = { -std::sin(input.LookYaw), 0.0f, -std::cos(input.LookYaw) };
			glm::vec3 right = { std::cos(input.LookYaw), 0.0f, -std::sin(input.LookYaw) };
			glm::vec3 wishDir = right * input.MoveAxis.x + forward * input.MoveAxis.y;

			float wishLenSq = glm::dot(wishDir, wishDir);
			if (wishLenSq > 1e-6f)
				wishDir /= std::sqrt(wishLenSq);

			float targetSpeed = input.SprintHeld ? move.SprintSpeed : move.WalkSpeed;
			glm::vec3 targetHorizVel = wishDir * targetSpeed;

			glm::vec3 currentVel = physics->GetLinearVelocity(player);
			glm::vec3 currentHorizVel = { currentVel.x, 0.0f, currentVel.z };

			float dt = (float)ts;
			glm::vec3 newHorizVel = currentHorizVel;
			if (move.IsGrounded)
			{
				float rate = (wishLenSq > 1e-6f) ? move.GroundAcceleration : move.GroundDeceleration;
				newHorizVel = MoveTowards(currentHorizVel, targetHorizVel, rate * dt);
			}
			else if (wishLenSq > 1e-6f)
			{
				newHorizVel = MoveTowards(currentHorizVel, targetHorizVel, move.GroundAcceleration * move.AirControl * dt);
			}

			// 3. Salt
			if (input.JumpQueued)
			{
				input.JumpQueued = false;
				if (move.IsGrounded)
				{
					currentVel.y = move.JumpSpeed;
					move.IsGrounded = false;
				}
			}

			physics->SetLinearVelocity(player, { newHorizVel.x, currentVel.y, newHorizVel.z });
		}
	}
}