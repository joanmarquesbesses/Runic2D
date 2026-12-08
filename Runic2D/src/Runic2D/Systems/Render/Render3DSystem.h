#pragma once

#include "Runic2D/Systems/System.h"
#include <glm/glm.hpp>

namespace Runic2D {

	class RUNIC_API Render3DSystem : public System
	{
	public:
		Render3DSystem() = default;
		virtual ~Render3DSystem() override = default;

		virtual void OnRender(Scene* scene) override;

		void SetCustomCamera(const glm::mat4& vp)
		{
			m_CustomViewProj = vp;
			m_UseCustomCamera = true;
		}

		void ClearCustomCamera()
		{
			m_UseCustomCamera = false;
		}

	private:
		glm::mat4 m_CustomViewProj = glm::mat4(1.0f);
		bool m_UseCustomCamera = false;
	};

}