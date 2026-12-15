#include "R2Dpch.h"
#include "Runic2D/Renderer/Camera/EditorCamera.h"

#include "Runic2D/Core/Input/Input.h"
#include "Runic2D/Core/Input/KeyCodes.h"
#include "Runic2D/Core/Input/MouseButtonCodes.h"

#include <algorithm>

#include <glfw/glfw3.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

namespace Runic2D {

	EditorCamera::EditorCamera(float fov, float aspectRatio, float nearClip, float farClip)
		: m_FOV(fov), m_AspectRatio(aspectRatio), m_NearClip(nearClip), m_FarClip(farClip), Camera(glm::perspective(glm::radians(fov), aspectRatio, nearClip, farClip))
	{
		UpdateView();
	}

	void EditorCamera::SetProjectionType(ProjectionType type)
	{
		m_ProjectionType = type;
		UpdateProjection();
	}

	void EditorCamera::UpdateProjection()
	{
		m_AspectRatio = m_ViewportWidth / m_ViewportHeight;

		if (m_ProjectionType == ProjectionType::Perspective)
		{
			m_Projection = glm::perspective(glm::radians(m_FOV), m_AspectRatio, m_NearClip, m_FarClip);
		}
		else
		{
			float orthoLeft = -m_OrthographicSize * m_AspectRatio * 0.5f;
			float orthoRight = m_OrthographicSize * m_AspectRatio * 0.5f;
			float orthoBottom = -m_OrthographicSize * 0.5f;
			float orthoTop = m_OrthographicSize * 0.5f;

			m_Projection = glm::ortho(orthoLeft, orthoRight, orthoBottom, orthoTop, m_OrthographicNear, m_OrthographicFar);
		}
	}

	void EditorCamera::UpdateView()
	{
		m_Position = CalculatePosition();

		glm::quat orientation = GetOrientation();
		m_ViewMatrix = glm::translate(glm::mat4(1.0f), m_Position) * glm::toMat4(orientation);
		m_ViewMatrix = glm::inverse(m_ViewMatrix);
	}

	std::pair<float, float> EditorCamera::PanSpeed() const
	{
		float x = std::min(m_ViewportWidth / 1000.0f, 2.4f); // max = 2.4f
		float xFactor = 0.0366f * (x * x) - 0.1778f * x + 0.3021f;

		float y = std::min(m_ViewportHeight / 1000.0f, 2.4f); // max = 2.4f
		float yFactor = 0.0366f * (y * y) - 0.1778f * y + 0.3021f;

		return { xFactor, yFactor };
	}

	float EditorCamera::RotationSpeed() const
	{
		return 0.8f;
	}

	float EditorCamera::ZoomSpeed() const
	{
		float distance = m_Distance * 0.2f;
		distance = std::max(distance, 0.0f);
		float speed = distance * distance;
		speed = std::min(speed, 100.0f); // max speed = 100
		return speed;
	}

	void EditorCamera::OnUpdate(Timestep ts)
	{
		bool altPressed = Input::IsKeyPressed(KeyCode::LeftAlt);
		bool rightPressed = Input::IsMouseButtonPressed(MouseButton::Right);
		bool anyMousePressed = Input::IsMouseButtonPressed(MouseButton::Middle)
			|| Input::IsMouseButtonPressed(MouseButton::Left)
			|| rightPressed;

		if (altPressed && anyMousePressed)
		{
			m_IsFlyMode = false;
			const glm::vec2& mouse{ Input::GetMouseX(), Input::GetMouseY() };
			if (!m_IsDragging)
			{
				m_InitialMousePosition = mouse;
				m_IsDragging = true;
			}

			glm::vec2 delta = (mouse - m_InitialMousePosition) * 0.003f;
			m_InitialMousePosition = mouse;

			if (Input::IsMouseButtonPressed(MouseButton::Middle))
				MousePan(delta);
			else if (Input::IsMouseButtonPressed(MouseButton::Left)) {
				if (!m_RotationLocked)
					MouseRotate(delta);
			}
			else if (rightPressed)
				MouseZoom(delta.y);
		}
		else if (!altPressed && rightPressed)
		{
			if (!m_IsFlyMode)
			{
				m_IsFlyMode = true;
				m_IsDragging = false;
				Input::SetCursorMode(CursorMode::Locked);
			}

			glm::vec2 delta = Input::GetMouseDelta() * 0.003f;

			if (m_ProjectionType == ProjectionType::Perspective && !m_RotationLocked)
			{
				glm::vec3 currentPos = m_Position;
				m_Yaw += delta.x * RotationSpeed();
				m_Pitch = std::clamp(m_Pitch + delta.y * RotationSpeed(), -glm::radians(89.0f), glm::radians(89.0f));
				m_FocalPoint = currentPos + GetForwardDirection() * m_Distance;
			}
			else
			{
				MousePan(delta);
			}

			glm::vec3 forward = GetForwardDirection();
			glm::vec3 right = GetRightDirection();
			glm::vec3 up = { 0.0f, 1.0f, 0.0f };

			glm::vec3 moveDir = { 0.0f, 0.0f, 0.0f };
			if (m_ProjectionType == ProjectionType::Perspective)
			{
				if (Input::IsKeyPressed(KeyCode::W)) moveDir += forward;
				if (Input::IsKeyPressed(KeyCode::S)) moveDir -= forward;
				if (Input::IsKeyPressed(KeyCode::D)) moveDir += right;
				if (Input::IsKeyPressed(KeyCode::A)) moveDir -= right;
				if (Input::IsKeyPressed(KeyCode::E)) moveDir += up;
				if (Input::IsKeyPressed(KeyCode::Q)) moveDir -= up;
			}
			else
			{
				if (Input::IsKeyPressed(KeyCode::W)) moveDir += up;
				if (Input::IsKeyPressed(KeyCode::S)) moveDir -= up;
				if (Input::IsKeyPressed(KeyCode::D)) moveDir += right;
				if (Input::IsKeyPressed(KeyCode::A)) moveDir -= right;
			}

			float lenSq = glm::dot(moveDir, moveDir);
			if (lenSq > 1e-6f)
			{
				moveDir /= std::sqrt(lenSq);
				float speed = m_FlySpeed * (Input::IsKeyPressed(KeyCode::LeftShift) ? 2.5f : 1.0f);
				m_FocalPoint += moveDir * speed * (float)ts;
			}
		}
		else
		{
			m_IsDragging = false;
			if (m_IsFlyMode)
			{
				m_IsFlyMode = false;
				Input::SetCursorMode(CursorMode::Normal);
			}
		}

		UpdateView();
	}

