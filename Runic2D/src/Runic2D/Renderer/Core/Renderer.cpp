#include "R2Dpch.h"
#include "Runic2D/Renderer/Core/Renderer.h"

#include "Platform/OpenGL/OpenGLShader.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"
#include "Runic2D/Renderer/Pipeline/PostProcessing.h"

namespace Runic2D
{

	Renderer::SceneData* Renderer::s_SceneData = new Renderer::SceneData();

	void Renderer::Init()
	{
		R2D_PROFILE_FUNCTION();

		RenderCommand::Init();
		Renderer3D::Init();
		Renderer2D::Init();
		PostProcessing::Init();
	}

	void Renderer::OnWindowResize(uint32_t width, uint32_t height)
	{
		RenderCommand::SetViewport(0, 0, width, height);
		s_SceneData->ViewProjectionMatrix = glm::mat4(1.0f);
	}

	void Renderer::EndScene()
	{
	}

	void Renderer::Submit(const Ref<Shader>& shader, const Ref<VertexArray>& vertexArray, const glm::mat4& transform)
	{
		shader->Bind();
		std::dynamic_pointer_cast<OpenGLShader>(shader)->UploadUniformMat4("u_ViewProjection", s_SceneData->ViewProjectionMatrix);
		std::dynamic_pointer_cast<OpenGLShader>(shader)->UploadUniformMat4("u_Transform", transform);

		vertexArray->Bind();
		RenderCommand::DrawIndexed(vertexArray);
	}

	void Renderer::Shutdown()
	{
		R2D_PROFILE_FUNCTION();
		
		Renderer3D::Shutdown();
		Renderer2D::Shutdown();
		PostProcessing::Shutdown();
		delete s_SceneData;
	}
}
