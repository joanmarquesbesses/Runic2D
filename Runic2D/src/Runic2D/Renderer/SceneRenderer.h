#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Renderer/FrameBuffer.h"
#include "Runic2D/Renderer/Texture.h"

#include <glm/glm.hpp>

namespace Runic2D {

	struct PostProcessSettings
	{
		bool BloomEnabled = true;
		int BloomIterations = 5;
		float BloomIntensity = 2.5f;
		float BloomThreshold = 1.0f;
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
		void EndShadowPass();
		void BindShadowMap(uint32_t slot = 4) const;
		const Ref<FrameBuffer>& GetShadowMapFramebuffer() const { return m_ShadowMapFBO; }

		const Ref<FrameBuffer>& GetMainHDRFramebuffer() const { return m_MainHDR_FBO; }
		const Ref<Texture2D>& GetMainHDRTexture() const { return m_MainHDRTexture; }

		PostProcessSettings& GetPostProcessSettings() { return m_PostProcessSettings; }
		const PostProcessSettings& GetPostProcessSettings() const { return m_PostProcessSettings; }

		EnvironmentSettings& GetEnvironmentSettings() { return m_EnvironmentSettings; }
		const EnvironmentSettings& GetEnvironmentSettings() const { return m_EnvironmentSettings; }

		void UpdateIBL(const glm::vec3& dirLightDir, const glm::vec3& dirLightColorIntensity, bool hasDirLight);
		void BindIBL(uint32_t irradianceSlot = 5, uint32_t prefilterSlot = 6, uint32_t brdfSlot = 7) const;
		bool HasActiveIBL() const { return m_EnvironmentSettings.SkyMode != SkyboxMode::None && m_IrradianceMap && m_PrefilterMap; }

	private:
		uint32_t m_ViewportWidth = 1280;
		uint32_t m_ViewportHeight = 720;

		int m_DestinationFBO = 0;
		int m_ShadowPreviousFBO = 0;

		Ref<FrameBuffer> m_MainHDR_FBO;
		Ref<Texture2D> m_MainHDRTexture;
		Ref<FrameBuffer> m_ShadowMapFBO;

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
	};

}