#pragma once

#include "Runic2D/Systems/System.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"

#include <glm/glm.hpp>

#include <array>
#include <vector>
#include <cstdint>
#include <unordered_map>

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

		void SetDepthPrepassEnabled(bool enabled) { m_DepthPrepassEnabled = enabled; }
		bool IsDepthPrepassEnabled() const { return m_DepthPrepassEnabled; }

		void SetSpotShadowMaxDistance(float distance) { m_SpotShadowMaxDistance = std::max(distance, 2.0f); }
		float GetSpotShadowMaxDistance() const { return m_SpotShadowMaxDistance; }

		void SetSpotShadowFadeStart(float fraction) { m_SpotShadowFadeStart = std::clamp(fraction, 0.05f, 0.99f); }
		float GetSpotShadowFadeStart() const { return m_SpotShadowFadeStart; }

		void SetPointShadowMaxDistance(float distance) { m_PointShadowMaxDistance = std::max(distance, 2.0f); }
		float GetPointShadowMaxDistance() const { return m_PointShadowMaxDistance; }

		void SetPointShadowFadeStart(float fraction) { m_PointShadowFadeStart = std::clamp(fraction, 0.05f, 0.99f); }
		float GetPointShadowFadeStart() const { return m_PointShadowFadeStart; }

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
			int BoneOffset = -1;
			uint8_t DepthMode = 0;
			float DistanceSq = 0.0f;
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
			int BoneOffset = -1;
			Ref<Texture2D> AlphaMap = nullptr;
			float AlphaCutoff = 0.0f;
			float AlbedoAlpha = 1.0f;
		};

		struct SpotShadowSlot
		{
			uint32_t EntityID = 0xFFFFFFFFu;
			glm::mat4 LightSpaceMatrix{ 1.0f };
			float Bias = 0.0008f;
			float Range = 20.0f;
			float Strength = 0.0f;
			float DistanceSq = 0.0f;
		};

		struct PointShadowSlot
		{
			uint32_t EntityID = 0xFFFFFFFFu;
			glm::vec3 Position{ 0.0f };
			float Bias = 0.04f;
			float Range = 10.0f;
			float Strength = 0.0f;
			float DistanceSq = 0.0f;
		};

	private:
		void CollectRenderData(Scene* scene, bool collectShadows);
		void SubmitShadowItems(const Ref<VertexArray>& cubeVAO);
		void ClearFrameBuffers();

		glm::mat4 m_CustomViewProj = glm::mat4(1.0f);
		glm::vec3 m_CustomCameraPos = glm::vec3(0.0f);
		glm::vec3 m_CustomFocusPoint = glm::vec3(0.0f);
		glm::mat4 m_CustomView = glm::mat4(1.0f);
		glm::mat4 m_CustomProj = glm::mat4(1.0f);
		float m_ShadowBias = 0.005f;

		bool m_HasCustomFocus = false;
		bool m_UseCustomCamera = false;

		std::array<glm::mat4, SHADOW_CASCADE_COUNT> m_CascadeMatrices{
			glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f)
		};
		glm::vec4 m_CascadePlaneDistances{ 10.0f, 25.0f, 50.0f, 100.0f };
		glm::vec4 m_CascadeBiasScales{ 1.0f, 1.0f, 1.0f, 1.0f };
		bool m_HasActiveShadows = false;
		bool m_FrameDataCollected = false;
		std::array<SpotShadowSlot, MAX_SPOT_SHADOWS> m_SpotShadowSlots{};
		uint32_t m_SpotShadowCount = 0;
		std::array<PointShadowSlot, MAX_POINT_SHADOWS> m_PointShadowSlots{};
		uint32_t m_PointShadowCount = 0;

		bool m_FrustumCullingEnabled = true;
		bool m_InstancingEnabled = true;

		bool m_DepthPrepassEnabled = true;
		float m_SpotShadowMaxDistance = 45.0f;
		float m_SpotShadowFadeStart = 0.75f;
		float m_PointShadowMaxDistance = 45.0f;
		float m_PointShadowFadeStart = 0.75f;
		bool m_BoneBufferOverflowWarned = false;

		// Buffers persistents per evitar reserves de memòria per frame
		std::vector<RenderCandidate> m_RenderCandidates;
		std::vector<RenderCandidate> m_VisibleRenderItems;
		std::vector<LoadingPlaceholder> m_LoadingPlaceholders;
		std::vector<ShadowCandidate> m_ShadowCandidates;
		std::vector<ShadowCandidate> m_VisibleShadowItems;
		std::vector<uint8_t> m_VisibleFlags;
		std::vector<InstanceData> m_InstanceBatch;
		std::vector<PointLight3DData> m_PointLights;
		std::vector<glm::mat4> m_FrameBoneMatrices;
		std::unordered_map<const Mesh*, int> m_MeshBindPoseOffsets;
		std::vector<SpotShadowSlot> m_SpotShadowCandidates;
		std::vector<PointShadowSlot> m_PointShadowCandidates;
	};

}