#pragma once

#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/ScriptingComponents.h"

#include "Core/Test3DLevelManager.h"

namespace Test3D
{

#define REGISTER_SCRIPT(ScriptType) \
	if (name == #ScriptType) \
	{ \
		if (entity.HasComponent<Runic2D::NativeScriptComponent>()) \
			entity.RemoveComponent<Runic2D::NativeScriptComponent>(); \
		auto& nsc = entity.AddComponent<Runic2D::NativeScriptComponent>(); \
		nsc.Bind<ScriptType>(); \
		nsc.ClassName = #ScriptType; \
		return; \
	}

	namespace ScriptRegistry {

		static std::vector<std::string> GetScriptNames()
		{
			return { "Test3DLevelManager" };
		}

		static void BindScript(std::string name, Runic2D::Entity entity)
		{
			REGISTER_SCRIPT(Test3DLevelManager);
		}
	}

}