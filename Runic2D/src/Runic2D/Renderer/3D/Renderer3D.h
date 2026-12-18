#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Renderer/Camera/Camera.h"
#include "Runic2D/Renderer/Camera/EditorCamera.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/Core/Texture.h"
#include "Runic2D/Renderer/3D/Material.h"
#include "Runic2D/Renderer/3D/Mesh.h"

#include <glm/glm.hpp>
#include <array>

namespace Runic2D {

	static constexpr uint32_t MAX_POINT_LIGHTS_3D = 16;
	static constexpr uint32_t MAX_CLUSTER_POINT_LIGHTS = 1024;
	static constexpr uint32_t CLUSTER_GRID_X = 16;
	static constexpr uint32_t CLUSTER_GRID_Y = 9;
	static constexpr uint32_t CLUSTER_GRID_Z = 24;
	static constexpr uint32_t CLUSTER_COUNT = CLUSTER_GRID_X * CLUSTER_GRID_Y * CLUSTER_GRID_Z;
	static constexpr uint32_t MAX_LIGHTS_PER_CLUSTER = 128;
	static constexpr uint32_t MAX_TOTAL_BONE_MATRICES = 16384;
	static constexpr uint32_t SHADOW_CASCADE_COUNT = 4;
	static constexpr uint32_t SHADOW_MAP_RESOLUTION = 2048;
	static constexpr uint32_t MAX_SPOT_SHADOWS = 4;
	static constexpr uint32_t SPOT_SHADOW_MAP_RESOLUTION = 1024;
	static constexpr uint32_t MAX_POINT_SHADOWS = 4;
	static constexpr uint32_t POINT_SHADOW_MAP_RESOLUTION = 512;

	struct PointLight3DData
	{
		glm::vec4 PositionRadius{ 0.0f };    // xyz = pos, w = radius/range
		glm::vec4 ColorIntensity{ 0.0f };    // rgb = color, w = intensity
		glm::vec4 Params{ 1.0f, 0.0f, 0.0f, -1.0f }; // x = falloff, y = isSpot (0/1), z = outerCos, w = spotShadowSlot (-1 = none, 0..3)
		glm::vec4 DirectionInner{ 0.0f, -1.0f, 0.0f, 1.0f }; // xyz = worldDir, w = innerCos
		glm::vec4 VolumetricParams{ 1.0f, 0.0f, 0.0f, 0.0f }; // x = volumetricIntensity
	};

