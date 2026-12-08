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

	struct EnvironmentSettings
	{
		glm::vec3 AmbientColor = { 0.15f, 0.17f, 0.22f };
		float AmbientIntensity = 1.0f;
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
	};

}