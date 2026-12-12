#pragma once

#include "Runic2D/Core/App/Window.h"
#include "Runic2D/Renderer/Core/GraphicsContext.h"

#include <GLFW/glfw3.h>

namespace Runic2D {

	class WindowsWindow : public Window
	{
	public:
		WindowsWindow(const WindowProps& props);
		virtual ~WindowsWindow();

		void OnUpdate() override;

		inline unsigned int GetWidth() const override { return m_Data.Width; }
		inline unsigned int GetHeight() const override { return m_Data.Height; }

		// Window attributes
		void SetEventCallback(const EventCallbackFn& callback) override { m_Data.EventCallback = callback; }
		void SetVSync(bool enabled) override;
		bool IsVSync() const override;

		virtual void SetTitle(const std::string& title) override;

		void SetCursorMode(CursorMode mode) override;
		CursorMode GetCursorMode() const override { return m_Data.CurrentCursorMode; }
		glm::vec2 GetMouseDelta() const override { return m_Data.MouseDelta; }

		inline virtual void* GetNativeWindow() const override { return m_Window; }

	private:
		void Init(const WindowProps& props);
		void Shutdown();

	private:
		GLFWwindow* m_Window;
		Scope<GraphicsContext>m_Context;

		struct WindowData
		{
			std::string Title;
			unsigned int Width, Height;
			bool VSync;

			CursorMode CurrentCursorMode = CursorMode::Normal;
			glm::vec2 LastMousePos = { 0.0f, 0.0f };
			glm::vec2 MouseDelta = { 0.0f, 0.0f };
			bool FirstMouse = true;

			EventCallbackFn EventCallback;
		};

		WindowData m_Data;
	};

} // namespace Runic2D


