#include "Test3DPCH.h"
#include "Systems/WeaponSystem.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"
#include "Runic2D/Audio/AudioEngine.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Utils/Random.h"

#include "Systems/FloatingTextSystem.h"

#include <algorithm>
#include <cmath>

namespace Test3D
{
	namespace
	{
		Runic2D::Entity FindAncestorWithInput(Runic2D::Entity entity)
		{
			Runic2D::Entity cur = entity;
			while (cur)
			{
				if (cur.HasComponent<PlayerInputComponent>())
					return cur;

				if (!cur.HasComponent<Runic2D::RelationshipComponent>())
					break;

				entt::entity parentID = cur.GetComponent<Runic2D::RelationshipComponent>().Parent;
				if (parentID == entt::null)
					break;
				cur = { parentID, cur.GetScene() };
			}
			return {};
		}

		Runic2D::Entity FindAncestorCamera(Runic2D::Entity entity, Runic2D::Scene* scene)
		{
			Runic2D::Entity cur = entity;
			while (cur)
			{
				if (cur.HasComponent<Runic2D::CameraComponent>())
					return cur;

				if (!cur.HasComponent<Runic2D::RelationshipComponent>())
					break;

				entt::entity parentID = cur.GetComponent<Runic2D::RelationshipComponent>().Parent;
				if (parentID == entt::null)
					break;
				cur = { parentID, scene };
			}
			return scene->GetPrimaryCameraEntity();
		}

		Runic2D::Entity FindAnimatorEntity(Runic2D::Entity entity)
		{
			if (!entity)
				return {};
			if (entity.HasComponent<Runic2D::Animator3DComponent>())
				return entity;
			if (!entity.HasComponent<Runic2D::RelationshipComponent>())
				return {};

			Runic2D::Scene* scene = entity.GetScene();
			entt::entity childID = entity.GetComponent<Runic2D::RelationshipComponent>().FirstChild;
			while (childID != entt::null)
			{
				Runic2D::Entity child{ childID, scene };
				if (Runic2D::Entity found = FindAnimatorEntity(child))
					return found;

				childID = child.GetComponent<Runic2D::RelationshipComponent>().NextSibling;
			}
			return {};
		}

		Runic2D::Entity ResolveWeaponAnimator(Runic2D::Scene* scene, Runic2D::Entity weaponEntity, WeaponComponent& weapon)
		{
			auto& registry = scene->GetEntityRegistry();
			if (weapon.AnimatorEntityHandle != entt::null && registry.valid(weapon.AnimatorEntityHandle))
			{
				Runic2D::Entity cached{ weapon.AnimatorEntityHandle, scene };
				if (cached.HasComponent<Runic2D::Animator3DComponent>())
					return cached;
			}

			Runic2D::Entity animEntity = FindAnimatorEntity(weaponEntity);
			weapon.AnimatorEntityHandle = animEntity ? (entt::entity)animEntity : entt::null;
			return animEntity;
		}

		bool PlayWeaponClip(Runic2D::Entity animEntity, int clipIndex, bool loop, float speed, bool restart = false, float blendDuration = 0.12f)
		{
			if (clipIndex < 0 || !animEntity || !animEntity.HasComponent<Runic2D::Animator3DComponent>())
				return false;

			auto& anim = animEntity.GetComponent<Runic2D::Animator3DComponent>();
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
			return true;
		}

		float GetClipDuration(Runic2D::Entity animEntity, int clipIndex)
		{
			if (clipIndex < 0 || !animEntity || !animEntity.HasComponent<Runic2D::MeshComponent>())
				return 0.0f;

			const auto& mc = animEntity.GetComponent<Runic2D::MeshComponent>();
			if (!mc.MeshAsset || !mc.MeshAsset->IsLoaded())
				return 0.0f;

			const auto& clips = mc.MeshAsset->GetSkeleton().Clips;
			if (clipIndex >= (int)clips.size())
				return 0.0f;

			return clips[clipIndex].Duration;
		}

		Runic2D::Ref<Runic2D::AudioClip> ResolveClip(Runic2D::UUID uuid, Runic2D::Ref<Runic2D::AudioClip>& cache)
		{
			if (uuid == 0)
			{
				cache = nullptr;
				return nullptr;
			}
			if (!cache || (uint64_t)cache->Handle != (uint64_t)uuid)
				cache = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(uuid);
			return cache;
		}

