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
		if (instanceColor.a < 0.99f || (mat && mat->AlbedoColor.a < 0.99f))
			return MaterialDepthMode::Translucent;
		if (mat && mat->AlphaCutoff > 0.0f)
			return MaterialDepthMode::AlphaMasked;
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

		m_PointLights.clear();
		auto pointLightView = registry.view<TransformComponent, PointLight3DComponent>();
		pointLightView.each([&](auto entityID, auto& tc, auto& pl)
			{
				if (m_PointLights.size() >= MAX_CLUSTER_POINT_LIGHTS)
					return;

				Entity lightEntity{ entityID, scene };
				glm::vec3 worldPos = glm::vec3(lightEntity.GetWorldTransform()[3]);

				PointLight3DData dst;
				dst.PositionRadius = glm::vec4(worldPos, pl.Radius);
				dst.ColorIntensity = glm::vec4(pl.Color, pl.Intensity);
				dst.Params = glm::vec4(pl.Falloff, 0.0f, 0.0f, 0.0f);
				m_PointLights.push_back(dst);
			});

		lighting.PointLightCount = (int)m_PointLights.size();
		lighting.LightSpaceMatrices = m_CascadeMatrices;
		lighting.CascadePlaneDistances = m_CascadePlaneDistances;
		lighting.CascadeBiasScales = m_CascadeBiasScales;
		lighting.ShadowParams = glm::vec4(m_HasActiveShadows ? 1.0f : 0.0f, m_ShadowBias, 0.0f, 0.0f);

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
			sceneRenderer->BindIBL(5, 6, 7);
			sceneRenderer->BindClusterBuffers();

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

		PrepareBoneMatrices(scene);
		m_RenderCandidates.clear();
		m_LoadingPlaceholders.clear();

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
					m_RenderCandidates.push_back({ cubeVAO, defaultMat, worldTransform, mesh.Color, id, 24, s_CubeBounds, -1 });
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
							int entityBoneOffset = GetEntityBoneOffset((uint32_t)entityID);
							const Animator3DComponent* animComp = registry.try_get<Animator3DComponent>(entityID);
							for (const auto& sub : submeshes)
							{
								Ref<Material> mat = (sub.MaterialIndex < materials.size()) ? materials[sub.MaterialIndex] : defaultMat;
								int subBoneOffset = (sub.IsSkinned && entityBoneOffset >= 0) ? entityBoneOffset : -1;
								glm::mat4 subLocalTx = sub.LocalTransform;
								if (!sub.IsSkinned && animComp && sub.NodeIndex >= 0 && sub.NodeIndex < (int)animComp->NodeGlobalTransforms.size())
									subLocalTx = animComp->NodeGlobalTransforms[sub.NodeIndex];

								AABB bounds = (subBoneOffset >= 0) ? AABB() : sub.BoundingBox;
								m_RenderCandidates.push_back(
									{
										sub.VAO,
										mat,
										worldTransform * subLocalTx,
										mesh.Color,
										id,
										sub.VertexCount,
										bounds,
										subBoneOffset
									}
								);
							}
						}
						else if (mesh.MeshAsset->IsLoading())
						{
							m_LoadingPlaceholders.push_back({ worldTransform, id });
						}
					}
					break;
				}
			}
		);

		uint32_t culledCount = FilterCandidatesByFrustum(
			viewProj,
			m_FrustumCullingEnabled,
			m_RenderCandidates,
			m_VisibleFlags,
			m_VisibleRenderItems
		);
		Renderer3D::AddCulledCount(culledCount);

		if (!m_VisibleRenderItems.empty())
		{
			// Ordenem sempre Opaque -> AlphaMasked -> Translucent (i per VAO/Material si instancing est� actiu)
			std::sort(m_VisibleRenderItems.begin(), m_VisibleRenderItems.end(), [&](const RenderCandidate& a, const RenderCandidate& b)
				{
					MaterialDepthMode modeA = GetMaterialDepthMode(a.Mat, a.Color);
					MaterialDepthMode modeB = GetMaterialDepthMode(b.Mat, b.Color);
					if (modeA != modeB) return (int)modeA < (int)modeB;
					if (m_InstancingEnabled)
					{
						if (a.VAO.get() != b.VAO.get()) return a.VAO.get() < b.VAO.get();
						return a.Mat.get() < b.Mat.get();
					}
					return false;
				});

			// 1. Depth Pre-Pass (nom�s per a opacs)
			if (m_DepthPrepassEnabled)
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
							&& ((m_VisibleRenderItems[j].Mat ? m_VisibleRenderItems[j].Mat->TwoSided : false) == twoSidedI)
							&& m_VisibleRenderItems[i].BoneOffset < 0 && m_VisibleRenderItems[j].BoneOffset < 0)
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
								m_InstanceBatch.push_back(InstanceData::FromMatrix(m_VisibleRenderItems[k].WorldTransform, glm::vec4(1.0f), -1));

							Renderer3D::DrawDepthSubmeshInstanced(m_VisibleRenderItems[i].VAO, m_InstanceBatch, twoSidedI);
						}
						i = j;
					}
				}

				Renderer3D::EndDepthPrepass();
				RenderCommand::SetColorMask(true);
				RenderCommand::EnableEntityIDWriting(true);
			}

			// 2. Passada PBR de Color
			int lastModeInt = -1;
			auto applyDepthStateForMode = [&](MaterialDepthMode mode)
				{
					if ((int)mode == lastModeInt)
						return;
					lastModeInt = (int)mode;

					switch (mode)
					{
					case MaterialDepthMode::Opaque:
						RenderCommand::SetDepthMask(!m_DepthPrepassEnabled);
						RenderCommand::SetDepthFunc(m_DepthPrepassEnabled ? DepthFunc::LessEqual : DepthFunc::Less);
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
				for (const auto& item : m_VisibleRenderItems)
				{
					applyDepthStateForMode(GetMaterialDepthMode(item.Mat, item.Color));
					Renderer3D::DrawSubmesh(item.VAO, item.WorldTransform, item.Mat, item.Color, item.EntityID, item.VertexCount, item.BoneOffset);
				}
			}
			else
			{
				size_t i = 0;
				while (i < m_VisibleRenderItems.size())
				{
					MaterialDepthMode modeI = GetMaterialDepthMode(m_VisibleRenderItems[i].Mat, m_VisibleRenderItems[i].Color);
					size_t j = i + 1;
					while (j < m_VisibleRenderItems.size()
						&& GetMaterialDepthMode(m_VisibleRenderItems[j].Mat, m_VisibleRenderItems[j].Color) == modeI
						&& m_VisibleRenderItems[j].VAO.get() == m_VisibleRenderItems[i].VAO.get()
						&& m_VisibleRenderItems[j].Mat.get() == m_VisibleRenderItems[i].Mat.get()
						&& m_VisibleRenderItems[i].BoneOffset < 0 && m_VisibleRenderItems[j].BoneOffset < 0)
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
							m_InstanceBatch.push_back(InstanceData::FromMatrix(item.WorldTransform, item.Color, item.EntityID));
						}
						Renderer3D::DrawSubmeshInstanced(m_VisibleRenderItems[i].VAO, m_InstanceBatch, m_VisibleRenderItems[i].Mat, m_VisibleRenderItems[i].VertexCount);
					}
					i = j;
				}
			}

			RenderCommand::SetDepthMask(true);
			RenderCommand::SetDepthFunc(DepthFunc::Less);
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

		if (!m_LoadingPlaceholders.empty())
		{
			RenderCommand::SetDepthMask(false);
			for (const auto& placeholder : m_LoadingPlaceholders)
			{
				Renderer3D::DrawCube(placeholder.Transform, { 0.35f, 0.75f, 1.0f, 0.35f }, placeholder.EntityID);
			}
			RenderCommand::SetDepthMask(true);
		}

		Renderer3D::EndScene();

		// Alliberem les refer�ncies d'aquest frame conservant la capacitat dels buffers
		m_RenderCandidates.clear();
		m_PointLights.clear();
		m_VisibleRenderItems.clear();
		m_LoadingPlaceholders.clear();
		m_FrameBoneMatrices.clear(); 
		m_EntityBoneOffsets.clear();
		m_MeshBindPoseOffsets.clear();

		// Restaurem CullMode::None per no trencar textos ni sprites/ombres 2D
		RenderCommand::SetCullMode(CullMode::None);
	}

	void Render3DSystem::PrepareBoneMatrices(Scene* scene)
	{
		m_FrameBoneMatrices.clear();
		m_EntityBoneOffsets.clear();
		m_MeshBindPoseOffsets.clear();

		auto& registry = scene->GetEntityRegistry();

		// 1. Entitats amb Animator3DComponent actiu
		auto animView = registry.view<MeshComponent, Animator3DComponent>();
		animView.each([&](auto entityID, auto& mesh, auto& anim)
			{
				if (anim.BoneMatrices.empty())
					return;

				size_t boneCount = std::min<size_t>(anim.BoneMatrices.size(), MAX_BONES_3D);
				if (m_FrameBoneMatrices.size() + boneCount > MAX_TOTAL_BONE_MATRICES)
					return;

				int offset = (int)m_FrameBoneMatrices.size();
				m_FrameBoneMatrices.insert(
					m_FrameBoneMatrices.end(),
					anim.BoneMatrices.begin(),
					anim.BoneMatrices.begin() + boneCount
				);
				m_EntityBoneOffsets[(uint32_t)entityID] = offset;
			});

		// 2. Models amb esquelet per� sense Animator3DComponent (Bind Pose compartida per Mesh)
		auto meshOnlyView = registry.view<MeshComponent>(entt::exclude<Animator3DComponent>);
		meshOnlyView.each([&](auto entityID, auto& mesh)
			{
				if (!mesh.Visible || mesh.Type != MeshComponent::PrimitiveType::Model)
					return;

				if (!mesh.MeshAsset && mesh.MeshHandle != 0)
					mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

				if (!mesh.MeshAsset || !mesh.MeshAsset->IsLoaded() || !mesh.MeshAsset->HasSkeleton())
					return;

				const Mesh* meshPtr = mesh.MeshAsset.get();
				auto it = m_MeshBindPoseOffsets.find(meshPtr);
				if (it != m_MeshBindPoseOffsets.end())
				{
					m_EntityBoneOffsets[(uint32_t)entityID] = it->second;
					return;
				}

				const auto& bindPose = meshPtr->GetSkeleton().BindPoseMatrices;
				if (bindPose.empty())
					return;

				size_t boneCount = std::min<size_t>(bindPose.size(), MAX_BONES_3D);
				if (m_FrameBoneMatrices.size() + boneCount > MAX_TOTAL_BONE_MATRICES)
					return;

				int offset = (int)m_FrameBoneMatrices.size();
				m_FrameBoneMatrices.insert(
					m_FrameBoneMatrices.end(),
					bindPose.begin(),
					bindPose.begin() + boneCount
				);
				m_MeshBindPoseOffsets[meshPtr] = offset;
				m_EntityBoneOffsets[(uint32_t)entityID] = offset;
			});

		Renderer3D::UploadBoneMatrices(m_FrameBoneMatrices);
	}

	int Render3DSystem::GetEntityBoneOffset(uint32_t entityID) const
	{
		auto it = m_EntityBoneOffsets.find(entityID);
		return (it != m_EntityBoneOffsets.end()) ? it->second : -1;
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
				shadowDistance = std::max(dl.ShadowDistance, 2.0f);
				m_HasActiveShadows = true;
				foundShadowLight = true;
				m_ShadowBias = dl.ShadowBias;
			});

		if (!m_HasActiveShadows)
			return;

		// Obtenim la c�mera activa (Editor o Joc) per ajustar-hi les 4 cascades
		glm::mat4 camView(1.0f);
		glm::mat4 camProj(1.0f);
		glm::vec3 camPos(0.0f);
		glm::vec3 camForward(0.0f, 0.0f, -1.0f);

		if (m_UseCustomCamera)
		{
			camView = m_CustomView;
			camProj = m_CustomProj;
			camPos = m_CustomCameraPos;
			glm::mat4 invV = glm::inverse(camView);
			camForward = -glm::normalize(glm::vec3(invV[2]));
		}
		else if (Entity camEntity = scene->GetPrimaryCameraEntity())
		{
			auto& camera = camEntity.GetComponent<CameraComponent>().Camera;
			glm::mat4 camTx = camEntity.GetWorldTransform();
			camPos = glm::vec3(camTx[3]);
			camForward = -glm::normalize(glm::vec3(camTx[2]));
			camView = glm::inverse(camTx);
			camProj = camera.GetProjection();
		}
		else
		{
			m_HasActiveShadows = false;
			return;
		}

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

		PrepareBoneMatrices(scene);
		// Recollim candidats un sol cop per a totes les cascades
		m_ShadowCandidates.clear();
		const auto& cubeVAO = Renderer3D::GetCubeVertexArray();
		const auto& defaultMat = Renderer3D::GetDefaultMaterial();

		auto meshView = registry.view<TransformComponent, MeshComponent>(entt::exclude<RectTransformComponent>);
		meshView.each([&](auto entityID, auto& tc, auto& mesh)
			{
				if (!mesh.Visible || !mesh.CastShadows)
					return;

				Entity e{ entityID, scene };
				glm::mat4 worldTransform = e.GetWorldTransform();

				switch (mesh.Type)
				{
				case MeshComponent::PrimitiveType::Cube:
					m_ShadowCandidates.push_back({ cubeVAO, worldTransform, false, s_CubeBounds, -1 });
					break;

				case MeshComponent::PrimitiveType::Model:
					if (!mesh.MeshAsset && mesh.MeshHandle != 0)
						mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

					if (mesh.MeshAsset && mesh.MeshAsset->IsLoaded())
					{
						const auto& submeshes = mesh.MeshAsset->GetSubmeshes();
						const auto& materials = mesh.MeshAsset->GetMaterials();
						int entityBoneOffset = GetEntityBoneOffset((uint32_t)entityID);
						const Animator3DComponent* animComp = registry.try_get<Animator3DComponent>(entityID);
						for (const auto& sub : submeshes)
						{
							Ref<Material> mat = (sub.MaterialIndex < materials.size()) ? materials[sub.MaterialIndex] : defaultMat;
							int subBoneOffset = (sub.IsSkinned && entityBoneOffset >= 0) ? entityBoneOffset : -1;
							glm::mat4 subLocalTx = sub.LocalTransform;
							if (!sub.IsSkinned && animComp && sub.NodeIndex >= 0 && sub.NodeIndex < (int)animComp->NodeGlobalTransforms.size())
								subLocalTx = animComp->NodeGlobalTransforms[sub.NodeIndex];

							AABB bounds = (subBoneOffset >= 0) ? AABB() : sub.BoundingBox;
							m_ShadowCandidates.push_back({ sub.VAO, worldTransform * subLocalTx, mat ? mat->TwoSided : false, bounds, subBoneOffset });
						}
					}
					break;
				}
			});

		if (m_InstancingEnabled && !m_ShadowCandidates.empty())
		{
			std::sort(m_ShadowCandidates.begin(), m_ShadowCandidates.end(), [](const ShadowCandidate& a, const ShadowCandidate& b)
				{
					if (a.VAO.get() != b.VAO.get()) return a.VAO.get() < b.VAO.get();
					return a.TwoSided < b.TwoSided;
				});
		}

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

			if (!m_InstancingEnabled)
			{
				for (const auto& item : m_VisibleShadowItems)
				{
					if (item.VAO == cubeVAO)
						Renderer3D::DrawShadowCube(item.WorldTransform);
					else
						Renderer3D::DrawShadowSubmesh(item.VAO, item.WorldTransform, item.TwoSided, item.BoneOffset);
				}
			}
			else if (!m_VisibleShadowItems.empty())
			{
				size_t i = 0;
				while (i < m_VisibleShadowItems.size())
				{
					size_t j = i + 1;
					while (j < m_VisibleShadowItems.size()
						&& m_VisibleShadowItems[j].VAO.get() == m_VisibleShadowItems[i].VAO.get()
						&& m_VisibleShadowItems[j].TwoSided == m_VisibleShadowItems[i].TwoSided
						&& m_VisibleShadowItems[i].BoneOffset < 0 && m_VisibleShadowItems[j].BoneOffset < 0)
					{
						++j;
					}

					size_t runCount = j - i;
					if (runCount == 1)
					{
						const auto& item = m_VisibleShadowItems[i];
						Renderer3D::DrawShadowSubmesh(item.VAO, item.WorldTransform, item.TwoSided, item.BoneOffset);
					}
					else
					{
						m_InstanceBatch.clear();
						if (m_InstanceBatch.capacity() < runCount)
							m_InstanceBatch.reserve(runCount);
						for (size_t k = i; k < j; ++k)
							m_InstanceBatch.push_back(InstanceData::FromMatrix(m_VisibleShadowItems[k].WorldTransform, glm::vec4(1.0f), -1));

						Renderer3D::DrawShadowSubmeshInstanced(m_VisibleShadowItems[i].VAO, m_InstanceBatch, m_VisibleShadowItems[i].TwoSided);
					}
					i = j;
				}
			}
		}

		Renderer3D::EndShadowPass();

		m_ShadowCandidates.clear();
		m_VisibleShadowItems.clear();
		m_FrameBoneMatrices.clear(); 
		m_EntityBoneOffsets.clear();
		m_MeshBindPoseOffsets.clear();

		RenderCommand::SetCullMode(CullMode::None);
		sceneRenderer->EndShadowPass();
	}

}