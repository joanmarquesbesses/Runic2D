#include "R2Dpch.h"
#include "Render3DSystem.h"

#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"

#include "Runic2D/Assets/ResourceManager.h"

#include "Runic2D/Renderer/RenderCommand.h"
#include "Runic2D/Renderer/SceneRenderer.h"
#include "Runic2D/Renderer/Renderer3D.h"

#include <glm/gtc/matrix_transform.hpp>

namespace Runic2D {

	void Render3DSystem::OnRender(Scene* scene)
	{
		R2D_PROFILE_SCOPE("Render3D System: OnRender");

		glm::mat4 viewProj(1.0f);
		glm::vec3 cameraPos(0.0f);

		if (m_UseCustomCamera)
		{
			viewProj = m_CustomViewProj;
			cameraPos = m_CustomCameraPos;
		}
		else
		{
			Entity cameraEntity = scene->GetPrimaryCameraEntity();
			if (!cameraEntity)
				return;

			auto& camera = cameraEntity.GetComponent<CameraComponent>().Camera;
			glm::mat4 camTransform = cameraEntity.GetWorldTransform();
			cameraPos = glm::vec3(camTransform[3]);
			viewProj = camera.GetProjection() * glm::inverse(camTransform);
		}

		// Recollir llums 3D de l'escena
		SceneLightingData lighting;
		if (auto sceneRenderer = scene->GetSceneRenderer())
		{
			const auto& env = sceneRenderer->GetEnvironmentSettings();
			lighting.AmbientColorIntensity = glm::vec4(env.AmbientColor, env.AmbientIntensity);
		}

		auto& registry = scene->GetEntityRegistry();

		bool foundDirLight = false;
		auto dirLightView = registry.view<TransformComponent, DirectionalLightComponent>();
		dirLightView.each([&](auto entityID, auto& tc, auto& dl)
			{
				if (foundDirLight)
					return;

				Entity lightEntity{ entityID, scene };
				glm::mat4 worldTx = lightEntity.GetWorldTransform();
				glm::vec3 forward = -glm::normalize(glm::vec3(worldTx[2]));

				lighting.DirLightDirection = glm::vec4(forward, 1.0f);
				lighting.DirLightColorIntensity = glm::vec4(dl.Color, dl.Intensity);
				foundDirLight = true;
			});

		auto pointLightView = registry.view<TransformComponent, PointLight3DComponent>();
		pointLightView.each([&](auto entityID, auto& tc, auto& pl)
			{
				if (lighting.PointLightCount >= (int)MAX_POINT_LIGHTS_3D)
					return;

				Entity lightEntity{ entityID, scene };
				glm::vec3 worldPos = glm::vec3(lightEntity.GetWorldTransform()[3]);

				auto& dst = lighting.PointLights[lighting.PointLightCount++];
				dst.PositionRadius = glm::vec4(worldPos, pl.Radius);
				dst.ColorIntensity = glm::vec4(pl.Color, pl.Intensity);
				dst.Params = glm::vec4(pl.Falloff, 0.0f, 0.0f, 0.0f);
			});

		lighting.LightSpaceMatrix = m_CachedLightSpaceMatrix;
		lighting.ShadowParams = glm::vec4(m_HasActiveShadows ? 1.0f : 0.0f, 0.005f, 0.0f, 0.0f);

		if (auto sceneRenderer = scene->GetSceneRenderer())
			sceneRenderer->BindShadowMap(4);

		RenderCommand::SetCullMode(CullMode::Back);
		RenderCommand::SetDepthTest(true);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetDepthMask(true);
		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::EnableEntityIDWriting(true);

		Renderer3D::BeginScene(viewProj, cameraPos, lighting);

		struct LoadingPlaceholder
		{
			glm::mat4 Transform;
			int EntityID;
		};
		std::vector<LoadingPlaceholder> loadingPlaceholders;

		auto view = registry.view<TransformComponent, MeshComponent>(entt::exclude<RectTransformComponent>);
		view.each([&](auto entityID, auto& transform, auto& mesh)
			{
				if (!mesh.Visible)
					return;

				Entity e{ entityID, scene };
				glm::mat4 worldTransform = e.GetWorldTransform();
				int id = (int)(uint32_t)entityID;

				switch (mesh.Type)
				{
				case MeshComponent::PrimitiveType::Cube:
					Renderer3D::DrawCube(worldTransform, mesh.Color, id);
					break;

				case MeshComponent::PrimitiveType::Model:
					if (!mesh.MeshAsset && mesh.MeshHandle != 0)
						mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

					if (mesh.MeshAsset)
					{
						if (mesh.MeshAsset->IsLoaded())
							Renderer3D::DrawMesh(worldTransform, mesh.MeshAsset, mesh.Color, id);
						else if (mesh.MeshAsset->IsLoading())
							loadingPlaceholders.push_back({ worldTransform, id });
					}
					break;
				}
			});

		if (!loadingPlaceholders.empty())
		{
			RenderCommand::SetDepthMask(false);
			for (const auto& placeholder : loadingPlaceholders)
			{
				Renderer3D::DrawCube(placeholder.Transform, { 0.35f, 0.75f, 1.0f, 0.35f }, placeholder.EntityID);
			}
			RenderCommand::SetDepthMask(true);
		}

		Renderer3D::EndScene();

		// Restaurem CullMode::None per no trencar textos ni sprites/ombres 2D
		RenderCommand::SetCullMode(CullMode::None);
	}

