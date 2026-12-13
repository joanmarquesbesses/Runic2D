#include "Test3DPCH.h"
#include "Systems/FloatingTextSystem.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Utils/Random.h"

#include <glm/gtc/quaternion.hpp>
#include <algorithm>

namespace Test3D
{
	void FloatingTextSystem::OnStart(Runic2D::Scene* scene)
	{
		if (!scene)
			return;

		m_Pool.clear();
		m_Pool.reserve(POOL_SIZE);
		m_NextCursor = 0;

		for (size_t i = 0; i < POOL_SIZE; ++i)
		{
			Runic2D::Entity e = scene->CreateEntity("FloatingText");
			auto& textComp = e.AddComponent<Runic2D::TextComponent>();
			textComp.TextAlignment = Runic2D::TextComponent::Alignment::Center;
			textComp.Visible = false;

			auto& ft = e.AddComponent<FloatingTextComponent>();
			ft.Active = false;

			m_Pool.push_back((entt::entity)e);
		}
	}

	void FloatingTextSystem::OnStop(Runic2D::Scene* scene)
	{
		m_Pool.clear();
		m_NextCursor = 0;
	}

	void FloatingTextSystem::Spawn(Runic2D::Scene* scene,
		const glm::vec3& worldPos,
		const std::string& text,
		const glm::vec4& color,
		float scale,
		float lifetime)
	{
		if (!scene)
			return;

		if (auto sys = scene->GetSystem<FloatingTextSystem>())
			sys->SpawnInternal(scene, worldPos, text, color, scale, lifetime);
	}

	void FloatingTextSystem::SpawnInternal(Runic2D::Scene* scene,
		const glm::vec3& worldPos,
		const std::string& text,
		const glm::vec4& color,
		float scale,
		float lifetime)
	{
		if (m_Pool.empty())
			return;

		auto& registry = scene->GetEntityRegistry();
		entt::entity chosen = entt::null;

		for (size_t offset = 0; offset < m_Pool.size(); ++offset)
		{
			size_t idx = (m_NextCursor + offset) % m_Pool.size();
			entt::entity candidate = m_Pool[idx];
			if (!registry.valid(candidate) || !registry.all_of<FloatingTextComponent>(candidate))
				continue;

			if (!registry.get<FloatingTextComponent>(candidate).Active)
			{
				chosen = candidate;
				m_NextCursor = (idx + 1) % m_Pool.size();
				break;
			}
		}

		// Si tots estan ocupats, reciclem el següent slot circularment
		if (chosen == entt::null)
		{
			entt::entity fallback = m_Pool[m_NextCursor];
			m_NextCursor = (m_NextCursor + 1) % m_Pool.size();
			if (registry.valid(fallback))
				chosen = fallback;
		}

		if (chosen == entt::null)
			return;

		Runic2D::Entity e{ chosen, scene };
		auto& tc = e.GetComponent<Runic2D::TransformComponent>();
		glm::vec3 jitter = {
			Runic2D::Random::Range(-0.14f, 0.14f),
			Runic2D::Random::Range(0.05f, 0.20f),
			Runic2D::Random::Range(-0.14f, 0.14f)
		};
		tc.SetTranslation(worldPos + jitter);
		tc.SetScale({ scale * 1.3f, scale * 1.3f, 1.0f });

		auto& textComp = e.GetComponent<Runic2D::TextComponent>();
		textComp.SetText(text);
		textComp.Color = color;
		textComp.TextAlignment = Runic2D::TextComponent::Alignment::Center;
		textComp.Visible = true;

		auto& ft = e.GetComponent<FloatingTextComponent>();
		ft.Lifetime = std::max(0.1f, lifetime);
		ft.Elapsed = 0.0f;
		ft.Velocity = {
			Runic2D::Random::Range(-0.22f, 0.22f),
			1.35f,
			Runic2D::Random::Range(-0.22f, 0.22f)
		};
		ft.BaseColor = color;
		ft.BaseScale = scale;
		ft.FadeStartRatio = 0.45f;
		ft.Active = true;
	}

	void FloatingTextSystem::OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		float dt = std::min((float)ts, 0.1f);

		// Calculem l'orientació de la càmera una sola vegada per fer billboard 3D
		glm::vec3 camEuler(0.0f);
		if (Runic2D::Entity camEntity = scene->GetPrimaryCameraEntity())
		{
			const glm::mat4& camTx = camEntity.GetWorldTransform();
			glm::vec3 right = glm::normalize(glm::vec3(camTx[0]));
			glm::vec3 up = glm::normalize(glm::vec3(camTx[1]));
			glm::vec3 back = glm::normalize(glm::vec3(camTx[2]));
			glm::mat3 rotBasis(right, up, back);
			camEuler = glm::eulerAngles(glm::quat_cast(rotBasis));
		}

		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<Runic2D::TransformComponent, Runic2D::TextComponent, FloatingTextComponent>();
		view.each([&](auto, auto& tc, auto& textComp, auto& ft)
			{
				if (!ft.Active)
					return;

				ft.Elapsed += dt;
				if (ft.Elapsed >= ft.Lifetime)
				{
					ft.Active = false;
					textComp.Visible = false;
					return;
				}

				float tNorm = ft.Elapsed / ft.Lifetime;

				// Moviment suau cap amunt
				glm::vec3 pos = tc.GetTranslation();
				pos += ft.Velocity * dt;
				ft.Velocity.y = std::max(0.25f, ft.Velocity.y - 1.25f * dt);
				tc.SetTranslation(pos);

				// Billboard mirant sempre cap a la càmera
				tc.SetRotation(camEuler);

				// Petit pop-in d'escala al principi
				float popT = std::clamp(ft.Elapsed / 0.12f, 0.0f, 1.0f);
				float scaleMult = 1.3f - 0.3f * popT;
				float s = ft.BaseScale * scaleMult;
				tc.SetScale({ s, s, 1.0f });

				// Fade out al tram final
				if (tNorm >= ft.FadeStartRatio)
				{
					float fadeT = (tNorm - ft.FadeStartRatio) / std::max(0.01f, 1.0f - ft.FadeStartRatio);
					textComp.Color.a = ft.BaseColor.a * (1.0f - std::clamp(fadeT, 0.0f, 1.0f));
				}
				else
				{
					textComp.Color.a = ft.BaseColor.a;
				}
			});
	}
}