		Runic2D::Entity EnsureImpactEmitter(Runic2D::Scene* scene, entt::entity& handle)
		{
			auto& registry = scene->GetEntityRegistry();
			if (handle != entt::null && registry.valid(handle))
				return { handle, scene };

			Runic2D::Entity emitterEntity = scene->CreateEntity("WeaponImpactEmitter");
			auto& pe = emitterEntity.AddComponent<Runic2D::ParticleEmitter3DComponent>();
			pe.Playing = false;
			pe.Looping = false;
			pe.AdditiveBlend = true;
			pe.MaxParticles = 512;
			pe.EmissionRate = 0.0f;
			pe.Shape = Runic2D::ParticleEmitter3DComponent::EmitterShape::Cone;
			pe.ShapeExtents = { 0.04f, 0.85f, 0.04f };
			pe.VelocityMin = { -0.6f, 2.0f, -0.6f };
			pe.VelocityMax = { 0.6f, 5.5f,  0.6f };
			pe.Gravity = { 0.0f, -12.0f, 0.0f };
			pe.LifeTimeMin = 0.10f;
			pe.LifeTimeMax = 0.30f;
			pe.SizeBegin = 0.08f;
			pe.SizeEnd = 0.0f;
			pe.RotationSpeed = 8.0f;
			pe.ColorBegin = { 1.0f, 0.78f, 0.30f, 1.0f };
			pe.ColorEnd = { 1.0f, 0.25f, 0.0f, 0.0f };
			pe.EmissiveIntensity = 3.5f;
			pe.SoftCircleFallback = true;

			handle = (entt::entity)emitterEntity;
			return emitterEntity;
		}

		Runic2D::Entity EnsureBloodEmitter(Runic2D::Scene* scene, entt::entity& handle)
		{
			auto& registry = scene->GetEntityRegistry();
			if (handle != entt::null && registry.valid(handle))
				return { handle, scene };

			Runic2D::Entity emitterEntity = scene->CreateEntity("WeaponBloodEmitter");
			auto& pe = emitterEntity.AddComponent<Runic2D::ParticleEmitter3DComponent>();
			pe.Playing = false;
			pe.Looping = false;
			pe.AdditiveBlend = false; // Important perquè la sang sigui fosca i no brilli com un làser
			pe.MaxParticles = 512;
			pe.EmissionRate = 0.0f;
			pe.Shape = Runic2D::ParticleEmitter3DComponent::EmitterShape::Cone;
			pe.ShapeExtents = { 0.06f, 0.75f, 0.06f };
			pe.VelocityMin = { -1.1f, 0.8f, -1.1f };
			pe.VelocityMax = { 1.1f, 3.2f,  1.1f };
			pe.Gravity = { 0.0f, -15.0f, 0.0f };
			pe.LifeTimeMin = 0.16f;
			pe.LifeTimeMax = 0.42f;
			pe.SizeBegin = 0.12f;
			pe.SizeEnd = 0.02f;
			pe.RotationSpeed = 6.0f;
			pe.ColorBegin = { 0.72f, 0.02f, 0.02f, 0.95f };
			pe.ColorEnd = { 0.22f, 0.00f, 0.00f, 0.0f };
			pe.EmissiveIntensity = 0.10f;
			pe.SoftCircleFallback = true;

			handle = (entt::entity)emitterEntity;
			return emitterEntity;
		}

		Runic2D::Entity FindZombieEntityFromHit(Runic2D::Entity hitEntity)
		{
			Runic2D::Entity cur = hitEntity;
			while (cur)
			{
				if (cur.HasComponent<ZombieComponent>())
					return cur;

				if (!cur.HasComponent<Runic2D::RelationshipComponent>())
					break;

				entt::entity parentID = cur.GetComponent<Runic2D::RelationshipComponent>().Parent;
				if (parentID == entt::null)
					break;
				cur = { parentID, cur.GetScene() };
			}
			return {};
		}

