#include "R2Dpch.h"
#include "Runic2D/Renderer/Core/RenderCommand.h"

#include "Platform/OpenGL/OpenGLRendererAPI.h"

namespace Runic2D {

	RendererAPI* RenderCommand::s_RendererAPI = new OpenGLRendererAPI;

} // namespace Runic2D