	void Render3DSystem::OnRenderShadowPass(Scene* scene)
	{
		R2D_PROFILE_SCOPE("Render3D System: OnRenderShadowPass");

		m_HasActiveShadows = false;
		auto sceneRenderer = scene->GetSceneRenderer();
		if (!sceneRenderer)
			return;

		auto& registry = scene->GetEntityRegistry();

		bool foundShadowLight = false;
		glm::vec3 lightDir(0.0f, -1.0f, 0.0f);
		float shadowDistance = 25.0f;

		auto dirLightView = registry.view<TransformComponent, DirectionalLightComponent>();
		dirLightView.each([&](auto entityID, auto& tc, auto& dl)
			{
				if (foundShadowLight)
					return;

				if (!dl.CastShadows)
				{
					foundShadowLight = true;
					return;
				}

				Entity lightEntity{ entityID, scene };
				glm::mat4 worldTx = lightEntity.GetWorldTransform();
				lightDir = -glm::normalize(glm::vec3(worldTx[2]));
				shadowDistance = dl.ShadowDistance;
				m_HasActiveShadows = true;
				foundShadowLight = true;
			});

		if (!m_HasActiveShadows)
			return;

		glm::vec3 focusPoint(0.0f);
		if (m_UseCustomCamera && m_HasCustomFocus)
		{
			focusPoint = m_CustomFocusPoint;
		}
		else if (Entity camEntity = scene->GetPrimaryCameraEntity())
		{
			glm::mat4 camTx = camEntity.GetWorldTransform();
			glm::vec3 camPos = glm::vec3(camTx[3]);
			glm::vec3 camForward = -glm::normalize(glm::vec3(camTx[2]));
			focusPoint = camPos + camForward * (shadowDistance * 0.4f);
		}

		glm::vec3 up = (std::abs(glm::dot(lightDir, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f)
			? glm::vec3(0.0f, 0.0f, 1.0f)
			: glm::vec3(0.0f, 1.0f, 0.0f);

		glm::vec3 lightPos = focusPoint - lightDir * (shadowDistance * 1.5f);
		glm::mat4 lightView = glm::lookAt(lightPos, focusPoint, up);
		glm::mat4 lightProj = glm::ortho(-shadowDistance, shadowDistance, -shadowDistance, shadowDistance, 0.1f, shadowDistance * 4.0f);
		m_CachedLightSpaceMatrix = lightProj * lightView;

		sceneRenderer->BeginShadowPass();

		RenderCommand::SetDepthTest(true);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetDepthMask(true);

		Renderer3D::BeginShadowPass(m_CachedLightSpaceMatrix);

		auto meshView = registry.view<TransformComponent, MeshComponent>(entt::exclude<RectTransformComponent>);
		meshView.each([&](auto entityID, auto& tc, auto& mesh)
			{
				if (!mesh.Visible)
					return;

				Entity e{ entityID, scene };
				glm::mat4 worldTransform = e.GetWorldTransform();

				switch (mesh.Type)
				{
				case MeshComponent::PrimitiveType::Cube:
					Renderer3D::DrawShadowCube(worldTransform);
					break;

				case MeshComponent::PrimitiveType::Model:
					if (!mesh.MeshAsset && mesh.MeshHandle != 0)
						mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

					if (mesh.MeshAsset && mesh.MeshAsset->IsLoaded())
						Renderer3D::DrawShadowMesh(worldTransform, mesh.MeshAsset);
					break;
				}
			});

		Renderer3D::EndShadowPass();
		RenderCommand::SetCullMode(CullMode::None);
		sceneRenderer->EndShadowPass();
	}

}