#pragma once

#include "Runic2D/Systems/System.h"

namespace Runic2D {

	class RUNIC_API BoneAttachment3DSystem : public System
	{
	public:
		BoneAttachment3DSystem() = default;
		virtual ~BoneAttachment3DSystem() override = default;

		virtual void OnUpdate(Timestep ts, Scene* scene) override;
	};

}