		bool HasChildHitboxes(Runic2D::Entity entity)
		{
			if (!entity || !entity.HasComponent<Runic2D::RelationshipComponent>())
				return false;

			Runic2D::Scene* scene = entity.GetScene();
			entt::entity childID = entity.GetComponent<Runic2D::RelationshipComponent>().FirstChild;
			while (childID != entt::null)
			{
				Runic2D::Entity child{ childID, scene };
				if (child.HasComponent<Runic2D::BoneAttachment3DComponent>())
					return true;
				if (HasChildHitboxes(child))
					return true;
				childID = child.GetComponent<Runic2D::RelationshipComponent>().NextSibling;
			}
			return false;
		}

		glm::vec3 NormalToEulerYX(const glm::vec3& normal)
		{
			glm::vec3 n = glm::normalize(normal);
			float pitch = std::acos(std::clamp(n.y, -1.0f, 1.0f));
			float yaw = (std::abs(n.x) + std::abs(n.z) > 1e-5f) ? std::atan2(n.x, n.z) : 0.0f;
			return { pitch, yaw, 0.0f };
		}
	}

	void WeaponSystem::OnStart(Runic2D::Scene* scene)
	{
		if (!scene)
			return;

		EnsureImpactEmitter(scene, m_ImpactEmitterHandle);
		EnsureBloodEmitter(scene, m_BloodEmitterHandle);

		auto view = scene->GetEntityRegistry().view<WeaponComponent>();
		for (auto entityID : view)
		{
			Runic2D::Entity weaponEntity{ entityID, scene };
			auto& weapon = view.get<WeaponComponent>(entityID);
			Runic2D::Entity animEntity = ResolveWeaponAnimator(scene, weaponEntity, weapon);

			if (PlayWeaponClip(animEntity, weapon.DrawClipIndex, false, weapon.DrawAnimSpeed, true, 0.0f))
			{
				weapon.AnimState = WeaponAnimState::Drawing;
			}
			else if (PlayWeaponClip(animEntity, weapon.IdleClipIndex, true, weapon.IdleAnimSpeed, true, 0.0f))
			{
				weapon.AnimState = WeaponAnimState::Idle;
			}
		}
	}

	void WeaponSystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		float dt = (float)ts;
		auto physics = scene->GetSystem<Runic2D::Physics3DSystem>();

