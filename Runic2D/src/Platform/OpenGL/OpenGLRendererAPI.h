#pragma once

#include "Runic2D/Renderer/Core/RendererAPI.h"

namespace Runic2D
{
	class OpenGLRendererAPI : public RendererAPI 
	{
	public:
		virtual void Init() override;

		virtual void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) override;

		virtual void SetClearColor(const glm::vec4& color) override;

		virtual void Clear() override;

		virtual void DrawIndexed(const Ref<class VertexArray>& vertexArray, uint32_t indexCount = 0) override;

		virtual void DrawIndexedInstanced(const Ref<class VertexArray>& vertexArray, uint32_t instanceCount, uint32_t indexCount = 0) override;

		virtual void DrawLines(const Ref<VertexArray>& vertexArray, uint32_t vertexCount) override;

		virtual void SetLineWidth(float width) override;

		virtual void DisableScissor() override;

		virtual void ClearDepth() override;

		virtual void SetBlendMode(BlendMode mode) override;

		virtual int GetBoundFramebuffer() override;

		virtual void BindFramebuffer(uint32_t framebufferID) override;

		virtual void EnableEntityIDWriting(bool enable) override;

		virtual void SetDepthMask(bool mask) override;

		virtual void SetCullMode(CullMode mode) override;

		virtual void SetDepthFunc(DepthFunc func) override;

		virtual void SetDepthTest(bool enable) override;

		virtual void SetColorMask(bool enabled) override;

		virtual void DispatchCompute(uint32_t numGroupsX, uint32_t numGroupsY, uint32_t numGroupsZ) override;

		virtual void MemoryBarrier(MemoryBarrierType barrier) override;

		virtual void ClearStencil() override;

		virtual void BeginStencilWrite() override;

		virtual void BeginStencilTest() override;

		virtual void DisableStencil() override;
	};
}
