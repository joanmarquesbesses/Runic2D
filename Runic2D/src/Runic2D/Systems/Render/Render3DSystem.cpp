#include "R2Dpch.h"
#include "Render3DSystem.h"

#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"

#include "Runic2D/Renderer/Renderer3D.h"
#include "Runic2D/Renderer/RenderCommand.h"

namespace Runic2D {

	void Render3DSystem::OnRender(Scene* scene)
	{
		R2D_PROFILE_SCOPE("Render3D System: OnRender");

		glm::mat4 viewProj(1.0f);
		if (m_UseCustomCamera)
		{
			viewProj = m_CustomViewProj;
		}
		else
		{
			Entity cameraEntity = scene->GetPrimaryCameraEntity();
			if (!cameraEntity)
				return;

			auto& camera = cameraEntity.GetComponent<CameraComponent>().Camera;
			glm::mat4 camTransform = cameraEntity.GetWorldTransform();
			viewProj = camera.GetProjection() * glm::inverse(camTransform);
		}

		RenderCommand::SetCullMode(CullMode::Back);
		RenderCommand::SetDepthTest(true);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetDepthMask(true);
		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::EnableEntityIDWriting(true);

		Renderer3D::BeginScene(viewProj);

		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<TransformComponent, MeshComponent>(entt::exclude<RectTransformComponent>);
		view.each([&](auto entityID, auto& transform, auto& mesh)
			{
				if (!mesh.Visible)
					return;

				Entity e{ entityID, scene };
				glm::mat4 worldTransform = e.GetWorldTransform();

				switch (mesh.Type)
				{
				case MeshComponent::PrimitiveType::Cube:
					Renderer3D::DrawCube(worldTransform, mesh.Color, (int)(uint32_t)entityID);
					break;
				}
			});

		Renderer3D::EndScene();

		// Restaurem CullMode::None per no trencar textos ni sprites/ombres 2D
		RenderCommand::SetCullMode(CullMode::None);
	}

}