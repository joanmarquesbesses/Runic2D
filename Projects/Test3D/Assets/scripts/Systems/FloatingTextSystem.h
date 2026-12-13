#pragma once

#include "Runic2D/Systems/System.h"
#include <glm/glm.hpp>
#include <entt.hpp>
#include <string>
#include <vector>

namespace Test3D
{
	class FloatingTextSystem : public Runic2D::System
	{
	public:
		virtual ~FloatingTextSystem() override = default;

		virtual void OnStart(Runic2D::Scene* scene) override;
		virtual void OnStop(Runic2D::Scene* scene) override;
		virtual void OnUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene) override;

		static void Spawn(Runic2D::Scene* scene,
			const glm::vec3& worldPos,
			const std::string& text,
			const glm::vec4& color = { 1.0f, 1.0f, 1.0f, 1.0f },
			float scale = 0.28f,
			float lifetime = 0.85f);

	private:
		void SpawnInternal(Runic2D::Scene* scene,
			const glm::vec3& worldPos,
			const std::string& text,
			const glm::vec4& color,
			float scale,
			float lifetime);

	private:
		static constexpr size_t POOL_SIZE = 32;
		std::vector<entt::entity> m_Pool;
		size_t m_NextCursor = 0;
	};
}