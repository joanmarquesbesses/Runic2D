#include "R2Dpch.h"
#include "Render3DSystem.h"

#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"

#include "Runic2D/Core/Threading/JobSystem.h"

#include "Runic2D/Assets/ResourceManager.h"

#include "Runic2D/Renderer/RenderCommand.h"
#include "Runic2D/Renderer/SceneRenderer.h"
#include "Runic2D/Renderer/Renderer3D.h"

#include "Runic2D/Math/Frustum.h"

#include <glm/gtc/matrix_transform.hpp>

namespace Runic2D {

	void Render3DSystem::OnRender(Scene* scene)
	{
		R2D_PROFILE_SCOPE("Render3D System: OnRender");

		glm::mat4 viewMatrix(1.0f);
		glm::mat4 projMatrix(1.0f);
		glm::mat4 viewProj(1.0f);
		glm::vec3 cameraPos(0.0f);

		if (m_UseCustomCamera)
		{
			viewMatrix = m_CustomView;
			projMatrix = m_CustomProj;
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
			viewMatrix = glm::inverse(camTransform);
			projMatrix = camera.GetProjection();
			viewProj = projMatrix * viewMatrix;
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
		lighting.ShadowParams = glm::vec4(m_HasActiveShadows ? 1.0f : 0.0f, m_ShadowBias, 0.0f, 0.0f);

		if (auto sceneRenderer = scene->GetSceneRenderer())
			sceneRenderer->BindShadowMap(4);

		RenderCommand::SetCullMode(CullMode::Back);
		RenderCommand::SetDepthTest(true);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetDepthMask(true);
		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::EnableEntityIDWriting(true);

		Renderer3D::BeginScene(viewProj, cameraPos, lighting);

		struct RenderCandidate
		{
			Ref<VertexArray> VAO;
			Ref<Material> Mat;
			glm::mat4 WorldTransform;
			glm::vec4 Color;
			int EntityID;
			uint32_t VertexCount;
			AABB LocalBounds;
		};

		struct LoadingPlaceholder
		{
			glm::mat4 Transform;
			int EntityID;
		};

		std::vector<RenderCandidate> candidates;
		std::vector<LoadingPlaceholder> loadingPlaceholders;

		static const AABB s_CubeBounds = { glm::vec3(-0.5f), glm::vec3(0.5f) };
		const auto& cubeVAO = Renderer3D::GetCubeVertexArray();
		const auto& defaultMat = Renderer3D::GetDefaultMaterial();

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
					candidates.push_back({ cubeVAO, defaultMat, worldTransform, mesh.Color, id, 24, s_CubeBounds });
					break;

				case MeshComponent::PrimitiveType::Model:
					if (!mesh.MeshAsset && mesh.MeshHandle != 0)
						mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

					if (mesh.MeshAsset)
					{
						if (mesh.MeshAsset->IsLoaded())
						{
							const auto& submeshes = mesh.MeshAsset->GetSubmeshes();
							const auto& materials = mesh.MeshAsset->GetMaterials();
							for (const auto& sub : submeshes)
							{
								Ref<Material> mat = (sub.MaterialIndex < materials.size()) ? materials[sub.MaterialIndex] : defaultMat;
								candidates.push_back(
									{
										sub.VAO,
										mat,
										worldTransform * sub.LocalTransform,
										mesh.Color,
										id,
										sub.VertexCount,
										sub.BoundingBox
									}
								);
							}
						}
						else if (mesh.MeshAsset->IsLoading())
						{
							loadingPlaceholders.push_back({ worldTransform, id });
						}
					}
					break;
				}
			}
		);

		// Frustum Culling en paral·lel amb JobSystem::Dispatch
		std::vector<uint8_t> visibleFlags(candidates.size(), 1);
		if (m_FrustumCullingEnabled && !candidates.empty())
		{
			R2D_PROFILE_SCOPE("Render3D: Frustum Culling");
			Frustum frustum = Frustum::FromViewProjection(viewProj);

			auto stats = JobSystem::Dispatch((uint32_t)candidates.size(), 64, [&](uint32_t start, uint32_t end)
				{
					for (uint32_t i = start; i < end; ++i)
					{
						if (!frustum.IsBoxVisible(candidates[i].WorldTransform, candidates[i].LocalBounds))
							visibleFlags[i] = 0;
					}
				}
			);
			if (stats.GroupsDispatched > 0)
				JobSystem::Wait();
		}

		std::vector<RenderCandidate> visibleItems;
		visibleItems.reserve(candidates.size());
		uint32_t culledCount = 0;
		for (size_t i = 0; i < candidates.size(); ++i)
		{
			if (visibleFlags[i])
				visibleItems.push_back(candidates[i]);
			else
				culledCount++;
		}
		Renderer3D::AddCulledCount(culledCount);

		if (!m_InstancingEnabled)
		{
			for (const auto& item : visibleItems)
				Renderer3D::DrawSubmesh(item.VAO, item.WorldTransform, item.Mat, item.Color, item.EntityID, item.VertexCount);
		}
		else if (!visibleItems.empty())
		{
			// Agrupem per (VAO, Material) per maximitzar GPU Instancing
			std::sort(visibleItems.begin(), visibleItems.end(), [](const RenderCandidate& a, const RenderCandidate& b)
				{
					if (a.VAO.get() != b.VAO.get()) return a.VAO.get() < b.VAO.get();
					return a.Mat.get() < b.Mat.get();
				});

			size_t i = 0;
			while (i < visibleItems.size())
			{
				size_t j = i + 1;
				while (j < visibleItems.size()
					&& visibleItems[j].VAO.get() == visibleItems[i].VAO.get()
					&& visibleItems[j].Mat.get() == visibleItems[i].Mat.get())
				{
					++j;
				}

				size_t runCount = j - i;
				if (runCount == 1)
				{
					const auto& item = visibleItems[i];
					Renderer3D::DrawSubmesh(item.VAO, item.WorldTransform, item.Mat, item.Color, item.EntityID, item.VertexCount);
				}
				else
				{
					std::vector<InstanceData> batch;
					batch.reserve(runCount);
					for (size_t k = i; k < j; ++k)
					{
						const auto& item = visibleItems[k];
						batch.push_back(InstanceData::FromMatrix(item.WorldTransform, item.Color, item.EntityID));
					}
					Renderer3D::DrawSubmeshInstanced(visibleItems[i].VAO, batch, visibleItems[i].Mat, visibleItems[i].VertexCount);
				}
				i = j;
			}
		}

		if (std::abs(projMatrix[3][3]) < 0.0001f)
		{
			if (auto sceneRenderer = scene->GetSceneRenderer())
			{
				const auto& env = sceneRenderer->GetEnvironmentSettings();
				if (env.SkyMode != SkyboxMode::None)
				{
					glm::mat4 skyboxViewProj = projMatrix * glm::mat4(glm::mat3(viewMatrix));
					Renderer3D::DrawSkybox(skyboxViewProj, env);
				}
			}
		}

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
				m_ShadowBias = dl.ShadowBias;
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

		struct ShadowCandidate
		{
			Ref<VertexArray> VAO;
			glm::mat4 WorldTransform;
			bool TwoSided;
		};
		std::vector<ShadowCandidate> shadowItems;

		const auto& cubeVAO = Renderer3D::GetCubeVertexArray();
		const auto& defaultMat = Renderer3D::GetDefaultMaterial();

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
					shadowItems.push_back({ cubeVAO, worldTransform, false });
					break;

				case MeshComponent::PrimitiveType::Model:
					if (!mesh.MeshAsset && mesh.MeshHandle != 0)
						mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

					if (mesh.MeshAsset && mesh.MeshAsset->IsLoaded())
					{
						const auto& submeshes = mesh.MeshAsset->GetSubmeshes();
						const auto& materials = mesh.MeshAsset->GetMaterials();
						for (const auto& sub : submeshes)
						{
							Ref<Material> mat = (sub.MaterialIndex < materials.size()) ? materials[sub.MaterialIndex] : defaultMat;
							shadowItems.push_back({ sub.VAO, worldTransform * sub.LocalTransform, mat ? mat->TwoSided : false });
						}
					}
					break;
				}
			});

		if (!m_InstancingEnabled)
		{
			for (const auto& item : shadowItems)
			{
				RenderCommand::SetCullMode(item.TwoSided ? CullMode::None : CullMode::Back);
				if (item.VAO == cubeVAO)
					Renderer3D::DrawShadowCube(item.WorldTransform);
				else
				{
					// Fem servir batch d'1 o DrawShadowSubmeshInstanced
					std::vector<InstanceData> single = { InstanceData::FromMatrix(item.WorldTransform, glm::vec4(1.0f), -1) };
					Renderer3D::DrawShadowSubmeshInstanced(item.VAO, single, item.TwoSided);
				}
			}
		}
		else if (!shadowItems.empty())
		{
			std::sort(shadowItems.begin(), shadowItems.end(), [](const ShadowCandidate& a, const ShadowCandidate& b)
				{
					if (a.VAO.get() != b.VAO.get()) return a.VAO.get() < b.VAO.get();
					return a.TwoSided < b.TwoSided;
				});

			size_t i = 0;
			while (i < shadowItems.size())
			{
				size_t j = i + 1;
				while (j < shadowItems.size()
					&& shadowItems[j].VAO.get() == shadowItems[i].VAO.get()
					&& shadowItems[j].TwoSided == shadowItems[i].TwoSided)
				{
					++j;
				}

				std::vector<InstanceData> batch;
				batch.reserve(j - i);
				for (size_t k = i; k < j; ++k)
					batch.push_back(InstanceData::FromMatrix(shadowItems[k].WorldTransform, glm::vec4(1.0f), -1));

				Renderer3D::DrawShadowSubmeshInstanced(shadowItems[i].VAO, batch, shadowItems[i].TwoSided);
				i = j;
			}
		}

		Renderer3D::EndShadowPass();
		RenderCommand::SetCullMode(CullMode::None);
		sceneRenderer->EndShadowPass();
	}

}