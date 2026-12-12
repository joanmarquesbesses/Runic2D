#include "R2Dpch.h"

#include "Runic2D/Core/Input/Input.h"
#include "Runic2D/Core/Input/InputManager.h"
#include "Runic2D/Core/App/Application.h"

#include <glm/glm.hpp>

#include <GLFW/glfw3.h>

namespace Runic2D
{

	bool Input::IsKeyPressed(KeyCode keycode)
	{
		auto* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
		auto state = glfwGetKey(window, static_cast<int>(keycode));
		return (state == GLFW_PRESS || state == GLFW_REPEAT);
	}

	bool Input::IsMouseButtonPressed(const MouseButton button)
	{
		auto* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
		auto state = glfwGetMouseButton(window, static_cast<int>(button));
		return (state == GLFW_PRESS);
	}

	glm::vec2 Input::GetMousePosition()
	{
		auto* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
		double xpos, ypos;
		glfwGetCursorPos(window, &xpos, &ypos);
		return { static_cast<float>(xpos), static_cast<float>(ypos) };
	}

	float Input::GetMouseX()
	{
		return GetMousePosition().x;
	}

	float Input::GetMouseY()
	{
		return GetMousePosition().y;
	}

	glm::vec2 Input::GetMouseDelta()
	{
#ifndef R2D_DIST
		if (!InputManager::IsViewportFocused())
			return { 0.0f, 0.0f };
#endif
		return Application::Get().GetWindow().GetMouseDelta();
	}

	void Input::SetCursorMode(CursorMode mode)
	{
		Application::Get().GetWindow().SetCursorMode(mode);
	}

	CursorMode Input::GetCursorMode()
	{
		return Application::Get().GetWindow().GetCursorMode();
	}
} // namespace Runic2D
