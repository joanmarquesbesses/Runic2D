#include "R2Dpch.h"
#include "SceneRenderer.h"

#include "Runic2D/Renderer/RenderCommand.h"
#include "Runic2D/Renderer/PostProcessing.h"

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
		shadowSpec.Width = 2048;
		shadowSpec.Height = 2048;
		m_ShadowMapFBO = FrameBuffer::Create(shadowSpec);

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

		PostProcessing::Render(
			m_MainHDRTexture,
			m_PostProcessSettings.BloomEnabled,
			m_PostProcessSettings.BloomIterations,
			m_PostProcessSettings.BloomIntensity,
			m_PostProcessSettings.BloomThreshold
		);

		m_MainHDR_FBO->CopyEntityIDsTo(m_DestinationFBO, m_ViewportWidth, m_ViewportHeight);
	}

	void SceneRenderer::BeginShadowPass()
	{
		m_ShadowPreviousFBO = RenderCommand::GetBoundFramebuffer();
		m_ShadowMapFBO->Bind();
		RenderCommand::SetDepthMask(true);
		RenderCommand::ClearDepth();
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

}