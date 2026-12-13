#include "Test3DPCH.h"
#include "Systems/ZombieAISystem.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"

#include <algorithm>
#include <cmath>

namespace Test3D
{
	namespace
	{
		Runic2D::Entity FindZombieVisual(Runic2D::Entity zombie)
		{
			if (!zombie || !zombie.HasComponent<Runic2D::RelationshipComponent>())
				return {};

			Runic2D::Scene* scene = zombie.GetScene();
			entt::entity childID = zombie.GetComponent<Runic2D::RelationshipComponent>().FirstChild;
			while (childID != entt::null)
			{
				Runic2D::Entity child{ childID, scene };
				if (child.HasComponent<Runic2D::Animator3DComponent>() || child.HasComponent<Runic2D::MeshComponent>())
					return child;

				if (Runic2D::Entity nested = FindZombieVisual(child))
					return nested;

				childID = child.GetComponent<Runic2D::RelationshipComponent>().NextSibling;
			}
			return {};
		}

		Runic2D::Entity ResolveZombieVisual(Runic2D::Scene* scene, Runic2D::Entity zombie, ZombieComponent& zc)
		{
			auto& registry = scene->GetEntityRegistry();
			if (zc.VisualEntityHandle != entt::null && registry.valid(zc.VisualEntityHandle))
				return { zc.VisualEntityHandle, scene };

			Runic2D::Entity visual = FindZombieVisual(zombie);
			if (visual)
			{
				zc.VisualEntityHandle = (entt::entity)visual;
				zc.BaseVisualRot = visual.GetComponent<Runic2D::TransformComponent>().GetRotation();
				if (!zc.YawInitialized)
				{
					zc.CurrentYaw = zc.BaseVisualRot.y;
					zc.YawInitialized = true;
				}
			}
			return visual;
		}

		Runic2D::Entity FindPlayerEntity(Runic2D::Scene* scene)
		{
			auto view = scene->GetEntityRegistry().view<Runic2D::TransformComponent, PlayerMovementComponent>();
			for (auto entityID : view)
				return { entityID, scene };
			return {};
		}

		void PlayClip(Runic2D::Entity visual, int clipIndex, bool loop, float speed, bool restart = false, float blendDuration = 0.18f)
		{
			if (clipIndex < 0 || !visual || !visual.HasComponent<Runic2D::Animator3DComponent>())
				return;

			auto& anim = visual.GetComponent<Runic2D::Animator3DComponent>();
			if (blendDuration <= 0.0f)
			{
				anim.Loop = loop;
				anim.Speed = speed;
				if (restart || anim.ClipIndex != clipIndex || (!anim.Playing && loop))
					anim.Play(clipIndex, true);
			}
			else
			{
				bool shouldRestart = restart || (!anim.Playing && loop && anim.ClipIndex == clipIndex);
				anim.Crossfade(clipIndex, blendDuration, loop, speed, shouldRestart);
			}
		}

		float LerpAngle(float current, float target, float t)
		{
			float diff = std::atan2(std::sin(target - current), std::cos(target - current));
			return current + diff * std::clamp(t, 0.0f, 1.0f);
		}
	}

	void ZombieAISystem::OnStart(Runic2D::Scene* scene)
	{
		if (!scene)
			return;

		auto view = scene->GetEntityRegistry().view<ZombieComponent>();
		for (auto entityID : view)
		{
			Runic2D::Entity zombie{ entityID, scene };
			auto& zc = view.get<ZombieComponent>(entityID);
			if (Runic2D::Entity visual = ResolveZombieVisual(scene, zombie, zc))
				PlayClip(visual, zc.WalkClipIndex, true, zc.WalkAnimSpeed, true, 0.0f);
		}
	}

	void ZombieAISystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		float dt = (float)ts;
		auto physics = scene->GetSystem<Runic2D::Physics3DSystem>();
		Runic2D::Entity player = FindPlayerEntity(scene);

		glm::vec3 playerPos = { 0.0f, 0.0f, 0.0f };
		bool hasPlayer = false;
		if (player)
		{
			playerPos = glm::vec3(player.GetWorldTransform()[3]);
			hasPlayer = true;
		}

