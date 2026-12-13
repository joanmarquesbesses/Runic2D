#pragma once

#include "Runic2D/Systems/System.h"
#include "Runic2D/Renderer/Core/Shader.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/Core/StorageBuffer.h"

#include <entt.hpp>
#include <glm/glm.hpp>
#include <unordered_map>
#include <vector>
#include <cstdint>

namespace Runic2D {

	class RUNIC_API Particle3DSystem : public System
	{
	public:
		Particle3DSystem() = default;
		virtual ~Particle3DSystem() override = default;

		virtual void OnUpdate(Timestep ts, Scene* scene) override;
		virtual void OnRender(Scene* scene) override;

		void SetCameraPosition(const glm::vec3& pos)
		{
			m_CustomCameraPos = pos;
			m_UseCustomCameraPos = true;
		}
		void ClearCameraPosition() { m_UseCustomCameraPos = false; }

		uint32_t GetActiveEmitterCount() const;

	private:
		void EnsureResources();

		struct EmitterGPUBuffer
		{
			Ref<StorageBuffer> ParticleBuffer;
			Ref<StorageBuffer> ControlBuffer;
			uint32_t Capacity = 0;
			bool SeenThisFrame = true;
			float RemainingActiveTime = 0.0f;
		};

		struct EmitterRenderItem
		{
			entt::entity EntityID = entt::null;
			uint64_t UUID = 0;
			int SortOrder = 0;
			int DistanceBucket = 0;
			bool AdditiveBlend = true;
			float DistanceSq = 0.0f;
		};

	private:
		Ref<Shader> m_SimulateShader;
		Ref<Shader> m_RenderShader;
		Ref<VertexArray> m_QuadVAO;

		std::unordered_map<uint64_t, EmitterGPUBuffer> m_Emitters;
		std::vector<EmitterRenderItem> m_SortedEmitters;
		glm::vec3 m_CustomCameraPos{ 0.0f };
		bool m_UseCustomCameraPos = false;
		uint32_t m_SimulationStep = 0;
	};

}