#include "R2Dpch.h"
#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"

#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/Pipeline/PostProcessing.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"

namespace Runic2D {

	SceneRenderer::SceneRenderer()
	{
		FrameBufferSpecification hdrSpec;
		hdrSpec.Attachments = { FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RED_INTEGER, FramebufferTextureFormat::Depth };
		hdrSpec.Width = m_ViewportWidth;
		hdrSpec.Height = m_ViewportHeight;
		m_MainHDR_FBO = FrameBuffer::Create(hdrSpec);

		FrameBufferSpecification shadowSpec;
		shadowSpec.Attachments = { FramebufferTextureFormat::DEPTH32F };
		shadowSpec.Width = SHADOW_MAP_RESOLUTION;
		shadowSpec.Height = SHADOW_MAP_RESOLUTION;
		shadowSpec.Layers = SHADOW_CASCADE_COUNT;
		m_ShadowMapFBO = FrameBuffer::Create(shadowSpec);

		FrameBufferSpecification spotShadowSpec;
		spotShadowSpec.Attachments = { FramebufferTextureFormat::DEPTH32F };
		spotShadowSpec.Width = SPOT_SHADOW_MAP_RESOLUTION;
		spotShadowSpec.Height = SPOT_SHADOW_MAP_RESOLUTION;
		spotShadowSpec.Layers = MAX_SPOT_SHADOWS;
		m_SpotShadowMapFBO = FrameBuffer::Create(spotShadowSpec);

		FrameBufferSpecification pointShadowSpec;
		pointShadowSpec.Attachments = { FramebufferTextureFormat::DEPTH32F };
		pointShadowSpec.Width = POINT_SHADOW_MAP_RESOLUTION;
		pointShadowSpec.Height = POINT_SHADOW_MAP_RESOLUTION;
		pointShadowSpec.Layers = MAX_POINT_SHADOWS * 6;
		pointShadowSpec.IsCubeMap = true;
		m_PointShadowMapFBO = FrameBuffer::Create(pointShadowSpec);

		m_MainHDRTexture = Texture2D::Create(m_MainHDR_FBO->GetColorAttachmentRendererID(), m_ViewportWidth, m_ViewportHeight);
	}

