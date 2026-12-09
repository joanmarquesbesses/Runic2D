#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Camera.h"
#include "EditorCamera.h"
#include "VertexArray.h"
#include "Texture.h"
#include "Material.h"
#include "Mesh.h"

#include <glm/glm.hpp>
#include <array>

namespace Runic2D {

	static constexpr uint32_t MAX_POINT_LIGHTS_3D = 16;

	struct PointLight3DData
	{
		glm::vec4 PositionRadius{ 0.0f }; // xyz = pos, w = radius
		glm::vec4 ColorIntensity{ 0.0f }; // rgb = color, w = intensity
		glm::vec4 Params{ 1.0f, 0.0f, 0.0f, 0.0f }; // x = falloff
	};

	struct SceneLightingData
	{
		glm::vec4 AmbientColorIntensity{ 0.15f, 0.17f, 0.22f, 1.0f };
		glm::vec4 DirLightDirection{ 0.0f, -1.0f, 0.0f, 0.0f }; // xyz = direcció, w = activa (1/0)
		glm::vec4 DirLightColorIntensity{ 1.0f, 0.98f, 0.95f, 0.0f };
		glm::mat4 LightSpaceMatrix{ 1.0f };
		glm::vec4 ShadowParams{ 0.0f, 0.005f, 0.0f, 0.0f }; // x = activa (1/0), y = bias
		int PointLightCount = 0;
		std::array<PointLight3DData, MAX_POINT_LIGHTS_3D> PointLights{};
	};

	struct InstanceData
	{
		glm::vec4 Col0{ 1.0f, 0.0f, 0.0f, 0.0f };
		glm::vec4 Col1{ 0.0f, 1.0f, 0.0f, 0.0f };
		glm::vec4 Col2{ 0.0f, 0.0f, 1.0f, 0.0f };
		glm::vec4 Col3{ 0.0f, 0.0f, 0.0f, 1.0f };
		glm::vec4 Color{ 1.0f };
		int EntityID = -1;

		static InstanceData FromMatrix(const glm::mat4& m, const glm::vec4& color, int entityID)
		{
			return { m[0], m[1], m[2], m[3], color, entityID };
		}
	};

	struct EnvironmentSettings;

	class RUNIC_API Renderer3D
	{
	public:
		static void Init();
		static void Shutdown();

		static void BeginScene(const Camera& camera, const glm::mat4& transform, const SceneLightingData& lighting = SceneLightingData());
		static void BeginScene(const EditorCamera& camera, const SceneLightingData& lighting = SceneLightingData());
		static void BeginScene(const glm::mat4& viewProj, const glm::vec3& cameraPos = glm::vec3(0.0f), const SceneLightingData& lighting = SceneLightingData());
		static void EndScene();

		static void BeginShadowPass(const glm::mat4& lightSpaceMatrix);
		static void EndShadowPass();
		static void DrawShadowCube(const glm::mat4& transform);
		static void DrawShadowMesh(const glm::mat4& transform, const Ref<Mesh>& mesh);

		static void DrawCube(const glm::mat4& transform, const glm::vec4& color = glm::vec4(1.0f), int entityID = -1);
		static void DrawCube(const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1);
		static void DrawSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1, uint32_t vertexCount = 0);
		static void DrawMesh(const glm::mat4& transform, const Ref<Mesh>& mesh, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1);

		static void DrawSkybox(const glm::mat4& skyboxViewProj, const EnvironmentSettings& env);
		static void BakeIBLMaps(
			const EnvironmentSettings& env,
			const glm::vec3& dirLightDir,
			const glm::vec3& dirLightColorIntensity,
			bool hasDirLight,
			const Ref<TextureCube>& outEnvCubemap,
			const Ref<TextureCube>& outIrradianceMap,
			const Ref<TextureCube>& outPrefilterMap);

		static void DrawSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, const Ref<Material>& material, uint32_t vertexCount = 0);
		static void DrawShadowSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, bool twoSided);

		static const Ref<VertexArray>& GetCubeVertexArray();
		static const Ref<VertexBuffer>& GetInstanceVertexBuffer();
		static const Ref<Texture2D>& GetWhiteTexture();
		static const Ref<Material>& GetDefaultMaterial();
		static const Ref<Texture2D>& GetBrdfLUT();
		static const Ref<TextureCube>& GetFallbackCubemap();

		struct Statistics
		{
			uint32_t DrawCalls = 0;
			uint32_t MeshCount = 0;
			uint32_t CulledCount = 0;
			uint32_t ShadowCulledCount = 0;
			uint32_t VertexCount = 0;
			uint32_t IndexCount = 0;
		};

		static void AddCulledCount(uint32_t count);
		static void AddShadowCulledCount(uint32_t count);

		static void ResetStats();
		static Statistics GetStats();
	};

}