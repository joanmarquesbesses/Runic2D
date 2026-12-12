#include "R2Dpch.h"
#include "Runic2D/Renderer/Core/StorageBuffer.h"

#include "Runic2D/Renderer/Core/Renderer.h"
#include "Platform/OpenGL/OpenGLStorageBuffer.h"

namespace Runic2D {

	Ref<StorageBuffer> StorageBuffer::Create(uint32_t size, uint32_t binding)
	{
		switch (Renderer::GetAPI())
		{
		case RendererAPI::API::None:   R2D_CORE_ASSERT(false, "RendererAPI::None is currently not supported!"); return nullptr;
		case RendererAPI::API::OpenGL: return CreateRef<OpenGLStorageBuffer>(size, binding);
		}

		R2D_CORE_ASSERT(false, "Unknown RendererAPI!");
		return nullptr;
	}

}