	void SceneRenderer::OnViewportResize(uint32_t width, uint32_t height)
	{
		if (width == 0 || height == 0)
			return;

		if (m_ViewportWidth == width && m_ViewportHeight == height)
			return;

		m_ViewportWidth = width;
		m_ViewportHeight = height;

		m_MainHDR_FBO->Resize(width, height);
		m_MainHDRTexture = Texture2D::Create(m_MainHDR_FBO->GetColorAttachmentRendererID(), width, height);

		if (m_VolumetricFBO && m_VolumetricBlurFBO)
		{
			uint32_t halfW = std::max(1u, width / 2);
			uint32_t halfH = std::max(1u, height / 2);
			m_VolumetricFBO->Resize(halfW, halfH);
			m_VolumetricTexture = Texture2D::Create(m_VolumetricFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_VolumetricBlurFBO->Resize(halfW, halfH);
			m_VolumetricBlurTexture = Texture2D::Create(m_VolumetricBlurFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_VolumetricWidth = halfW;
			m_VolumetricHeight = halfH;
		}

		if (m_SSAOFBO && m_SSAOBlurFBO)
		{
			uint32_t halfW = std::max(1u, width / 2);
			uint32_t halfH = std::max(1u, height / 2);
			m_SSAOFBO->Resize(halfW, halfH);
			m_SSAOTexture = Texture2D::Create(m_SSAOFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_SSAOBlurFBO->Resize(halfW, halfH);
			m_SSAOBlurTexture = Texture2D::Create(m_SSAOBlurFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_SSAOWidth = halfW;
			m_SSAOHeight = halfH;
		}

		if (m_ContactDepthCopyFBO)
		{
			m_ContactDepthCopyFBO->Resize(width, height);
			m_ContactDepthWidth = width;
			m_ContactDepthHeight = height;
		}

		PostProcessing::OnWindowResize(width, height);
	}

	void SceneRenderer::BeginScenePass(const glm::vec4& clearColor)
	{
		m_DestinationFBO = RenderCommand::GetBoundFramebuffer();

		m_MainHDR_FBO->Bind();
		RenderCommand::SetClearColor(clearColor);
		RenderCommand::Clear();
		m_MainHDR_FBO->ClearAttachment(1, -1);
		RenderCommand::EnableEntityIDWriting(true);
	}

	void SceneRenderer::BindMainHDRFramebuffer()
	{
		m_MainHDR_FBO->Bind();
		RenderCommand::SetViewport(0, 0, m_ViewportWidth, m_ViewportHeight);
	}

	void SceneRenderer::EndScenePass()
	{
		m_MainHDR_FBO->Unbind();

		RenderCommand::BindFramebuffer(m_DestinationFBO);
		RenderCommand::SetViewport(0, 0, m_ViewportWidth, m_ViewportHeight);
		RenderCommand::Clear();

		PostProcessing::Render(m_MainHDRTexture, m_PostProcessSettings);

		m_MainHDR_FBO->CopyEntityIDsTo(m_DestinationFBO, m_ViewportWidth, m_ViewportHeight);
	}

	void SceneRenderer::BeginShadowPass()
	{
		m_ShadowPreviousFBO = RenderCommand::GetBoundFramebuffer();
		m_ShadowMapFBO->Bind();
		RenderCommand::SetDepthMask(true);
		RenderCommand::ClearDepth();
	}

	void SceneRenderer::BindShadowCascadeLayer(uint32_t layer)
	{
		if (m_ShadowMapFBO)
		{
			m_ShadowMapFBO->BindDepthLayer(layer);
			RenderCommand::ClearDepth();
		}
	}

	void SceneRenderer::EndShadowPass()
	{
		m_ShadowMapFBO->Unbind();
		RenderCommand::BindFramebuffer(m_ShadowPreviousFBO);
		RenderCommand::SetViewport(0, 0, m_ViewportWidth, m_ViewportHeight);
	}

	void SceneRenderer::BindShadowMap(uint32_t slot) const
	{
		if (m_ShadowMapFBO)
			m_ShadowMapFBO->BindDepthTexture(slot);
	}

	void SceneRenderer::BeginSpotShadowPass()
	{
		m_ShadowPreviousFBO = RenderCommand::GetBoundFramebuffer();
		m_SpotShadowMapFBO->Bind();
		RenderCommand::SetDepthMask(true);
		RenderCommand::ClearDepth();
	}

	void SceneRenderer::BindSpotShadowLayer(uint32_t layer)
	{
		if (m_SpotShadowMapFBO)
		{
			m_SpotShadowMapFBO->BindDepthLayer(layer);
			RenderCommand::ClearDepth();
		}
	}

	void SceneRenderer::EndSpotShadowPass()
	{
		m_SpotShadowMapFBO->Unbind();
		RenderCommand::BindFramebuffer(m_ShadowPreviousFBO);
		RenderCommand::SetViewport(0, 0, m_ViewportWidth, m_ViewportHeight);
	}

	void SceneRenderer::BindSpotShadowMap(uint32_t slot) const
	{
		if (m_SpotShadowMapFBO)
			m_SpotShadowMapFBO->BindDepthTexture(slot);
	}

	void SceneRenderer::BeginPointShadowPass()
	{
		m_ShadowPreviousFBO = RenderCommand::GetBoundFramebuffer();
		m_PointShadowMapFBO->Bind();
		RenderCommand::SetDepthMask(true);
		RenderCommand::ClearDepth();
	}

	void SceneRenderer::BindPointShadowLayer(uint32_t layer)
	{
		if (m_PointShadowMapFBO)
		{
			m_PointShadowMapFBO->BindDepthLayer(layer);
			RenderCommand::ClearDepth();
		}
	}

	void SceneRenderer::EndPointShadowPass()
	{
		m_PointShadowMapFBO->Unbind();
		RenderCommand::BindFramebuffer(m_ShadowPreviousFBO);
		RenderCommand::SetViewport(0, 0, m_ViewportWidth, m_ViewportHeight);
	}

	void SceneRenderer::BindPointShadowMap(uint32_t slot) const
	{
		if (m_PointShadowMapFBO)
			m_PointShadowMapFBO->BindDepthTexture(slot);
	}

	void SceneRenderer::BindMainHDRDepthTexture(uint32_t slot) const
	{
		if (m_MainHDR_FBO)
			m_MainHDR_FBO->BindDepthTexture(slot);
	}

	void SceneRenderer::EnsureVolumetricResources()
	{
		uint32_t halfW = std::max(1u, m_ViewportWidth / 2);
		uint32_t halfH = std::max(1u, m_ViewportHeight / 2);

		if (!m_VolumetricFBO)
		{
			FrameBufferSpecification volSpec;
			volSpec.Attachments = { FramebufferTextureFormat::RGBA16F };
			volSpec.Width = halfW;
			volSpec.Height = halfH;
			m_VolumetricFBO = FrameBuffer::Create(volSpec);
			m_VolumetricTexture = Texture2D::Create(m_VolumetricFBO->GetColorAttachmentRendererID(), halfW, halfH);

			m_VolumetricBlurFBO = FrameBuffer::Create(volSpec);
			m_VolumetricBlurTexture = Texture2D::Create(m_VolumetricBlurFBO->GetColorAttachmentRendererID(), halfW, halfH);

			m_VolumetricWidth = halfW;
			m_VolumetricHeight = halfH;
		}
		else if (m_VolumetricWidth != halfW || m_VolumetricHeight != halfH)
		{
			m_VolumetricFBO->Resize(halfW, halfH);
			m_VolumetricTexture = Texture2D::Create(m_VolumetricFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_VolumetricBlurFBO->Resize(halfW, halfH);
			m_VolumetricBlurTexture = Texture2D::Create(m_VolumetricBlurFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_VolumetricWidth = halfW;
			m_VolumetricHeight = halfH;
		}
	}

	void SceneRenderer::EnsureSSAOResources()
	{
		uint32_t halfW = std::max(1u, m_ViewportWidth / 2);
		uint32_t halfH = std::max(1u, m_ViewportHeight / 2);

		if (!m_SSAOFBO)
		{
			FrameBufferSpecification ssaoSpec;
			ssaoSpec.Attachments = { FramebufferTextureFormat::RGBA8 };
			ssaoSpec.Width = halfW;
			ssaoSpec.Height = halfH;
			m_SSAOFBO = FrameBuffer::Create(ssaoSpec);
			m_SSAOTexture = Texture2D::Create(m_SSAOFBO->GetColorAttachmentRendererID(), halfW, halfH);

			m_SSAOBlurFBO = FrameBuffer::Create(ssaoSpec);
			m_SSAOBlurTexture = Texture2D::Create(m_SSAOBlurFBO->GetColorAttachmentRendererID(), halfW, halfH);

			m_SSAOWidth = halfW;
			m_SSAOHeight = halfH;
		}
		else if (m_SSAOWidth != halfW || m_SSAOHeight != halfH)
		{
			m_SSAOFBO->Resize(halfW, halfH);
			m_SSAOTexture = Texture2D::Create(m_SSAOFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_SSAOBlurFBO->Resize(halfW, halfH);
			m_SSAOBlurTexture = Texture2D::Create(m_SSAOBlurFBO->GetColorAttachmentRendererID(), halfW, halfH);
			m_SSAOWidth = halfW;
			m_SSAOHeight = halfH;
		}
	}

	void SceneRenderer::BindSSAOMap(uint32_t slot) const
	{
		if (m_PostProcessSettings.SSAOEnabled && m_SSAOTexture)
			m_SSAOTexture->Bind(slot);
		else if (const auto& white = Renderer3D::GetWhiteTexture())
			white->Bind(slot);
	}

	void SceneRenderer::EnsureContactDepthResources()
	{
		if (!m_ContactDepthCopyFBO)
		{
			FrameBufferSpecification depthSpec;
			depthSpec.Attachments = { FramebufferTextureFormat::Depth };
			depthSpec.Width = m_ViewportWidth;
			depthSpec.Height = m_ViewportHeight;
			m_ContactDepthCopyFBO = FrameBuffer::Create(depthSpec);
			m_ContactDepthWidth = m_ViewportWidth;
			m_ContactDepthHeight = m_ViewportHeight;
		}
		else if (m_ContactDepthWidth != m_ViewportWidth || m_ContactDepthHeight != m_ViewportHeight)
		{
			m_ContactDepthCopyFBO->Resize(m_ViewportWidth, m_ViewportHeight);
			m_ContactDepthWidth = m_ViewportWidth;
			m_ContactDepthHeight = m_ViewportHeight;
		}
	}

	void SceneRenderer::CopyMainHDRDepthForContactShadows()
	{
		EnsureContactDepthResources();
		if (m_MainHDR_FBO && m_ContactDepthCopyFBO)
			m_MainHDR_FBO->CopyDepthTo(m_ContactDepthCopyFBO);
	}

	void SceneRenderer::BindContactDepthMap(uint32_t slot) const
	{
		if (m_PostProcessSettings.ContactShadowsEnabled && m_ContactDepthCopyFBO)
			m_ContactDepthCopyFBO->BindDepthTexture(slot);
		else if (const auto& white = Renderer3D::GetWhiteTexture())
			white->Bind(slot);
	}

	void SceneRenderer::UpdateIBL(const glm::vec3& dirLightDir, const glm::vec3& dirLightColorIntensity, bool hasDirLight)
	{
		if (m_EnvironmentSettings.SkyMode == SkyboxMode::None)
		{
			m_IBLCache.Initialized = false;
			m_IBLCache.SkyMode = SkyboxMode::None;
			return;
		}

		uint32_t hdrID = m_EnvironmentSettings.SkyboxHDRTexture ? m_EnvironmentSettings.SkyboxHDRTexture->GetRendererID() : 0;
		uint32_t hdrW = m_EnvironmentSettings.SkyboxHDRTexture ? m_EnvironmentSettings.SkyboxHDRTexture->GetWidth() : 0;
		uint32_t hdrH = m_EnvironmentSettings.SkyboxHDRTexture ? m_EnvironmentSettings.SkyboxHDRTexture->GetHeight() : 0;

		bool dirty = !m_IBLCache.Initialized
			|| m_IBLCache.SkyMode != m_EnvironmentSettings.SkyMode
			|| m_IBLCache.SkyExposure != m_EnvironmentSettings.SkyExposure;

		if (m_EnvironmentSettings.SkyMode == SkyboxMode::Procedural)
		{
			dirty = dirty
				|| m_IBLCache.SkyZenithColor != m_EnvironmentSettings.SkyZenithColor
				|| m_IBLCache.SkyHorizonColor != m_EnvironmentSettings.SkyHorizonColor
				|| m_IBLCache.SkyGroundColor != m_EnvironmentSettings.SkyGroundColor
				|| m_IBLCache.HasDirLight != hasDirLight
				|| m_IBLCache.DirLightDir != dirLightDir
				|| m_IBLCache.DirLightColorIntensity != dirLightColorIntensity;
		}
		else if (m_EnvironmentSettings.SkyMode == SkyboxMode::EquirectangularHDR)
		{
			dirty = dirty
				|| m_IBLCache.HDRRendererID != hdrID
				|| m_IBLCache.HDRWidth != hdrW
				|| m_IBLCache.HDRHeight != hdrH;
		}

		if (!dirty)
			return;

		if (!m_EnvCubemap)
		{
			TextureSpecification envSpec;
			envSpec.Width = 512;
			envSpec.Height = 512;
			envSpec.Format = ImageFormat::RGBA16F;
			envSpec.Filter = TextureFilter::Linear;
			envSpec.Wrap = TextureWrap::ClampToEdge;
			envSpec.GenerateMips = true;
			m_EnvCubemap = TextureCube::Create(envSpec);

			TextureSpecification irrSpec;
			irrSpec.Width = 32;
			irrSpec.Height = 32;
			irrSpec.Format = ImageFormat::RGBA16F;
			irrSpec.Filter = TextureFilter::Linear;
			irrSpec.Wrap = TextureWrap::ClampToEdge;
			irrSpec.GenerateMips = false;
			m_IrradianceMap = TextureCube::Create(irrSpec);

			TextureSpecification preSpec;
			preSpec.Width = 128;
			preSpec.Height = 128;
			preSpec.Format = ImageFormat::RGBA16F;
			preSpec.Filter = TextureFilter::Linear;
			preSpec.Wrap = TextureWrap::ClampToEdge;
			preSpec.GenerateMips = true;
			m_PrefilterMap = TextureCube::Create(preSpec);
		}

		int prevFBO = RenderCommand::GetBoundFramebuffer();

		Renderer3D::BakeIBLMaps(
			m_EnvironmentSettings,
			dirLightDir,
			dirLightColorIntensity,
			hasDirLight,
			m_EnvCubemap,
			m_IrradianceMap,
			m_PrefilterMap
		);

		RenderCommand::BindFramebuffer(prevFBO);
		RenderCommand::SetViewport(0, 0, m_ViewportWidth, m_ViewportHeight);

		m_IBLCache.Initialized = true;
		m_IBLCache.SkyMode = m_EnvironmentSettings.SkyMode;
		m_IBLCache.SkyZenithColor = m_EnvironmentSettings.SkyZenithColor;
		m_IBLCache.SkyHorizonColor = m_EnvironmentSettings.SkyHorizonColor;
		m_IBLCache.SkyGroundColor = m_EnvironmentSettings.SkyGroundColor;
		m_IBLCache.SkyExposure = m_EnvironmentSettings.SkyExposure;
		m_IBLCache.HDRRendererID = hdrID;
		m_IBLCache.HDRWidth = hdrW;
		m_IBLCache.HDRHeight = hdrH;
		m_IBLCache.HasDirLight = hasDirLight;
		m_IBLCache.DirLightDir = dirLightDir;
		m_IBLCache.DirLightColorIntensity = dirLightColorIntensity;
	}

	void SceneRenderer::BindIBL(uint32_t irradianceSlot, uint32_t prefilterSlot, uint32_t brdfSlot) const
	{
		if (HasActiveIBL())
		{
			m_IrradianceMap->Bind(irradianceSlot);
			m_PrefilterMap->Bind(prefilterSlot);
		}
		else
		{
			if (const auto& fallback = Renderer3D::GetFallbackCubemap())
			{
				fallback->Bind(irradianceSlot);
				fallback->Bind(prefilterSlot);
			}
		}

		if (const auto& brdf = Renderer3D::GetBrdfLUT())
			brdf->Bind(brdfSlot);
	}

	void SceneRenderer::UpdateClusters(const glm::mat4& viewMatrix, const glm::mat4& projMatrix, const std::vector<PointLight3DData>& pointLights)
	{
		if (!m_ClusterAABBBuffer)
		{
			m_ClusterAABBBuffer = StorageBuffer::Create(CLUSTER_COUNT * sizeof(glm::vec4) * 2, 3);
			m_PointLightsBuffer = StorageBuffer::Create(MAX_CLUSTER_POINT_LIGHTS * sizeof(PointLight3DData), 4);
			m_ClusterGridBuffer = StorageBuffer::Create(CLUSTER_COUNT * sizeof(uint32_t) * 2, 5);
			m_ClusterIndicesBuffer = StorageBuffer::Create(sizeof(uint32_t) + CLUSTER_COUNT * MAX_LIGHTS_PER_CLUSTER * sizeof(uint32_t), 6);
		}

		bool isOrtho = std::abs(projMatrix[3][3]) > 0.5f;
		glm::mat4 invProj = glm::inverse(projMatrix);
		glm::vec4 nearView = invProj * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f);
		glm::vec4 farView = invProj * glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
		m_ClusterViewNearZ = nearView.z / nearView.w;
		m_ClusterViewFarZ = farView.z / farView.w;
		m_ClusterIsOrtho = isOrtho;

		bool projDirty = !m_ClustersInitialized
			|| m_CachedClusterProj != projMatrix
			|| m_CachedClusterWidth != m_ViewportWidth
			|| m_CachedClusterHeight != m_ViewportHeight;

		if (projDirty)
		{
			m_ClusterAABBBuffer->Bind(3);
			Renderer3D::BuildClusterGrid(invProj, m_ClusterViewNearZ, m_ClusterViewFarZ, isOrtho);

			m_ClustersInitialized = true;
			m_CachedClusterProj = projMatrix;
			m_CachedClusterWidth = m_ViewportWidth;
			m_CachedClusterHeight = m_ViewportHeight;
		}

		uint32_t lightCount = (uint32_t)std::min<size_t>(pointLights.size(), MAX_CLUSTER_POINT_LIGHTS);
		if (lightCount > 0)
			m_PointLightsBuffer->SetData(pointLights.data(), lightCount * sizeof(PointLight3DData), 0);

		uint32_t zeroCounter = 0;
		m_ClusterIndicesBuffer->SetData(&zeroCounter, sizeof(uint32_t), 0);

		m_ClusterAABBBuffer->Bind(3);
		m_PointLightsBuffer->Bind(4);
		m_ClusterGridBuffer->Bind(5);
		m_ClusterIndicesBuffer->Bind(6);

		Renderer3D::CullClusterLights(viewMatrix, lightCount);
	}

	void SceneRenderer::BindClusterBuffers() const
	{
		if (m_PointLightsBuffer)
			m_PointLightsBuffer->Bind(4);
		if (m_ClusterGridBuffer)
			m_ClusterGridBuffer->Bind(5);
		if (m_ClusterIndicesBuffer)
			m_ClusterIndicesBuffer->Bind(6);
	}

}