#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Camera.h"
#include "EditorCamera.h"
#include "VertexArray.h"
#include "Texture.h"
#include "Mesh.h"
#include "Material.h"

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
		static void DrawCube(const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1);
		static void DrawSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1, uint32_t vertexCount = 0);
		static void DrawMesh(const glm::mat4& transform, const Ref<Mesh>& mesh, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1);

		static const Ref<Texture2D>& GetWhiteTexture();
		static const Ref<Material>& GetDefaultMaterial();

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