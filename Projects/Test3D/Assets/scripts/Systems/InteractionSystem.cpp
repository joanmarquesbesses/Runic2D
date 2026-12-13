#include "Test3DPCH.h"
#include "Systems/InteractionSystem.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"

#include <algorithm>
#include <string>

namespace Test3D
{
	namespace
	{
		Runic2D::Entity FindInteractableInHierarchy(Runic2D::Entity entity)
		{
			Runic2D::Entity cur = entity;
			while (cur)
			{
				if (cur.HasComponent<InteractableComponent>())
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

		void UnlockZoneInRoundManagers(Runic2D::Scene* scene, int zoneID)
		{
			auto rmView = scene->GetEntityRegistry().view<RoundManagerComponent>();
			for (auto rmID : rmView)
			{
				auto& rm = rmView.get<RoundManagerComponent>(rmID);
				if (std::find(rm.UnlockedZones.begin(), rm.UnlockedZones.end(), zoneID) == rm.UnlockedZones.end())
					rm.UnlockedZones.push_back(zoneID);
			}
		}

		void RefillPlayerWeapon(Runic2D::Scene* scene, int ammoAmount)
		{
			auto weaponView = scene->GetEntityRegistry().view<WeaponComponent>();
			for (auto wID : weaponView)
			{
				auto& w = weaponView.get<WeaponComponent>(wID);
				w.CurrentAmmo = w.ClipSize;
				w.ReserveAmmo += std::max(0, ammoAmount);
				w.IsReloading = false;
				w.PendingAutoReload = false;
				w.ReloadTimer = 0.0f;
				break;
			}
		}
	}

	void InteractionSystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		auto physics = scene->GetSystem<Runic2D::Physics3DSystem>();
		auto& registry = scene->GetEntityRegistry();

		Runic2D::Entity player;
		auto playerView = registry.view<PlayerMovementComponent, PlayerInputComponent, PlayerStatsComponent>();
		for (auto entityID : playerView)
		{
			player = { entityID, scene };
			break;
		}

		if (!player)
			return;

		auto& input = player.GetComponent<PlayerInputComponent>();
		auto& stats = player.GetComponent<PlayerStatsComponent>();

		stats.ActiveInteractPrompt.clear();
		stats.CanAffordInteract = true;

		Runic2D::Entity camEntity = scene->GetPrimaryCameraEntity();
		if (camEntity && physics && physics->HasActiveWorld())
		{
			glm::mat4 camTx = camEntity.GetWorldTransform();
			glm::vec3 camPos = glm::vec3(camTx[3]);
			glm::vec3 camForward = -glm::normalize(glm::vec3(camTx[2]));

			const uint32_t interactMask =
				PhysicsLayers::Default |
				PhysicsLayers::Static |
				PhysicsLayers::Environment |
				PhysicsLayers::Trigger |
				PhysicsLayers::Item;

			Runic2D::RaycastHit3D hit;
			if (physics->Raycast(camPos, camForward, 6.0f, hit, interactMask, true, player) && hit.HitEntity)
			{
				Runic2D::Entity target = FindInteractableInHierarchy(hit.HitEntity);
				if (target)
				{
					auto& inter = target.GetComponent<InteractableComponent>();
					if (!inter.Used && hit.Distance <= inter.InteractRange)
					{
						stats.CanAffordInteract = (stats.Points >= inter.Cost);
						stats.ActiveInteractPrompt = "Press [E] to " + inter.PromptLabel + " [Cost: " + std::to_string(inter.Cost) + "]";

						if (input.InteractPressed && stats.CanAffordInteract)
						{
							stats.Points -= inter.Cost;

							if (inter.Type == InteractableType::Door)
							{
								inter.Used = true;
								UnlockZoneInRoundManagers(scene, inter.UnlockZoneID);
								R2D_CORE_INFO("Door opened! Unlocked Zone {0}", inter.UnlockZoneID);

								if (inter.DestroyOnUse)
								{
									target.Destroy();
								}
								else
								{
									if (target.HasComponent<Runic2D::MeshComponent>())
										target.GetComponent<Runic2D::MeshComponent>().Visible = false;
									if (target.HasComponent<Runic2D::Rigidbody3DComponent>())
										target.RemoveComponent<Runic2D::Rigidbody3DComponent>();
								}
							}
							else if (inter.Type == InteractableType::AmmoWallBuy)
							{
								RefillPlayerWeapon(scene, inter.AmmoAmount);
								R2D_CORE_INFO("Ammo purchased! (+{0} reserve)", inter.AmmoAmount);
							}
						}
					}
				}
			}
		}

		input.InteractPressed = false;
	}
}