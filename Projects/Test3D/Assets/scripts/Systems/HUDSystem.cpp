#include "Test3DPCH.h"
#include "Systems/HUDSystem.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"

#include <algorithm>
#include <string>

namespace Test3D
{
	namespace
	{
		Runic2D::Entity CreateHUDText(
			Runic2D::Scene* scene,
			const std::string& name,
			const std::string& initialText,
			const glm::vec2& anchor,
			const glm::vec2& pivot,
			const glm::vec2& pos,
			const glm::vec2& size,
			Runic2D::TextComponent::Alignment align,
			const glm::vec4& color)
		{
			Runic2D::Entity e = scene->CreateEntity(name);
			auto& rt = e.AddComponent<Runic2D::RectTransformComponent>();
			rt.SetAnchorMin(anchor);
			rt.SetAnchorMax(anchor);
			rt.SetPivot(pivot);
			rt.SetPosition(pos);
			rt.SetSize(size);
			rt.ZIndex = 10;

			auto& txt = e.AddComponent<Runic2D::TextComponent>();
			txt.SetText(initialText);
			txt.TextAlignment = align;
			txt.Color = color;
			return e;
		}

		Runic2D::Entity CreateCrosshairBar(Runic2D::Scene* scene, const std::string& name, const glm::vec2& size, const glm::vec2& pos)
		{
			Runic2D::Entity e = scene->CreateEntity(name);
			auto& rt = e.AddComponent<Runic2D::RectTransformComponent>();
			rt.SetAnchorMin({ 0.5f, 0.5f });
			rt.SetAnchorMax({ 0.5f, 0.5f });
			rt.SetPivot({ 0.5f, 0.5f });
			rt.SetSize(size);
			rt.SetPosition(pos);
			rt.ZIndex = 10;

			auto& sr = e.AddComponent<Runic2D::SpriteRendererComponent>();
			sr.Color = { 1.0f, 1.0f, 1.0f, 0.85f };
			return e;
		}
	}

	void HUDSystem::OnStart(Runic2D::Scene* scene)
	{
		if (!scene)
			return;

		// Ens assegurem que el Player tingui PlayerStatsComponent
		auto playerView = scene->GetEntityRegistry().view<PlayerMovementComponent>();
		for (auto entityID : playerView)
		{
			Runic2D::Entity player{ entityID, scene };
			auto& stats = player.GetOrAddComponent<PlayerStatsComponent>();
			stats.TimeSinceLastHit = 0.0f;
			stats.HitmarkerTimer = 0.0f;
			stats.IsGameOver = false;
			if (player.HasComponent<HealthComponent>())
				stats.LastObservedHealth = player.GetComponent<HealthComponent>().CurrentHealth;
		}

		m_LastHP = -1;
		m_LastMaxHP = -1;
		m_LastRound = -1;
		m_LastBetweenRounds = false;
		m_LastPoints = -1;
		m_LastAmmo = -1;
		m_LastReserve = -1;
		m_LastReloading = false;
		m_LastGameOver = false;
		m_LastInteractPrompt.clear(); 
		m_LastCanAfford = true;

		// Cantonada inferior esquerra: Salut + Ronda
		m_HealthText = CreateHUDText(
			scene, "HUD_Health", "HP: 100/100",
			{ 0.0f, 0.0f }, { 0.0f, 0.0f }, { 40.0f, 95.0f }, { 450.0f, 36.0f },
			Runic2D::TextComponent::Alignment::Left, { 0.2f, 1.0f, 0.3f, 1.0f });

		m_RoundText = CreateHUDText(
			scene, "HUD_Round", "ROUND 1",
			{ 0.0f, 0.0f }, { 0.0f, 0.0f }, { 40.0f, 32.0f }, { 450.0f, 52.0f },
			Runic2D::TextComponent::Alignment::Left, { 0.85f, 0.12f, 0.12f, 1.0f });

		// Cantonada inferior dreta: Punts + Munició
		m_PointsText = CreateHUDText(
			scene, "HUD_Points", "500",
			{ 1.0f, 0.0f }, { 1.0f, 0.0f }, { -40.0f, 95.0f }, { 450.0f, 40.0f },
			Runic2D::TextComponent::Alignment::Right, { 0.98f, 0.85f, 0.25f, 1.0f });

		m_AmmoText = CreateHUDText(
			scene, "HUD_Ammo", "8 / 64",
			{ 1.0f, 0.0f }, { 1.0f, 0.0f }, { -40.0f, 32.0f }, { 450.0f, 52.0f },
			Runic2D::TextComponent::Alignment::Right, { 1.0f, 1.0f, 1.0f, 1.0f });

		// Centre: Game Over (buit fins que caigui)
		m_GameOverText = CreateHUDText(
			scene, "HUD_GameOver", "",
			{ 0.5f, 0.5f }, { 0.5f, 0.5f }, { 0.0f, 90.0f }, { 900.0f, 72.0f },
			Runic2D::TextComponent::Alignment::Center, { 0.9f, 0.1f, 0.1f, 1.0f });

		// Centre-inferior: Prompt d'interacció (buit fins mirar un interactuable)
		m_InteractPromptText = CreateHUDText(
			scene, "HUD_InteractPrompt", "",
			{ 0.5f, 0.0f }, { 0.5f, 0.0f }, { 0.0f, 180.0f }, { 900.0f, 36.0f },
			Runic2D::TextComponent::Alignment::Center, { 1.0f, 1.0f, 1.0f, 1.0f });

		// Mira central (Crosshair)
		m_CrosshairTop = CreateCrosshairBar(scene, "HUD_CrosshairTop", { 3.0f, 12.0f }, { 0.0f,  14.0f });
		m_CrosshairBottom = CreateCrosshairBar(scene, "HUD_CrosshairBottom", { 3.0f, 12.0f }, { 0.0f, -14.0f });
		m_CrosshairLeft = CreateCrosshairBar(scene, "HUD_CrosshairLeft", { 12.0f, 3.0f }, { -14.0f,   0.0f });
		m_CrosshairRight = CreateCrosshairBar(scene, "HUD_CrosshairRight", { 12.0f, 3.0f }, { 14.0f,   0.0f });
	}

