#include "Test3DPCH.h"
#include "Systems/RoundSystem.h"
#include "Core/GameComponents.h"

#include "Runic2D/Project/Project.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/SceneSerializer.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"
#include "Runic2D/Utils/Random.h"

#include <algorithm>
#include <filesystem>
#include <vector>

namespace Test3D
{
	namespace
	{
		bool IsZoneUnlocked(const RoundManagerComponent& rm, int zoneID)
		{
			if (zoneID == 0)
				return true;
			return std::find(rm.UnlockedZones.begin(), rm.UnlockedZones.end(), zoneID) != rm.UnlockedZones.end();
		}
	}

	void RoundSystem::OnStart(Runic2D::Scene* scene)
	{
		if (!scene)
			return;

		auto view = scene->GetEntityRegistry().view<RoundManagerComponent>();
		for (auto entityID : view)
		{
			auto& rm = view.get<RoundManagerComponent>(entityID);
			rm.CurrentRound = 1;
			rm.ZombiesRemainingToSpawn = std::max(1, rm.StartingZombies);
			rm.SpawnTimer = 1.0f;
			rm.BreakTimer = 0.0f;
			rm.IsBetweenRounds = false;
			rm.MissingPrefabWarned = false;
			rm.UnlockedZones = { 0 };
		}
	}

	void RoundSystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		float dt = (float)ts;
		auto& registry = scene->GetEntityRegistry();
		auto physics = scene->GetSystem<Runic2D::Physics3DSystem>();

		// Comptem quants zombis vius hi ha a l'escena
		int aliveZombies = 0;
		auto zombieView = registry.view<ZombieComponent>();
		for (auto zID : zombieView)
		{
			if (zombieView.get<ZombieComponent>(zID).State != ZombieState::Dead)
				aliveZombies++;
		}

		auto rmView = registry.view<RoundManagerComponent>();
		for (auto entityID : rmView)
		{
			auto& rm = rmView.get<RoundManagerComponent>(entityID);

			if (rm.IsBetweenRounds)
			{
				rm.BreakTimer -= dt;
				if (rm.BreakTimer <= 0.0f)
				{
					rm.CurrentRound++;
					rm.IsBetweenRounds = false;
					rm.ZombiesRemainingToSpawn = std::max(1, rm.StartingZombies + (rm.CurrentRound - 1) * rm.ZombiesPerRoundIncrement);
					rm.SpawnTimer = 0.5f;
					R2D_CORE_INFO("Round {0} started! Zombies: {1}", rm.CurrentRound, rm.ZombiesRemainingToSpawn);
				}
				continue;
			}

			if (rm.ZombiesRemainingToSpawn > 0)
			{
				if (aliveZombies >= rm.MaxAliveZombies)
					continue;

				rm.SpawnTimer -= dt;
				if (rm.SpawnTimer > 0.0f)
					continue;

				// Recollim spawners actius dins de zones desbloquejades
				std::vector<Runic2D::Entity> activeSpawners;
				auto spawnerView = registry.view<Runic2D::TransformComponent, ZombieSpawnerComponent>();
				for (auto sID : spawnerView)
				{
					const auto& sp = spawnerView.get<ZombieSpawnerComponent>(sID);
					if (sp.Active && IsZoneUnlocked(rm, sp.ZoneID))
						activeSpawners.emplace_back(sID, scene);
				}

				if (activeSpawners.empty())
					continue;

				std::filesystem::path prefabPath = Runic2D::Project::GetActive()
					? Runic2D::Project::GetAssetFileSystemPath(rm.ZombiePrefabPath)
					: std::filesystem::path(rm.ZombiePrefabPath);

				if (rm.ZombiePrefabPath.empty() || !std::filesystem::exists(prefabPath))
				{
					if (!rm.MissingPrefabWarned)
					{
						R2D_CORE_WARN("RoundSystem: No s'ha trobat el prefab del zombi a '{0}'", prefabPath.string());
						rm.MissingPrefabWarned = true;
					}
					continue;
				}

				int idx = std::clamp((int)Runic2D::Random::Range(0.0f, (float)activeSpawners.size() - 0.001f), 0, (int)activeSpawners.size() - 1);
				Runic2D::Entity spawner = activeSpawners[idx];
				const auto& spComp = spawner.GetComponent<ZombieSpawnerComponent>();
				glm::vec3 spawnPos = glm::vec3(spawner.GetWorldTransform()[3]);

				if (spComp.SpawnRadius > 0.01f)
				{
					spawnPos.x += Runic2D::Random::Range(-spComp.SpawnRadius, spComp.SpawnRadius);
					spawnPos.z += Runic2D::Random::Range(-spComp.SpawnRadius, spComp.SpawnRadius);
				}

				Runic2D::Entity zombie = Runic2D::SceneSerializer::DeserializePrefabToScene(prefabPath, scene);
				if (zombie)
				{
					zombie.GetComponent<Runic2D::TransformComponent>().SetTranslation(spawnPos);
					if (physics && physics->HasActiveWorld() && zombie.HasComponent<Runic2D::Rigidbody3DComponent>())
						physics->SetPositionAndRotation(zombie, spawnPos, glm::quat(1.0f, 0.0f, 0.0f, 0.0f));

					float roundHP = rm.ZombieBaseHealth + (float)(rm.CurrentRound - 1) * rm.ZombieHealthPerRound;
					float roundSpeed = std::min(rm.MaxZombieSpeed, rm.ZombieBaseSpeed + (float)(rm.CurrentRound - 1) * rm.ZombieSpeedPerRound);

					if (zombie.HasComponent<HealthComponent>())
					{
						auto& hp = zombie.GetComponent<HealthComponent>();
						hp.MaxHealth = roundHP;
						hp.CurrentHealth = roundHP;
					}
					if (zombie.HasComponent<ZombieComponent>())
					{
						auto& zc = zombie.GetComponent<ZombieComponent>();
						zc.MoveSpeed = roundSpeed;
						zc.State = ZombieState::Chasing;
					}

					rm.ZombiesRemainingToSpawn--;
					aliveZombies++;
					rm.SpawnTimer = std::max(0.1f, rm.SpawnInterval);
				}
			}
			else if (aliveZombies == 0)
			{
				rm.IsBetweenRounds = true;
				rm.BreakTimer = rm.RoundBreakTime;
				R2D_CORE_INFO("Round {0} cleared!", rm.CurrentRound);
			}
		}
	}
}