		auto view = scene->GetEntityRegistry().view<Runic2D::TransformComponent, ZombieComponent>();
		for (auto entityID : view)
		{
			Runic2D::Entity zombie{ entityID, scene };
			auto& tc = view.get<Runic2D::TransformComponent>(entityID);
			auto& zc = view.get<ZombieComponent>(entityID);

			Runic2D::Entity visual = ResolveZombieVisual(scene, zombie, zc);

			// 1. Comprovació de mort
			if (zc.State != ZombieState::Dead && zombie.HasComponent<HealthComponent>())
			{
				const auto& hp = zombie.GetComponent<HealthComponent>();
				if (hp.CurrentHealth <= 0.0f)
				{
					zc.State = ZombieState::Dead;
					zc.DeadTimer = zc.DeathDespawnTime;

					// Eliminem el cos físic perquè no bloquegi bales ni el pas mentre cau
					if (zombie.HasComponent<Runic2D::Rigidbody3DComponent>())
						zombie.RemoveComponent<Runic2D::Rigidbody3DComponent>();

					PlayClip(visual, zc.DeathClipIndex, false, zc.DeathAnimSpeed, true, 0.12f);
				}
			}

			// 2. Estat Dead
			if (zc.State == ZombieState::Dead)
			{
				if (visual && zc.DeathClipIndex < 0)
				{
					// Fallback visual si no hi ha animació de mort: tombar el model
					auto& vtc = visual.GetComponent<Runic2D::TransformComponent>();
					float fallProgress = 1.0f - std::clamp(zc.DeadTimer / std::max(0.1f, zc.DeathDespawnTime), 0.0f, 1.0f);
					float fallAngle = glm::radians(-90.0f) * std::min(1.0f, fallProgress * 4.0f);
					vtc.SetRotation({ zc.BaseVisualRot.x + fallAngle, zc.CurrentYaw, zc.BaseVisualRot.z });
				}

				zc.DeadTimer -= dt;
				if (zc.DeadTimer <= 0.0f)
					zombie.Destroy();
				continue;
			}

			if (!hasPlayer)
				continue;

			glm::vec3 zombiePos = tc.GetTranslation();
			glm::vec3 toPlayer = playerPos - zombiePos;
			toPlayer.y = 0.0f;
			float distSq = glm::dot(toPlayer, toPlayer);
			float dist = (distSq > 1e-6f) ? std::sqrt(distSq) : 0.0f;

			// 3. Rotació suau del fill visual cap al jugador
			if (visual && dist > 1e-3f)
			{
				float targetYaw = std::atan2(-toPlayer.x, -toPlayer.z) + glm::radians(zc.ModelYawOffsetDeg);
				zc.CurrentYaw = LerpAngle(zc.CurrentYaw, targetYaw, zc.RotationSpeed * dt);
				auto& vtc = visual.GetComponent<Runic2D::TransformComponent>();
				vtc.SetRotation({ zc.BaseVisualRot.x, zc.CurrentYaw, zc.BaseVisualRot.z });
			}

			// 4. Màquina d'estats Chasing / Attacking
			if (zc.State == ZombieState::Chasing)
			{
				PlayClip(visual, zc.WalkClipIndex, true, zc.WalkAnimSpeed);

				if (dist <= zc.AttackRange)
				{
					zc.State = ZombieState::Attacking;
					zc.AttackTimer = 0.0f;
					zc.HitAppliedThisAttack = false;
					PlayClip(visual, zc.AttackClipIndex, false, zc.AttackAnimSpeed, true, 0.12f);
				}
			}
			else if (zc.State == ZombieState::Attacking)
			{
				zc.AttackTimer += dt;

				if (!zc.HitAppliedThisAttack && zc.AttackTimer >= zc.AttackHitDelay)
				{
					zc.HitAppliedThisAttack = true;
					if (dist <= zc.AttackRange * 1.3f && player.HasComponent<HealthComponent>())
					{
						auto& playerHp = player.GetComponent<HealthComponent>();
						playerHp.CurrentHealth = std::max(0.0f, playerHp.CurrentHealth - zc.AttackDamage);
						R2D_CORE_INFO("Zombie attack! Player HP: {0}/{1}", playerHp.CurrentHealth, playerHp.MaxHealth);
						if (playerHp.CurrentHealth <= 0.0f)
							R2D_CORE_WARN("Player down!");
					}
				}

				if (zc.AttackTimer >= zc.AttackCooldown)
				{
					if (dist <= zc.AttackRange)
					{
						// Segueix a rang: encadenem un altre atac
						zc.AttackTimer = 0.0f;
						zc.HitAppliedThisAttack = false;
						PlayClip(visual, zc.AttackClipIndex, false, zc.AttackAnimSpeed, true, 0.12f);
					}
					else
					{
						zc.State = ZombieState::Chasing;
						PlayClip(visual, zc.WalkClipIndex, true, zc.WalkAnimSpeed, true);
					}
				}
			}
		}
	}

	void ZombieAISystem::OnFixedUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		auto physics = scene->GetSystem<Runic2D::Physics3DSystem>();
		if (!physics || !physics->HasActiveWorld())
			return;

		Runic2D::Entity player = FindPlayerEntity(scene);
		if (!player)
			return;

		glm::vec3 playerPos = glm::vec3(player.GetWorldTransform()[3]);

		auto view = scene->GetEntityRegistry().view<Runic2D::TransformComponent, Runic2D::Rigidbody3DComponent, ZombieComponent>();
		for (auto entityID : view)
		{
			Runic2D::Entity zombie{ entityID, scene };
			const auto& tc = view.get<Runic2D::TransformComponent>(entityID);
			const auto& zc = view.get<ZombieComponent>(entityID);

			glm::vec3 currentVel = physics->GetLinearVelocity(zombie);

			if (zc.State != ZombieState::Chasing)
			{
				physics->SetLinearVelocity(zombie, { 0.0f, currentVel.y, 0.0f });
				continue;
			}

			glm::vec3 toPlayer = playerPos - tc.GetTranslation();
			toPlayer.y = 0.0f;
			float lenSq = glm::dot(toPlayer, toPlayer);
			if (lenSq > 1e-4f)
			{
				glm::vec3 dir = toPlayer / std::sqrt(lenSq);
				physics->SetLinearVelocity(zombie, { dir.x * zc.MoveSpeed, currentVel.y, dir.z * zc.MoveSpeed });
			}
			else
			{
				physics->SetLinearVelocity(zombie, { 0.0f, currentVel.y, 0.0f });
			}
		}
	}
}