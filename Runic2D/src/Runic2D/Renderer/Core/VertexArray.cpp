#include "R2Dpch.h"
#include "Runic2D/Renderer/Core/VertexArray.h"

#include "Runic2D/Renderer/Core/Renderer.h"
#include "Platform/OpenGL/OpenGLVertexArray.h"

namespace Runic2D {

	Ref<VertexArray> Runic2D::VertexArray::Create()
	{
		switch (Renderer::GetAPI())
		{
			case RendererAPI::API::None:    R2D_CORE_ASSERT(false, "RendererAPI::None is currently not supported!"); return nullptr;
			case RendererAPI::API::OpenGL:  return CreateRef<OpenGLVertexArray>();
		}

		R2D_CORE_ASSERT(false, "Unknown RendererAPI!");
		return nullptr;

	};

} // namespace Runic2D

