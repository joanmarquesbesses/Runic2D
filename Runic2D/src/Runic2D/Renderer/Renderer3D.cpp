#include "R2Dpch.h"
#include "Renderer3D.h"

#include "Shader.h"
#include "UniformBuffer.h"
#include "RenderCommand.h"
#include "Runic2D/Assets/ResourceManager.h"

namespace Runic2D {

	struct CubeVertex
	{
		glm::vec3 Position;
		glm::vec3 Normal;
		glm::vec2 TexCoord;
		glm::vec3 Tangent;
	};

	struct Renderer3DData
	{
		Ref<VertexArray> CubeVertexArray;
		Ref<Shader> BasicShader;
		Ref<Texture2D> WhiteTexture;
		Ref<Material> DefaultMaterial;

		struct CameraData
		{
			glm::mat4 ViewProjection;
		};
		CameraData CameraBuffer;
		Ref<UniformBuffer> CameraUniformBuffer;

		Renderer3D::Statistics Stats;
	};

	static Renderer3DData s_Data;

	void Renderer3D::Init()
	{
		R2D_PROFILE_FUNCTION();

		// Cub unitari [-0.5, 0.5] amb 24 vèrtexs (4 per cara), normals, UVs i tangents
		CubeVertex cubeVertices[24] = {
			// Front (+Z)
			{ { -0.5f, -0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 0.0f, 0.0f }, {  1.0f,  0.0f,  0.0f } },
			{ {  0.5f, -0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 1.0f, 0.0f }, {  1.0f,  0.0f,  0.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 1.0f, 1.0f }, {  1.0f,  0.0f,  0.0f } },
			{ { -0.5f,  0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 0.0f, 1.0f }, {  1.0f,  0.0f,  0.0f } },

			// Back (-Z)
			{ {  0.5f, -0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 0.0f, 0.0f }, { -1.0f,  0.0f,  0.0f } },
			{ { -0.5f, -0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 1.0f, 0.0f }, { -1.0f,  0.0f,  0.0f } },
			{ { -0.5f,  0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f,  0.0f,  0.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 0.0f, 1.0f }, { -1.0f,  0.0f,  0.0f } },

			// Right (+X)
			{ {  0.5f, -0.5f,  0.5f }, {  1.0f,  0.0f,  0.0f }, { 0.0f, 0.0f }, {  0.0f,  0.0f, -1.0f } },
			{ {  0.5f, -0.5f, -0.5f }, {  1.0f,  0.0f,  0.0f }, { 1.0f, 0.0f }, {  0.0f,  0.0f, -1.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  1.0f,  0.0f,  0.0f }, { 1.0f, 1.0f }, {  0.0f,  0.0f, -1.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  1.0f,  0.0f,  0.0f }, { 0.0f, 1.0f }, {  0.0f,  0.0f, -1.0f } },

			// Left (-X)
			{ { -0.5f, -0.5f, -0.5f }, { -1.0f,  0.0f,  0.0f }, { 0.0f, 0.0f }, {  0.0f,  0.0f,  1.0f } },
			{ { -0.5f, -0.5f,  0.5f }, { -1.0f,  0.0f,  0.0f }, { 1.0f, 0.0f }, {  0.0f,  0.0f,  1.0f } },
			{ { -0.5f,  0.5f,  0.5f }, { -1.0f,  0.0f,  0.0f }, { 1.0f, 1.0f }, {  0.0f,  0.0f,  1.0f } },
			{ { -0.5f,  0.5f, -0.5f }, { -1.0f,  0.0f,  0.0f }, { 0.0f, 1.0f }, {  0.0f,  0.0f,  1.0f } },

			// Top (+Y)
			{ { -0.5f,  0.5f,  0.5f }, {  0.0f,  1.0f,  0.0f }, { 0.0f, 0.0f }, {  1.0f,  0.0f,  0.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  0.0f,  1.0f,  0.0f }, { 1.0f, 0.0f }, {  1.0f,  0.0f,  0.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  0.0f,  1.0f,  0.0f }, { 1.0f, 1.0f }, {  1.0f,  0.0f,  0.0f } },
			{ { -0.5f,  0.5f, -0.5f }, {  0.0f,  1.0f,  0.0f }, { 0.0f, 1.0f }, {  1.0f,  0.0f,  0.0f } },

			// Bottom (-Y)
			{ { -0.5f, -0.5f, -0.5f }, {  0.0f, -1.0f,  0.0f }, { 0.0f, 0.0f }, {  1.0f,  0.0f,  0.0f } },
			{ {  0.5f, -0.5f, -0.5f }, {  0.0f, -1.0f,  0.0f }, { 1.0f, 0.0f }, {  1.0f,  0.0f,  0.0f } },
			{ {  0.5f, -0.5f,  0.5f }, {  0.0f, -1.0f,  0.0f }, { 1.0f, 1.0f }, {  1.0f,  0.0f,  0.0f } },
			{ { -0.5f, -0.5f,  0.5f }, {  0.0f, -1.0f,  0.0f }, { 0.0f, 1.0f }, {  1.0f,  0.0f,  0.0f } }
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
			{ ShaderDataType::Float3, "a_Position" },
			{ ShaderDataType::Float3, "a_Normal"   },
			{ ShaderDataType::Float2, "a_TexCoord" },
			{ ShaderDataType::Float3, "a_Tangent"  }
			});
		s_Data.CubeVertexArray->AddVertexBuffer(cubeVB);

