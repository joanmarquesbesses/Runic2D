#include "R2Dpch.h"
#include "Render3DSystem.h"

#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"
#include "Runic2D/Scene/Components/MotionComponents.h"

#include "Runic2D/Core/Threading/JobSystem.h"

#include "Runic2D/Assets/ResourceManager.h"

#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"

#include "Runic2D/Math/Frustum.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

namespace Runic2D {

	static const AABB s_CubeBounds = { glm::vec3(-0.5f), glm::vec3(0.5f) };

	enum class MaterialDepthMode
	{
		Opaque = 0,
		AlphaMasked = 1,
		Translucent = 2
	};

	static MaterialDepthMode GetMaterialDepthMode(const Ref<Material>& mat, const glm::vec4& instanceColor)
	{
		if (instanceColor.a < 0.99f)
			return MaterialDepthMode::Translucent;
		if (mat)
		{
			if (mat->AlphaMode == MaterialAlphaMode::Blend || mat->AlbedoColor.a < 0.99f)
				return MaterialDepthMode::Translucent;
			if (mat->AlphaMode == MaterialAlphaMode::Mask && mat->AlphaCutoff > 0.0f)
				return MaterialDepthMode::AlphaMasked;
		}
		return MaterialDepthMode::Opaque;
	}

	template<typename TCandidate>
	static uint32_t FilterCandidatesByFrustum(
		const glm::mat4& viewProj,
		bool cullingEnabled,
		const std::vector<TCandidate>& candidates,
		std::vector<uint8_t>& visibleFlags,
		std::vector<TCandidate>& outVisible)
	{
		visibleFlags.assign(candidates.size(), 1);
		if (cullingEnabled && !candidates.empty())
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

		outVisible.clear();
		if (outVisible.capacity() < candidates.size())
			outVisible.reserve(candidates.size());

		uint32_t culledCount = 0;
		for (size_t i = 0; i < candidates.size(); ++i)
		{
			if (visibleFlags[i])
				outVisible.push_back(candidates[i]);
			else
				culledCount++;
		}
		return culledCount;
	}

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
			{
				ClearFrameBuffers();
				return;
			}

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

		uint32_t dirLightCount = 0;
		bool foundDirLight = false;
		auto dirLightView = registry.view<TransformComponent, DirectionalLightComponent>();
		dirLightView.each([&](auto entityID, auto& tc, auto& dl)
			{
				if (!dl.Enabled)
					return;

				dirLightCount++;
				if (foundDirLight)
					return;

				Entity lightEntity{ entityID, scene };
				glm::mat4 worldTx = lightEntity.GetWorldTransform();
				glm::vec3 forward = -glm::normalize(glm::vec3(worldTx[2]));

				lighting.DirLightDirection = glm::vec4(forward, 1.0f);
				lighting.DirLightColorIntensity = glm::vec4(dl.Color, dl.Intensity);
				foundDirLight = true;
			});

		uint32_t pointLightCount = 0;
		m_PointLights.clear();
		auto pointLightView = registry.view<TransformComponent, PointLight3DComponent>();
		pointLightView.each([&](auto entityID, auto& tc, auto& pl)
			{
				if (!pl.Enabled || m_PointLights.size() >= MAX_CLUSTER_POINT_LIGHTS)
					return;

				pointLightCount++;
				Entity lightEntity{ entityID, scene };
				glm::vec3 worldPos = glm::vec3(lightEntity.GetWorldTransform()[3]);

				int pointShadowSlot = -1;
				for (uint32_t p = 0; p < m_PointShadowCount; ++p)
				{
					if (m_PointShadowSlots[p].EntityID == (uint32_t)entityID)
					{
						pointShadowSlot = (int)p;
						break;
					}
				}

				PointLight3DData dst;
				dst.PositionRadius = glm::vec4(worldPos, pl.Radius);
				dst.ColorIntensity = glm::vec4(pl.Color, pl.Intensity);
				dst.Params = glm::vec4(pl.Falloff, 0.0f, 0.0f, (float)pointShadowSlot);
				m_PointLights.push_back(dst);
			});

		uint32_t spotLightCount = 0;
		auto spotLightView = registry.view<TransformComponent, SpotLight3DComponent>();
		spotLightView.each([&](auto entityID, auto& tc, auto& sl)
			{
				if (!sl.Enabled || m_PointLights.size() >= MAX_CLUSTER_POINT_LIGHTS)
					return;

				spotLightCount++;
				Entity lightEntity{ entityID, scene };
				glm::mat4 worldTx = lightEntity.GetWorldTransform();
				glm::vec3 worldPos = glm::vec3(worldTx[3]);
				glm::vec3 worldDir = -glm::normalize(glm::vec3(worldTx[2]));

				float outerDeg = std::clamp(sl.OuterConeAngle, 1.0f, 89.0f);
				float innerDeg = std::clamp(sl.InnerConeAngle, 0.5f, outerDeg);
				float innerCos = std::cos(glm::radians(innerDeg));
				float outerCos = std::cos(glm::radians(outerDeg));

				int spotShadowSlot = -1;
				for (uint32_t s = 0; s < m_SpotShadowCount; ++s)
				{
					if (m_SpotShadowSlots[s].EntityID == (uint32_t)entityID)
					{
						spotShadowSlot = (int)s;
						break;
					}
				}

				PointLight3DData dst;
				dst.PositionRadius = glm::vec4(worldPos, sl.Range);
				dst.ColorIntensity = glm::vec4(sl.Color, sl.Intensity);
				dst.Params = glm::vec4(sl.Falloff, 1.0f, outerCos, (float)spotShadowSlot);
				dst.DirectionInner = glm::vec4(worldDir, innerCos);
				dst.VolumetricParams = glm::vec4(sl.VolumetricIntensity, 0.0f, 0.0f, 0.0f);
				m_PointLights.push_back(dst);
			});

