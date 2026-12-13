#include "R2Dpch.h"
#include "Particle3DSystem.h"

#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"

#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Renderer/Core/Buffer.h"
#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"

#include <algorithm>
#include <vector>
#include <cmath>

namespace Runic2D {

	struct GPUParticleData
	{
		glm::vec4 PositionLife;
		glm::vec4 VelocityMaxLife;
		glm::vec4 ColorBegin;
		glm::vec4 ColorEnd;
		glm::vec4 SizeRot;
	};

	static constexpr uint32_t MAX_PARTICLES_PER_EMITTER = 100000;

	void Particle3DSystem::EnsureResources()
	{
		if (m_SimulateShader && m_RenderShader && m_QuadVAO)
			return;

		m_SimulateShader = ResourceManager::Get<Shader>("Resources/Shaders/Particle3D_Simulate.glsl");
		m_RenderShader = ResourceManager::Get<Shader>("Resources/Shaders/Particle3D_Render.glsl");

		m_QuadVAO = VertexArray::Create();
		float quadVertices[] = {
			-0.5f, -0.5f,  0.0f, 0.0f,
			 0.5f, -0.5f,  1.0f, 0.0f,
			 0.5f,  0.5f,  1.0f, 1.0f,
			-0.5f,  0.5f,  0.0f, 1.0f
		};
		Ref<VertexBuffer> vb = VertexBuffer::Create(quadVertices, sizeof(quadVertices));
		vb->SetLayout({
			{ ShaderDataType::Float2, "a_Position" },
			{ ShaderDataType::Float2, "a_TexCoord" }
			});
		m_QuadVAO->AddVertexBuffer(vb);

		uint32_t indices[] = { 0, 1, 2, 2, 3, 0 };
		m_QuadVAO->SetIndexBuffer(IndexBuffer::Create(indices, 6));
	}

