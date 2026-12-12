#pragma once

#include "Runic2D/Systems/System.h"
#include "Runic2D/Renderer/Core/Shader.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/Core/StorageBuffer.h"

#include <unordered_map>
#include <cstdint>

namespace Runic2D {

	class RUNIC_API Particle3DSystem : public System
	{
	public:
		Particle3DSystem() = default;
		virtual ~Particle3DSystem() override = default;

		virtual void OnUpdate(Timestep ts, Scene* scene) override;
		virtual void OnRender(Scene* scene) override;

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

	private:
		Ref<Shader> m_SimulateShader;
		Ref<Shader> m_RenderShader;
		Ref<VertexArray> m_QuadVAO;

		std::unordered_map<uint64_t, EmitterGPUBuffer> m_Emitters;
		uint32_t m_SimulationStep = 0;
	};

}