		auto view = scene->GetEntityRegistry().view<Runic2D::TransformComponent, WeaponComponent>();
		for (auto entityID : view)
		{
			Runic2D::Entity weaponEntity{ entityID, scene };
			auto& weaponTc = view.get<Runic2D::TransformComponent>(entityID);
			auto& weapon = view.get<WeaponComponent>(entityID);

			if (!weapon.BaseTransformCaptured)
			{
				weapon.BaseLocalPos = weaponTc.GetTranslation();
				weapon.BaseLocalRot = weaponTc.GetRotation();
				weapon.BaseTransformCaptured = true;
			}

			if (weapon.FireCooldown > 0.0f)
				weapon.FireCooldown = std::max(0.0f, weapon.FireCooldown - dt);

			Runic2D::Entity animEntity = ResolveWeaponAnimator(scene, weaponEntity, weapon);

			Runic2D::Entity ownerPlayer = FindAncestorWithInput(weaponEntity);
			if (!ownerPlayer)
				continue;

			auto& input = ownerPlayer.GetComponent<PlayerInputComponent>();

			// 1. Gestió de recàrrega
			if (weapon.IsReloading)
			{
				weapon.ReloadTimer -= dt;
				if (weapon.ReloadTimer <= 0.0f)
				{
					int needed = std::max(0, weapon.ClipSize - weapon.CurrentAmmo);
					int toLoad = std::min(needed, weapon.ReserveAmmo);
					weapon.CurrentAmmo += toLoad;
					weapon.ReserveAmmo -= toLoad;
					weapon.IsReloading = false;
					weapon.ReloadTimer = 0.0f;

					weapon.AnimState = WeaponAnimState::Idle;
					PlayWeaponClip(animEntity, weapon.IdleClipIndex, true, weapon.IdleAnimSpeed, true);
				}
			}

			auto startReload = [&]() {
				if (weapon.IsReloading || weapon.CurrentAmmo >= weapon.ClipSize || weapon.ReserveAmmo <= 0)
					return;

				const bool isEmptyReload = (weapon.CurrentAmmo == 0);
				weapon.IsReloading = true;
				weapon.PendingAutoReload = false;

				int reloadClip = (isEmptyReload && weapon.ReloadEmptyClipIndex >= 0)
					? weapon.ReloadEmptyClipIndex
					: weapon.ReloadClipIndex;

				float reloadDuration = weapon.ReloadTime;
				if (weapon.SyncReloadToClip && reloadClip >= 0)
				{
					float clipDur = GetClipDuration(animEntity, reloadClip);
					if (clipDur > 0.01f)
						reloadDuration = clipDur / std::max(0.05f, weapon.ReloadAnimSpeed);
				}
				weapon.ReloadTimer = reloadDuration;

				if (auto clip = ResolveClip(weapon.ReloadSoundUUID, weapon.ReloadClip))
					Runic2D::AudioEngine::Play(clip, Runic2D::AudioGroup::SFX, weapon.SoundVolume, 1.0f);

				if (PlayWeaponClip(animEntity, reloadClip, false, weapon.ReloadAnimSpeed, true, 0.10f))
					weapon.AnimState = WeaponAnimState::Reloading;
				};

			if (weapon.PendingAutoReload && weapon.FireCooldown <= 0.0f)
				startReload();

			if (input.ReloadPressed)
				startReload();

			// 2. Tret
			bool wantsFire = weapon.Automatic ? input.FireHeld : input.FirePressed;
			if (!weapon.IsReloading && wantsFire && weapon.FireCooldown <= 0.0f)
			{
				if (weapon.CurrentAmmo > 0)
				{
					weapon.CurrentAmmo--;
					weapon.FireCooldown = (weapon.FireRate > 0.0f) ? (1.0f / weapon.FireRate) : 0.2f;
					weapon.CurrentRecoil = std::min(weapon.CurrentRecoil + weapon.RecoilKick, weapon.RecoilKick * 2.5f);

					if (PlayWeaponClip(animEntity, weapon.FireClipIndex, false, weapon.FireAnimSpeed, true, 0.035f))
						weapon.AnimState = WeaponAnimState::Firing;

					if (auto clip = ResolveClip(weapon.FireSoundUUID, weapon.FireClip))
					{
						float pitch = Runic2D::Random::Range(0.95f, 1.05f);
						Runic2D::AudioEngine::Play(clip, Runic2D::AudioGroup::SFX, weapon.SoundVolume, pitch);
					}

					Runic2D::Entity camEntity = FindAncestorCamera(weaponEntity, scene);
					if (camEntity && physics && physics->HasActiveWorld())
					{
						glm::mat4 camTx = camEntity.GetWorldTransform();
						glm::vec3 camPos = glm::vec3(camTx[3]);
						glm::vec3 camForward = -glm::normalize(glm::vec3(camTx[2]));
						glm::vec3 camRight = glm::normalize(glm::vec3(camTx[0]));
						glm::vec3 camUp = glm::normalize(glm::vec3(camTx[1]));

						glm::vec3 rayDir = camForward;
						if (weapon.SpreadDeg > 0.0f)
						{
							float spreadRad = glm::radians(weapon.SpreadDeg);
							float rx = Runic2D::Random::Range(-spreadRad, spreadRad);
							float ry = Runic2D::Random::Range(-spreadRad, spreadRad);
							rayDir = glm::normalize(camForward + camRight * rx + camUp * ry);
						}

						const uint32_t shootMask =
							PhysicsLayers::Default |
							PhysicsLayers::Static |
							PhysicsLayers::Environment |
							PhysicsLayers::Enemy |
							PhysicsLayers::HitboxHead |
							PhysicsLayers::HitboxBody;

						Runic2D::RaycastHit3D finalHit{};
						bool hasFinalHit = false;
						bool hitZombie = false;
						bool isHeadshot = false;
						Runic2D::Entity hitZombieEntity{};

						glm::vec3 rayOrigin = camPos;
						float remainingDist = weapon.Range;
						Runic2D::Entity ignoreEnt = ownerPlayer;

						// Bucle curt per travessar la càpsula física externa del zombi (Default) i impactar a la hitbox real (Head/Body)
						for (int step = 0; step < 8 && remainingDist > 0.01f; ++step)
						{
							Runic2D::RaycastHit3D hit;
							if (!physics->Raycast(rayOrigin, rayDir, remainingDist, hit, shootMask, true, ignoreEnt))
								break;

							Runic2D::Entity hitEnt = hit.HitEntity;
							if (!hitEnt)
							{
								finalHit = hit;
								hasFinalHit = true;
								break;
							}

							uint32_t hitCategory = 0u;
							if (hitEnt.HasComponent<Runic2D::Rigidbody3DComponent>())
								hitCategory = hitEnt.GetComponent<Runic2D::Rigidbody3DComponent>().CategoryBits;

							const bool hitHeadLayer = (hitCategory & PhysicsLayers::HitboxHead) != 0u;
							const bool hitBodyLayer = (hitCategory & PhysicsLayers::HitboxBody) != 0u;

							if (Runic2D::Entity zEnt = FindZombieEntityFromHit(hitEnt))
							{
								const auto& zc = zEnt.GetComponent<ZombieComponent>();
								if (zc.State == ZombieState::Dead)
								{
									rayOrigin = hit.Point;
									remainingDist -= hit.Distance;
									ignoreEnt = hitEnt;
									continue;
								}

								// Si toca la càpsula de moviment del zombi i té hitboxes d'ossos, seguim cap endins
								if (!hitHeadLayer && !hitBodyLayer && hitEnt == zEnt && HasChildHitboxes(zEnt))
								{
									rayOrigin = hit.Point;
									remainingDist -= hit.Distance;
									ignoreEnt = hitEnt;
									continue;
								}

								hitZombie = true;
								isHeadshot = hitHeadLayer;
								hitZombieEntity = zEnt;
								finalHit = hit;
								hasFinalHit = true;
								break;
							}

							// Paret, terra o obstacle estàtic
							finalHit = hit;
							hasFinalHit = true;
							break;
						}

						if (hasFinalHit)
						{
							if (hitZombie)
							{
								Runic2D::Entity bloodEmitter = EnsureBloodEmitter(scene, m_BloodEmitterHandle);
								auto& emitterTc = bloodEmitter.GetComponent<Runic2D::TransformComponent>();
								emitterTc.SetTranslation(finalHit.Point + finalHit.Normal * 0.03f);
								emitterTc.SetRotation(NormalToEulerYX(finalHit.Normal));
								bloodEmitter.GetComponent<Runic2D::ParticleEmitter3DComponent>().EmitBurst(isHeadshot ? 28u : 16u);
							}
							else
							{
								Runic2D::Entity emitter = EnsureImpactEmitter(scene, m_ImpactEmitterHandle);
								auto& emitterTc = emitter.GetComponent<Runic2D::TransformComponent>();
								emitterTc.SetTranslation(finalHit.Point + finalHit.Normal * 0.02f);
								emitterTc.SetRotation(NormalToEulerYX(finalHit.Normal));
								emitter.GetComponent<Runic2D::ParticleEmitter3DComponent>().EmitBurst(18u);
							}

							Runic2D::Entity targetHealthEntity = hitZombie ? hitZombieEntity : finalHit.HitEntity;
							if (targetHealthEntity && targetHealthEntity.HasComponent<HealthComponent>())
							{
								auto& hp = targetHealthEntity.GetComponent<HealthComponent>();
								const bool wasAlive = (hp.CurrentHealth > 0.0f);
								const float damageMult = isHeadshot ? 5.0f : 1.0f;
								hp.CurrentHealth = std::max(0.0f, hp.CurrentHealth - weapon.Damage * damageMult);

								if (wasAlive && ownerPlayer.HasComponent<PlayerStatsComponent>() && targetHealthEntity.HasComponent<ZombieComponent>())
								{
									auto& stats = ownerPlayer.GetComponent<PlayerStatsComponent>();
									const auto& zc = targetHealthEntity.GetComponent<ZombieComponent>();
									int gainedPoints = zc.PointsOnHit;
									stats.Points += zc.PointsOnHit;
									stats.HitmarkerTimer = 0.12f;

									const bool killed = (hp.CurrentHealth <= 0.0f);
									if (killed)
									{
										int killBonus = isHeadshot ? (zc.PointsOnKill + 50) : zc.PointsOnKill;
										gainedPoints += killBonus;
										stats.Points += killBonus;
										stats.Kills++;
									}

									glm::vec3 spawnPos = finalHit.Point - rayDir * 0.15f + glm::vec3(0.0f, 0.25f, 0.0f);
									if (killed)
									{
										glm::vec4 color = isHeadshot
											? glm::vec4{ 1.0f, 0.25f, 0.20f, 1.0f }
										: glm::vec4{ 1.0f, 0.84f, 0.20f, 1.0f };
										FloatingTextSystem::Spawn(
											scene,
											spawnPos,
											"+" + std::to_string(gainedPoints),
											color,
											isHeadshot ? 0.44f : 0.38f,
											1.05f
										);
									}
									else
									{
										FloatingTextSystem::Spawn(
											scene,
											spawnPos,
											"+" + std::to_string(gainedPoints),
											{ 1.0f, 1.0f, 1.0f, 1.0f },
											0.26f,
											0.75f
										);
									}
								}

								if (hp.CurrentHealth <= 0.0f && hp.DestroyOnDeath)
									targetHealthEntity.Destroy();
							}
						}
					}

					// Deixem veure el tret final i iniciem la recàrrega en acabar el cooldown
					if (weapon.CurrentAmmo == 0 && weapon.ReserveAmmo > 0)
						weapon.PendingAutoReload = true;
				}
				else
				{
					if (weapon.ReserveAmmo > 0)
					{
						startReload();
					}
					else if (input.FirePressed)
					{
						weapon.FireCooldown = 0.25f;
						if (auto clip = ResolveClip(weapon.EmptySoundUUID, weapon.EmptyClip))
							Runic2D::AudioEngine::Play(clip, Runic2D::AudioGroup::SFX, weapon.SoundVolume, 1.0f);
					}
				}
			}

			input.FirePressed = false;
			input.ReloadPressed = false;

			// 3. Locomoció (Idle / Walk / Run) i tornada automàtica quan acaben Draw o Fire
			bool isMoving = (glm::dot(input.MoveAxis, input.MoveAxis) > 0.01f);
			bool isGrounded = ownerPlayer.HasComponent<PlayerMovementComponent>()
				? ownerPlayer.GetComponent<PlayerMovementComponent>().IsGrounded
				: true;
			bool isSprinting = isMoving && isGrounded && input.SprintHeld;

			int locoClip = weapon.IdleClipIndex;
			float locoSpeed = weapon.IdleAnimSpeed;
			if (isSprinting && weapon.RunClipIndex >= 0)
			{
				locoClip = weapon.RunClipIndex;
				locoSpeed = weapon.RunAnimSpeed;
			}
			else if (isMoving && isGrounded && weapon.WalkClipIndex >= 0)
			{
				locoClip = weapon.WalkClipIndex;
				locoSpeed = weapon.WalkAnimSpeed;
			}

			if (!weapon.IsReloading && animEntity)
			{
				auto& anim = animEntity.GetComponent<Runic2D::Animator3DComponent>();
				if ((weapon.AnimState == WeaponAnimState::Drawing || weapon.AnimState == WeaponAnimState::Firing) && !anim.Playing)
				{
					weapon.AnimState = WeaponAnimState::Idle;
					PlayWeaponClip(animEntity, locoClip, true, locoSpeed, true, 0.10f);
				}
				else if (weapon.AnimState == WeaponAnimState::Idle)
				{
					PlayWeaponClip(animEntity, locoClip, true, locoSpeed, false);
				}
			}

			// 4. Retrocés del crosshair i animació procedural opcional (cub placeholder)
			weapon.CurrentRecoil = std::max(0.0f, weapon.CurrentRecoil - weapon.RecoilKick * 10.0f * dt);

			if (weapon.UseProceduralAnim)
			{
				float targetReloadBlend = weapon.IsReloading ? 1.0f : 0.0f;
				weapon.ReloadVisualBlend += (targetReloadBlend - weapon.ReloadVisualBlend) * std::min(1.0f, 12.0f * dt);

				weaponTc.SetTranslation(weapon.BaseLocalPos + glm::vec3(0.0f, -0.09f * weapon.ReloadVisualBlend, weapon.CurrentRecoil));
				weaponTc.SetRotation(weapon.BaseLocalRot + glm::vec3(weapon.CurrentRecoil * 1.8f - 0.55f * weapon.ReloadVisualBlend, 0.0f, 0.0f));
			}
		}
	}
}