	void Particle3DSystem::OnUpdate(Timestep ts, Scene* scene)
	{
		if (!scene || scene->IsPaused())
			return;

		R2D_PROFILE_SCOPE("Particle3D System: OnUpdate");

		EnsureResources();
		if (!m_SimulateShader)
			return;

		float dt = std::min((float)ts, 0.1f);
		if (dt <= 0.0f)
			return;

		m_SimulationStep++;

		for (auto& [id, gpu] : m_Emitters)
			gpu.SeenThisFrame = false;

		bool anyDispatched = false;
		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<IDComponent, TransformComponent, ParticleEmitter3DComponent>(entt::exclude<RectTransformComponent>);
		view.each([&](auto entityID, auto& idComp, auto& tc, auto& emitter)
			{
				uint64_t uuid = (uint64_t)idComp.ID;
				uint32_t maxParticles = std::clamp(emitter.MaxParticles, 1u, MAX_PARTICLES_PER_EMITTER);

				auto& gpu = m_Emitters[uuid];
				gpu.SeenThisFrame = true;

				uint32_t emitCount = 0;
				if (emitter.PendingBurst > 0)
				{
					emitCount += emitter.PendingBurst;
					emitter.PendingBurst = 0;
				}

				if (emitter.Playing && emitter.Looping && emitter.EmissionRate > 0.0f)
				{
					emitter.SpawnAccumulator += emitter.EmissionRate * dt;
					uint32_t rateEmit = (uint32_t)emitter.SpawnAccumulator;
					emitter.SpawnAccumulator -= (float)rateEmit;
					emitCount += rateEmit;
				}

				emitCount = std::min(emitCount, maxParticles);

				if (emitCount > 0)
				{
					float maxLife = std::max(emitter.LifeTimeMax, emitter.LifeTimeMin);
					gpu.RemainingActiveTime = std::max(gpu.RemainingActiveTime, maxLife + 0.05f);
				}

				// Si mai ha em�s o ja ha expirat l'�ltima part�cula, ens estalviem el Compute
				if (gpu.RemainingActiveTime <= 0.0f)
					return;

				if (!gpu.ParticleBuffer || gpu.Capacity != maxParticles)
				{
					uint32_t bufferSize = maxParticles * (uint32_t)sizeof(GPUParticleData);
					gpu.ParticleBuffer = StorageBuffer::Create(bufferSize, 7);
					std::vector<uint8_t> zeros(bufferSize, 0);
					gpu.ParticleBuffer->SetData(zeros.data(), bufferSize, 0);

					if (!gpu.ControlBuffer)
						gpu.ControlBuffer = StorageBuffer::Create(sizeof(uint32_t), 8);

					gpu.Capacity = maxParticles;
				}

				uint32_t zeroSpawned = 0;
				gpu.ControlBuffer->SetData(&zeroSpawned, sizeof(uint32_t), 0);

				gpu.ParticleBuffer->Bind(7);
				gpu.ControlBuffer->Bind(8);

				Entity e{ entityID, scene };
				glm::mat4 worldTx = e.GetWorldTransform();

				m_SimulateShader->Bind();
				m_SimulateShader->SetInt("u_MaxParticles", (int)maxParticles);
				m_SimulateShader->SetInt("u_EmitCount", (int)emitCount);
				m_SimulateShader->SetFloat("u_DeltaTime", dt);
				m_SimulateShader->SetInt("u_RandomSeed", (int)(m_SimulationStep ^ ((uint32_t)entityID * 2654435761u)));
				m_SimulateShader->SetMat4("u_EmitterTransform", worldTx);
				m_SimulateShader->SetInt("u_Shape", (int)emitter.Shape);
				m_SimulateShader->SetFloat3("u_ShapeExtents", emitter.ShapeExtents);
				m_SimulateShader->SetFloat3("u_VelocityMin", emitter.VelocityMin);
				m_SimulateShader->SetFloat3("u_VelocityMax", emitter.VelocityMax);
				m_SimulateShader->SetFloat3("u_Gravity", emitter.Gravity);
				m_SimulateShader->SetFloat("u_LifeMin", emitter.LifeTimeMin);
				m_SimulateShader->SetFloat("u_LifeMax", emitter.LifeTimeMax);
				m_SimulateShader->SetFloat("u_SizeBegin", emitter.SizeBegin);
				m_SimulateShader->SetFloat("u_SizeEnd", emitter.SizeEnd);
				m_SimulateShader->SetFloat("u_RotationSpeed", emitter.RotationSpeed);
				m_SimulateShader->SetFloat4("u_ColorBegin", emitter.ColorBegin);
				m_SimulateShader->SetFloat4("u_ColorEnd", emitter.ColorEnd);

				uint32_t groups = (maxParticles + 127) / 128;
				RenderCommand::DispatchCompute(groups, 1, 1);
				anyDispatched = true;

				gpu.RemainingActiveTime = std::max(0.0f, gpu.RemainingActiveTime - dt);
			});

		if (anyDispatched)
			RenderCommand::MemoryBarrier(MemoryBarrierType::ShaderStorage);

		// Netegem emissors d'entitats eliminades
		for (auto it = m_Emitters.begin(); it != m_Emitters.end(); )
		{
			if (!it->second.SeenThisFrame)
				it = m_Emitters.erase(it);
			else
				++it;
		}
	}