		lighting.PointLightCount = (int)m_PointLights.size();
		lighting.DirectionalLightStatsCount = dirLightCount;
		lighting.PointLightStatsCount = pointLightCount;
		lighting.SpotLightStatsCount = spotLightCount;
		lighting.LightSpaceMatrices = m_CascadeMatrices;
		lighting.CascadePlaneDistances = m_CascadePlaneDistances;
		lighting.CascadeBiasScales = m_CascadeBiasScales;
		lighting.ShadowParams = glm::vec4(m_HasActiveShadows ? 1.0f : 0.0f, m_ShadowBias, 0.0f, 0.0f);
		lighting.ActiveSpotShadowCount = m_SpotShadowCount;
		for (uint32_t s = 0; s < MAX_SPOT_SHADOWS; ++s)
		{
			if (s < m_SpotShadowCount)
			{
				lighting.SpotLightSpaceMatrices[s] = m_SpotShadowSlots[s].LightSpaceMatrix;
				lighting.SpotShadowParams[s] = glm::vec4(1.0f, m_SpotShadowSlots[s].Bias, m_SpotShadowSlots[s].Range, m_SpotShadowSlots[s].Strength);
			}
			else
			{
				lighting.SpotLightSpaceMatrices[s] = glm::mat4(1.0f);
				lighting.SpotShadowParams[s] = glm::vec4(0.0f);
			}
		}

		lighting.ActivePointShadowCount = m_PointShadowCount;
		for (uint32_t p = 0; p < MAX_POINT_SHADOWS; ++p)
		{
			if (p < m_PointShadowCount)
				lighting.PointShadowParams[p] = glm::vec4(1.0f, m_PointShadowSlots[p].Bias, m_PointShadowSlots[p].Range, m_PointShadowSlots[p].Strength);
			else
				lighting.PointShadowParams[p] = glm::vec4(0.0f);
		}

		glm::vec4 clusterParams(-0.1f, -1000.0f, 1280.0f, 720.0f);
		bool isOrtho = std::abs(projMatrix[3][3]) > 0.5f;

		if (auto sceneRenderer = scene->GetSceneRenderer())
		{
			sceneRenderer->UpdateIBL(
				glm::vec3(lighting.DirLightDirection),
				glm::vec3(lighting.DirLightColorIntensity) * lighting.DirLightColorIntensity.w,
				foundDirLight
			);
			sceneRenderer->UpdateClusters(viewMatrix, projMatrix, m_PointLights);

			sceneRenderer->BindShadowMap(4);
			sceneRenderer->BindSpotShadowMap(8);
			sceneRenderer->BindPointShadowMap(9);
			const auto& pp = sceneRenderer->GetPostProcessSettings();
			lighting.SSAOParams = glm::vec4(pp.SSAOEnabled ? 1.0f : 0.0f, pp.SSAODirectInfluence, 0.0f, 0.0f);
			sceneRenderer->BindSSAOMap(10);
			lighting.InvProjection = pp.ContactShadowsEnabled ? glm::inverse(projMatrix) : glm::mat4(1.0f);
			lighting.ContactShadowParams = glm::vec4(
				pp.ContactShadowsEnabled ? 1.0f : 0.0f,
				pp.ContactShadowLength,
				pp.ContactShadowBias,
				pp.ContactShadowIntensity
			);
			lighting.ContactShadowSteps = pp.ContactShadowSteps;
			sceneRenderer->BindContactDepthMap(11);
			sceneRenderer->BindIBL(5, 6, 7);

			const auto& env = sceneRenderer->GetEnvironmentSettings();
			lighting.ShadowParams.z = sceneRenderer->HasActiveIBL() ? 1.0f : 0.0f;
			lighting.ShadowParams.w = env.IBLIntensity;
			lighting.ClusteredEnabled = true;

			clusterParams = glm::vec4(
				sceneRenderer->GetClusterViewNearZ(),
				sceneRenderer->GetClusterViewFarZ(),
				(float)sceneRenderer->GetViewportWidth(),
				(float)sceneRenderer->GetViewportHeight()
			);
			isOrtho = sceneRenderer->IsClusterOrtho();
		}
		else
		{
			lighting.ClusteredEnabled = false;
		}

		RenderCommand::SetCullMode(CullMode::Back);
		RenderCommand::SetDepthTest(true);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetDepthMask(true);
		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::EnableEntityIDWriting(true);

		Renderer3D::BeginScene(viewProj, viewMatrix, cameraPos, lighting, clusterParams, isOrtho);

		if (!m_FrameDataCollected)
			CollectRenderData(scene, false);

		uint32_t culledCount = FilterCandidatesByFrustum(
			viewProj,
			m_FrustumCullingEnabled,
			m_RenderCandidates,
			m_VisibleFlags,
			m_VisibleRenderItems
		);
		Renderer3D::AddCulledCount(culledCount);

		size_t translucentStart = 0;

		const auto& sceneRendererPtr = scene->GetSceneRenderer();
		const bool ssaoActive = (sceneRendererPtr != nullptr) && sceneRendererPtr->GetPostProcessSettings().SSAOEnabled;
		const bool contactShadowsActive = (sceneRendererPtr != nullptr) && sceneRendererPtr->GetPostProcessSettings().ContactShadowsEnabled;
		const bool depthPrepassActive = m_DepthPrepassEnabled || ssaoActive || contactShadowsActive;

		auto drawItemRange = [&](size_t beginIdx, size_t endIdx)
			{
				int lastModeInt = -1;
				auto applyDepthStateForMode = [&](MaterialDepthMode mode)
					{
						if ((int)mode == lastModeInt)
							return;
						lastModeInt = (int)mode;

						switch (mode)
						{
						case MaterialDepthMode::Opaque:
							RenderCommand::SetDepthMask(!depthPrepassActive);
							RenderCommand::SetDepthFunc(depthPrepassActive ? DepthFunc::LessEqual : DepthFunc::Less);
							break;
						case MaterialDepthMode::AlphaMasked:
							RenderCommand::SetDepthMask(true);
							RenderCommand::SetDepthFunc(DepthFunc::Less);
							break;
						case MaterialDepthMode::Translucent:
							RenderCommand::SetDepthMask(false);
							RenderCommand::SetDepthFunc(DepthFunc::LessEqual);
							break;
						}
					};

				if (!m_InstancingEnabled)
				{
					for (size_t idx = beginIdx; idx < endIdx; ++idx)
					{
						const auto& item = m_VisibleRenderItems[idx];
						applyDepthStateForMode(GetMaterialDepthMode(item.Mat, item.Color));
						Renderer3D::DrawSubmesh(item.VAO, item.WorldTransform, item.Mat, item.Color, item.EntityID, item.VertexCount, item.BoneOffset);
					}
					return;
				}

				size_t i = beginIdx;
				while (i < endIdx)
				{
					MaterialDepthMode modeI = GetMaterialDepthMode(m_VisibleRenderItems[i].Mat, m_VisibleRenderItems[i].Color);
					size_t j = i + 1;
					while (j < endIdx
						&& GetMaterialDepthMode(m_VisibleRenderItems[j].Mat, m_VisibleRenderItems[j].Color) == modeI
						&& m_VisibleRenderItems[j].VAO.get() == m_VisibleRenderItems[i].VAO.get()
						&& m_VisibleRenderItems[j].Mat.get() == m_VisibleRenderItems[i].Mat.get())
					{
						++j;
					}

					applyDepthStateForMode(modeI);

					size_t runCount = j - i;
					if (runCount == 1)
					{
						const auto& item = m_VisibleRenderItems[i];
						Renderer3D::DrawSubmesh(item.VAO, item.WorldTransform, item.Mat, item.Color, item.EntityID, item.VertexCount, item.BoneOffset);
					}
					else
					{
						m_InstanceBatch.clear();
						if (m_InstanceBatch.capacity() < runCount)
							m_InstanceBatch.reserve(runCount);
						for (size_t k = i; k < j; ++k)
						{
							const auto& item = m_VisibleRenderItems[k];
							m_InstanceBatch.push_back(InstanceData::FromMatrix(item.WorldTransform, item.Color, item.EntityID, item.BoneOffset));
						}
						Renderer3D::DrawSubmeshInstanced(m_VisibleRenderItems[i].VAO, m_InstanceBatch, m_VisibleRenderItems[i].Mat, m_VisibleRenderItems[i].VertexCount);
					}
					i = j;
				}
			};

