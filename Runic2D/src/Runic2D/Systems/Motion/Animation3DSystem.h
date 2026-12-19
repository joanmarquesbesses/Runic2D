#pragma once

#include "Runic2D/Systems/System.h"
#include <entt.hpp>
#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

namespace Runic2D {

	class RUNIC_API Animation3DSystem : public System
	{
	public:
		Animation3DSystem() = default;
		virtual ~Animation3DSystem() override = default;

		virtual void OnUpdate(Timestep ts, Scene* scene) override;

		void SetCustomCamera(const glm::mat4& viewMatrix, const glm::mat4& projMatrix, const glm::vec3& cameraPos)
		{
			m_UseCustomCamera = true;
			m_CustomViewProj = projMatrix * viewMatrix;
			m_CustomCameraPos = cameraPos;
		}

		void ClearCustomCamera() { m_UseCustomCamera = false; }

		bool IsLODEnabled() const { return m_LODEnabled; }
		void SetLODEnabled(bool enabled) { m_LODEnabled = enabled; }

		uint32_t GetEvaluatedCount() const { return m_LastEvaluatedCount; }
		uint32_t GetSkippedCount() const { return m_LastSkippedCount; }

	private:
		std::vector<entt::entity> m_AnimatedEntities;

		bool m_UseCustomCamera = false;
		glm::mat4 m_CustomViewProj{ 1.0f };
		glm::vec3 m_CustomCameraPos{ 0.0f };

		bool m_LODEnabled = true;
		float m_LODStartDistance = 12.0f;
		float m_LODFarDistance = 28.0f;
		float m_OffscreenCullDistance = 20.0f;

		uint32_t m_LastEvaluatedCount = 0;
		uint32_t m_LastSkippedCount = 0;
	};

}