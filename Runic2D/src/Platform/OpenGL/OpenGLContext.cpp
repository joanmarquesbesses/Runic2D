#include "R2Dpch.h"
#include "OpenGLContext.h"

#include <GLFW/glfw3.h>
#include <glad/glad.h>
#include <cstdlib>

namespace Runic2D
{

	OpenGLContext::OpenGLContext(GLFWwindow* windowHandle)
		: m_WindowHandle(windowHandle)
	{
		R2D_CORE_ASSERT(windowHandle, "Window handle is null!");
	}

	void OpenGLContext::Init()
	{
		R2D_PROFILE_FUNCTION();

		glfwMakeContextCurrent(m_WindowHandle);
		int status = gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);
		R2D_CORE_ASSERT(status, "Failed to initialize Glad!");

		if (!status)
		{
			R2D_CORE_ERROR("OpenGLContext: No s'ha pogut inicialitzar Glad!");
#ifdef R2D_PLATFORM_WINDOWS
			MessageBoxA(nullptr, "No s'ha pogut inicialitzar el context gràfic OpenGL.", "Error gràfic", MB_OK | MB_ICONERROR);
#endif
			std::exit(1);
		}

		const char* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
		const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
		const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
		const char* glsl = reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION));

		R2D_CORE_INFO("OpenGL Info:");
		R2D_CORE_INFO("  Vendor:   {0}", vendor ? vendor : "Unknown");
		R2D_CORE_INFO("  Renderer: {0}", renderer ? renderer : "Unknown");
		R2D_CORE_INFO("  Version:  {0}", version ? version : "Unknown");
		R2D_CORE_INFO("  GLSL:     {0}", glsl ? glsl : "Unknown");

		GLint major = 0, minor = 0;
		glGetIntegerv(GL_MAJOR_VERSION, &major);
		glGetIntegerv(GL_MINOR_VERSION, &minor);
		if (major < 4 || (major == 4 && minor < 5))
		{
			R2D_CORE_ERROR("OpenGL {0}.{1} no suportat. Es requereix OpenGL 4.5 o superior.", major, minor);
#ifdef R2D_PLATFORM_WINDOWS
			MessageBoxA(nullptr, "Runic2D requereix una targeta gràfica compatible amb OpenGL 4.5 o superior.", "Error gràfic", MB_OK | MB_ICONERROR);
#endif
			std::exit(1);
		}
	}

	void OpenGLContext::SwapBuffers()
	{
		glfwSwapBuffers(m_WindowHandle);
	}

}