		if (!m_VisibleRenderItems.empty())
		{
			for (auto& item : m_VisibleRenderItems)
			{
				if (item.DepthMode != (uint8_t)MaterialDepthMode::Translucent)
					continue;

				glm::vec3 localCenter = item.LocalBounds.IsValid()
					? (item.LocalBounds.Min + item.LocalBounds.Max) * 0.5f
					: glm::vec3(0.0f);
				glm::vec3 worldCenter = glm::vec3(item.WorldTransform * glm::vec4(localCenter, 1.0f));
				glm::vec3 diff = worldCenter - cameraPos;
				item.DistanceSq = glm::dot(diff, diff);
			}

			// Ordenem: Opaque -> AlphaMasked (per VAO/Material per Instancing) -> Translucent (back-to-front)
			std::sort(m_VisibleRenderItems.begin(), m_VisibleRenderItems.end(), [&](const RenderCandidate& a, const RenderCandidate& b)
				{
					if (a.DepthMode != b.DepthMode)
						return a.DepthMode < b.DepthMode;

					if (a.DepthMode == (uint8_t)MaterialDepthMode::Translucent)
					{
						if (a.DistanceSq != b.DistanceSq)
							return a.DistanceSq > b.DistanceSq;
					}

					if (m_InstancingEnabled)
					{
						if (a.VAO.get() != b.VAO.get()) return a.VAO.get() < b.VAO.get();
						return a.Mat.get() < b.Mat.get();
					}
					return false;
				});

			// 1. Depth Pre-Pass (nom�s per a opacs)
			if (depthPrepassActive)
			{
				R2D_PROFILE_SCOPE("Render3D: Depth Pre-Pass");

				RenderCommand::SetColorMask(false);
				RenderCommand::EnableEntityIDWriting(false);
				RenderCommand::SetDepthTest(true);
				RenderCommand::SetDepthMask(true);
				RenderCommand::SetDepthFunc(DepthFunc::Less);

				Renderer3D::BeginDepthPrepass();

				if (!m_InstancingEnabled)
				{
					for (const auto& item : m_VisibleRenderItems)
					{
						if (GetMaterialDepthMode(item.Mat, item.Color) != MaterialDepthMode::Opaque)
							break;
						bool twoSided = item.Mat ? item.Mat->TwoSided : false;
						Renderer3D::DrawDepthSubmesh(item.VAO, item.WorldTransform, twoSided, item.BoneOffset);
					}
				}
				else
				{
					size_t i = 0;
					while (i < m_VisibleRenderItems.size()
						&& GetMaterialDepthMode(m_VisibleRenderItems[i].Mat, m_VisibleRenderItems[i].Color) == MaterialDepthMode::Opaque)
					{
						bool twoSidedI = m_VisibleRenderItems[i].Mat ? m_VisibleRenderItems[i].Mat->TwoSided : false;
						size_t j = i + 1;
						while (j < m_VisibleRenderItems.size()
							&& GetMaterialDepthMode(m_VisibleRenderItems[j].Mat, m_VisibleRenderItems[j].Color) == MaterialDepthMode::Opaque
							&& m_VisibleRenderItems[j].VAO.get() == m_VisibleRenderItems[i].VAO.get()
							&& ((m_VisibleRenderItems[j].Mat ? m_VisibleRenderItems[j].Mat->TwoSided : false) == twoSidedI))
						{
							++j;
						}

						size_t runCount = j - i;
						if (runCount == 1)
						{
							Renderer3D::DrawDepthSubmesh(m_VisibleRenderItems[i].VAO, m_VisibleRenderItems[i].WorldTransform, twoSidedI, m_VisibleRenderItems[i].BoneOffset);
						}
						else
						{
							m_InstanceBatch.clear();
							if (m_InstanceBatch.capacity() < runCount)
								m_InstanceBatch.reserve(runCount);
							for (size_t k = i; k < j; ++k)
								m_InstanceBatch.push_back(InstanceData::FromMatrix(m_VisibleRenderItems[k].WorldTransform, glm::vec4(1.0f), -1, m_VisibleRenderItems[k].BoneOffset));

							Renderer3D::DrawDepthSubmeshInstanced(m_VisibleRenderItems[i].VAO, m_InstanceBatch, twoSidedI);
						}
						i = j;
					}
				}

				Renderer3D::EndDepthPrepass();
				RenderCommand::SetColorMask(true);
				RenderCommand::EnableEntityIDWriting(true);
			}

			if (ssaoActive)
			{
				Renderer3D::RenderSSAO(*sceneRendererPtr, projMatrix);
				sceneRendererPtr->BindSSAOMap(10);
			}

			if (contactShadowsActive)
			{
				sceneRendererPtr->CopyMainHDRDepthForContactShadows();
				sceneRendererPtr->BindContactDepthMap(11);
			}

			// 2a. Passada PBR de Color (Opaque i AlphaMasked)
			translucentStart = 0;
			while (translucentStart < m_VisibleRenderItems.size()
				&& m_VisibleRenderItems[translucentStart].DepthMode != (uint8_t)MaterialDepthMode::Translucent)
			{
				++translucentStart;
			}

			if (translucentStart > 0)
			{
				drawItemRange(0, translucentStart);
				RenderCommand::SetDepthMask(true);
				RenderCommand::SetDepthFunc(DepthFunc::Less);
			}
		}

