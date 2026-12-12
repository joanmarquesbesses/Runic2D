#pragma once

#include "Runic2D/Renderer/Core/StorageBuffer.h"

namespace Runic2D {

	class OpenGLStorageBuffer : public StorageBuffer
	{
	public:
		OpenGLStorageBuffer(uint32_t size, uint32_t binding);
		virtual ~OpenGLStorageBuffer() override;

		virtual void SetData(const void* data, uint32_t size, uint32_t offset = 0) override;
		virtual void Bind(uint32_t binding) const override;
		virtual uint32_t GetSize() const override { return m_Size; }

	private:
		uint32_t m_RendererID = 0;
		uint32_t m_Size = 0;
	};

}