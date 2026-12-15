#pragma once

#include "Runic2D/Renderer/Camera/Camera.h"
#include "Runic2D/Core/Base/Timestep.h"
#include "Runic2D/Events/Event.h"
#include "Runic2D/Events/MouseEvent.h"

#include <glm/glm.hpp>

namespace Runic2D {

	class RUNIC_API EditorCamera : public Camera
	{
	public:
		enum class ProjectionType { Perspective = 0, Orthographic = 1 };
	public:
		EditorCamera() = default;
		EditorCamera(float fov, float aspectRatio, float nearClip, float farClip);

		void OnUpdate(Timestep ts);
		void OnEvent(Event& e);

		inline float GetDistance() const { return m_Distance; }
		inline void SetDistance(float distance) { m_Distance = distance; }

		inline float GetFOV() const { return m_FOV; }
		inline void SetFOV(float fov) { m_FOV = fov; UpdateProjection(); }

		inline float GetNearClip() const { return m_NearClip; }
		inline float GetFarClip() const { return m_FarClip; }

		inline void SetNearClip(float nearClip) { m_NearClip = nearClip; UpdateProjection(); }
		inline void SetFarClip(float farClip) { m_FarClip = farClip; UpdateProjection(); }

		inline float GetOrthographicSize() const { return m_OrthographicSize; }
		inline void SetOrthographicSize(float size) { m_OrthographicSize = size; UpdateProjection(); }
		inline float GetOrthographicNearClip() const { return m_OrthographicNear; }
		inline void SetOrthographicNearClip(float nearClip) { m_OrthographicNear = nearClip; UpdateProjection(); }
		inline float GetOrthographicFarClip() const { return m_OrthographicFar; }
		inline void SetOrthographicFarClip(float farClip) { m_OrthographicFar = farClip; UpdateProjection(); }

		inline void SetViewportSize(float width, float height) { m_ViewportWidth = width; m_ViewportHeight = height; UpdateProjection(); }

		const glm::mat4& GetViewMatrix() const { return m_ViewMatrix; }
		glm::mat4 GetViewProjection() const { return m_Projection * m_ViewMatrix; }

		glm::vec3 GetUpDirection() const;
		glm::vec3 GetRightDirection() const;
		glm::vec3 GetForwardDirection() const;
		const glm::vec3& GetPosition() const { return m_Position; }
		const glm::vec3& GetFocalPoint() const { return m_FocalPoint; }
		glm::quat GetOrientation() const;

		float GetPitch() const { return m_Pitch; }
		float GetYaw() const { return m_Yaw; }

		void SetRotationLocked(bool locked);
		bool IsRotationLocked() const { return m_RotationLocked; }

		void ResetDrag();
		void Focus(const glm::vec3& targetPosition, float distance = 6.0f);
		bool IsFlyMode() const { return m_IsFlyMode; }

		ProjectionType GetProjectionType() const { return m_ProjectionType; }
		void SetProjectionType(ProjectionType type);
	private:
		void UpdateProjection();
		void UpdateView();

		bool OnMouseScroll(MouseScrolledEvent& e);

		void MousePan(const glm::vec2& delta);
		void MouseRotate(const glm::vec2& delta);
		void MouseZoom(float delta);

		glm::vec3 CalculatePosition() const;

		std::pair<float, float> PanSpeed() const;
		float RotationSpeed() const;
		float ZoomSpeed() const;
	private:
		ProjectionType m_ProjectionType = ProjectionType::Perspective;

		float m_FOV = 45.0f, m_AspectRatio = 1.778f, m_NearClip = 0.1f, m_FarClip = 1000.0f;

		float m_OrthographicSize = 10.0f;
		float m_OrthographicNear = -1.0f, m_OrthographicFar = 10000.0f;

		glm::mat4 m_ViewMatrix;
		glm::vec3 m_Position = { 0.0f, 0.0f, 0.0f };
		glm::vec3 m_FocalPoint = { 0.0f, 0.0f, 0.0f };

		glm::vec2 m_InitialMousePosition = { 0.0f, 0.0f };

		float m_Distance = 10.0f;
		float m_Pitch = 0.0f, m_Yaw = 0.0f;

		bool m_IsDragging = false;
		bool m_IsFlyMode = false;
		float m_FlySpeed = 8.0f;

		float m_ViewportWidth = 1280, m_ViewportHeight = 720;

		bool m_RotationLocked = false;
	};

}


