#pragma once

#include "R2Dpch.h"

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Core/Input/Input.h"
#include "Runic2D/Events/Event.h"

namespace Runic2D {

	struct WindowProps {
		std::string Title;
		uint32_t Width;
		uint32_t Height;

		WindowProps(const std::string& title = "Runic2D Engine", 
			uint32_t width = 1600, 
			uint32_t height = 900)
			: Title(title), Width(width), Height(height) {}
	};

	//Interface representing a desktop system based Window
	class Window {
	public:
		using EventCallbackFn = std::function<void(Event&)>;

		virtual ~Window() {}

		virtual void OnUpdate() = 0;

		virtual uint32_t GetWidth() const = 0;
		virtual uint32_t GetHeight() const = 0;

		// Window attributes
		virtual void SetEventCallback(const EventCallbackFn& callback) = 0;
		virtual void SetVSync(bool enabled) = 0;
		virtual bool IsVSync() const = 0;

		virtual void SetTitle(const std::string& title) = 0;

		virtual void SetCursorMode(CursorMode mode) = 0;
		virtual CursorMode GetCursorMode() const = 0;
		virtual glm::vec2 GetMouseDelta() const = 0;

		virtual void* GetNativeWindow() const = 0;

		static Scope<Window> Create(const WindowProps& props = WindowProps());
	};

}