	void HUDSystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene)
			return;

		float dt = (float)ts;
		auto& registry = scene->GetEntityRegistry();

		// 0. Ronda actual
		int currentRound = 1;
		bool betweenRounds = false;
		auto rmView = registry.view<RoundManagerComponent>();
		for (auto entityID : rmView)
		{
			const auto& rm = rmView.get<RoundManagerComponent>(entityID);
			currentRound = rm.CurrentRound;
			betweenRounds = rm.IsBetweenRounds;
			break;
		}

		if (m_RoundText && (currentRound != m_LastRound || betweenRounds != m_LastBetweenRounds))
		{
			m_LastRound = currentRound;
			m_LastBetweenRounds = betweenRounds;
			std::string roundStr = "ROUND " + std::to_string(currentRound);
			if (betweenRounds)
				roundStr += " (NEXT...)";
			m_RoundText.GetComponent<Runic2D::TextComponent>().SetText(roundStr);
		}

		// 1. Jugador: regeneració de vida, detecció de Game Over i actualització de HP / Punts
		auto playerView = registry.view<PlayerMovementComponent, PlayerStatsComponent>();
		for (auto entityID : playerView)
		{
			Runic2D::Entity player{ entityID, scene };
			auto& stats = playerView.get<PlayerStatsComponent>(entityID);

			if (stats.HitmarkerTimer > 0.0f)
				stats.HitmarkerTimer = std::max(0.0f, stats.HitmarkerTimer - dt);

			if (player.HasComponent<HealthComponent>())
			{
				auto& hp = player.GetComponent<HealthComponent>();

				if (!scene->IsPaused() && !stats.IsGameOver)
				{
					if (stats.LastObservedHealth >= 0.0f && hp.CurrentHealth < stats.LastObservedHealth)
						stats.TimeSinceLastHit = 0.0f;
					else
						stats.TimeSinceLastHit += dt;

					if (hp.CurrentHealth <= 0.0f)
					{
						hp.CurrentHealth = 0.0f;
						stats.IsGameOver = true;
						scene->SetPaused(true);
					}
					else if (hp.CurrentHealth < hp.MaxHealth && stats.TimeSinceLastHit >= stats.HealthRegenDelay)
					{
						hp.CurrentHealth = std::min(hp.MaxHealth, hp.CurrentHealth + stats.HealthRegenRate * dt);
					}

					stats.LastObservedHealth = hp.CurrentHealth;
				}

				int curHP = (int)std::ceil(hp.CurrentHealth);
				int maxHP = (int)std::ceil(hp.MaxHealth);
				if (m_HealthText && (curHP != m_LastHP || maxHP != m_LastMaxHP))
				{
					m_LastHP = curHP;
					m_LastMaxHP = maxHP;
					auto& txt = m_HealthText.GetComponent<Runic2D::TextComponent>();
					txt.SetText("HP: " + std::to_string(curHP) + "/" + std::to_string(maxHP));
					float ratio = (hp.MaxHealth > 0.0f) ? (hp.CurrentHealth / hp.MaxHealth) : 0.0f;
					txt.Color = { 1.0f - ratio, ratio, 0.15f, 1.0f };
				}
			}

			if (m_PointsText && stats.Points != m_LastPoints)
			{
				m_LastPoints = stats.Points;
				m_PointsText.GetComponent<Runic2D::TextComponent>().SetText(std::to_string(stats.Points));
			}

			if (m_GameOverText && stats.IsGameOver != m_LastGameOver)
			{
				m_LastGameOver = stats.IsGameOver;
				m_GameOverText.GetComponent<Runic2D::TextComponent>().SetText(
					stats.IsGameOver ? ("GAME OVER - ROUND " + std::to_string(currentRound)) : "");
			}

			if (m_InteractPromptText && (stats.ActiveInteractPrompt != m_LastInteractPrompt || stats.CanAffordInteract != m_LastCanAfford))
			{
				m_LastInteractPrompt = stats.ActiveInteractPrompt;
				m_LastCanAfford = stats.CanAffordInteract;
				auto& txt = m_InteractPromptText.GetComponent<Runic2D::TextComponent>();
				txt.SetText(stats.ActiveInteractPrompt);
				txt.Color = stats.CanAffordInteract
					? glm::vec4(1.0f, 1.0f, 1.0f, 1.0f)
					: glm::vec4(1.0f, 0.25f, 0.2f, 1.0f);
			}

			// Color hitmarker al crosshair
			glm::vec4 crossColor = (stats.HitmarkerTimer > 0.0f)
				? glm::vec4(1.0f, 0.2f, 0.15f, 1.0f)
				: glm::vec4(1.0f, 1.0f, 1.0f, 0.85f);

			if (m_CrosshairTop)    m_CrosshairTop.GetComponent<Runic2D::SpriteRendererComponent>().Color = crossColor;
			if (m_CrosshairBottom) m_CrosshairBottom.GetComponent<Runic2D::SpriteRendererComponent>().Color = crossColor;
			if (m_CrosshairLeft)   m_CrosshairLeft.GetComponent<Runic2D::SpriteRendererComponent>().Color = crossColor;
			if (m_CrosshairRight)  m_CrosshairRight.GetComponent<Runic2D::SpriteRendererComponent>().Color = crossColor;

			break;
		}

		// 2. Arma: munició i obertura dinàmica del crosshair
		auto weaponView = registry.view<WeaponComponent>();
		for (auto entityID : weaponView)
		{
			const auto& weapon = weaponView.get<WeaponComponent>(entityID);

			if (m_AmmoText && (weapon.CurrentAmmo != m_LastAmmo || weapon.ReserveAmmo != m_LastReserve || weapon.IsReloading != m_LastReloading))
			{
				m_LastAmmo = weapon.CurrentAmmo;
				m_LastReserve = weapon.ReserveAmmo;
				m_LastReloading = weapon.IsReloading;

				auto& txt = m_AmmoText.GetComponent<Runic2D::TextComponent>();
				if (weapon.IsReloading)
				{
					txt.SetText("RELOADING...");
					txt.Color = { 1.0f, 0.75f, 0.25f, 1.0f };
				}
				else
				{
					txt.SetText(std::to_string(weapon.CurrentAmmo) + " / " + std::to_string(weapon.ReserveAmmo));
					txt.Color = (weapon.CurrentAmmo == 0)
						? glm::vec4(1.0f, 0.25f, 0.2f, 1.0f)
						: glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
				}
			}

			float gap = 14.0f + weapon.CurrentRecoil * 240.0f;
			if (m_CrosshairTop)    m_CrosshairTop.GetComponent<Runic2D::RectTransformComponent>().SetPosition({ 0.0f,  gap });
			if (m_CrosshairBottom) m_CrosshairBottom.GetComponent<Runic2D::RectTransformComponent>().SetPosition({ 0.0f, -gap });
			if (m_CrosshairLeft)   m_CrosshairLeft.GetComponent<Runic2D::RectTransformComponent>().SetPosition({ -gap,   0.0f });
			if (m_CrosshairRight)  m_CrosshairRight.GetComponent<Runic2D::RectTransformComponent>().SetPosition({ gap,   0.0f });

			break;
		}
	}
}