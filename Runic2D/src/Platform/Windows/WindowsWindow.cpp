#include "R2Dpch.h"
#include "WindowsWindow.h"


#include "Runic2D/Events/ApplicationEvent.h"
#include "Runic2D/Events/KeyEvent.h"
#include "Runic2D/Events/MouseEvent.h"

#include "Platform/OpenGL/OpenGLContext.h"

#include <cstdlib>

namespace Runic2D {

	static uint8_t s_GLFWWindowCount = 0;

	Scope<Window> Window::Create(const WindowProps& props)
	{
		return CreateScope<WindowsWindow>(props);
	}

	WindowsWindow::WindowsWindow(const WindowProps& props)
	{
		R2D_PROFILE_FUNCTION();

		Init(props);
	}

	WindowsWindow::~WindowsWindow()
	{
		R2D_PROFILE_FUNCTION();

		Shutdown();
	}

	void WindowsWindow::Init(const WindowProps& props)
	{
		R2D_PROFILE_FUNCTION();

		m_Data.Title = props.Title;
		m_Data.Width = props.Width;
		m_Data.Height = props.Height;

		R2D_CORE_INFO("Creating window {0} ({1}, {2})", m_Data.Title, m_Data.Width, m_Data.Height);

		if (s_GLFWWindowCount == 0)
		{
			R2D_PROFILE_SCOPE("glfwInit");
			int success = glfwInit();
			R2D_CORE_ASSERT(success, "Could not initialize GLFW!");
			glfwSetErrorCallback([](int error, const char* description) {
				R2D_CORE_ERROR("GLFW Error ({0}): {1}", error, description);
				});
		}

		{
			R2D_PROFILE_SCOPE("glfwCreateWindow");
			m_Window = glfwCreateWindow((int)m_Data.Width, (int)m_Data.Height, m_Data.Title.c_str(), nullptr, nullptr);
			if (!m_Window)
			{
				R2D_CORE_ERROR("WindowsWindow: glfwCreateWindow ha fallat! Possible falta de suport OpenGL.");
#ifdef R2D_PLATFORM_WINDOWS
				MessageBoxA(nullptr, "No s'ha pogut crear la finestra gràfica. Comprova els drivers de la targeta gràfica.", "Error gràfic", MB_OK | MB_ICONERROR);
#endif
				std::exit(1);
			}
			++s_GLFWWindowCount;
		}

		m_Context = CreateScope<OpenGLContext>(m_Window);
		m_Context->Init();

		glfwSetWindowUserPointer(m_Window, &m_Data);
		SetVSync(true);

		//Set GLFW callbacks
		glfwSetWindowSizeCallback(m_Window, [](GLFWwindow* window, int width, int height) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
			data.Width = width;
			data.Height = height;

			WindowResizeEvent event(width, height);
			data.EventCallback(event);
		});

		glfwSetWindowCloseCallback(m_Window, [](GLFWwindow* window) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
			WindowCloseEvent event;
			data.EventCallback(event);
		});

		glfwSetKeyCallback(m_Window, [](GLFWwindow* window, int key, int scancode, int action, int mods) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
			switch (action)
			{
				case GLFW_PRESS:
				{
					KeyPressedEvent event(key, 0);
					data.EventCallback(event);
					break;
				}
				case GLFW_RELEASE:
				{
					KeyReleasedEvent event(key);
					data.EventCallback(event);
					break;
				}
				case GLFW_REPEAT:
				{
					KeyPressedEvent event(key, 1);
					data.EventCallback(event);
					break;
				}
			}
		});

		glfwSetCharCallback(m_Window, [](GLFWwindow* window, unsigned int keycode) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);

			KeyTypedEvent event(keycode);
			data.EventCallback(event);
		});

		glfwSetMouseButtonCallback(m_Window, [](GLFWwindow* window, int button, int action, int mods) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
			switch (action)
			{
				case GLFW_PRESS:
				{
					MouseButtonPressedEvent event(button);
					data.EventCallback(event);
					break;
				}
				case GLFW_RELEASE:
				{
					MouseButtonReleasedEvent event(button);
					data.EventCallback(event);
					break;
				}
			}
		});

		glfwSetScrollCallback(m_Window, [](GLFWwindow* window, double xOffset, double yOffset) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
			MouseScrolledEvent event((float)xOffset, (float)yOffset);
			data.EventCallback(event);
		});

		glfwSetCursorPosCallback(m_Window, [](GLFWwindow* window, double xPos, double yPos) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);

			glm::vec2 currentPos = { static_cast<float>(xPos), static_cast<float>(yPos) };
			if (data.FirstMouse)
			{
				data.LastMousePos = currentPos;
				data.FirstMouse = false;
			}
			else
			{
				data.MouseDelta += (currentPos - data.LastMousePos);
				data.LastMousePos = currentPos;
			}

			MouseMovedEvent event(currentPos.x, currentPos.y);
			data.EventCallback(event);
			});

		glfwSetWindowFocusCallback(m_Window, [](GLFWwindow* window, int focused) {
			WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
			data.FirstMouse = true;
			data.MouseDelta = { 0.0f, 0.0f };

			if (!focused && data.CurrentCursorMode == CursorMode::Locked)
			{
				data.CurrentCursorMode = CursorMode::Normal;
				glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
				if (glfwRawMouseMotionSupported())
					glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
			}
			});

	}

	void WindowsWindow::Shutdown()
	{
		R2D_PROFILE_FUNCTION();

		glfwDestroyWindow(m_Window);
		--s_GLFWWindowCount;

		if (s_GLFWWindowCount == 0)
		{
			glfwTerminate();
		}
	}

	void WindowsWindow::OnUpdate()
	{
		R2D_PROFILE_SCOPE("Window: OnUpdate");

		m_Data.MouseDelta = { 0.0f, 0.0f };
		glfwPollEvents();
		m_Context->SwapBuffers();
	}

	void WindowsWindow::SetVSync(bool enabled)
	{
		m_Data.VSync = enabled;
		if (enabled)
			glfwSwapInterval(1);
		else
			glfwSwapInterval(0);
		R2D_CORE_INFO("VSync is {0}", m_Data.VSync ? "enabled" : "disabled");
	}

	bool WindowsWindow::IsVSync() const
	{
		return m_Data.VSync;
	}

	void WindowsWindow::SetTitle(const std::string& title)
	{
		glfwSetWindowTitle(m_Window, title.c_str());
	}

	void WindowsWindow::SetCursorMode(CursorMode mode)
	{
		if (m_Data.CurrentCursorMode == mode)
			return;

		m_Data.CurrentCursorMode = mode;
		glfwSetInputMode(m_Window, GLFW_CURSOR,
			mode == CursorMode::Locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);

		if (glfwRawMouseMotionSupported())
		{
			glfwSetInputMode(m_Window, GLFW_RAW_MOUSE_MOTION,
				mode == CursorMode::Locked ? GLFW_TRUE : GLFW_FALSE);
		}

		m_Data.FirstMouse = true;
		m_Data.MouseDelta = { 0.0f, 0.0f };
	}

}
