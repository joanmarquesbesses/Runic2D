#include "R2Dpch.h"
#include "OpenGLRendererAPI.h"

#include <glad/glad.h>

namespace Runic2D {

	void OpenGLRendererAPI::Init()
	{
		R2D_PROFILE_FUNCTION();

		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		glEnable(GL_DEPTH_TEST);
		glEnable(GL_LINE_SMOOTH);
		glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
	}

	void OpenGLRendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
	{
		glViewport(x, y, width, height);
	}

	void OpenGLRendererAPI::SetClearColor(const glm::vec4& color)
	{
		glClearColor(color.r, color.g, color.b, color.a);
	}

	void OpenGLRendererAPI::Clear()
	{
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}

	void OpenGLRendererAPI::DrawIndexed(const Ref<VertexArray>& vertexArray, uint32_t indexCount)
	{
		vertexArray->Bind();
		uint32_t count = indexCount ? indexCount : vertexArray->GetIndexBuffer()->GetCount();
		glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
	}

	void OpenGLRendererAPI::DrawIndexedInstanced(const Ref<VertexArray>& vertexArray, uint32_t instanceCount, uint32_t indexCount)
	{
		vertexArray->Bind();
		uint32_t count = indexCount ? indexCount : vertexArray->GetIndexBuffer()->GetCount();
		glDrawElementsInstanced(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr, instanceCount);
	}

	void OpenGLRendererAPI::DrawLines(const Ref<VertexArray>& vertexArray, uint32_t vertexCount)
	{
		vertexArray->Bind();
		glDrawArrays(GL_LINES, 0, vertexCount);
	}

	void OpenGLRendererAPI::SetLineWidth(float width)
	{
		glLineWidth(width);
	}

	void OpenGLRendererAPI::DisableScissor()
	{
		glDisable(GL_SCISSOR_TEST);
	}

	void OpenGLRendererAPI::ClearDepth()
	{
		glClear(GL_DEPTH_BUFFER_BIT);
	}

	void OpenGLRendererAPI::SetBlendMode(BlendMode mode)
	{
		switch (mode)
		{
		case BlendMode::None:
			glDisable(GL_BLEND);
			break;
		case BlendMode::Alpha:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		case BlendMode::Additive:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			break;
		case BlendMode::Multiply:
			glEnable(GL_BLEND);
			glBlendFunc(GL_DST_COLOR, GL_ZERO);
			break;
		}
	}

	int OpenGLRendererAPI::GetBoundFramebuffer()
	{
		int previousFBO = 0;
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFBO);
		return previousFBO;
	}

	void OpenGLRendererAPI::BindFramebuffer(uint32_t framebufferID)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, framebufferID);
	}

	void OpenGLRendererAPI::EnableEntityIDWriting(bool enable)
	{
		int boundFBO = 0;
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFBO);
		if (boundFBO == 0) return;
		if (enable)
		{
			GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
			glDrawBuffers(2, buffers);
		}
		else
		{
			GLenum buffers[1] = { GL_COLOR_ATTACHMENT0 };
			glDrawBuffers(1, buffers);
		}
	}

	void OpenGLRendererAPI::SetDepthMask(bool mask)
	{
		glDepthMask(mask ? GL_TRUE : GL_FALSE);
	}

	void OpenGLRendererAPI::SetCullMode(CullMode mode)
	{
		switch (mode)
		{
		case CullMode::None:
			glDisable(GL_CULL_FACE);
			break;
		case CullMode::Front:
			glEnable(GL_CULL_FACE);
			glCullFace(GL_FRONT);
			break;
		case CullMode::Back:
			glEnable(GL_CULL_FACE);
			glCullFace(GL_BACK);
			break;
		case CullMode::FrontAndBack:
			glEnable(GL_CULL_FACE);
			glCullFace(GL_FRONT_AND_BACK);
			break;
		}
	}

	void OpenGLRendererAPI::SetDepthFunc(DepthFunc func)
	{
		switch (func)
		{
		case DepthFunc::Less:      glDepthFunc(GL_LESS); break;
		case DepthFunc::LessEqual: glDepthFunc(GL_LEQUAL); break;
		case DepthFunc::Equal:     glDepthFunc(GL_EQUAL); break;
		case DepthFunc::Greater:   glDepthFunc(GL_GREATER); break;
		case DepthFunc::Always:    glDepthFunc(GL_ALWAYS); break;
		case DepthFunc::Never:     glDepthFunc(GL_NEVER); break;
		}
	}

	void OpenGLRendererAPI::SetDepthTest(bool enable)
	{
		if (enable)
			glEnable(GL_DEPTH_TEST);
		else
			glDisable(GL_DEPTH_TEST);
	}

	void OpenGLRendererAPI::SetColorMask(bool enabled)
	{
		GLboolean mask = enabled ? GL_TRUE : GL_FALSE;
		glColorMask(mask, mask, mask, mask);
	}

	void OpenGLRendererAPI::DispatchCompute(uint32_t numGroupsX, uint32_t numGroupsY, uint32_t numGroupsZ)
	{
		glDispatchCompute(numGroupsX, numGroupsY, numGroupsZ);
	}

	void OpenGLRendererAPI::MemoryBarrier(MemoryBarrierType barrier)
	{
		switch (barrier)
		{
		case MemoryBarrierType::ShaderStorage:
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
			break;
		case MemoryBarrierType::ShaderImageAccess:
			glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
			break;
		case MemoryBarrierType::All:
			glMemoryBarrier(GL_ALL_BARRIER_BITS);
			break;
		}
	}

	void OpenGLRendererAPI::ClearStencil()
	{
		glStencilMask(0xFF);
		glClear(GL_STENCIL_BUFFER_BIT);
	}

	void OpenGLRendererAPI::BeginStencilWrite()
	{
		glEnable(GL_STENCIL_TEST);
		glStencilMask(0xFF);                                 
		glStencilFunc(GL_ALWAYS, 1, 0xFF);                   
		glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);           
		glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); 
	}

	void OpenGLRendererAPI::BeginStencilTest()
	{
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);     
		glStencilFunc(GL_EQUAL, 0, 0xFF);                    
		glStencilMask(0x00);                                 
		glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
	}

	void OpenGLRendererAPI::DisableStencil()
	{
		glDisable(GL_STENCIL_TEST);
		glStencilMask(0xFF);                                  
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	}

}
