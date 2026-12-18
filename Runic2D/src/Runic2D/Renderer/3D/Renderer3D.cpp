#include "R2Dpch.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"

#include "Runic2D/Renderer/Core/FrameBuffer.h"
#include "Runic2D/Renderer/Core/StorageBuffer.h"
#include "Runic2D/Renderer/Core/Shader.h"
#include "Runic2D/Renderer/Core/UniformBuffer.h"
#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"

#include "Runic2D/Assets/ResourceManager.h"

#include <glm/gtc/matrix_transform.hpp>

namespace Runic2D {

	struct CubeVertex
	{
		glm::vec3 Position;
		glm::vec3 Normal;
		glm::vec2 TexCoord;
		glm::vec4 Tangent;
		glm::ivec4 BoneIDs{ -1, -1, -1, -1 };
		glm::vec4 BoneWeights{ 0.0f };
	};

	struct Renderer3DData
	{
		Ref<VertexArray> CubeVertexArray;
		Ref<Shader> BasicShader;
		
		Ref<Shader> ShadowShader;
		Ref<Shader> PointShadowShader;
		Ref<Shader> ActiveShadowShader;
		
		Ref<Texture2D> WhiteTexture;
		Ref<Material> DefaultMaterial;
		
		Ref<Shader> SkyboxShader;
		Ref<VertexArray> FullscreenQuadVAO;
		Ref<Shader> IBLSkyToCubeShader;
		Ref<Shader> IBLIrradianceShader;
		Ref<Shader> IBLPrefilterShader;
		Ref<Shader> IBLBrdfShader;
		Ref<FrameBuffer> IBLCaptureFBO;
		Ref<Texture2D> BrdfLUT;
		Ref<TextureCube> FallbackCubemap;
		Ref<StorageBuffer> BoneMatricesBuffer;

		Ref<Shader> DepthPrepassShader;
		Ref<Shader> VolumetricShader;
		Ref<Shader> VolumetricBlurShader;
		Ref<Shader> SSAOShader;

		Ref<Shader> ClusterBuildGridShader;
		Ref<Shader> ClusterCullLightsShader;

		struct CameraData
		{
			glm::mat4 ViewProjection;
			glm::mat4 ViewMatrix;
			glm::vec4 CameraPosition;
			glm::vec4 ClusterParams;    // x = viewNearZ, y = viewFarZ, z = width, w = height
			glm::ivec4 ClusterGridInfo; // xyz = gridSize, w = isOrtho
		};
		CameraData CameraBuffer;
		Ref<UniformBuffer> CameraUniformBuffer;

		struct LightsUBOData
		{
			glm::vec4 AmbientColorIntensity;
			glm::vec4 DirLightDirection;
			glm::vec4 DirLightColorIntensity;
			glm::mat4 LightSpaceMatrices[SHADOW_CASCADE_COUNT];
			glm::vec4 CascadePlaneDistances;
			glm::vec4 CascadeBiasScales;
			glm::vec4 ShadowParams;
			glm::ivec4 Counts; // x = PointLightCount, y = ClusteredEnabled, z = ActiveSpotShadowCount, w = ActivePointShadowCount
			glm::mat4 SpotLightSpaceMatrices[MAX_SPOT_SHADOWS];
			glm::vec4 SpotShadowParams[MAX_SPOT_SHADOWS];
			glm::vec4 PointShadowParams[MAX_POINT_SHADOWS];
		};
		LightsUBOData LightsBuffer;
		Ref<UniformBuffer> LightsUniformBuffer;

		static constexpr uint32_t MaxInstancesPerBatch = 4096;
		Ref<VertexBuffer> InstanceVertexBuffer;

		Renderer3D::Statistics Stats;
	};

	static Renderer3DData s_Data;

