#pragma once

#include "Runic2D/Systems/System.h"

#include <glm/glm.hpp>
#include <cstdint>
#include <utility>
#include <vector>

namespace Runic2D {

	struct NavMesh3DSettings
	{
		float AgentRadius = 0.40f;
		float AgentHeight = 1.80f;
		float MaxSlopeDeg = 48.0f;
		float MaxClimb = 0.40f;
		float CellSize = 0.20f;
		float CellHeight = 0.15f;
		bool AutoBakeOnPlay = true;
	};

	struct NavMeshDebugEdge
	{
		glm::vec3 A{ 0.0f };
		glm::vec3 B{ 0.0f };
		bool IsBoundary = false;
	};

	struct NavMesh3DData;

	class RUNIC_API NavMesh3DSystem : public System
	{
	public:
		NavMesh3DSystem();
		virtual ~NavMesh3DSystem() override;

		virtual void OnStart(Scene* scene) override;
		virtual void OnUpdate(Timestep ts, Scene* scene) override;

		bool Bake(Scene* scene);
		void Clear();
		bool IsBaked() const;

		bool CopyFrom(const NavMesh3DSystem& other);

		// Consultes thread-safe (prepares per a JobSystem)
		bool FindPath(
			const glm::vec3& startPos,
			const glm::vec3& endPos,
			std::vector<glm::vec3>& outPath,
			const glm::vec3& searchExtents = { 2.0f, 4.0f, 2.0f }
		) const;

		bool FindNearestPoint(
			const glm::vec3& pos,
			glm::vec3& outPoint,
			const glm::vec3& searchExtents = { 2.0f, 4.0f, 2.0f }
		) const;

		bool GetRandomPoint(glm::vec3& outPoint) const;
		bool Raycast(const glm::vec3& startPos, const glm::vec3& endPos, glm::vec3& outHitPos) const;

		NavMesh3DSettings& GetSettings() { return m_Settings; }
		const NavMesh3DSettings& GetSettings() const { return m_Settings; }

		uint32_t GetPolygonCount() const { return m_PolygonCount; }
		uint32_t GetVertexCount() const { return m_VertexCount; }
		float GetLastBakeTimeMs() const { return m_LastBakeTimeMs; }
		const std::vector<NavMeshDebugEdge>& GetDebugEdges() const { return m_DebugEdges; }

	private:
		void RebuildDebugEdges();

	private:
		Scope<NavMesh3DData> m_Data;
		NavMesh3DSettings m_Settings;

		uint32_t m_PolygonCount = 0;
		uint32_t m_VertexCount = 0;
		float m_LastBakeTimeMs = 0.0f;
		bool m_PendingAutoBake = false;

		std::vector<NavMeshDebugEdge> m_DebugEdges;
	};

}