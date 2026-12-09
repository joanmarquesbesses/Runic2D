#pragma once

#include "Runic2D/Systems/System.h"
#include "Runic2D/Renderer/Renderer3D.h"
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

namespace Runic2D {

	class RUNIC_API Render3DSystem : public System
	{
	public:
		Render3DSystem() = default;
		virtual ~Render3DSystem() override = default;

		void OnRenderShadowPass(Scene* scene);
		virtual void OnRender(Scene* scene) override;

		void SetCustomCamera(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& cameraPos = glm::vec3(0.0f), const glm::vec3& focusPoint = glm::vec3(0.0f))
		{
			m_CustomView = view;
			m_CustomProj = proj;
			m_CustomViewProj = proj * view;
			m_CustomCameraPos = cameraPos;
			m_CustomFocusPoint = focusPoint;
			m_HasCustomFocus = true;
			m_UseCustomCamera = true;
		}

		void ClearCustomCamera()
		{
			m_UseCustomCamera = false;
			m_HasCustomFocus = false;
		}

		void SetFrustumCullingEnabled(bool enabled) { m_FrustumCullingEnabled = enabled; }
		bool IsFrustumCullingEnabled() const { return m_FrustumCullingEnabled; }

		void SetInstancingEnabled(bool enabled) { m_InstancingEnabled = enabled; }
		bool IsInstancingEnabled() const { return m_InstancingEnabled; }

	private:
		struct RenderCandidate
		{
			Ref<VertexArray> VAO;
			Ref<Material> Mat;
			glm::mat4 WorldTransform;
			glm::vec4 Color;
			int EntityID;
			uint32_t VertexCount;
			AABB LocalBounds;
		};

		struct LoadingPlaceholder
		{
			glm::mat4 Transform;
			int EntityID;
		};

		struct ShadowCandidate
		{
			Ref<VertexArray> VAO;
			glm::mat4 WorldTransform;
			bool TwoSided;
			AABB LocalBounds;
		};

	private:
		glm::mat4 m_CustomViewProj = glm::mat4(1.0f);
		glm::vec3 m_CustomCameraPos = glm::vec3(0.0f);
		glm::vec3 m_CustomFocusPoint = glm::vec3(0.0f);
		glm::mat4 m_CustomView = glm::mat4(1.0f);
		glm::mat4 m_CustomProj = glm::mat4(1.0f);
		float m_ShadowBias = 0.005f;

		bool m_HasCustomFocus = false;
		bool m_UseCustomCamera = false;

		glm::mat4 m_CachedLightSpaceMatrix = glm::mat4(1.0f);
		bool m_HasActiveShadows = false;

		bool m_FrustumCullingEnabled = true;
		bool m_InstancingEnabled = true;

		// Buffers persistents per evitar reserves de memòria per frame
		std::vector<RenderCandidate> m_RenderCandidates;
		std::vector<RenderCandidate> m_VisibleRenderItems;
		std::vector<LoadingPlaceholder> m_LoadingPlaceholders;
		std::vector<ShadowCandidate> m_ShadowCandidates;
		std::vector<ShadowCandidate> m_VisibleShadowItems;
		std::vector<uint8_t> m_VisibleFlags;
		std::vector<InstanceData> m_InstanceBatch;
	};

}