	void Renderer3D::Init()
	{
		R2D_PROFILE_FUNCTION();

		// Cub unitari [-0.5, 0.5] amb 24 v�rtexs (4 per cara), normals, UVs i tangents
		CubeVertex cubeVertices[24] = {
			// Front (+Z)
			{ { -0.5f, -0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 0.0f, 0.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ {  0.5f, -0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 1.0f, 0.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 1.0f, 1.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ { -0.5f,  0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 0.0f, 1.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },

			// Back (-Z)
			{ {  0.5f, -0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 0.0f, 0.0f }, { -1.0f,  0.0f,  0.0f, 1.0f } },
			{ { -0.5f, -0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 1.0f, 0.0f }, { -1.0f,  0.0f,  0.0f, 1.0f } },
			{ { -0.5f,  0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f,  0.0f,  0.0f, 1.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 0.0f, 1.0f }, { -1.0f,  0.0f,  0.0f, 1.0f } },

			// Right (+X)
			{ {  0.5f, -0.5f,  0.5f }, {  1.0f,  0.0f,  0.0f }, { 0.0f, 0.0f }, {  0.0f,  0.0f, -1.0f, 1.0f } },
			{ {  0.5f, -0.5f, -0.5f }, {  1.0f,  0.0f,  0.0f }, { 1.0f, 0.0f }, {  0.0f,  0.0f, -1.0f, 1.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  1.0f,  0.0f,  0.0f }, { 1.0f, 1.0f }, {  0.0f,  0.0f, -1.0f, 1.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  1.0f,  0.0f,  0.0f }, { 0.0f, 1.0f }, {  0.0f,  0.0f, -1.0f, 1.0f } },

			// Left (-X)
			{ { -0.5f, -0.5f, -0.5f }, { -1.0f,  0.0f,  0.0f }, { 0.0f, 0.0f }, {  0.0f,  0.0f,  1.0f, 1.0f } },
			{ { -0.5f, -0.5f,  0.5f }, { -1.0f,  0.0f,  0.0f }, { 1.0f, 0.0f }, {  0.0f,  0.0f,  1.0f, 1.0f } },
			{ { -0.5f,  0.5f,  0.5f }, { -1.0f,  0.0f,  0.0f }, { 1.0f, 1.0f }, {  0.0f,  0.0f,  1.0f, 1.0f } },
			{ { -0.5f,  0.5f, -0.5f }, { -1.0f,  0.0f,  0.0f }, { 0.0f, 1.0f }, {  0.0f,  0.0f,  1.0f, 1.0f } },

			// Top (+Y)
			{ { -0.5f,  0.5f,  0.5f }, {  0.0f,  1.0f,  0.0f }, { 0.0f, 0.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  0.0f,  1.0f,  0.0f }, { 1.0f, 0.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  0.0f,  1.0f,  0.0f }, { 1.0f, 1.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ { -0.5f,  0.5f, -0.5f }, {  0.0f,  1.0f,  0.0f }, { 0.0f, 1.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },

			// Bottom (-Y)
			{ { -0.5f, -0.5f, -0.5f }, {  0.0f, -1.0f,  0.0f }, { 0.0f, 0.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ {  0.5f, -0.5f, -0.5f }, {  0.0f, -1.0f,  0.0f }, { 1.0f, 0.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ {  0.5f, -0.5f,  0.5f }, {  0.0f, -1.0f,  0.0f }, { 1.0f, 1.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } },
			{ { -0.5f, -0.5f,  0.5f }, {  0.0f, -1.0f,  0.0f }, { 0.0f, 1.0f }, {  1.0f,  0.0f,  0.0f, 1.0f } }
		};

		uint32_t cubeIndices[36] = {
			 0,  1,  2,  2,  3,  0, // Front
			 4,  5,  6,  6,  7,  4, // Back
			 8,  9, 10, 10, 11,  8, // Right
			12, 13, 14, 14, 15, 12, // Left
			16, 17, 18, 18, 19, 16, // Top
			20, 21, 22, 22, 23, 20  // Bottom
		};

		s_Data.CubeVertexArray = VertexArray::Create();
		Ref<VertexBuffer> cubeVB = VertexBuffer::Create(cubeVertices, sizeof(cubeVertices));
		cubeVB->SetLayout({
			{ ShaderDataType::Float3, "a_Position"    },
			{ ShaderDataType::Float3, "a_Normal"      },
			{ ShaderDataType::Float2, "a_TexCoord"    },
			{ ShaderDataType::Float4, "a_Tangent"     },
			{ ShaderDataType::Int4,   "a_BoneIDs"     },
			{ ShaderDataType::Float4, "a_BoneWeights" }
			});
		s_Data.CubeVertexArray->AddVertexBuffer(cubeVB);

		Ref<IndexBuffer> cubeIB = IndexBuffer::Create(cubeIndices, 36);
		s_Data.CubeVertexArray->SetIndexBuffer(cubeIB);

		s_Data.InstanceVertexBuffer = VertexBuffer::Create(Renderer3DData::MaxInstancesPerBatch * sizeof(InstanceData));
		s_Data.InstanceVertexBuffer->SetLayout({
			{ ShaderDataType::Float4, "a_InstanceCol0",       false, 1 },
			{ ShaderDataType::Float4, "a_InstanceCol1",       false, 1 },
			{ ShaderDataType::Float4, "a_InstanceCol2",       false, 1 },
			{ ShaderDataType::Float4, "a_InstanceCol3",       false, 1 },
			{ ShaderDataType::Float4, "a_InstanceColor",      false, 1 },
			{ ShaderDataType::Int,    "a_InstanceEntityID",   false, 1 },
			{ ShaderDataType::Int,    "a_InstanceBoneOffset", false, 1 }
		});
		s_Data.CubeVertexArray->AddVertexBuffer(s_Data.InstanceVertexBuffer);

		s_Data.WhiteTexture = Texture2D::Create(TextureSpecification());
		uint32_t whiteTextureData = 0xffffffff;
		s_Data.WhiteTexture->SetData(&whiteTextureData, sizeof(uint32_t));

		s_Data.DefaultMaterial = CreateRef<Material>("Default Material");

		s_Data.BasicShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Basic.glsl");
		s_Data.BasicShader->Bind();
		s_Data.BasicShader->SetInt("u_AlbedoMap", 0);
		s_Data.BasicShader->SetInt("u_NormalMap", 1);
		s_Data.BasicShader->SetInt("u_EmissiveMap", 2);
		s_Data.BasicShader->SetInt("u_MetallicRoughnessMap", 3);
		s_Data.BasicShader->SetInt("u_ShadowMap", 4);
		s_Data.BasicShader->SetInt("u_IrradianceMap", 5);
		s_Data.BasicShader->SetInt("u_PrefilterMap", 6);
		s_Data.BasicShader->SetInt("u_BrdfLUT", 7);
		s_Data.BasicShader->SetInt("u_SpotShadowMap", 8);
		s_Data.BasicShader->SetInt("u_PointShadowMaps", 9);
		s_Data.BasicShader->SetInt("u_SSAOMap", 10);
		s_Data.BasicShader->SetInt("u_ContactDepthMap", 11);

		s_Data.ShadowShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Shadow.glsl");

		s_Data.DepthPrepassShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_DepthPrepass.glsl");

		s_Data.ClusterBuildGridShader = ResourceManager::Get<Shader>("Resources/Shaders/Cluster_BuildGrid.glsl");
		s_Data.ClusterCullLightsShader = ResourceManager::Get<Shader>("Resources/Shaders/Cluster_CullLights.glsl");

		s_Data.SkyboxShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Skybox.glsl");
		s_Data.SkyboxShader->Bind();
		s_Data.SkyboxShader->SetInt("u_EquirectangularMap", 0);

		// Quad per generar la BRDF LUT
		s_Data.FullscreenQuadVAO = VertexArray::Create();
		float quadVertices[] = {
			-1.0f, -1.0f,  0.0f, 0.0f,
			 1.0f, -1.0f,  1.0f, 0.0f,
			 1.0f,  1.0f,  1.0f, 1.0f,
			-1.0f,  1.0f,  0.0f, 1.0f
		};
		Ref<VertexBuffer> quadVB = VertexBuffer::Create(quadVertices, sizeof(quadVertices));
		quadVB->SetLayout({
			{ ShaderDataType::Float2, "a_Position" },
			{ ShaderDataType::Float2, "a_TexCoord" }
			});
		s_Data.FullscreenQuadVAO->AddVertexBuffer(quadVB);
		uint32_t quadIndices[] = { 0, 1, 2, 2, 3, 0 };
		s_Data.FullscreenQuadVAO->SetIndexBuffer(IndexBuffer::Create(quadIndices, 6));

		s_Data.IBLSkyToCubeShader = ResourceManager::Get<Shader>("Resources/Shaders/IBL_SkyToCubemap.glsl");
		s_Data.IBLIrradianceShader = ResourceManager::Get<Shader>("Resources/Shaders/IBL_Irradiance.glsl");
		s_Data.IBLPrefilterShader = ResourceManager::Get<Shader>("Resources/Shaders/IBL_Prefilter.glsl");
		s_Data.IBLBrdfShader = ResourceManager::Get<Shader>("Resources/Shaders/IBL_BRDF.glsl");

		FrameBufferSpecification captureSpec;
		captureSpec.Width = 1;
		captureSpec.Height = 1;
		captureSpec.Attachments = { FramebufferTextureFormat::RGBA16F };
		s_Data.IBLCaptureFBO = FrameBuffer::Create(captureSpec);

		TextureSpecification cubeFallbackSpec;
		cubeFallbackSpec.Width = 1;
		cubeFallbackSpec.Height = 1;
		cubeFallbackSpec.Format = ImageFormat::RGBA16F;
		cubeFallbackSpec.Filter = TextureFilter::Linear;
		cubeFallbackSpec.Wrap = TextureWrap::ClampToEdge;
		cubeFallbackSpec.GenerateMips = false;
		s_Data.FallbackCubemap = TextureCube::Create(cubeFallbackSpec);

		TextureSpecification brdfSpec;
		brdfSpec.Width = 512;
		brdfSpec.Height = 512;
		brdfSpec.Format = ImageFormat::RG16F;
		brdfSpec.Filter = TextureFilter::Linear;
		brdfSpec.Wrap = TextureWrap::ClampToEdge;
		brdfSpec.GenerateMips = false;
		s_Data.BrdfLUT = Texture2D::Create(brdfSpec);

		int prevFBO = RenderCommand::GetBoundFramebuffer();
		RenderCommand::SetDepthTest(false);
		RenderCommand::SetDepthMask(false);
		RenderCommand::SetCullMode(CullMode::None);
		RenderCommand::SetBlendMode(BlendMode::Alpha);

		// Netegem el FallbackCubemap a negre (0,0,0,1)
		RenderCommand::SetViewport(0, 0, 1, 1);
		RenderCommand::SetClearColor({ 0.0f, 0.0f, 0.0f, 1.0f });
		for (uint32_t face = 0; face < 6; ++face)
		{
			s_Data.IBLCaptureFBO->AttachColorTextureCubeFace(s_Data.FallbackCubemap, face, 0);
			RenderCommand::Clear();
		}

		// Generem la BRDF LUT (512x512) un sol cop
		s_Data.IBLCaptureFBO->AttachColorTexture2D(s_Data.BrdfLUT, 0);
		RenderCommand::SetViewport(0, 0, 512, 512);
		RenderCommand::Clear();
		s_Data.IBLBrdfShader->Bind();
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		RenderCommand::BindFramebuffer(prevFBO);
		RenderCommand::SetDepthMask(true);
		RenderCommand::SetDepthTest(true);

		s_Data.BoneMatricesBuffer = StorageBuffer::Create(MAX_TOTAL_BONE_MATRICES * (uint32_t)sizeof(glm::mat4), 9);

		s_Data.ShadowShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Shadow.glsl");
		s_Data.ShadowShader->Bind();
		s_Data.ShadowShader->SetInt("u_AlbedoMap", 0);

		s_Data.PointShadowShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_PointShadow.glsl");
		s_Data.PointShadowShader->Bind();
		s_Data.PointShadowShader->SetInt("u_AlbedoMap", 0);

		s_Data.VolumetricShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Volumetric.glsl");
		s_Data.VolumetricBlurShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_VolumetricBlur.glsl");
		s_Data.SSAOShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_SSAO.glsl");

		s_Data.SkyboxShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Skybox.glsl");
		s_Data.SkyboxShader->Bind();
		s_Data.SkyboxShader->SetInt("u_EquirectangularMap", 0);

		s_Data.CameraUniformBuffer = UniformBuffer::Create(sizeof(Renderer3DData::CameraData), 1);
		s_Data.LightsUniformBuffer = UniformBuffer::Create(sizeof(Renderer3DData::LightsUBOData), 2);
	}

	void Renderer3D::Shutdown()
	{
		R2D_PROFILE_FUNCTION();

		s_Data.CubeVertexArray = nullptr;
		s_Data.BasicShader = nullptr;
		s_Data.WhiteTexture = nullptr;
		s_Data.DefaultMaterial = nullptr;
		s_Data.CameraUniformBuffer = nullptr;
		s_Data.LightsUniformBuffer = nullptr;
		s_Data.ShadowShader = nullptr;
		s_Data.PointShadowShader = nullptr;
		s_Data.ActiveShadowShader = nullptr;
		s_Data.SkyboxShader = nullptr;
		s_Data.InstanceVertexBuffer = nullptr;
		s_Data.FullscreenQuadVAO = nullptr;
		s_Data.IBLSkyToCubeShader = nullptr;
		s_Data.IBLIrradianceShader = nullptr;
		s_Data.IBLPrefilterShader = nullptr;
		s_Data.IBLBrdfShader = nullptr;
		s_Data.IBLCaptureFBO = nullptr;
		s_Data.BrdfLUT = nullptr;
		s_Data.FallbackCubemap = nullptr;
		s_Data.DepthPrepassShader = nullptr;
		s_Data.VolumetricShader = nullptr;
		s_Data.VolumetricBlurShader = nullptr;
		s_Data.SSAOShader = nullptr;
		s_Data.ClusterBuildGridShader = nullptr;
		s_Data.ClusterCullLightsShader = nullptr;
		s_Data.BoneMatricesBuffer = nullptr;
	}

	void Renderer3D::BeginScene(const Camera& camera, const glm::mat4& transform, const SceneLightingData& lighting)
	{
		glm::mat4 viewMatrix = glm::inverse(transform);
		glm::mat4 viewProj = camera.GetProjection() * viewMatrix;
		glm::vec3 camPos = glm::vec3(transform[3]);
		BeginScene(viewProj, viewMatrix, camPos, lighting, glm::vec4(-0.1f, -1000.0f, 1280.0f, 720.0f), false);
	}

	void Renderer3D::BeginScene(const EditorCamera& camera, const SceneLightingData& lighting)
	{
		BeginScene(
			camera.GetViewProjection(),
			camera.GetViewMatrix(),
			camera.GetPosition(),
			lighting,
			glm::vec4(-0.1f, -1000.0f, 1280.0f, 720.0f),
			camera.GetProjectionType() == EditorCamera::ProjectionType::Orthographic
		);
	}

	void Renderer3D::BeginScene(const glm::mat4& viewProj, const glm::vec3& cameraPos, const SceneLightingData& lighting)
	{
		BeginScene(viewProj, glm::mat4(1.0f), cameraPos, lighting, glm::vec4(-0.1f, -1000.0f, 1280.0f, 720.0f), false);
	}

	void Renderer3D::BeginScene(const glm::mat4& viewProj, const glm::mat4& viewMatrix, const glm::vec3& cameraPos, const SceneLightingData& lighting,
		const glm::vec4& clusterParams, bool isOrtho)
	{
		R2D_PROFILE_SCOPE("Renderer3D: BeginScene");

		s_Data.CameraBuffer.ViewProjection = viewProj;
		s_Data.CameraBuffer.ViewMatrix = viewMatrix;
		s_Data.CameraBuffer.CameraPosition = glm::vec4(cameraPos, 1.0f);
		s_Data.CameraBuffer.ClusterParams = clusterParams;
		s_Data.CameraBuffer.ClusterGridInfo = glm::ivec4((int)CLUSTER_GRID_X, (int)CLUSTER_GRID_Y, (int)CLUSTER_GRID_Z, isOrtho ? 1 : 0);
		s_Data.CameraUniformBuffer->SetData(&s_Data.CameraBuffer, sizeof(Renderer3DData::CameraData));

		s_Data.LightsBuffer.AmbientColorIntensity = lighting.AmbientColorIntensity;
		s_Data.LightsBuffer.DirLightDirection = lighting.DirLightDirection;
		s_Data.LightsBuffer.DirLightColorIntensity = lighting.DirLightColorIntensity;
		for (uint32_t i = 0; i < SHADOW_CASCADE_COUNT; ++i)
			s_Data.LightsBuffer.LightSpaceMatrices[i] = lighting.LightSpaceMatrices[i];
		s_Data.LightsBuffer.CascadePlaneDistances = lighting.CascadePlaneDistances;
		s_Data.LightsBuffer.CascadeBiasScales = lighting.CascadeBiasScales;
		s_Data.LightsBuffer.ShadowParams = lighting.ShadowParams;
		s_Data.LightsBuffer.Counts = glm::ivec4(
			lighting.PointLightCount,
			lighting.ClusteredEnabled ? 1 : 0,
			(int)lighting.ActiveSpotShadowCount,
			(int)lighting.ActivePointShadowCount
		);
		for (uint32_t i = 0; i < MAX_SPOT_SHADOWS; ++i)
		{
			s_Data.LightsBuffer.SpotLightSpaceMatrices[i] = lighting.SpotLightSpaceMatrices[i];
			s_Data.LightsBuffer.SpotShadowParams[i] = lighting.SpotShadowParams[i];
		}
		for (uint32_t i = 0; i < MAX_POINT_SHADOWS; ++i)
			s_Data.LightsBuffer.PointShadowParams[i] = lighting.PointShadowParams[i];
		s_Data.Stats.DirectionalLightCount = lighting.DirectionalLightStatsCount;
		s_Data.Stats.PointLightCount = lighting.PointLightStatsCount;
		s_Data.Stats.SpotLightCount = lighting.SpotLightStatsCount;
		s_Data.Stats.HasDirectionalShadow = lighting.ShadowParams.x > 0.5f;
		s_Data.Stats.SpotShadowCount = lighting.ActiveSpotShadowCount;
		s_Data.Stats.PointShadowCount = lighting.ActivePointShadowCount;

		s_Data.LightsUniformBuffer->SetData(&s_Data.LightsBuffer, sizeof(Renderer3DData::LightsUBOData));
		if (s_Data.BasicShader)
		{
			s_Data.BasicShader->Bind();
			s_Data.BasicShader->SetFloat4("u_SSAOParams", lighting.SSAOParams);
			s_Data.BasicShader->SetFloat4("u_ContactShadowParams", lighting.ContactShadowParams);
			s_Data.BasicShader->SetInt("u_ContactShadowSteps", lighting.ContactShadowSteps);
			s_Data.BasicShader->SetMat4("u_InvProj", lighting.InvProjection);
		}
	}

	void Renderer3D::EndScene()
	{
	}

	void Renderer3D::BeginShadowPass()
	{
		R2D_PROFILE_SCOPE("Renderer3D: BeginShadowPass");
		s_Data.ActiveShadowShader = s_Data.ShadowShader;
		if (s_Data.ActiveShadowShader)
			s_Data.ActiveShadowShader->Bind();
	}

	void Renderer3D::BeginShadowPass(const glm::mat4& lightSpaceMatrix)
	{
		BeginShadowPass();
		SetShadowCascadeMatrix(lightSpaceMatrix);
	}

	void Renderer3D::BeginPointShadowPass(const glm::vec3& lightPos, float farPlane)
	{
		R2D_PROFILE_SCOPE("Renderer3D: BeginPointShadowPass");
		s_Data.ActiveShadowShader = s_Data.PointShadowShader;
		if (s_Data.ActiveShadowShader)
		{
			s_Data.ActiveShadowShader->Bind();
			s_Data.ActiveShadowShader->SetFloat3("u_LightPos", lightPos);
			s_Data.ActiveShadowShader->SetFloat("u_FarPlane", farPlane);
		}
	}

	void Renderer3D::SetShadowCascadeMatrix(const glm::mat4& lightSpaceMatrix)
	{
		if (s_Data.ActiveShadowShader)
			s_Data.ActiveShadowShader->SetMat4("u_LightSpaceMatrix", lightSpaceMatrix);
	}

	void Renderer3D::EndShadowPass()
	{
		s_Data.ActiveShadowShader = nullptr;
	}

	void Renderer3D::DrawShadowCube(const glm::mat4& transform)
	{
		if (!s_Data.ActiveShadowShader || !s_Data.CubeVertexArray)
			return;

		RenderCommand::SetCullMode(CullMode::Back);
		s_Data.ActiveShadowShader->SetMat4("u_Transform", transform);
		s_Data.ActiveShadowShader->SetInt("u_UseInstancing", 0);
		s_Data.ActiveShadowShader->SetInt("u_IsSkinned", 0);
		s_Data.ActiveShadowShader->SetFloat("u_AlphaCutoff", 0.0f);
		RenderCommand::DrawIndexed(s_Data.CubeVertexArray);
		s_Data.Stats.ShadowDrawCalls++;
	}

	void Renderer3D::DrawShadowSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, bool twoSided, int boneOffset,
		const Ref<Texture2D>& alphaMap, float alphaCutoff, float albedoAlpha)
	{
		if (!s_Data.ActiveShadowShader || !vertexArray || !vertexArray->GetIndexBuffer())
			return;

		RenderCommand::SetCullMode(twoSided ? CullMode::None : CullMode::Back);
		s_Data.ActiveShadowShader->SetMat4("u_Transform", transform);
		s_Data.ActiveShadowShader->SetInt("u_UseInstancing", 0);
		s_Data.ActiveShadowShader->SetInt("u_IsSkinned", boneOffset >= 0 ? 1 : 0);
		s_Data.ActiveShadowShader->SetInt("u_BoneOffset", boneOffset >= 0 ? boneOffset : 0);
		s_Data.ActiveShadowShader->SetFloat("u_AlphaCutoff", alphaCutoff);
		s_Data.ActiveShadowShader->SetFloat("u_AlbedoAlpha", albedoAlpha);
		if (alphaCutoff > 0.0f)
		{
			const Ref<Texture2D>& tex = alphaMap ? alphaMap : s_Data.WhiteTexture;
			if (tex)
				tex->Bind(0);
		}
		RenderCommand::DrawIndexed(vertexArray);
		s_Data.Stats.ShadowDrawCalls++;
	}

	void Renderer3D::DrawCube(const glm::mat4& transform, const glm::vec4& color, int entityID)
	{
		DrawSubmesh(s_Data.CubeVertexArray, transform, s_Data.DefaultMaterial, color, entityID, 24);
	}

	void Renderer3D::DrawCube(const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor, int entityID)
	{
		DrawSubmesh(s_Data.CubeVertexArray, transform, material, tintColor, entityID, 24);
	}

	void Renderer3D::DrawSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor, int entityID, uint32_t vertexCount, int boneOffset)
	{
		R2D_PROFILE_SCOPE("Renderer3D: DrawSubmesh");

		if (!vertexArray || !vertexArray->GetIndexBuffer())
			return;

		const Ref<Material>& mat = material ? material : s_Data.DefaultMaterial;

		RenderCommand::SetCullMode(mat->TwoSided ? CullMode::None : CullMode::Back);

		s_Data.BasicShader->Bind();
		mat->Bind(s_Data.BasicShader, s_Data.WhiteTexture, tintColor);
		s_Data.BasicShader->SetMat4("u_Transform", transform);
		s_Data.BasicShader->SetInt("u_EntityID", entityID);
		s_Data.BasicShader->SetInt("u_UseInstancing", 0);
		s_Data.BasicShader->SetInt("u_IsSkinned", boneOffset >= 0 ? 1 : 0);
		s_Data.BasicShader->SetInt("u_BoneOffset", boneOffset >= 0 ? boneOffset : 0);

		RenderCommand::DrawIndexed(vertexArray);

		s_Data.Stats.DrawCalls++;
		s_Data.Stats.MeshCount++;
		s_Data.Stats.VertexCount += vertexCount;
		s_Data.Stats.IndexCount += vertexArray->GetIndexBuffer()->GetCount();
	}

	void Renderer3D::UploadBoneMatrices(const std::vector<glm::mat4>& boneMatrices)
	{
		if (!s_Data.BoneMatricesBuffer)
			return;

		s_Data.BoneMatricesBuffer->Bind(9);
		if (!boneMatrices.empty())
		{
			uint32_t count = (uint32_t)std::min<size_t>(boneMatrices.size(), MAX_TOTAL_BONE_MATRICES);
			s_Data.BoneMatricesBuffer->SetData(boneMatrices.data(), count * (uint32_t)sizeof(glm::mat4), 0);
		}
	}

	void Renderer3D::DrawMesh(const glm::mat4& transform, const Ref<Mesh>& mesh, const glm::vec4& tintColor, int entityID)
	{
		if (!mesh || !mesh->IsLoaded())
			return;

		const auto& submeshes = mesh->GetSubmeshes();
		const auto& materials = mesh->GetMaterials();

		for (const auto& submesh : submeshes)
		{
			Ref<Material> mat = (submesh.MaterialIndex < materials.size())
				? materials[submesh.MaterialIndex]
				: s_Data.DefaultMaterial;

			DrawSubmesh(submesh.VAO, transform * submesh.LocalTransform, mat, tintColor, entityID, submesh.VertexCount);
		}
	}

	static uint32_t SubmitInstancedShaderBatch(
		const Ref<Shader>& shader,
		const Ref<VertexArray>& vertexArray,
		const Ref<VertexBuffer>& instanceBuffer,
		uint32_t maxInstancesPerBatch,
		const std::vector<InstanceData>& instances,
		bool twoSided)
	{
		if (!shader || !vertexArray || !vertexArray->GetIndexBuffer() || instances.empty())
			return 0;

		RenderCommand::SetCullMode(twoSided ? CullMode::None : CullMode::Back);
		shader->SetInt("u_UseInstancing", 1);

		uint32_t drawCalls = 0;
		size_t total = instances.size();
		size_t offset = 0;

		while (offset < total)
		{
			uint32_t batchCount = (uint32_t)std::min<size_t>(maxInstancesPerBatch, total - offset);
			instanceBuffer->SetData(instances.data() + offset, batchCount * sizeof(InstanceData));
			RenderCommand::DrawIndexedInstanced(vertexArray, batchCount);
			drawCalls++;
			offset += batchCount;
		}

		shader->SetInt("u_UseInstancing", 0);
		return drawCalls;
	}

	void Renderer3D::BeginDepthPrepass()
	{
		R2D_PROFILE_SCOPE("Renderer3D: BeginDepthPrepass");
		if (s_Data.DepthPrepassShader)
			s_Data.DepthPrepassShader->Bind();
	}

	void Renderer3D::EndDepthPrepass()
	{
	}

	void Renderer3D::DrawDepthSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, bool twoSided, int boneOffset)
	{
		if (!s_Data.DepthPrepassShader || !vertexArray || !vertexArray->GetIndexBuffer())
			return;

		RenderCommand::SetCullMode(twoSided ? CullMode::None : CullMode::Back);
		s_Data.DepthPrepassShader->SetMat4("u_Transform", transform);
		s_Data.DepthPrepassShader->SetInt("u_UseInstancing", 0);
		s_Data.DepthPrepassShader->SetInt("u_IsSkinned", boneOffset >= 0 ? 1 : 0);
		s_Data.DepthPrepassShader->SetInt("u_BoneOffset", boneOffset >= 0 ? boneOffset : 0);
		RenderCommand::DrawIndexed(vertexArray);
		s_Data.Stats.DepthPrepassDrawCalls++;
	}

	void Renderer3D::DrawDepthSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, bool twoSided)
	{
		s_Data.Stats.DepthPrepassDrawCalls += SubmitInstancedShaderBatch(
			s_Data.DepthPrepassShader,
			vertexArray,
			s_Data.InstanceVertexBuffer,
			Renderer3DData::MaxInstancesPerBatch,
			instances,
			twoSided
		);
	}

	void Renderer3D::DrawSkybox(const glm::mat4& skyboxViewProj, const EnvironmentSettings& env)
	{
		if (env.SkyMode == SkyboxMode::None || !s_Data.CubeVertexArray || !s_Data.SkyboxShader) return;

		RenderCommand::SetCullMode(CullMode::Front);
		RenderCommand::SetDepthFunc(DepthFunc::LessEqual);
		RenderCommand::SetDepthMask(false);

		s_Data.SkyboxShader->Bind();
		s_Data.SkyboxShader->SetMat4("u_SkyboxViewProj", skyboxViewProj);
		s_Data.SkyboxShader->SetInt("u_SkyboxMode", (int)env.SkyMode);
		s_Data.SkyboxShader->SetFloat3("u_ZenithColor", env.SkyZenithColor);
		s_Data.SkyboxShader->SetFloat3("u_HorizonColor", env.SkyHorizonColor);
		s_Data.SkyboxShader->SetFloat3("u_GroundColor", env.SkyGroundColor);
		s_Data.SkyboxShader->SetFloat("u_Exposure", env.SkyExposure);

		if (env.SkyMode == SkyboxMode::EquirectangularHDR)
		{
			if (env.SkyboxHDRTexture)
				env.SkyboxHDRTexture->Bind(0);
			else if (s_Data.WhiteTexture)
				s_Data.WhiteTexture->Bind(0);
		}

		RenderCommand::DrawIndexed(s_Data.CubeVertexArray);

		RenderCommand::SetDepthMask(true);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetCullMode(CullMode::Back);
	}

	void Renderer3D::DrawSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, const Ref<Material>& material, uint32_t vertexCount)
	{
		R2D_PROFILE_SCOPE("Renderer3D: DrawSubmeshInstanced");

		if (!vertexArray || !vertexArray->GetIndexBuffer() || instances.empty())
			return;

		const Ref<Material>& mat = material ? material : s_Data.DefaultMaterial;
		RenderCommand::SetCullMode(mat->TwoSided ? CullMode::None : CullMode::Back);

		s_Data.BasicShader->Bind();
		mat->Bind(s_Data.BasicShader, s_Data.WhiteTexture, glm::vec4(1.0f));
		s_Data.BasicShader->SetInt("u_UseInstancing", 1);

		uint32_t indexCount = vertexArray->GetIndexBuffer()->GetCount();
		size_t total = instances.size();
		size_t offset = 0;

		while (offset < total)
		{
			uint32_t batchCount = (uint32_t)std::min<size_t>(Renderer3DData::MaxInstancesPerBatch, total - offset);
			s_Data.InstanceVertexBuffer->SetData(instances.data() + offset, batchCount * sizeof(InstanceData));

			RenderCommand::DrawIndexedInstanced(vertexArray, batchCount);

			s_Data.Stats.DrawCalls++;
			s_Data.Stats.InstancedDrawCalls++;
			s_Data.Stats.MeshCount += batchCount;
			s_Data.Stats.VertexCount += vertexCount * batchCount;
			s_Data.Stats.IndexCount += indexCount * batchCount;

			offset += batchCount;
		}

		s_Data.BasicShader->SetInt("u_UseInstancing", 0);
	}

	void Renderer3D::DrawShadowSubmeshInstanced(const Ref<VertexArray>& vertexArray, const std::vector<InstanceData>& instances, bool twoSided,
		const Ref<Texture2D>& alphaMap, float alphaCutoff, float albedoAlpha)
	{
		if (!vertexArray || !vertexArray->GetIndexBuffer() || instances.empty() || !s_Data.ActiveShadowShader)
			return;

		RenderCommand::SetCullMode(twoSided ? CullMode::None : CullMode::Back);
		s_Data.ActiveShadowShader->SetInt("u_UseInstancing", 1);
		s_Data.ActiveShadowShader->SetFloat("u_AlphaCutoff", alphaCutoff);
		s_Data.ActiveShadowShader->SetFloat("u_AlbedoAlpha", albedoAlpha);
		if (alphaCutoff > 0.0f)
		{
			const Ref<Texture2D>& tex = alphaMap ? alphaMap : s_Data.WhiteTexture;
			if (tex)
				tex->Bind(0);
		}

		size_t total = instances.size();
		size_t offset = 0;

		while (offset < total)
		{
			uint32_t batchCount = (uint32_t)std::min<size_t>(Renderer3DData::MaxInstancesPerBatch, total - offset);
			s_Data.InstanceVertexBuffer->SetData(instances.data() + offset, batchCount * sizeof(InstanceData));
			RenderCommand::DrawIndexedInstanced(vertexArray, batchCount);
			s_Data.Stats.ShadowDrawCalls++;
			offset += batchCount;
		}

		s_Data.ActiveShadowShader->SetInt("u_UseInstancing", 0);
	}

	const Ref<VertexArray>& Renderer3D::GetCubeVertexArray()
	{
		return s_Data.CubeVertexArray;
	}

	const Ref<VertexBuffer>& Renderer3D::GetInstanceVertexBuffer()
	{
		return s_Data.InstanceVertexBuffer;
	}

	void Renderer3D::AddCulledCount(uint32_t count)
	{
		s_Data.Stats.CulledCount += count;
	}

	void Renderer3D::AddShadowCulledCount(uint32_t count)
	{
		s_Data.Stats.ShadowCulledCount += count;
	}

	const Ref<Texture2D>& Renderer3D::GetWhiteTexture()
	{
		return s_Data.WhiteTexture;
	}

	const Ref<Material>& Renderer3D::GetDefaultMaterial()
	{
		return s_Data.DefaultMaterial;
	}

	void Renderer3D::BakeIBLMaps(
		const EnvironmentSettings& env,
		const glm::vec3& dirLightDir,
		const glm::vec3& dirLightColorIntensity,
		bool hasDirLight,
		const Ref<TextureCube>& outEnvCubemap,
		const Ref<TextureCube>& outIrradianceMap,
		const Ref<TextureCube>& outPrefilterMap)
	{
		if (!s_Data.IBLCaptureFBO || !s_Data.CubeVertexArray || !outEnvCubemap || !outIrradianceMap || !outPrefilterMap)
			return;

		static const glm::mat4 captureProjection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
		static const glm::mat4 captureViews[6] =
		{
			glm::lookAt(glm::vec3(0.0f), glm::vec3(1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
			glm::lookAt(glm::vec3(0.0f), glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
			glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  1.0f,  0.0f), glm::vec3(0.0f,  0.0f,  1.0f)),
			glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f, -1.0f,  0.0f), glm::vec3(0.0f,  0.0f, -1.0f)),
			glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  0.0f,  1.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
			glm::lookAt(glm::vec3(0.0f), glm::vec3(0.0f,  0.0f, -1.0f), glm::vec3(0.0f, -1.0f,  0.0f))
		};

		RenderCommand::SetDepthTest(false);
		RenderCommand::SetDepthMask(false);
		RenderCommand::SetCullMode(CullMode::None);
		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::SetClearColor({ 0.0f, 0.0f, 0.0f, 1.0f });

		// 1. Cel (Procedural o HDR) -> Environment Cubemap
		uint32_t envSize = outEnvCubemap->GetWidth();
		s_Data.IBLSkyToCubeShader->Bind();
		s_Data.IBLSkyToCubeShader->SetInt("u_SkyboxMode", (int)env.SkyMode);
		s_Data.IBLSkyToCubeShader->SetFloat3("u_ZenithColor", env.SkyZenithColor);
		s_Data.IBLSkyToCubeShader->SetFloat3("u_HorizonColor", env.SkyHorizonColor);
		s_Data.IBLSkyToCubeShader->SetFloat3("u_GroundColor", env.SkyGroundColor);
		s_Data.IBLSkyToCubeShader->SetFloat("u_Exposure", env.SkyExposure);
		s_Data.IBLSkyToCubeShader->SetFloat4("u_DirLightDirActive", glm::vec4(dirLightDir, hasDirLight ? 1.0f : 0.0f));
		s_Data.IBLSkyToCubeShader->SetFloat4("u_DirLightColorIntensity", glm::vec4(dirLightColorIntensity, 1.0f));
		s_Data.IBLSkyToCubeShader->SetInt("u_EquirectangularMap", 0);

		if (env.SkyMode == SkyboxMode::EquirectangularHDR)
		{
			if (env.SkyboxHDRTexture)
				env.SkyboxHDRTexture->Bind(0);
			else if (s_Data.WhiteTexture)
				s_Data.WhiteTexture->Bind(0);
		}

		RenderCommand::SetViewport(0, 0, envSize, envSize);
		for (uint32_t face = 0; face < 6; ++face)
		{
			s_Data.IBLCaptureFBO->AttachColorTextureCubeFace(outEnvCubemap, face, 0);
			RenderCommand::Clear();
			s_Data.IBLSkyToCubeShader->SetMat4("u_ViewProj", captureProjection * captureViews[face]);
			RenderCommand::DrawIndexed(s_Data.CubeVertexArray);
		}
		outEnvCubemap->GenerateMips();

		// 2. Irradiance Cubemap (difusa)
		uint32_t irrSize = outIrradianceMap->GetWidth();
		s_Data.IBLIrradianceShader->Bind();
		s_Data.IBLIrradianceShader->SetInt("u_EnvironmentMap", 0);
		outEnvCubemap->Bind(0);

		RenderCommand::SetViewport(0, 0, irrSize, irrSize);
		for (uint32_t face = 0; face < 6; ++face)
		{
			s_Data.IBLCaptureFBO->AttachColorTextureCubeFace(outIrradianceMap, face, 0);
			RenderCommand::Clear();
			s_Data.IBLIrradianceShader->SetMat4("u_ViewProj", captureProjection * captureViews[face]);
			RenderCommand::DrawIndexed(s_Data.CubeVertexArray);
		}

		// 3. Prefilter Cubemap (especular segons roughness, 5 mips)
		uint32_t preSize = outPrefilterMap->GetWidth();
		s_Data.IBLPrefilterShader->Bind();
		s_Data.IBLPrefilterShader->SetInt("u_EnvironmentMap", 0);
		outEnvCubemap->Bind(0);

		constexpr uint32_t maxMipLevels = 5;
		for (uint32_t mip = 0; mip < maxMipLevels; ++mip)
		{
			uint32_t mipWidth = std::max(1u, preSize >> mip);
			uint32_t mipHeight = std::max(1u, preSize >> mip);
			float roughness = (float)mip / (float)(maxMipLevels - 1);
			s_Data.IBLPrefilterShader->SetFloat("u_Roughness", roughness);

			RenderCommand::SetViewport(0, 0, mipWidth, mipHeight);
			for (uint32_t face = 0; face < 6; ++face)
			{
				s_Data.IBLCaptureFBO->AttachColorTextureCubeFace(outPrefilterMap, face, mip);
				RenderCommand::Clear();
				s_Data.IBLPrefilterShader->SetMat4("u_ViewProj", captureProjection * captureViews[face]);
				RenderCommand::DrawIndexed(s_Data.CubeVertexArray);
			}
		}

		RenderCommand::SetDepthMask(true);
		RenderCommand::SetDepthTest(true);
	}

	void Renderer3D::RenderVolumetricLights(SceneRenderer& sceneRenderer, const glm::mat4& viewMatrix, const glm::mat4& projMatrix)
	{
		const auto& pp = sceneRenderer.GetPostProcessSettings();
		if (!pp.VolumetricEnabled || pp.VolumetricIntensity <= 0.001f)
			return;
		if (!s_Data.VolumetricShader || !s_Data.VolumetricBlurShader || !s_Data.FullscreenQuadVAO)
			return;

		R2D_PROFILE_SCOPE("Renderer3D: RenderVolumetricLights");

		sceneRenderer.EnsureVolumetricResources();
		const auto& volFBO = sceneRenderer.GetVolumetricFramebuffer();
		const auto& volTex = sceneRenderer.GetVolumetricTexture();
		const auto& blurFBO = sceneRenderer.GetVolumetricBlurFramebuffer();
		const auto& blurTex = sceneRenderer.GetVolumetricBlurTexture();
		if (!volFBO || !volTex || !blurFBO || !blurTex)
			return;

		uint32_t halfW = volFBO->GetSpecification().Width;
		uint32_t halfH = volFBO->GetSpecification().Height;
		uint32_t fullW = sceneRenderer.GetViewportWidth();
		uint32_t fullH = sceneRenderer.GetViewportHeight();

		glm::mat4 invViewProj = glm::inverse(projMatrix * viewMatrix);
		glm::mat4 invProj = glm::inverse(projMatrix);

		RenderCommand::SetCullMode(CullMode::None);
		RenderCommand::SetDepthTest(false);
		RenderCommand::SetDepthMask(false);
		RenderCommand::SetBlendMode(BlendMode::None);
		RenderCommand::EnableEntityIDWriting(false);

		// 1. Raymarching half-res
		volFBO->Bind();
		RenderCommand::SetViewport(0, 0, halfW, halfH);
		RenderCommand::SetClearColor({ 0.0f, 0.0f, 0.0f, 1.0f });
		RenderCommand::Clear();

		sceneRenderer.BindMainHDRDepthTexture(0);
		sceneRenderer.BindShadowMap(4);
		sceneRenderer.BindSpotShadowMap(8);
		sceneRenderer.BindClusterBuffers();

		s_Data.VolumetricShader->Bind();
		s_Data.VolumetricShader->SetInt("u_DepthMap", 0);
		s_Data.VolumetricShader->SetInt("u_ShadowMap", 4);
		s_Data.VolumetricShader->SetInt("u_SpotShadowMap", 8);
		s_Data.VolumetricShader->SetMat4("u_InvViewProj", invViewProj);
		s_Data.VolumetricShader->SetFloat("u_VolumetricIntensity", pp.VolumetricIntensity);
		s_Data.VolumetricShader->SetFloat("u_VolumetricScattering", pp.VolumetricScattering);
		s_Data.VolumetricShader->SetFloat("u_VolumetricMaxDistance", pp.VolumetricMaxDistance);
		s_Data.VolumetricShader->SetInt("u_VolumetricSteps", pp.VolumetricSteps);
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		// 2. Blur bilateral separable (half-res)
		glm::vec2 halfTexel(1.0f / (float)std::max(halfW, 1u), 1.0f / (float)std::max(halfH, 1u));
		s_Data.VolumetricBlurShader->Bind();
		s_Data.VolumetricBlurShader->SetInt("u_SourceTex", 0);
		s_Data.VolumetricBlurShader->SetInt("u_DepthMap", 1);
		s_Data.VolumetricBlurShader->SetMat4("u_InvProj", invProj);
		s_Data.VolumetricBlurShader->SetFloat2("u_TexelSize", halfTexel);

		// Horitzontal: volTex -> blurFBO
		blurFBO->Bind();
		RenderCommand::SetViewport(0, 0, halfW, halfH);
		volTex->Bind(0);
		sceneRenderer.BindMainHDRDepthTexture(1);
		s_Data.VolumetricBlurShader->SetInt("u_Pass", 0);
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		// Vertical: blurTex -> volFBO
		volFBO->Bind();
		RenderCommand::SetViewport(0, 0, halfW, halfH);
		blurTex->Bind(0);
		s_Data.VolumetricBlurShader->SetInt("u_Pass", 1);
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		// 3. Composició additiva sobre m_MainHDR_FBO (sense trencar o_EntityID!)
		sceneRenderer.BindMainHDRFramebuffer();
		RenderCommand::SetViewport(0, 0, fullW, fullH);
		RenderCommand::SetBlendMode(BlendMode::Additive);
		volTex->Bind(0);
		s_Data.VolumetricBlurShader->SetInt("u_Pass", 2);
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		// Restaurem estat de render estàndard
		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::EnableEntityIDWriting(true);
		RenderCommand::SetDepthMask(true);
		RenderCommand::SetDepthTest(true);
	}

	void Renderer3D::RenderSSAO(SceneRenderer& sceneRenderer, const glm::mat4& projMatrix)
	{
		const auto& pp = sceneRenderer.GetPostProcessSettings();
		if (!pp.SSAOEnabled || !s_Data.SSAOShader || !s_Data.VolumetricBlurShader || !s_Data.FullscreenQuadVAO)
			return;

		R2D_PROFILE_SCOPE("Renderer3D: RenderSSAO");

		sceneRenderer.EnsureSSAOResources();
		const auto& ssaoFBO = sceneRenderer.GetSSAOFramebuffer();
		const auto& ssaoTex = sceneRenderer.GetSSAOTexture();
		const auto& blurFBO = sceneRenderer.GetSSAOBlurFramebuffer();
		const auto& blurTex = sceneRenderer.GetSSAOBlurTexture();
		if (!ssaoFBO || !ssaoTex || !blurFBO || !blurTex)
			return;

		uint32_t halfW = ssaoFBO->GetSpecification().Width;
		uint32_t halfH = ssaoFBO->GetSpecification().Height;
		uint32_t fullW = sceneRenderer.GetViewportWidth();
		uint32_t fullH = sceneRenderer.GetViewportHeight();

		glm::mat4 invProj = glm::inverse(projMatrix);
		glm::vec2 halfTexel(1.0f / (float)std::max(halfW, 1u), 1.0f / (float)std::max(halfH, 1u));

		RenderCommand::SetCullMode(CullMode::None);
		RenderCommand::SetDepthTest(false);
		RenderCommand::SetDepthMask(false);
		RenderCommand::SetBlendMode(BlendMode::None);
		RenderCommand::EnableEntityIDWriting(false);
		RenderCommand::SetColorMask(true);

		// 1. Càlcul SSAO half-res
		ssaoFBO->Bind();
		RenderCommand::SetViewport(0, 0, halfW, halfH);
		RenderCommand::SetClearColor({ 1.0f, 1.0f, 1.0f, 1.0f });
		RenderCommand::Clear();

		sceneRenderer.BindMainHDRDepthTexture(0);
		s_Data.SSAOShader->Bind();
		s_Data.SSAOShader->SetInt("u_DepthMap", 0);
		s_Data.SSAOShader->SetMat4("u_InvProj", invProj);
		s_Data.SSAOShader->SetMat4("u_Proj", projMatrix);
		s_Data.SSAOShader->SetFloat2("u_TexelSize", halfTexel);
		s_Data.SSAOShader->SetFloat("u_SSAORadius", pp.SSAORadius);
		s_Data.SSAOShader->SetFloat("u_SSAOBias", pp.SSAOBias);
		s_Data.SSAOShader->SetFloat("u_SSAOStrength", pp.SSAOStrength);
		s_Data.SSAOShader->SetInt("u_SSAOSamples", pp.SSAOSamples);
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		// 2. Blur bilateral separable reutilitzant VolumetricBlurShader
		s_Data.VolumetricBlurShader->Bind();
		s_Data.VolumetricBlurShader->SetInt("u_SourceTex", 0);
		s_Data.VolumetricBlurShader->SetInt("u_DepthMap", 1);
		s_Data.VolumetricBlurShader->SetMat4("u_InvProj", invProj);
		s_Data.VolumetricBlurShader->SetFloat2("u_TexelSize", halfTexel);

		blurFBO->Bind();
		RenderCommand::SetViewport(0, 0, halfW, halfH);
		ssaoTex->Bind(0);
		sceneRenderer.BindMainHDRDepthTexture(1);
		s_Data.VolumetricBlurShader->SetInt("u_Pass", 0);
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		ssaoFBO->Bind();
		RenderCommand::SetViewport(0, 0, halfW, halfH);
		blurTex->Bind(0);
		s_Data.VolumetricBlurShader->SetInt("u_Pass", 1);
		RenderCommand::DrawIndexed(s_Data.FullscreenQuadVAO);

		// Restaurem Main HDR FBO i estat per a la passada PBR de Color
		sceneRenderer.BindMainHDRFramebuffer();
		RenderCommand::SetViewport(0, 0, fullW, fullH);
		RenderCommand::SetDepthTest(true);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetDepthMask(true);
		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::EnableEntityIDWriting(true);
		RenderCommand::SetCullMode(CullMode::Back);
	}

	void Renderer3D::BuildClusterGrid(const glm::mat4& inverseProjection, float viewNearZ, float viewFarZ, bool isOrtho)
	{
		if (!s_Data.ClusterBuildGridShader)
			return;

		s_Data.ClusterBuildGridShader->Bind();
		s_Data.ClusterBuildGridShader->SetMat4("u_InverseProjection", inverseProjection);
		s_Data.ClusterBuildGridShader->SetFloat("u_ViewNearZ", viewNearZ);
		s_Data.ClusterBuildGridShader->SetFloat("u_ViewFarZ", viewFarZ);
		s_Data.ClusterBuildGridShader->SetInt("u_IsOrtho", isOrtho ? 1 : 0);
		s_Data.ClusterBuildGridShader->SetInt("u_GridSizeX", (int)CLUSTER_GRID_X);
		s_Data.ClusterBuildGridShader->SetInt("u_GridSizeY", (int)CLUSTER_GRID_Y);
		s_Data.ClusterBuildGridShader->SetInt("u_GridSizeZ", (int)CLUSTER_GRID_Z);

		RenderCommand::DispatchCompute(CLUSTER_GRID_X, CLUSTER_GRID_Y, CLUSTER_GRID_Z);
		RenderCommand::MemoryBarrier(MemoryBarrierType::ShaderStorage);
	}

	void Renderer3D::CullClusterLights(const glm::mat4& viewMatrix, uint32_t pointLightCount)
	{
		if (!s_Data.ClusterCullLightsShader)
			return;

		s_Data.ClusterCullLightsShader->Bind();
		s_Data.ClusterCullLightsShader->SetMat4("u_ViewMatrix", viewMatrix);
		s_Data.ClusterCullLightsShader->SetInt("u_PointLightCount", (int)pointLightCount);
		s_Data.ClusterCullLightsShader->SetInt("u_ClusterCount", (int)CLUSTER_COUNT);
		s_Data.ClusterCullLightsShader->SetInt("u_MaxTotalIndices", (int)(CLUSTER_COUNT * MAX_LIGHTS_PER_CLUSTER));

		uint32_t groups = (CLUSTER_COUNT + 63) / 64;
		RenderCommand::DispatchCompute(groups, 1, 1);
		RenderCommand::MemoryBarrier(MemoryBarrierType::ShaderStorage);
	}

	const Ref<Texture2D>& Renderer3D::GetBrdfLUT()
	{
		return s_Data.BrdfLUT;
	}

	const Ref<TextureCube>& Renderer3D::GetFallbackCubemap()
	{
		return s_Data.FallbackCubemap;
	}

	void Renderer3D::ResetStats()
	{
		memset(&s_Data.Stats, 0, sizeof(Statistics));
	}

	Renderer3D::Statistics Renderer3D::GetStats()
	{
		return s_Data.Stats;
	}

}