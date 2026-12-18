#pragma once

#include "Runic2D/Renderer/Core/FrameBuffer.h"

namespace Runic2D
{
	class OpenGLFrameBuffer : public FrameBuffer
	{
	public:
		OpenGLFrameBuffer(const FrameBufferSpecification& spec);
		virtual ~OpenGLFrameBuffer() override;

		virtual void Bind() override;
		virtual void Unbind() override;

		virtual void Resize(uint32_t width, uint32_t height) override;
		virtual int ReadPixel(uint32_t attachmentIndex, int x, int y) override;

		virtual void ClearAttachment(uint32_t attachmentIndex, int value) override;

		virtual uint32_t GetColorAttachmentRendererID(uint32_t index = 0) const override { R2D_CORE_ASSERT(index < m_ColorAttachments.size()); return m_ColorAttachments[index]; }

		virtual void BindDepthTexture(uint32_t slot = 0) const override;
		virtual void BindDepthLayer(uint32_t layer) override;

		virtual void AttachColorTexture2D(const Ref<Texture2D>& texture, uint32_t mipLevel = 0) override;
		virtual void AttachColorTextureCubeFace(const Ref<TextureCube>& cubemap, uint32_t face, uint32_t mipLevel = 0) override;
		
		virtual const FrameBufferSpecification& GetSpecification() const override { return m_Specification; }

		void Invalidate();

		virtual void CopyEntityIDsTo(uint32_t targetFramebufferID, uint32_t width, uint32_t height) override;
		virtual void CopyDepthTo(const Ref<FrameBuffer>& targetFBO) const override;
	
	private:
		uint32_t m_RendererID = 0;
		FrameBufferSpecification m_Specification;

		std::vector<FramebufferTextureSpecification> m_ColorAttachmentSpecifications;
		FramebufferTextureSpecification m_DepthAttachmentSpecification = FramebufferTextureFormat::None;

		std::vector<uint32_t> m_ColorAttachments;
		uint32_t m_DepthAttachment = 0;
	};
}



