#pragma once

#include "Runic2D/Systems/System.h"
#include "Runic2D/Scene/Entity.h"

namespace Test3D
{
	class HUDSystem : public Runic2D::System
	{
	public:
		virtual ~HUDSystem() override = default;

		virtual void OnStart(Runic2D::Scene* scene) override;
		virtual void OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;

	private:
		Runic2D::Entity m_HealthText;
		Runic2D::Entity m_RoundText;
		Runic2D::Entity m_PointsText;
		Runic2D::Entity m_AmmoText;
		Runic2D::Entity m_GameOverText;

		Runic2D::Entity m_CrosshairTop;
		Runic2D::Entity m_CrosshairBottom;
		Runic2D::Entity m_CrosshairLeft;
		Runic2D::Entity m_CrosshairRight;
		Runic2D::Entity m_InteractPromptText;

		int m_LastHP = -1;
		int m_LastMaxHP = -1;
		int m_LastRound = -1;
		bool m_LastBetweenRounds = false;
		int m_LastPoints = -1;
		int m_LastAmmo = -1;
		int m_LastReserve = -1;
		bool m_LastReloading = false;
		bool m_LastGameOver = false;
		std::string m_LastInteractPrompt;
		bool m_LastCanAfford = true;
	};
}