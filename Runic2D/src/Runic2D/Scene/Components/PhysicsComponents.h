#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Renderer/3D/Mesh.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Runic2D {

	struct RUNIC_API Rigidbody2DComponent
	{
		enum class BodyType { Static = 0, Dynamic, Kinematic };
		BodyType Type = BodyType::Static;
		bool FixedRotation = false;

		float GravityScale = 1.0f;

		uint64_t RuntimeBodyID = 0;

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

		uint64_t RuntimeShapeID = 0;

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

		uint64_t RuntimeShapeID = 0;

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

		uint64_t RuntimeShapeID = 0;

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

	struct RUNIC_API MeshCollider3DComponent
	{
		AssetHandle MeshHandle = 0; // 0 = fa servir el MeshComponent de la mateixa entitat
		Ref<Mesh> MeshAsset = nullptr;

		glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
		bool Convex = false; // false = MeshShape (només Static), true = ConvexHull (Static/Dynamic/Kinematic)
		int SubmeshIndex = -1; // -1 = tots els submeshes no-skinned

		float Friction = 0.5f;
		float Restitution = 0.0f;
		bool IsTrigger = false;

		std::vector<glm::vec3> DebugHullEdges;
		const Mesh* DebugHullSourceMesh = nullptr;
		int DebugHullSubmeshIndex = -2;

		MeshCollider3DComponent() = default;
		MeshCollider3DComponent(const MeshCollider3DComponent&) = default;
	};

	struct RUNIC_API CharacterController3DComponent
	{
		glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
		float Radius = 0.4f;
		float Height = 1.8f; // Alçada total incloent les semiesferes

		float MaxSlopeAngle = 50.0f;  // Graus màxims de pendent caminable
		float StepUpHeight = 0.4f;    // Alçada màxima d'esglaó per WalkStairs
		float StepDownHeight = 0.5f;  // Distància de StickToFloor en baixar escales/rampes
		float GravityFactor = 1.0f;
		float Mass = 70.0f;
		float MaxStrength = 100.0f;   // Força màxima per empènyer cossos dinàmics

		uint32_t CategoryBits = 0x0001;
		uint32_t MaskBits = 0xFFFFFFFFu;

		bool EnableContactEvents = false;
		bool EnableSensorEvents = true;

		// Estat de runtime (no serialitzat)
		uint32_t RuntimeCharacterID = INVALID_BODY_3D_ID;
		bool IsGrounded = false;
		glm::vec3 GroundNormal = { 0.0f, 1.0f, 0.0f };
		glm::vec3 LinearVelocity = { 0.0f, 0.0f, 0.0f };
		glm::vec3 PreviousTranslation = { 0.0f, 0.0f, 0.0f };
		bool InterpolationInitialized = false;

		CharacterController3DComponent() = default;
		CharacterController3DComponent(const CharacterController3DComponent&) = default;
	};
}
