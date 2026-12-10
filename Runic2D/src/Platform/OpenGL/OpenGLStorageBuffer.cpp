#include "R2Dpch.h"
#include "OpenGLStorageBuffer.h"

#include <glad/glad.h>

namespace Runic2D {

	OpenGLStorageBuffer::OpenGLStorageBuffer(uint32_t size, uint32_t binding)
		: m_Size(size)
	{
		glCreateBuffers(1, &m_RendererID);
		glNamedBufferData(m_RendererID, size, nullptr, GL_DYNAMIC_DRAW);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, m_RendererID);
	}

	OpenGLStorageBuffer::~OpenGLStorageBuffer()
	{
		glDeleteBuffers(1, &m_RendererID);
	}

	void OpenGLStorageBuffer::SetData(const void* data, uint32_t size, uint32_t offset)
	{
		R2D_CORE_ASSERT(offset + size <= m_Size, "StorageBuffer::SetData out of bounds!");
		if (size == 0)
			return;
		glNamedBufferSubData(m_RendererID, offset, size, data);
	}

	void OpenGLStorageBuffer::Bind(uint32_t binding) const
	{
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, m_RendererID);
	}

}