	struct SceneLightingData
	{
		glm::vec4 AmbientColorIntensity{ 0.15f, 0.17f, 0.22f, 1.0f };
		glm::vec4 DirLightDirection{ 0.0f, -1.0f, 0.0f, 0.0f }; // xyz = direcció, w = activa (1/0)
		glm::vec4 DirLightColorIntensity{ 1.0f, 0.98f, 0.95f, 0.0f };
		std::array<glm::mat4, SHADOW_CASCADE_COUNT> LightSpaceMatrices{
			glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f)
		};
		glm::vec4 CascadePlaneDistances{ 10.0f, 25.0f, 50.0f, 100.0f };
		glm::vec4 CascadeBiasScales{ 1.0f, 1.0f, 1.0f, 1.0f };
		glm::vec4 ShadowParams{ 0.0f, 0.005f, 0.0f, 0.0f }; // x = activa (1/0), y = bias, z = IBL actiu, w = IBL intensity
		std::array<glm::mat4, MAX_SPOT_SHADOWS> SpotLightSpaceMatrices{
			glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f)
		};
		std::array<glm::vec4, MAX_SPOT_SHADOWS> SpotShadowParams{
			glm::vec4(0.0f), glm::vec4(0.0f), glm::vec4(0.0f), glm::vec4(0.0f)
		}; // x = activa (1/0), y = bias, z = range, w = strength (0..1)
		uint32_t ActiveSpotShadowCount = 0;
		std::array<glm::vec4, MAX_POINT_SHADOWS> PointShadowParams{
			glm::vec4(0.0f), glm::vec4(0.0f), glm::vec4(0.0f), glm::vec4(0.0f)
		}; // x = activa (1/0), y = bias, z = radius/farPlane, w = strength (0..1)
		uint32_t ActivePointShadowCount = 0;
		glm::vec4 SSAOParams{ 0.0f, 0.35f, 0.0f, 0.0f }; // x = active (1/0), y = directLightInfluence
		glm::vec4 ContactShadowParams{ 0.0f, 0.35f, 0.08f, 0.85f }; // x = enabled, y = length, z = thickness, w = intensity
		int ContactShadowSteps = 10;
		glm::mat4 InvProjection{ 1.0f };
		int PointLightCount = 0; // Total de llums puntuals + focus al cluster buffer
		uint32_t DirectionalLightStatsCount = 0;
		uint32_t PointLightStatsCount = 0;
		uint32_t SpotLightStatsCount = 0;
		bool ClusteredEnabled = true;
	};

	struct InstanceData
	{
		glm::vec4 Col0{ 1.0f, 0.0f, 0.0f, 0.0f };
		glm::vec4 Col1{ 0.0f, 1.0f, 0.0f, 0.0f };
		glm::vec4 Col2{ 0.0f, 0.0f, 1.0f, 0.0f };
		glm::vec4 Col3{ 0.0f, 0.0f, 0.0f, 1.0f };
		glm::vec4 Color{ 1.0f };
		int EntityID = -1;
		int BoneOffset = -1;

		static InstanceData FromMatrix(const glm::mat4& m, const glm::vec4& color, int entityID, int boneOffset = -1)
		{
			return { m[0], m[1], m[2], m[3], color, entityID, boneOffset };
		}
	};

	struct EnvironmentSettings;
	class SceneRenderer;

	class RUNIC_API Renderer3D
	{
	public:
		static void Init();
		static void Shutdown();

		static void BeginScene(const Camera& camera, const glm::mat4& transform, const SceneLightingData& lighting = SceneLightingData());
		static void BeginScene(const EditorCamera& camera, const SceneLightingData& lighting = SceneLightingData());
		static void BeginScene(const glm::mat4& viewProj, const glm::vec3& cameraPos = glm::vec3(0.0f), const SceneLightingData& lighting = SceneLightingData());
		static void BeginScene(const glm::mat4& viewProj, const glm::mat4& viewMatrix, const glm::vec3& cameraPos, const SceneLightingData& lighting, 
			const glm::vec4& clusterParams, bool isOrtho);
		static void EndScene();

		static void BeginShadowPass();
		static void BeginShadowPass(const glm::mat4& lightSpaceMatrix);
		static void BeginPointShadowPass(const glm::vec3& lightPos, float farPlane);
		static void SetShadowCascadeMatrix(const glm::mat4& lightSpaceMatrix);
		static void EndShadowPass();
		static void DrawShadowCube(const glm::mat4& transform);
		static void DrawShadowSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, bool twoSided, int boneOffset = -1,
			const Ref<Texture2D>& alphaMap = nullptr, float alphaCutoff = 0.0f, float albedoAlpha = 1.0f);

		static void BeginDepthPrepass();
		static void EndDepthPrepass();
		static void DrawDepthSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, bool twoSided, int boneOffset = -1);
		static void DrawDepthSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, bool twoSided);

		static void DrawCube(const glm::mat4& transform, const glm::vec4& color = glm::vec4(1.0f), int entityID = -1);
		static void DrawCube(const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1);
		static void DrawSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1, uint32_t vertexCount = 0, int boneOffset = -1);
		static void DrawMesh(const glm::mat4& transform, const Ref<Mesh>& mesh, const glm::vec4& tintColor = glm::vec4(1.0f), int entityID = -1);

		static void UploadBoneMatrices(const std::vector<glm::mat4>& boneMatrices);

		static void DrawSkybox(const glm::mat4& skyboxViewProj, const EnvironmentSettings& env);
		static void BakeIBLMaps(
			const EnvironmentSettings& env,
			const glm::vec3& dirLightDir,
			const glm::vec3& dirLightColorIntensity,
			bool hasDirLight,
			const Ref<TextureCube>& outEnvCubemap,
			const Ref<TextureCube>& outIrradianceMap,
			const Ref<TextureCube>& outPrefilterMap);

		static void RenderVolumetricLights(SceneRenderer& sceneRenderer, const glm::mat4& viewMatrix, const glm::mat4& projMatrix);
		static void RenderSSAO(SceneRenderer& sceneRenderer, const glm::mat4& projMatrix);

		static void BuildClusterGrid(const glm::mat4& inverseProjection, float viewNearZ, float viewFarZ, bool isOrtho);
		static void CullClusterLights(const glm::mat4& viewMatrix, uint32_t pointLightCount);

		static void DrawSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, const Ref<Material>& material, uint32_t vertexCount = 0);
		static void DrawShadowSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, bool twoSided,
			const Ref<Texture2D>& alphaMap = nullptr, float alphaCutoff = 0.0f, float albedoAlpha = 1.0f);

		static const Ref<VertexArray>& GetCubeVertexArray();
		static const Ref<VertexBuffer>& GetInstanceVertexBuffer();
		static const Ref<Texture2D>& GetWhiteTexture();
		static const Ref<Material>& GetDefaultMaterial();
		static const Ref<Texture2D>& GetBrdfLUT();
		static const Ref<TextureCube>& GetFallbackCubemap();

		struct Statistics
		{
			uint32_t DrawCalls = 0;
			uint32_t InstancedDrawCalls = 0;
			uint32_t DepthPrepassDrawCalls = 0;
			uint32_t ShadowDrawCalls = 0;
			uint32_t MeshCount = 0;
			uint32_t CulledCount = 0;
			uint32_t ShadowCulledCount = 0;
			uint32_t VertexCount = 0;
			uint32_t IndexCount = 0;
			uint32_t DirectionalLightCount = 0;
			uint32_t PointLightCount = 0;
			uint32_t SpotLightCount = 0;
			uint32_t SpotShadowCount = 0;
			uint32_t PointShadowCount = 0;
			bool HasDirectionalShadow = false;
		};

		static void AddCulledCount(uint32_t count);
		static void AddShadowCulledCount(uint32_t count);

		static void ResetStats();
		static Statistics GetStats();
	};

}