#pragma once

#include "Runic2D/Core/Base/Core.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <box2d/types.h>

namespace Runic2D {

	struct RUNIC_API Rigidbody2DComponent
	{
		enum class BodyType { Static = 0, Dynamic, Kinematic };
		BodyType Type = BodyType::Static;
		bool FixedRotation = false;

		float GravityScale = 1.0f;

		b2BodyId RuntimeBody = b2_nullBodyId;

		glm::vec2 PreviousTranslation = { 0.0f, 0.0f };
		float PreviousRotation = 0.0f;
		bool InterpolationInitialized = false; // Prevents first-frame visual glitch

		Rigidbody2DComponent() = default;
		Rigidbody2DComponent(const Rigidbody2DComponent&) = default;
	};

	struct RUNIC_API BoxCollider2DComponent
	{
		glm::vec2 Offset = { 0.0f, 0.0f };
		glm::vec2 Size = { 1.0f, 1.0f };

		float Density = 1.0f;
		float Friction = 0.5f;
		float Restitution = 0.0f;
		float RestitutionThreshold = 0.5f;

		uint32_t CategoryBits = 0x0001;
		uint32_t MaskBits = 0xFFFFFFFF;
		int32_t GroupIndex = 0;

		bool IsSensor = false;
		bool EnableContactEvents = true;
		bool EnableSensorEvents = false;

		b2ShapeId RuntimeShape = b2_nullShapeId;

		BoxCollider2DComponent() = default;
		BoxCollider2DComponent(const BoxCollider2DComponent&) = default;
	};

	struct RUNIC_API CircleCollider2DComponent
	{
		glm::vec2 Offset = { 0.0f, 0.0f };
		float Radius = 0.5f;

		// TODO(Yan): move into physics material in the future maybe
		float Density = 1.0f;
		float Friction = 0.5f;
		float Restitution = 0.0f;
		float RestitutionThreshold = 0.5f;

		uint32_t CategoryBits = 0x0001;
		uint32_t MaskBits = 0xFFFFFFFF;
		int32_t GroupIndex = 0;

		bool IsSensor = false;
		bool EnableContactEvents = true;
		bool EnableSensorEvents = false;

		b2ShapeId RuntimeShape = b2_nullShapeId;

		CircleCollider2DComponent() = default;
		CircleCollider2DComponent(const CircleCollider2DComponent&) = default;
	};

	struct RUNIC_API PolygonCollider2DComponent
	{
		std::vector<glm::vec2> Vertices;
		glm::vec2 Offset = { 0.0f, 0.0f };

		float Density = 1.0f;
		float Friction = 0.5f;
		float Restitution = 0.0f;
		float RestitutionThreshold = 0.5f;

		uint32_t CategoryBits = 0x0001;
		uint32_t MaskBits = 0xFFFFFFFF;
		int32_t GroupIndex = 0;

		bool IsSensor = false;
		bool EnableContactEvents = true;
		bool EnableSensorEvents = false;

		b2ShapeId RuntimeShape = b2_nullShapeId;

		PolygonCollider2DComponent() = default;
		PolygonCollider2DComponent(const PolygonCollider2DComponent&) = default;
	};

	// =========================================================================
	// 3D Physics Components (Jolt Physics)
	// =========================================================================

	constexpr uint32_t INVALID_BODY_3D_ID = 0xFFFFFFFFu;

	struct RUNIC_API Rigidbody3DComponent
	{
		enum class BodyType { Static = 0, Dynamic, Kinematic };
		BodyType Type = BodyType::Static;

		float Mass = 1.0f;
		float LinearDamping = 0.05f;
		float AngularDamping = 0.05f;
		float GravityFactor = 1.0f;

		bool LockPositionX = false;
		bool LockPositionY = false;
		bool LockPositionZ = false;
		bool LockRotationX = false;
		bool LockRotationY = false;
		bool LockRotationZ = false;

		bool AllowSleeping = true;
		bool IsContinuous = false; // LinearCast CCD per projectils ràpids

		uint32_t CategoryBits = 0x0001;
		uint32_t MaskBits = 0xFFFFFFFFu;

		bool EnableContactEvents = true;
		bool EnableSensorEvents = true;

		// Estat de runtime (no serialitzat)
		uint32_t RuntimeBodyID = INVALID_BODY_3D_ID;
		glm::vec3 PreviousTranslation = { 0.0f, 0.0f, 0.0f };
		glm::quat PreviousRotation = { 1.0f, 0.0f, 0.0f, 0.0f };
		bool InterpolationInitialized = false;

		Rigidbody3DComponent() = default;
		Rigidbody3DComponent(const Rigidbody3DComponent&) = default;
	};

	struct RUNIC_API BoxCollider3DComponent
	{
		glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
		glm::vec3 Size = { 1.0f, 1.0f, 1.0f };

		float Friction = 0.5f;
		float Restitution = 0.0f;
		bool IsTrigger = false;

		BoxCollider3DComponent() = default;
		BoxCollider3DComponent(const BoxCollider3DComponent&) = default;
	};

	struct RUNIC_API SphereCollider3DComponent
	{
		glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
		float Radius = 0.5f;

		float Friction = 0.5f;
		float Restitution = 0.0f;
		bool IsTrigger = false;

		SphereCollider3DComponent() = default;
		SphereCollider3DComponent(const SphereCollider3DComponent&) = default;
	};

	struct RUNIC_API CapsuleCollider3DComponent
	{
		glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
		float Radius = 0.5f;
		float Height = 2.0f; // Alçada total incloent les semiesferes

		float Friction = 0.5f;
		float Restitution = 0.0f;
		bool IsTrigger = false;

		CapsuleCollider3DComponent() = default;
		CapsuleCollider3DComponent(const CapsuleCollider3DComponent&) = default;
	};
}
