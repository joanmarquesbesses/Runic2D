#pragma once

#include "Runic2D/Core/Base/Core.h"

#include "Runic2D/Renderer/Core/FrameBuffer.h"
#include "Runic2D/Renderer/Core/Texture.h"
#include "Runic2D/Renderer/Core/StorageBuffer.h"

#include <glm/glm.hpp>

#include <vector>

namespace Runic2D {

	enum class AntiAliasingMode : uint8_t
	{
		None = 0,
		FXAA = 1,
		SMAA = 2
	};

	struct PostProcessSettings
	{
		bool BloomEnabled = true;
		int BloomIterations = 5;
		float BloomIntensity = 2.5f;
		float BloomThreshold = 1.0f;
		int BloomDownsample = 2; // 1 = Full, 2 = Half, 4 = Quarter

		AntiAliasingMode AAMode = AntiAliasingMode::None;
		float AAEdgeThreshold = 0.08f;
		float AASubpixelBlend = 0.75f;
		bool VolumetricEnabled = false;
		float VolumetricIntensity = 0.35f;
		float VolumetricScattering = 0.65f;
		float VolumetricMaxDistance = 40.0f;
		int VolumetricSteps = 20;
		bool SSAOEnabled = false;
		float SSAORadius = 0.55f;
		float SSAOBias = 0.025f;
		float SSAOStrength = 1.2f;
		float SSAODirectInfluence = 0.35f;
		int SSAOSamples = 16;
		bool ContactShadowsEnabled = false;
		float ContactShadowLength = 0.35f;
		float ContactShadowBias = 0.08f;
		float ContactShadowIntensity = 0.85f;
		int ContactShadowSteps = 10;
	};

	enum class SkyboxMode
	{
		None = 0,
		Procedural = 1,
		EquirectangularHDR = 2
	};

	struct EnvironmentSettings
	{
		glm::vec3 AmbientColor = { 0.15f, 0.17f, 0.22f };
		float AmbientIntensity = 1.0f;
		float IBLIntensity = 1.0f;

		SkyboxMode SkyMode = SkyboxMode::None;
		glm::vec3 SkyZenithColor = { 0.12f, 0.34f, 0.72f };
		glm::vec3 SkyHorizonColor = { 0.55f, 0.72f, 0.90f };
		glm::vec3 SkyGroundColor = { 0.18f, 0.16f, 0.14f };
		float SkyExposure = 1.0f;

		AssetHandle SkyboxHDRHandle = 0;
		Ref<Texture2D> SkyboxHDRTexture = nullptr;
	};

	struct PointLight3DData;

	class RUNIC_API SceneRenderer
	{
	public:
		SceneRenderer();
		~SceneRenderer() = default;

		void OnViewportResize(uint32_t width, uint32_t height);

		void BeginScenePass(const glm::vec4& clearColor = { 0.1f, 0.1f, 0.1f, 1.0f });
		void BindMainHDRFramebuffer();
		void EndScenePass();

		void BeginShadowPass();
		void BindShadowCascadeLayer(uint32_t layer);
		void EndShadowPass();
		void BindShadowMap(uint32_t slot = 4) const;
		const Ref<FrameBuffer>& GetShadowMapFramebuffer() const { return m_ShadowMapFBO; }

		void BeginSpotShadowPass();
		void BindSpotShadowLayer(uint32_t layer);
		void EndSpotShadowPass();
		void BindSpotShadowMap(uint32_t slot = 8) const;
		void BeginPointShadowPass();
		void BindPointShadowLayer(uint32_t layer);
		void EndPointShadowPass();
		void BindPointShadowMap(uint32_t slot = 9) const;
		void BindMainHDRDepthTexture(uint32_t slot = 0) const;
		void EnsureVolumetricResources();
		const Ref<FrameBuffer>& GetVolumetricFramebuffer() const { return m_VolumetricFBO; }
		const Ref<Texture2D>& GetVolumetricTexture() const { return m_VolumetricTexture; }
		const Ref<FrameBuffer>& GetVolumetricBlurFramebuffer() const { return m_VolumetricBlurFBO; }
		const Ref<Texture2D>& GetVolumetricBlurTexture() const { return m_VolumetricBlurTexture; }
		void EnsureSSAOResources();
		void BindSSAOMap(uint32_t slot = 10) const;
		const Ref<FrameBuffer>& GetSSAOFramebuffer() const { return m_SSAOFBO; }
		const Ref<Texture2D>& GetSSAOTexture() const { return m_SSAOTexture; }
		const Ref<FrameBuffer>& GetSSAOBlurFramebuffer() const { return m_SSAOBlurFBO; }
		const Ref<Texture2D>& GetSSAOBlurTexture() const { return m_SSAOBlurTexture; }
		void EnsureContactDepthResources();
		void CopyMainHDRDepthForContactShadows();
		void BindContactDepthMap(uint32_t slot = 11) const;