	void Particle3DSystem::OnRender(Scene* scene)
	{
		if (!scene || m_Emitters.empty())
			return;

		R2D_PROFILE_SCOPE("Particle3D System: OnRender");

		glm::vec3 cameraPos(0.0f);
		if (m_UseCustomCameraPos)
		{
			cameraPos = m_CustomCameraPos;
		}
		else if (Entity camEntity = scene->GetPrimaryCameraEntity())
		{
			cameraPos = glm::vec3(camEntity.GetWorldTransform()[3]);
		}

		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<IDComponent, TransformComponent, ParticleEmitter3DComponent>(entt::exclude<RectTransformComponent>);

		m_SortedEmitters.clear();
		view.each([&](auto entityID, auto& idComp, auto& tc, auto& emitter)
			{
				auto it = m_Emitters.find((uint64_t)idComp.ID);
				if (it == m_Emitters.end() || !it->second.ParticleBuffer || it->second.RemainingActiveTime <= 0.0f)
					return;

				Entity e{ entityID, scene };
				glm::vec3 emitterPos = glm::vec3(e.GetWorldTransform()[3]);
				glm::vec3 diff = emitterPos - cameraPos;
				float distSq = glm::dot(diff, diff);
				int distBucket = (int)std::floor(std::sqrt(distSq) * 4.0f); // Buckets de 25 cm per empat net

				m_SortedEmitters.push_back({
					entityID,
					(uint64_t)idComp.ID,
					emitter.SortOrder,
					distBucket,
					emitter.AdditiveBlend,
					distSq
					});
			});

		if (m_SortedEmitters.empty())
			return;

		std::sort(m_SortedEmitters.begin(), m_SortedEmitters.end(), [](const EmitterRenderItem& a, const EmitterRenderItem& b)
			{
				if (a.SortOrder != b.SortOrder)
					return a.SortOrder < b.SortOrder;

				if (a.DistanceBucket != b.DistanceBucket)
					return a.DistanceBucket > b.DistanceBucket; // Back-to-front

				// Dins el mateix bucket de distància: Alpha (ex. fum) abans que Additive (ex. xispes)
				if (a.AdditiveBlend != b.AdditiveBlend)
					return !a.AdditiveBlend;

				return a.DistanceSq > b.DistanceSq;
			});

		EnsureResources();
		if (!m_RenderShader || !m_QuadVAO)
			return;

		RenderCommand::SetCullMode(CullMode::None);
		RenderCommand::SetDepthTest(true);
		RenderCommand::SetDepthFunc(DepthFunc::LessEqual);
		RenderCommand::SetDepthMask(false);
		RenderCommand::EnableEntityIDWriting(true);

		m_RenderShader->Bind();
		m_RenderShader->SetInt("u_Texture", 0);

		const auto& whiteTex = Renderer3D::GetWhiteTexture();
		int lastBlend = -1;

		for (const auto& item : m_SortedEmitters)
		{
			auto it = m_Emitters.find(item.UUID);
			if (it == m_Emitters.end() || !it->second.ParticleBuffer)
				continue;

			auto& emitter = registry.get<ParticleEmitter3DComponent>(item.EntityID);

			if (!emitter.Texture && emitter.TextureUUID != 0)
				emitter.Texture = ResourceManager::Get<Texture2D>(emitter.TextureUUID);

			int desiredBlend = emitter.AdditiveBlend ? 1 : 0;
			if (desiredBlend != lastBlend)
			{
				RenderCommand::SetBlendMode(emitter.AdditiveBlend ? BlendMode::Additive : BlendMode::Alpha);
				lastBlend = desiredBlend;
			}

			if (emitter.Texture)
				emitter.Texture->Bind(0);
			else if (whiteTex)
				whiteTex->Bind(0);

			it->second.ParticleBuffer->Bind(7);

			m_RenderShader->SetFloat("u_EmissiveIntensity", emitter.EmissiveIntensity);
			m_RenderShader->SetInt("u_SoftCircle", (emitter.Texture || !emitter.SoftCircleFallback) ? 0 : 1);
			m_RenderShader->SetInt("u_EntityID", (int)(uint32_t)item.EntityID);

			RenderCommand::DrawIndexedInstanced(m_QuadVAO, it->second.Capacity);
		}

		m_SortedEmitters.clear();

		RenderCommand::SetBlendMode(BlendMode::Alpha);
		RenderCommand::SetDepthFunc(DepthFunc::Less);
		RenderCommand::SetDepthMask(true);
	}

	uint32_t Particle3DSystem::GetActiveEmitterCount() const
	{
		uint32_t count = 0;
		for (const auto& [id, gpu] : m_Emitters)
		{
			if (gpu.RemainingActiveTime > 0.0f)
				count++;
		}
		return count;
	}

}