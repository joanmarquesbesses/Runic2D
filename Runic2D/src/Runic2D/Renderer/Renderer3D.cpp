#include "R2Dpch.h"
#include "Renderer3D.h"

#include "Shader.h"
#include "VertexArray.h"
#include "UniformBuffer.h"
#include "RenderCommand.h"
#include "Runic2D/Assets/ResourceManager.h"

namespace Runic2D {

	struct CubeVertex
	{
		glm::vec3 Position;
		glm::vec3 Normal;
		glm::vec2 TexCoord;
	};

	struct Renderer3DData
	{
		Ref<VertexArray> CubeVertexArray;
		Ref<Shader> BasicShader;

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

		// Cub unitari [-0.5, 0.5] amb 24 vèrtexs (4 per cara) i winding CCW cap enfora
		CubeVertex cubeVertices[24] = {
			// Front (+Z)
			{ { -0.5f, -0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 0.0f, 0.0f } },
			{ {  0.5f, -0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 1.0f, 0.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 1.0f, 1.0f } },
			{ { -0.5f,  0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f }, { 0.0f, 1.0f } },

			// Back (-Z)
			{ {  0.5f, -0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 0.0f, 0.0f } },
			{ { -0.5f, -0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 1.0f, 0.0f } },
			{ { -0.5f,  0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 1.0f, 1.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f }, { 0.0f, 1.0f } },

			// Right (+X)
			{ {  0.5f, -0.5f,  0.5f }, {  1.0f,  0.0f,  0.0f }, { 0.0f, 0.0f } },
			{ {  0.5f, -0.5f, -0.5f }, {  1.0f,  0.0f,  0.0f }, { 1.0f, 0.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  1.0f,  0.0f,  0.0f }, { 1.0f, 1.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  1.0f,  0.0f,  0.0f }, { 0.0f, 1.0f } },

			// Left (-X)
			{ { -0.5f, -0.5f, -0.5f }, { -1.0f,  0.0f,  0.0f }, { 0.0f, 0.0f } },
			{ { -0.5f, -0.5f,  0.5f }, { -1.0f,  0.0f,  0.0f }, { 1.0f, 0.0f } },
			{ { -0.5f,  0.5f,  0.5f }, { -1.0f,  0.0f,  0.0f }, { 1.0f, 1.0f } },
			{ { -0.5f,  0.5f, -0.5f }, { -1.0f,  0.0f,  0.0f }, { 0.0f, 1.0f } },

			// Top (+Y)
			{ { -0.5f,  0.5f,  0.5f }, {  0.0f,  1.0f,  0.0f }, { 0.0f, 0.0f } },
			{ {  0.5f,  0.5f,  0.5f }, {  0.0f,  1.0f,  0.0f }, { 1.0f, 0.0f } },
			{ {  0.5f,  0.5f, -0.5f }, {  0.0f,  1.0f,  0.0f }, { 1.0f, 1.0f } },
			{ { -0.5f,  0.5f, -0.5f }, {  0.0f,  1.0f,  0.0f }, { 0.0f, 1.0f } },

			// Bottom (-Y)
			{ { -0.5f, -0.5f, -0.5f }, {  0.0f, -1.0f,  0.0f }, { 0.0f, 0.0f } },
			{ {  0.5f, -0.5f, -0.5f }, {  0.0f, -1.0f,  0.0f }, { 1.0f, 0.0f } },
			{ {  0.5f, -0.5f,  0.5f }, {  0.0f, -1.0f,  0.0f }, { 1.0f, 1.0f } },
			{ { -0.5f, -0.5f,  0.5f }, {  0.0f, -1.0f,  0.0f }, { 0.0f, 1.0f } }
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
			{ ShaderDataType::Float2, "a_TexCoord" }
			});
		s_Data.CubeVertexArray->AddVertexBuffer(cubeVB);

		Ref<IndexBuffer> cubeIB = IndexBuffer::Create(cubeIndices, 36);
		s_Data.CubeVertexArray->SetIndexBuffer(cubeIB);

		s_Data.BasicShader = ResourceManager::Get<Shader>("Resources/Shaders/Renderer3D_Basic.glsl");
		s_Data.CameraUniformBuffer = UniformBuffer::Create(sizeof(Renderer3DData::CameraData), 1);
	}

	void Renderer3D::Shutdown()
	{
		R2D_PROFILE_FUNCTION();

		s_Data.CubeVertexArray = nullptr;
		s_Data.BasicShader = nullptr;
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
		R2D_PROFILE_SCOPE("Renderer3D: DrawCube");

		s_Data.BasicShader->Bind();
		s_Data.BasicShader->SetMat4("u_Transform", transform);
		s_Data.BasicShader->SetFloat4("u_Color", color);
		s_Data.BasicShader->SetInt("u_EntityID", entityID);

		RenderCommand::DrawIndexed(s_Data.CubeVertexArray);

		s_Data.Stats.DrawCalls++;
		s_Data.Stats.MeshCount++;
		s_Data.Stats.VertexCount += 24;
		s_Data.Stats.IndexCount += 36;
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