#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Camera.h"
#include "EditorCamera.h"

#include <glm/glm.hpp>

namespace Runic2D {

	class RUNIC_API Renderer3D
	{
	public:
		static void Init();
		static void Shutdown();

		static void BeginScene(const Camera& camera, const glm::mat4& transform);
		static void BeginScene(const EditorCamera& camera);
		static void BeginScene(const glm::mat4& viewProj);
		static void EndScene();

		static void DrawCube(const glm::mat4& transform, const glm::vec4& color = glm::vec4(1.0f), int entityID = -1);

		struct Statistics
		{
			uint32_t DrawCalls = 0;
			uint32_t MeshCount = 0;
			uint32_t VertexCount = 0;
			uint32_t IndexCount = 0;
		};

		static void ResetStats();
		static Statistics GetStats();
	};

}