		// 2b. Skybox abans dels objectes Translucent perquè no els sobrescrigui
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

		// 2c. Passada PBR de Color (Translucent, back-to-front damunt del Skybox)
		if (translucentStart < m_VisibleRenderItems.size())
		{
			drawItemRange(translucentStart, m_VisibleRenderItems.size());
			RenderCommand::SetDepthMask(true);
			RenderCommand::SetDepthFunc(DepthFunc::Less);
		}

		if (!m_LoadingPlaceholders.empty())
		{
			RenderCommand::SetDepthMask(false);
			for (const auto& placeholder : m_LoadingPlaceholders)
			{
				Renderer3D::DrawCube(placeholder.Transform, { 0.35f, 0.75f, 1.0f, 0.35f }, placeholder.EntityID);
			}
			RenderCommand::SetDepthMask(true);
		}

		if (auto sceneRenderer = scene->GetSceneRenderer())
			Renderer3D::RenderVolumetricLights(*sceneRenderer, viewMatrix, projMatrix);

		Renderer3D::EndScene();

		ClearFrameBuffers();

		// Restaurem CullMode::None per no trencar textos ni sprites/ombres 2D
		RenderCommand::SetCullMode(CullMode::None);
	}

	void Render3DSystem::ClearFrameBuffers()
	{
		// Alliberem les referències d'aquest frame conservant la capacitat dels buffers
		m_RenderCandidates.clear();
		m_LoadingPlaceholders.clear();
		m_ShadowCandidates.clear();
		m_VisibleRenderItems.clear();
		m_VisibleShadowItems.clear();
		m_PointLights.clear();
		m_FrameBoneMatrices.clear();
		m_MeshBindPoseOffsets.clear();
		m_FrameDataCollected = false;
	}

	void Render3DSystem::CollectRenderData(Scene* scene, bool collectShadows)
	{
		R2D_PROFILE_SCOPE("Render3D: CollectRenderData");

		m_RenderCandidates.clear();
		m_LoadingPlaceholders.clear();
		m_ShadowCandidates.clear();
		m_FrameBoneMatrices.clear();
		m_MeshBindPoseOffsets.clear();

		auto& registry = scene->GetEntityRegistry();
		const auto& cubeVAO = Renderer3D::GetCubeVertexArray();
		const auto& defaultMat = Renderer3D::GetDefaultMaterial();

		bool boneOverflowThisFrame = false;

		auto view = registry.view<TransformComponent, MeshComponent>(entt::exclude<RectTransformComponent>);
		view.each([&](auto entityID, auto& transform, auto& mesh)
			{
				if (!mesh.Visible)
					return;

				Entity e{ entityID, scene };
				glm::mat4 worldTransform = e.GetWorldTransform();
				int id = (int)(uint32_t)entityID;
				const bool castShadow = collectShadows && mesh.CastShadows;

				switch (mesh.Type)
				{
				case MeshComponent::PrimitiveType::Cube:
				{
					uint8_t depthMode = (uint8_t)GetMaterialDepthMode(defaultMat, mesh.Color);
					m_RenderCandidates.push_back({ cubeVAO, defaultMat, worldTransform, mesh.Color, id, 24, s_CubeBounds, -1, depthMode, 0.0f });
					if (castShadow)
						m_ShadowCandidates.push_back({ cubeVAO, worldTransform, false, s_CubeBounds, -1 });
					break;
				}
				case MeshComponent::PrimitiveType::Model:
					if (!mesh.MeshAsset && mesh.MeshHandle != 0)
						mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

					if (!mesh.MeshAsset)
						break;

					if (!mesh.MeshAsset->IsLoaded())
					{
						if (mesh.MeshAsset->IsLoading())
						{
							glm::mat4 placeholderTx = worldTransform * glm::scale(glm::mat4(1.0f), glm::vec3(0.75f));
							m_LoadingPlaceholders.push_back({ placeholderTx, id });
						}
						break;
					}

					int entityBoneOffset = -1;
					const Animator3DComponent* animComp = registry.try_get<Animator3DComponent>(entityID);

					if (animComp && !animComp->BoneMatrices.empty())
					{
						size_t boneCount = std::min<size_t>(animComp->BoneMatrices.size(), MAX_BONES_3D);
						if (m_FrameBoneMatrices.size() + boneCount <= MAX_TOTAL_BONE_MATRICES)
						{
							entityBoneOffset = (int)m_FrameBoneMatrices.size();
							m_FrameBoneMatrices.insert(
								m_FrameBoneMatrices.end(),
								animComp->BoneMatrices.begin(),
								animComp->BoneMatrices.begin() + boneCount
							);
						}
						else
						{
							boneOverflowThisFrame = true;
						}
					}
					else if (mesh.MeshAsset->HasSkeleton())
					{
						const Mesh* meshPtr = mesh.MeshAsset.get();
						auto it = m_MeshBindPoseOffsets.find(meshPtr);
						if (it != m_MeshBindPoseOffsets.end())
						{
							entityBoneOffset = it->second;
						}
						else
						{
							const auto& bindPose = meshPtr->GetSkeleton().BindPoseMatrices;
							size_t boneCount = std::min<size_t>(bindPose.size(), MAX_BONES_3D);
							if (boneCount > 0 && m_FrameBoneMatrices.size() + boneCount <= MAX_TOTAL_BONE_MATRICES)
							{
								entityBoneOffset = (int)m_FrameBoneMatrices.size();
								m_FrameBoneMatrices.insert(
									m_FrameBoneMatrices.end(),
									bindPose.begin(),
									bindPose.begin() + boneCount
								);
								m_MeshBindPoseOffsets[meshPtr] = entityBoneOffset;
							}
							else if (boneCount > 0)
							{
								boneOverflowThisFrame = true;
							}
						}
					}

					const auto& submeshes = mesh.MeshAsset->GetSubmeshes();
					for (const auto& sub : submeshes)
					{
						Ref<Material> mat = mesh.ResolveMaterial(sub.MaterialIndex, defaultMat);
						int subBoneOffset = (sub.IsSkinned && entityBoneOffset >= 0) ? entityBoneOffset : -1;

						glm::mat4 subLocalTx = sub.LocalTransform;
						if (!sub.IsSkinned && animComp && sub.NodeIndex >= 0 && sub.NodeIndex < (int)animComp->NodeGlobalTransforms.size())
							subLocalTx = animComp->NodeGlobalTransforms[sub.NodeIndex];

						glm::mat4 finalTransform = worldTransform * subLocalTx;
						AABB bounds = sub.BoundingBox;
						if (subBoneOffset >= 0)
						{
							if (animComp && !animComp->BoneMatrices.empty() && animComp->DynamicBounds.IsValid())
								bounds = animComp->DynamicBounds;
							else
								bounds = mesh.MeshAsset->GetSkeleton().BindPoseBounds;
						}

						uint8_t depthMode = (uint8_t)GetMaterialDepthMode(mat, mesh.Color);
						m_RenderCandidates.push_back({ sub.VAO, mat, finalTransform, mesh.Color, id, sub.VertexCount, bounds, subBoneOffset, depthMode, 0.0f });
						if (castShadow)
						{
							float shadowAlphaCutoff = 0.0f;
							float shadowAlbedoAlpha = mesh.Color.a;
							Ref<Texture2D> shadowAlphaMap = nullptr;
							if (mat)
							{
								shadowAlbedoAlpha *= mat->AlbedoColor.a;
								if (mat->AlphaMode == MaterialAlphaMode::Mask && mat->AlphaCutoff > 0.0f)
								{
									shadowAlphaCutoff = mat->AlphaCutoff;
									shadowAlphaMap = mat->AlbedoMap;
								}
								else if (mat->AlphaMode == MaterialAlphaMode::Blend && mat->AlbedoMap)
								{
									shadowAlphaCutoff = (mat->AlphaCutoff > 0.0f) ? mat->AlphaCutoff : 0.5f;
									shadowAlphaMap = mat->AlbedoMap;
								}
							}
							m_ShadowCandidates.push_back({ sub.VAO, finalTransform, mat ? mat->TwoSided : false, bounds, subBoneOffset, shadowAlphaMap, shadowAlphaCutoff, shadowAlbedoAlpha });
						}
					}
					break;
				}
			});

		if (boneOverflowThisFrame)
		{
			if (!m_BoneBufferOverflowWarned)
			{
				R2D_CORE_WARN("Render3DSystem: s'ha superat MAX_TOTAL_BONE_MATRICES ({0}). Algunes entitats animades es dibuixaran sense skinning!", MAX_TOTAL_BONE_MATRICES);
				m_BoneBufferOverflowWarned = true;
			}
		}
		else
		{
			m_BoneBufferOverflowWarned = false;
		}

		Renderer3D::UploadBoneMatrices(m_FrameBoneMatrices);
		m_FrameDataCollected = true;
	}

	void Render3DSystem::SubmitShadowItems(const Ref<VertexArray>& cubeVAO)
	{
		if (!m_InstancingEnabled)
		{
			for (const auto& item : m_VisibleShadowItems)
			{
				if (item.VAO == cubeVAO)
					Renderer3D::DrawShadowCube(item.WorldTransform);
				else
					Renderer3D::DrawShadowSubmesh(item.VAO, item.WorldTransform, item.TwoSided, item.BoneOffset,
						item.AlphaMap, item.AlphaCutoff, item.AlbedoAlpha);
			}
			return;
		}

		if (m_VisibleShadowItems.empty())
			return;

		size_t i = 0;
		while (i < m_VisibleShadowItems.size())
		{
			size_t j = i + 1;
			while (j < m_VisibleShadowItems.size()
				&& m_VisibleShadowItems[j].VAO.get() == m_VisibleShadowItems[i].VAO.get()
				&& m_VisibleShadowItems[j].TwoSided == m_VisibleShadowItems[i].TwoSided
				&& (m_VisibleShadowItems[j].AlphaCutoff > 0.0f) == (m_VisibleShadowItems[i].AlphaCutoff > 0.0f)
				&& (m_VisibleShadowItems[i].AlphaCutoff <= 0.0f
					|| (m_VisibleShadowItems[j].AlphaMap.get() == m_VisibleShadowItems[i].AlphaMap.get()
						&& m_VisibleShadowItems[j].AlphaCutoff == m_VisibleShadowItems[i].AlphaCutoff
						&& m_VisibleShadowItems[j].AlbedoAlpha == m_VisibleShadowItems[i].AlbedoAlpha)))
			{
				++j;
			}

			size_t runCount = j - i;
			if (runCount == 1)
			{
				const auto& item = m_VisibleShadowItems[i];
				Renderer3D::DrawShadowSubmesh(item.VAO, item.WorldTransform, item.TwoSided, item.BoneOffset,
					item.AlphaMap, item.AlphaCutoff, item.AlbedoAlpha);
			}
			else
			{
				m_InstanceBatch.clear();
				if (m_InstanceBatch.capacity() < runCount)
					m_InstanceBatch.reserve(runCount);
				for (size_t k = i; k < j; ++k)
					m_InstanceBatch.push_back(InstanceData::FromMatrix(m_VisibleShadowItems[k].WorldTransform, glm::vec4(1.0f), -1, m_VisibleShadowItems[k].BoneOffset));

				Renderer3D::DrawShadowSubmeshInstanced(m_VisibleShadowItems[i].VAO, m_InstanceBatch, m_VisibleShadowItems[i].TwoSided,
					m_VisibleShadowItems[i].AlphaMap, m_VisibleShadowItems[i].AlphaCutoff, m_VisibleShadowItems[i].AlbedoAlpha);
			}
			i = j;
		}
	}

	void Render3DSystem::OnRenderShadowPass(Scene* scene)
	{
		R2D_PROFILE_SCOPE("Render3D System: OnRenderShadowPass");

		m_HasActiveShadows = false;
		m_SpotShadowCount = 0;
		m_SpotShadowCandidates.clear();
		for (auto& slot : m_SpotShadowSlots)
			slot = SpotShadowSlot{};
		m_PointShadowCount = 0;
		m_PointShadowCandidates.clear();
		for (auto& slot : m_PointShadowSlots)
			slot = PointShadowSlot{};

		auto sceneRenderer = scene->GetSceneRenderer();
		if (!sceneRenderer)
			return;

		// Resolem la càmera activa primer (per CSM i per culling/ordenació de SpotLights)
		glm::mat4 camView(1.0f);
		glm::mat4 camProj(1.0f);
		glm::vec3 camPos(0.0f);
		glm::vec3 camForward(0.0f, 0.0f, -1.0f);
		bool hasActiveCam = false;

		if (m_UseCustomCamera)
		{
			camView = m_CustomView;
			camProj = m_CustomProj;
			camPos = m_CustomCameraPos;
			glm::mat4 invV = glm::inverse(camView);
			camForward = -glm::normalize(glm::vec3(invV[2]));
			hasActiveCam = true;
		}
		else if (Entity camEntity = scene->GetPrimaryCameraEntity())
		{
			auto& camera = camEntity.GetComponent<CameraComponent>().Camera;
			glm::mat4 camTx = camEntity.GetWorldTransform();
			camPos = glm::vec3(camTx[3]);
			camForward = -glm::normalize(glm::vec3(camTx[2]));
			camView = glm::inverse(camTx);
			camProj = camera.GetProjection();
			hasActiveCam = true;
		}

		if (!hasActiveCam)
			return;

		const Frustum camFrustum = Frustum::FromViewProjection(camProj * camView);
		auto& registry = scene->GetEntityRegistry();

		bool foundShadowLight = false;
		glm::vec3 lightDir(0.0f, -1.0f, 0.0f);
		float shadowDistance = 25.0f;

		auto dirLightView = registry.view<TransformComponent, DirectionalLightComponent>();
		dirLightView.each([&](auto entityID, auto& tc, auto& dl)
			{
				if (!dl.Enabled || foundShadowLight)
					return;

				if (!dl.CastShadows)
				{
					foundShadowLight = true;
					return;
				}

				Entity lightEntity{ entityID, scene };
				glm::mat4 worldTx = lightEntity.GetWorldTransform();
				lightDir = -glm::normalize(glm::vec3(worldTx[2]));
				shadowDistance = std::max(dl.ShadowDistance, 2.0f);
				m_HasActiveShadows = true;
				foundShadowLight = true;
				m_ShadowBias = dl.ShadowBias;
			});

		auto spotLightView = registry.view<TransformComponent, SpotLight3DComponent>();
		spotLightView.each([&](auto entityID, auto& tc, auto& sl)
			{
				if (!sl.Enabled || !sl.CastShadows)
					return;

				Entity lightEntity{ entityID, scene };
				glm::mat4 worldTx = lightEntity.GetWorldTransform();
				glm::vec3 spotPos = glm::vec3(worldTx[3]);
				glm::vec3 spotDir = -glm::normalize(glm::vec3(worldTx[2]));

				float outerDeg = std::clamp(sl.OuterConeAngle, 1.0f, 89.0f);
				float range = std::max(sl.Range, 0.5f);

				glm::vec3 toSpot = spotPos - camPos;
				float distSq = glm::dot(toSpot, toSpot);
				float maxShadowDist = std::max(m_SpotShadowMaxDistance, 2.0f);
				if (distSq > maxShadowDist * maxShadowDist)
					return;

				if (m_FrustumCullingEnabled)
				{
					if (!camFrustum.IsSphereVisible(spotPos, range))
						return;

					if (outerDeg < 60.0f)
					{
						float halfRange = range * 0.5f;
						float endRad = range * std::tan(glm::radians(outerDeg));
						glm::vec3 coneCenter = spotPos + spotDir * halfRange;
						float coneRadius = std::sqrt(halfRange * halfRange + endRad * endRad);
						if (!camFrustum.IsSphereVisible(coneCenter, coneRadius))
							return;
					}
				}

				float dist = std::sqrt(distSq);
				float fadeStart = maxShadowDist * std::clamp(m_SpotShadowFadeStart, 0.05f, 0.99f);
				float strength = 1.0f;
				if (dist > fadeStart)
					strength = std::clamp(1.0f - (dist - fadeStart) / std::max(maxShadowDist - fadeStart, 0.001f), 0.0f, 1.0f);
				if (strength <= 0.01f)
					return;

				glm::vec3 spotUp = glm::normalize(glm::vec3(worldTx[1]));
				if (glm::length(spotUp) < 0.001f || std::abs(glm::dot(spotDir, spotUp)) > 0.99f)
				{
					spotUp = (std::abs(glm::dot(spotDir, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f)
						? glm::vec3(0.0f, 0.0f, 1.0f)
						: glm::vec3(0.0f, 1.0f, 0.0f);
				}

				glm::mat4 spotProj = glm::perspective(glm::radians(outerDeg * 2.0f), 1.0f, 0.05f, range);
				glm::mat4 spotView = glm::lookAt(spotPos, spotPos + spotDir, spotUp);

				SpotShadowSlot cand;
				cand.EntityID = (uint32_t)entityID;
				cand.LightSpaceMatrix = spotProj * spotView;
				cand.Bias = sl.ShadowBias;
				cand.Range = range;
				cand.Strength = strength;
				cand.DistanceSq = distSq;
				m_SpotShadowCandidates.push_back(cand);
			});

		if (!m_SpotShadowCandidates.empty())
		{
			std::sort(m_SpotShadowCandidates.begin(), m_SpotShadowCandidates.end(),
				[](const SpotShadowSlot& a, const SpotShadowSlot& b) { return a.DistanceSq < b.DistanceSq; });

			m_SpotShadowCount = (uint32_t)std::min<size_t>(m_SpotShadowCandidates.size(), MAX_SPOT_SHADOWS);
			for (uint32_t s = 0; s < m_SpotShadowCount; ++s)
				m_SpotShadowSlots[s] = m_SpotShadowCandidates[s];
		}

		auto pointLightView = registry.view<TransformComponent, PointLight3DComponent>();
		pointLightView.each([&](auto entityID, auto& tc, auto& pl)
			{
				if (!pl.Enabled || !pl.CastShadows)
					return;

				Entity lightEntity{ entityID, scene };
				glm::vec3 pointPos = glm::vec3(lightEntity.GetWorldTransform()[3]);
				float range = std::max(pl.Radius, 0.5f);

				glm::vec3 toPoint = pointPos - camPos;
				float distSq = glm::dot(toPoint, toPoint);
				float maxShadowDist = std::max(m_PointShadowMaxDistance, 2.0f);
				if (distSq > maxShadowDist * maxShadowDist)
					return;

				if (m_FrustumCullingEnabled && !camFrustum.IsSphereVisible(pointPos, range))
					return;

				float dist = std::sqrt(distSq);
				float fadeStart = maxShadowDist * std::clamp(m_PointShadowFadeStart, 0.05f, 0.99f);
				float strength = 1.0f;
				if (dist > fadeStart)
					strength = std::clamp(1.0f - (dist - fadeStart) / std::max(maxShadowDist - fadeStart, 0.001f), 0.0f, 1.0f);
				if (strength <= 0.01f)
					return;

				PointShadowSlot cand;
				cand.EntityID = (uint32_t)entityID;
				cand.Position = pointPos;
				cand.Bias = pl.ShadowBias;
				cand.Range = range;
				cand.Strength = strength;
				cand.DistanceSq = distSq;
				m_PointShadowCandidates.push_back(cand);
			});

		if (!m_PointShadowCandidates.empty())
		{
			std::sort(m_PointShadowCandidates.begin(), m_PointShadowCandidates.end(),
				[](const PointShadowSlot& a, const PointShadowSlot& b) { return a.DistanceSq < b.DistanceSq; });

			m_PointShadowCount = (uint32_t)std::min<size_t>(m_PointShadowCandidates.size(), MAX_POINT_SHADOWS);
			for (uint32_t p = 0; p < m_PointShadowCount; ++p)
				m_PointShadowSlots[p] = m_PointShadowCandidates[p];
		}

		if (!m_HasActiveShadows && m_SpotShadowCount == 0 && m_PointShadowCount == 0)
			return;

		if (m_HasActiveShadows)
		{
			bool isOrtho = std::abs(camProj[3][3]) > 0.5f;
			glm::mat4 invProj = glm::inverse(camProj);
			glm::vec4 nearPt = invProj * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f);
			glm::vec4 farPt = invProj * glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
			float viewNearZ = nearPt.z / nearPt.w;
			float viewFarZ = farPt.z / farPt.w;

			glm::vec3 up = (std::abs(glm::dot(lightDir, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f)
				? glm::vec3(0.0f, 0.0f, 1.0f)
				: glm::vec3(0.0f, 1.0f, 0.0f);
			glm::mat4 lightRot = glm::lookAt(glm::vec3(0.0f), lightDir, up);
			glm::mat4 invLightRot = glm::inverse(lightRot);

			float zPullBack = std::max(50.0f, shadowDistance * 1.5f);

			if (isOrtho)
			{
				glm::vec3 baseCenter = (m_UseCustomCamera && m_HasCustomFocus)
					? m_CustomFocusPoint
					: (camPos + camForward * (shadowDistance * 0.5f));

				const float orthoRatios[SHADOW_CASCADE_COUNT] = { 0.15f, 0.35f, 0.65f, 1.0f };
				for (uint32_t c = 0; c < SHADOW_CASCADE_COUNT; ++c)
				{
					float splitDist = shadowDistance * orthoRatios[c];
					m_CascadePlaneDistances[c] = splitDist;

					float radius = splitDist;
					float texelSize = (radius * 2.0f) / (float)SHADOW_MAP_RESOLUTION;

					glm::vec3 centerLS = glm::vec3(lightRot * glm::vec4(baseCenter, 1.0f));
					centerLS.x = std::floor(centerLS.x / texelSize) * texelSize;
					centerLS.y = std::floor(centerLS.y / texelSize) * texelSize;
					glm::vec3 snappedCenter = glm::vec3(invLightRot * glm::vec4(centerLS, 1.0f));

					float zRange = radius * 2.0f + zPullBack * 2.0f;
					glm::mat4 lightView = glm::lookAt(snappedCenter - lightDir * (radius + zPullBack), snappedCenter, up);
					glm::mat4 lightProj = glm::ortho(-radius, radius, -radius, radius, 0.1f, zRange);
					m_CascadeMatrices[c] = lightProj * lightView;
					m_CascadeBiasScales[c] = (radius / 25.0f) * (100.0f / zRange);
				}
			}
			else
			{
				float camNear = std::max(0.05f, -viewNearZ);
				float camFar = std::max(camNear + 1.0f, -viewFarZ);
				float maxShadowDist = std::clamp(shadowDistance, camNear + 1.0f, camFar);
				float splitBaseNear = std::max(camNear, 0.5f);

				float splitDistances[SHADOW_CASCADE_COUNT + 1];
				splitDistances[0] = camNear;
				constexpr float lambda = 0.85f;
				for (uint32_t i = 1; i <= SHADOW_CASCADE_COUNT; ++i)
				{
					float p = (float)i / (float)SHADOW_CASCADE_COUNT;
					float logSplit = splitBaseNear * std::pow(maxShadowDist / splitBaseNear, p);
					float uniformSplit = splitBaseNear + (maxShadowDist - splitBaseNear) * p;
					splitDistances[i] = lambda * logSplit + (1.0f - lambda) * uniformSplit;
					m_CascadePlaneDistances[i - 1] = splitDistances[i];
				}

				glm::mat4 invViewProj = glm::inverse(camProj * camView);
				glm::vec3 nearCorners[4];
				glm::vec3 farCorners[4];
				const glm::vec2 ndcXY[4] = {
					{ -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f }
				};
				for (int i = 0; i < 4; ++i)
				{
					glm::vec4 n = invViewProj * glm::vec4(ndcXY[i], -1.0f, 1.0f);
					glm::vec4 f = invViewProj * glm::vec4(ndcXY[i], 1.0f, 1.0f);
					nearCorners[i] = glm::vec3(n) / n.w;
					farCorners[i] = glm::vec3(f) / f.w;
				}

				for (uint32_t c = 0; c < SHADOW_CASCADE_COUNT; ++c)
				{
					float tNear = (splitDistances[c] - camNear) / (camFar - camNear);
					float tFar = (splitDistances[c + 1] - camNear) / (camFar - camNear);

					glm::vec3 frustumCorners[8];
					glm::vec3 center(0.0f);
					for (int i = 0; i < 4; ++i)
					{
						frustumCorners[i] = glm::mix(nearCorners[i], farCorners[i], tNear);
						frustumCorners[i + 4] = glm::mix(nearCorners[i], farCorners[i], tFar);
						center += frustumCorners[i] + frustumCorners[i + 4];
					}
					center /= 8.0f;

					float radius = 0.0f;
					for (int i = 0; i < 8; ++i)
						radius = std::max(radius, glm::length(frustumCorners[i] - center));
					radius = std::ceil(radius * 16.0f) / 16.0f;

					float texelSize = (radius * 2.0f) / (float)SHADOW_MAP_RESOLUTION;
					glm::vec3 centerLS = glm::vec3(lightRot * glm::vec4(center, 1.0f));
					centerLS.x = std::floor(centerLS.x / texelSize) * texelSize;
					centerLS.y = std::floor(centerLS.y / texelSize) * texelSize;
					glm::vec3 snappedCenter = glm::vec3(invLightRot * glm::vec4(centerLS, 1.0f));

					float zRange = radius * 2.0f + zPullBack * 2.0f;
					glm::mat4 lightView = glm::lookAt(snappedCenter - lightDir * (radius + zPullBack), snappedCenter, up);
					glm::mat4 lightProj = glm::ortho(-radius, radius, -radius, radius, 0.1f, zRange);
					m_CascadeMatrices[c] = lightProj * lightView;
					m_CascadeBiasScales[c] = (radius / 25.0f) * (100.0f / zRange);
				}
			}
		}

		CollectRenderData(scene, true);
		const auto& cubeVAO = Renderer3D::GetCubeVertexArray();

		if (m_InstancingEnabled && !m_ShadowCandidates.empty())
		{
			std::sort(m_ShadowCandidates.begin(), m_ShadowCandidates.end(), [](const ShadowCandidate& a, const ShadowCandidate& b)
				{
					bool aAlpha = a.AlphaCutoff > 0.0f;
					bool bAlpha = b.AlphaCutoff > 0.0f;
					if (aAlpha != bAlpha) return aAlpha < bAlpha;
					if (a.VAO.get() != b.VAO.get()) return a.VAO.get() < b.VAO.get();
					if (a.TwoSided != b.TwoSided) return a.TwoSided < b.TwoSided;
					if (aAlpha)
					{
						if (a.AlphaMap.get() != b.AlphaMap.get()) return a.AlphaMap.get() < b.AlphaMap.get();
						if (a.AlphaCutoff != b.AlphaCutoff) return a.AlphaCutoff < b.AlphaCutoff;
						return a.AlbedoAlpha < b.AlbedoAlpha;
					}
					return false;
				});
		}

		if (m_HasActiveShadows)
		{
			sceneRenderer->BeginShadowPass();
			RenderCommand::SetDepthTest(true);
			RenderCommand::SetDepthFunc(DepthFunc::Less);
			RenderCommand::SetDepthMask(true);
			Renderer3D::BeginShadowPass();

			for (uint32_t c = 0; c < SHADOW_CASCADE_COUNT; ++c)
			{
				sceneRenderer->BindShadowCascadeLayer(c);
				Renderer3D::SetShadowCascadeMatrix(m_CascadeMatrices[c]);

				uint32_t shadowCulled = FilterCandidatesByFrustum(
					m_CascadeMatrices[c],
					m_FrustumCullingEnabled,
					m_ShadowCandidates,
					m_VisibleFlags,
					m_VisibleShadowItems
				);
				Renderer3D::AddShadowCulledCount(shadowCulled);
				SubmitShadowItems(cubeVAO);
			}

			Renderer3D::EndShadowPass();
			sceneRenderer->EndShadowPass();
		}

		if (m_SpotShadowCount > 0)
		{
			sceneRenderer->BeginSpotShadowPass();
			RenderCommand::SetDepthTest(true);
			RenderCommand::SetDepthFunc(DepthFunc::Less);
			RenderCommand::SetDepthMask(true);
			Renderer3D::BeginShadowPass();

			for (uint32_t s = 0; s < m_SpotShadowCount; ++s)
			{
				sceneRenderer->BindSpotShadowLayer(s);
				Renderer3D::SetShadowCascadeMatrix(m_SpotShadowSlots[s].LightSpaceMatrix);

				uint32_t spotCulled = FilterCandidatesByFrustum(
					m_SpotShadowSlots[s].LightSpaceMatrix,
					m_FrustumCullingEnabled,
					m_ShadowCandidates,
					m_VisibleFlags,
					m_VisibleShadowItems
				);
				Renderer3D::AddShadowCulledCount(spotCulled);
				SubmitShadowItems(cubeVAO);
			}

			Renderer3D::EndShadowPass();
			sceneRenderer->EndSpotShadowPass();
		}

		if (m_PointShadowCount > 0)
		{
			static const glm::vec3 s_CubeDirs[6] = {
				{  1.0f,  0.0f,  0.0f },
				{ -1.0f,  0.0f,  0.0f },
				{  0.0f,  1.0f,  0.0f },
				{  0.0f, -1.0f,  0.0f },
				{  0.0f,  0.0f,  1.0f },
				{  0.0f,  0.0f, -1.0f }
			};
			static const glm::vec3 s_CubeUps[6] = {
				{  0.0f, -1.0f,  0.0f },
				{  0.0f, -1.0f,  0.0f },
				{  0.0f,  0.0f,  1.0f },
				{  0.0f,  0.0f, -1.0f },
				{  0.0f, -1.0f,  0.0f },
				{  0.0f, -1.0f,  0.0f }
			};

			sceneRenderer->BeginPointShadowPass();
			RenderCommand::SetDepthTest(true);
			RenderCommand::SetDepthFunc(DepthFunc::Less);
			RenderCommand::SetDepthMask(true);

			for (uint32_t p = 0; p < m_PointShadowCount; ++p)
			{
				const auto& slot = m_PointShadowSlots[p];
				glm::mat4 shadowProj = glm::perspective(glm::radians(90.0f), 1.0f, 0.05f, slot.Range);
				Renderer3D::BeginPointShadowPass(slot.Position, slot.Range);

				for (uint32_t face = 0; face < 6; ++face)
				{
					sceneRenderer->BindPointShadowLayer(p * 6 + face);
					glm::mat4 faceVP = shadowProj * glm::lookAt(slot.Position, slot.Position + s_CubeDirs[face], s_CubeUps[face]);
					Renderer3D::SetShadowCascadeMatrix(faceVP);

					uint32_t pointCulled = FilterCandidatesByFrustum(
						faceVP,
						m_FrustumCullingEnabled,
						m_ShadowCandidates,
						m_VisibleFlags,
						m_VisibleShadowItems
					);
					Renderer3D::AddShadowCulledCount(pointCulled);
					SubmitShadowItems(cubeVAO);
				}
			}

			Renderer3D::EndShadowPass();
			sceneRenderer->EndPointShadowPass();
		}

		m_ShadowCandidates.clear();
		m_VisibleShadowItems.clear();

		RenderCommand::SetCullMode(CullMode::None);
	}

}