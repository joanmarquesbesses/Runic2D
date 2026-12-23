#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Core/Base/UUID.h"
#include "Runic2D/Audio/AudioClip.h"

#include <glm/glm.hpp>
#include <entt.hpp>

#include <cstdint>
#include <string>
#include <vector>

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
			Item = 1 << 7,
			HitboxHead = 1 << 8,
			HitboxBody = 1 << 9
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

		bool FireHeld = false;
		bool FirePressed = false;
		bool FireWasDown = false;

		bool ReloadPressed = false;
		bool ReloadWasDown = false;

		bool InteractPressed = false;
		bool InteractWasDown = false;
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

	struct PlayerStatsComponent
	{
		int Points = 500;
		int Kills = 0;

		float HealthRegenDelay = 4.0f;
		float HealthRegenRate = 25.0f;

		// Estat de runtime (no serialitzat)
		float TimeSinceLastHit = 0.0f;
		float LastObservedHealth = -1.0f;
		float HitmarkerTimer = 0.0f;
		bool IsGameOver = false;

		std::string ActiveInteractPrompt;
		bool CanAffordInteract = true;
	};

	struct HealthComponent
	{
		float MaxHealth = 100.0f;
		float CurrentHealth = 100.0f;
		bool DestroyOnDeath = true;
	};

	enum class WeaponAnimState : uint8_t
	{
		Idle = 0,
		Drawing = 1,
		Firing = 2,
		Reloading = 3
	};

	struct WeaponComponent
	{
		float Damage = 25.0f;
		float Range = 100.0f;
		float FireRate = 6.0f; // trets per segon
		bool Automatic = false;

		int ClipSize = 8;
		int CurrentAmmo = 8;
		int ReserveAmmo = 64;
		float ReloadTime = 1.4f;

		bool UseProceduralAnim = true;
		bool SyncReloadToClip = true;
		float RecoilKick = 0.06f;
		float SpreadDeg = 0.5f;

		int IdleClipIndex = -1;
		int WalkClipIndex = -1;
		int RunClipIndex = -1;
		int DrawClipIndex = -1;
		int FireClipIndex = -1;
		int ReloadClipIndex = -1;
		int ReloadEmptyClipIndex = -1;

		float IdleAnimSpeed = 1.0f;
		float WalkAnimSpeed = 1.0f;
		float RunAnimSpeed = 1.0f;
		float DrawAnimSpeed = 1.0f;
		float FireAnimSpeed = 1.0f;
		float ReloadAnimSpeed = 1.0f;

		Runic2D::UUID FireSoundUUID = 0;
		Runic2D::UUID ReloadSoundUUID = 0;
		Runic2D::UUID EmptySoundUUID = 0;
		float SoundVolume = 1.0f;

		// Estat de runtime (no serialitzat)
		float FireCooldown = 0.0f;
		bool IsReloading = false;
		bool PendingAutoReload = false;
		float ReloadTimer = 0.0f;
		float CurrentRecoil = 0.0f;
		float ReloadVisualBlend = 0.0f;
		bool BaseTransformCaptured = false;
		glm::vec3 BaseLocalPos = { 0.0f, 0.0f, 0.0f };
		glm::vec3 BaseLocalRot = { 0.0f, 0.0f, 0.0f };
		WeaponAnimState AnimState = WeaponAnimState::Idle;
		entt::entity AnimatorEntityHandle = entt::null;
		Runic2D::Ref<Runic2D::AudioClip> FireClip;
		Runic2D::Ref<Runic2D::AudioClip> ReloadClip;
		Runic2D::Ref<Runic2D::AudioClip> EmptyClip;
	};

	enum class ZombieState : uint8_t
	{
		Chasing = 0,
		Attacking = 1,
		Dead = 2
	};

	struct ZombieComponent
	{
		float MoveSpeed = 3.2f;
		float RotationSpeed = 8.0f;
		float AttackRange = 1.8f;
		float AttackDamage = 34.0f;
		float AttackCooldown = 1.2f;
		float AttackHitDelay = 0.35f;
		float DeathDespawnTime = 2.0f;
		float ModelYawOffsetDeg = 0.0f;

		int WalkClipIndex = 0;
		int AttackClipIndex = -1;
		int DeathClipIndex = -1;

		float WalkAnimSpeed = 1.0f;
		float AttackAnimSpeed = 1.0f;
		float DeathAnimSpeed = 1.0f;

		int PointsOnHit = 10;
		int PointsOnKill = 100;

		// Estat de runtime (no serialitzat)
		ZombieState State = ZombieState::Chasing;
		float AttackTimer = 0.0f;
		bool HitAppliedThisAttack = false;
		float DeadTimer = 0.0f;
		float CurrentYaw = 0.0f;
		bool YawInitialized = false;
		glm::vec3 BaseVisualRot = { 0.0f, 0.0f, 0.0f };
		entt::entity VisualEntityHandle = entt::null;

		std::vector<glm::vec3> PathWaypoints;
		size_t CurrentWaypointIndex = 0;
		float RepathTimer = 0.0f;
		glm::vec3 MoveDirection = { 0.0f, 0.0f, 0.0f };
	};

	struct ZombieSpawnerComponent
	{
		int ZoneID = 0; // 0 = zona inicial sempre activa; 1+ = zones de portes
		float SpawnRadius = 1.0f;
		bool Active = true;
	};

	struct RoundManagerComponent
	{
		std::string ZombiePrefabPath = "prefabs/Zombie.r2dprefab";

		int StartingZombies = 6;
		int ZombiesPerRoundIncrement = 4;
		int MaxAliveZombies = 24;
		float SpawnInterval = 1.5f;
		float RoundBreakTime = 4.0f;

		float ZombieBaseHealth = 100.0f;
		float ZombieHealthPerRound = 50.0f;
		float ZombieBaseSpeed = 3.0f;
		float ZombieSpeedPerRound = 0.25f;
		float MaxZombieSpeed = 6.0f;

		// Estat de runtime (no serialitzat)
		int CurrentRound = 1;
		int ZombiesRemainingToSpawn = 0;
		float SpawnTimer = 0.0f;
		float BreakTimer = 0.0f;
		bool IsBetweenRounds = false;
		bool MissingPrefabWarned = false;
		std::vector<int> UnlockedZones;
	};

	enum class InteractableType : uint8_t
	{
		Door = 0,
		AmmoWallBuy = 1
	};

	struct InteractableComponent
	{
		InteractableType Type = InteractableType::Door;
		int Cost = 750;
		float InteractRange = 3.2f;
		int UnlockZoneID = 1;     // Per a Door: desbloqueja els ZombieSpawner amb aquest ZoneID
		int AmmoAmount = 90;      // Per a AmmoWallBuy: munició de reserva afegida
		std::string PromptLabel = "Open Door";
		bool DestroyOnUse = true; // Per a Door: destrueix l'entitat o només l'amaga i treu col·lisió

		// Estat de runtime (no serialitzat)
		bool Used = false;
	};

	struct FloatingTextComponent
	{
		float Lifetime = 0.85f;
		float Elapsed = 0.0f;
		glm::vec3 Velocity = { 0.0f, 1.35f, 0.0f };
		glm::vec4 BaseColor = { 1.0f, 1.0f, 1.0f, 1.0f };
		float BaseScale = 0.30f;
		float FadeStartRatio = 0.45f;
		bool Active = false;
	};
}