		Ref<IndexBuffer> cubeIB = IndexBuffer::Create(cubeIndices, 36);
		s_Data.CubeVertexArray->SetIndexBuffer(cubeIB);

		s_Data.WhiteTexture = Texture2D::Create(TextureSpecification());
		uint32_t whiteTextureData = 0xffffffff;
		s_Data.WhiteTexture->SetData(&whiteTextureData, sizeof(uint32_t));

		s_Data.DefaultMaterial = CreateRef<Material>("Default Material");

		s_Data.BasicShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Basic.glsl");
		s_Data.BasicShader->Bind();
		s_Data.BasicShader->SetInt("u_AlbedoMap", 0);
		s_Data.BasicShader->SetInt("u_NormalMap", 1);
		s_Data.BasicShader->SetInt("u_EmissiveMap", 2);

		s_Data.CameraUniformBuffer = UniformBuffer::Create(sizeof(Renderer3DData::CameraData), 1);
	}

	void Renderer3D::Shutdown()
	{
		R2D_PROFILE_FUNCTION();

		s_Data.CubeVertexArray = nullptr;
		s_Data.BasicShader = nullptr;
		s_Data.WhiteTexture = nullptr;
		s_Data.DefaultMaterial = nullptr;
		s_Data.CameraUniformBuffer = nullptr;
	}

	void Renderer3D::BeginScene(const Camera& camera, const glm::mat4& transform)
	{
		BeginScene(camera.GetProjection() * glm::inverse(transform));
	}

	void Renderer3D::BeginScene(const EditorCamera& camera)
	{
		BeginScene(camera.GetViewProjection());
	}

	void Renderer3D::BeginScene(const glm::mat4& viewProj)
	{
		R2D_PROFILE_SCOPE("Renderer3D: BeginScene");

		s_Data.CameraBuffer.ViewProjection = viewProj;
		s_Data.CameraUniformBuffer->SetData(&s_Data.CameraBuffer, sizeof(Renderer3DData::CameraData));
	}

	void Renderer3D::EndScene()
	{
	}

	void Renderer3D::DrawCube(const glm::mat4& transform, const glm::vec4& color, int entityID)
	{
		DrawSubmesh(s_Data.CubeVertexArray, transform, s_Data.DefaultMaterial, color, entityID, 24);
	}

	void Renderer3D::DrawCube(const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor, int entityID)
	{
		DrawSubmesh(s_Data.CubeVertexArray, transform, material, tintColor, entityID, 24);
	}

	void Renderer3D::DrawSubmesh(const Ref<VertexArray>& vertexArray, const glm::mat4& transform, const Ref<Material>& material, const glm::vec4& tintColor, int entityID, uint32_t vertexCount)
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

		RenderCommand::DrawIndexed(vertexArray);

		s_Data.Stats.DrawCalls++;
		s_Data.Stats.MeshCount++;
		s_Data.Stats.VertexCount += vertexCount;
		s_Data.Stats.IndexCount += vertexArray->GetIndexBuffer()->GetCount();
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

	const Ref<Texture2D>& Renderer3D::GetWhiteTexture()
	{
		return s_Data.WhiteTexture;
	}

	const Ref<Material>& Renderer3D::GetDefaultMaterial()
	{
		return s_Data.DefaultMaterial;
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