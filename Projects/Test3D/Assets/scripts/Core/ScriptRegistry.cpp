#include "Test3DPCH.h"
#include "ScriptRegistry.h"

#include "Runic2D/Scripting/ScriptEngine.h"
#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Core/Input/InputManager.h"

namespace Test3D
{
	extern "C" {
		__declspec(dllexport) void InitRuntimeModule() {
			Runic2D::ScriptEngine::SetScriptBinder(ScriptRegistry::BindScript);

#ifndef R2D_DIST
			Runic2D::ScriptEngine::SetScriptNamesGetter(ScriptRegistry::GetScriptNames);
#endif

			R2D_CORE_INFO("Test3D DLL: Inicialitzada.");
		}
	}

	extern "C" {
		__declspec(dllexport) void ShutdownRuntimeModule() {
#ifndef R2D_DIST
			Runic2D::ComponentRegistry::Clear();
#endif
			R2D_CORE_INFO("Test3D DLL: Shutdown correcte!");
		}
	}
}