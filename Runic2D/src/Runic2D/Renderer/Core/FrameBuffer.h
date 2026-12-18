#pragma once

#include "Runic2D/Core/Base/Core.h"

namespace Runic2D
{
	class Texture2D;
	class TextureCube;

	enum class FramebufferTextureFormat
	{
		None = 0,

		// Color
		RGBA8,

		// HDR FORMAT (16-bit Float)
		RGBA16F,

		//Red only for picking
		RED_INTEGER,

		// Depth/stencil
		DEPTH24STENCIL8,
		DEPTH32F,

		// Defaults
		Depth = DEPTH24STENCIL8
	};

	struct FramebufferTextureSpecification
	{
		FramebufferTextureSpecification() = default;
		FramebufferTextureSpecification(FramebufferTextureFormat format)
			: TextureFormat(format) {
		}

		FramebufferTextureFormat TextureFormat = FramebufferTextureFormat::None;
		// TODO: filtering/wrap
	};

	struct FramebufferAttachmentSpecification
	{
		FramebufferAttachmentSpecification() = default;
		FramebufferAttachmentSpecification(std::initializer_list<FramebufferTextureSpecification> attachments)
			: Attachments(attachments) {
		}

		std::vector<FramebufferTextureSpecification> Attachments;
	};

	struct FrameBufferSpecification
	{
		uint32_t Width = 0;
		uint32_t Height = 0;
		FramebufferAttachmentSpecification Attachments;
		bool SwapChainTarget = false;
		uint32_t Samples = 1;
		uint32_t Layers = 1;
		bool IsCubeMap = false;
		// TODO: Add more specification options
		// e.g. Texture formats, depth buffer, etc.
	};

	class RUNIC_API FrameBuffer
	{
	public:
		virtual ~FrameBuffer() = default;

		virtual void Bind() = 0;
		virtual void Unbind() = 0;

		virtual void Resize(uint32_t width, uint32_t height) = 0;
		virtual int ReadPixel(uint32_t attachmentIndex, int x, int y) = 0;

		virtual void ClearAttachment(uint32_t attachmentIndex, int value) = 0;

		virtual uint32_t GetColorAttachmentRendererID(uint32_t index = 0) const = 0;

		virtual void BindDepthTexture(uint32_t slot = 0) const = 0;
		virtual void BindDepthLayer(uint32_t layer) = 0;

		virtual void AttachColorTexture2D(const Ref<Texture2D>& texture, uint32_t mipLevel = 0) = 0;
		virtual void AttachColorTextureCubeFace(const Ref<TextureCube>& cubemap, uint32_t face, uint32_t mipLevel = 0) = 0;

		virtual const FrameBufferSpecification& GetSpecification() const = 0;

		static Ref<FrameBuffer> Create(const FrameBufferSpecification& spec);

		virtual void CopyEntityIDsTo(uint32_t targetFramebufferID, uint32_t width, uint32_t height) = 0;
		virtual void CopyDepthTo(const Ref<FrameBuffer>& targetFBO) const = 0;
	};
}