		const Ref<FrameBuffer>& GetMainHDRFramebuffer() const { return m_MainHDR_FBO; }
		const Ref<Texture2D>& GetMainHDRTexture() const { return m_MainHDRTexture; }

		PostProcessSettings& GetPostProcessSettings() { return m_PostProcessSettings; }
		const PostProcessSettings& GetPostProcessSettings() const { return m_PostProcessSettings; }

		EnvironmentSettings& GetEnvironmentSettings() { return m_EnvironmentSettings; }
		const EnvironmentSettings& GetEnvironmentSettings() const { return m_EnvironmentSettings; }

		void UpdateIBL(const glm::vec3& dirLightDir, const glm::vec3& dirLightColorIntensity, bool hasDirLight);
		void BindIBL(uint32_t irradianceSlot = 5, uint32_t prefilterSlot = 6, uint32_t brdfSlot = 7) const;
		bool HasActiveIBL() const { return m_EnvironmentSettings.SkyMode != SkyboxMode::None && m_IrradianceMap && m_PrefilterMap; }

		void UpdateClusters(const glm::mat4& viewMatrix, const glm::mat4& projMatrix, const std::vector<PointLight3DData>& pointLights);
		void BindClusterBuffers() const;
		float GetClusterViewNearZ() const { return m_ClusterViewNearZ; }
		float GetClusterViewFarZ() const { return m_ClusterViewFarZ; }
		bool IsClusterOrtho() const { return m_ClusterIsOrtho; }
		uint32_t GetViewportWidth() const { return m_ViewportWidth; }
		uint32_t GetViewportHeight() const { return m_ViewportHeight; }

	private:
		uint32_t m_ViewportWidth = 1280;
		uint32_t m_ViewportHeight = 720;

		int m_DestinationFBO = 0;
		int m_ShadowPreviousFBO = 0;

		Ref<FrameBuffer> m_MainHDR_FBO;
		Ref<Texture2D> m_MainHDRTexture;
		Ref<FrameBuffer> m_ShadowMapFBO;
		Ref<FrameBuffer> m_SpotShadowMapFBO;
		Ref<FrameBuffer> m_PointShadowMapFBO;
		Ref<FrameBuffer> m_VolumetricFBO;
		Ref<Texture2D> m_VolumetricTexture;
		Ref<FrameBuffer> m_VolumetricBlurFBO;
		Ref<Texture2D> m_VolumetricBlurTexture;
		uint32_t m_VolumetricWidth = 0;
		uint32_t m_VolumetricHeight = 0;
		Ref<FrameBuffer> m_SSAOFBO;
		Ref<Texture2D> m_SSAOTexture;
		Ref<FrameBuffer> m_SSAOBlurFBO;
		Ref<Texture2D> m_SSAOBlurTexture;
		uint32_t m_SSAOWidth = 0;
		uint32_t m_SSAOHeight = 0;
		Ref<FrameBuffer> m_ContactDepthCopyFBO;
		uint32_t m_ContactDepthWidth = 0;
		uint32_t m_ContactDepthHeight = 0;

		PostProcessSettings m_PostProcessSettings;
		EnvironmentSettings m_EnvironmentSettings;

		Ref<TextureCube> m_EnvCubemap;
		Ref<TextureCube> m_IrradianceMap;
		Ref<TextureCube> m_PrefilterMap;

		struct CachedIBLState
		{
			bool Initialized = false;
			SkyboxMode SkyMode = SkyboxMode::None;
			glm::vec3 SkyZenithColor{ 0.0f };
			glm::vec3 SkyHorizonColor{ 0.0f };
			glm::vec3 SkyGroundColor{ 0.0f };
			float SkyExposure = 1.0f;
			uint32_t HDRRendererID = 0;
			uint32_t HDRWidth = 0;
			uint32_t HDRHeight = 0;
			bool HasDirLight = false;
			glm::vec3 DirLightDir{ 0.0f };
			glm::vec3 DirLightColorIntensity{ 0.0f };
		};
		CachedIBLState m_IBLCache;

		Ref<StorageBuffer> m_ClusterAABBBuffer;
		Ref<StorageBuffer> m_PointLightsBuffer;
		Ref<StorageBuffer> m_ClusterGridBuffer;
		Ref<StorageBuffer> m_ClusterIndicesBuffer;

		bool m_ClustersInitialized = false;
		glm::mat4 m_CachedClusterProj{ 1.0f };
		uint32_t m_CachedClusterWidth = 0;
		uint32_t m_CachedClusterHeight = 0;
		float m_ClusterViewNearZ = -0.1f;
		float m_ClusterViewFarZ = -1000.0f;
		bool m_ClusterIsOrtho = false;
	};

}