	void EditorCamera::OnEvent(Event& e)
	{
		EventDispatcher dispatcher(e);
		dispatcher.Dispatch<MouseScrolledEvent>(R2D_BIND_EVENT_FN(EditorCamera::OnMouseScroll));
	}

	bool EditorCamera::OnMouseScroll(MouseScrolledEvent& e)
	{
		if (m_IsFlyMode)
		{
			m_FlySpeed = std::clamp(m_FlySpeed * (1.0f + e.GetYOffset() * 0.15f), 1.0f, 100.0f);
			return false;
		}

		float delta = e.GetYOffset() * 0.1f;
		MouseZoom(delta);
		UpdateView();
		return false;
	}

	void EditorCamera::MousePan(const glm::vec2& delta)
	{
		auto [xSpeed, ySpeed] = PanSpeed();
		m_FocalPoint += -GetRightDirection() * delta.x * xSpeed * m_Distance;
		m_FocalPoint += GetUpDirection() * delta.y * ySpeed * m_Distance;
	}

	void EditorCamera::MouseRotate(const glm::vec2& delta)
	{
		float yawSign = GetUpDirection().y < 0 ? -1.0f : 1.0f;
		m_Yaw += yawSign * delta.x * RotationSpeed();
		m_Pitch += delta.y * RotationSpeed();
	}

	void EditorCamera::MouseZoom(float delta)
	{
		if (m_ProjectionType == ProjectionType::Perspective)
		{
			m_Distance -= delta * ZoomSpeed();
			if (m_Distance < 1.0f)
			{
				m_FocalPoint += GetForwardDirection();
				m_Distance = 1.0f;
			}
		}
		else
		{
			m_OrthographicSize -= delta * ZoomSpeed() * 0.5f;
			m_OrthographicSize = std::max(m_OrthographicSize, 0.25f);
			UpdateProjection(); 
		}
	}

	glm::vec3 EditorCamera::GetUpDirection() const
	{
		return glm::rotate(GetOrientation(), glm::vec3(0.0f, 1.0f, 0.0f));
	}

	glm::vec3 EditorCamera::GetRightDirection() const
	{
		return glm::rotate(GetOrientation(), glm::vec3(1.0f, 0.0f, 0.0f));
	}

	glm::vec3 EditorCamera::GetForwardDirection() const
	{
		return glm::rotate(GetOrientation(), glm::vec3(0.0f, 0.0f, -1.0f));
	}

	glm::vec3 EditorCamera::CalculatePosition() const
	{
		return m_FocalPoint - GetForwardDirection() * m_Distance;
	}

	glm::quat EditorCamera::GetOrientation() const
	{
		return glm::quat(glm::vec3(-m_Pitch, -m_Yaw, 0.0f));
	}

	void EditorCamera::SetRotationLocked(bool locked)
	{
		m_RotationLocked = locked;

		if (m_RotationLocked)
		{
			m_Pitch = 0.0f;
			m_Yaw = 0.0f;
			UpdateView();
		}
	}

	void EditorCamera::ResetDrag()
	{
		m_IsDragging = false;
		if (m_IsFlyMode)
		{
			m_IsFlyMode = false;
			Input::SetCursorMode(CursorMode::Normal);
		}
	}

	void EditorCamera::Focus(const glm::vec3& targetPosition, float distance)
	{
		m_FocalPoint = targetPosition;
		if (m_ProjectionType == ProjectionType::Perspective)
			m_Distance = std::max(distance, 1.0f);
		UpdateView();
	}
}

