#pragma once

// For use in Runic2D applications
#include "Runic2D/Core/App/Application.h"

#include "Runic2D/Core/App/Layer.h"
#include "Runic2D/Core/Base/Log.h"

#include "Runic2D/Core/Base/Timestep.h"

#include "Runic2D/Core/Input/Input.h"
#include "Runic2D/Core/Input/KeyCodes.h"
#include "Runic2D/Core/Input/MouseButtonCodes.h"
#include "Runic2D/Core/Input/InputManager.h"

#include "Runic2D/Events/ApplicationEvent.h"
#include "Runic2D/Events/KeyEvent.h"
#include "Runic2D/Events/MouseEvent.h"

#ifndef R2D_DIST
#include "Runic2D/ImGui/ImGuiLayer.h"
#endif

#include "Runic2D/Project/Project.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/SceneManager.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/ScriptableEntity.h"
#include "Runic2D/Scene/SceneSerializer.h"
#include "Runic2D/Scene/Tween.h"

#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"
#include "Runic2D/Scene/Components/ScriptingComponents.h"
#include "Runic2D/Scene/Components/AIComponents.h"
#include "Runic2D/Scene/Components/AudioComponents.h"
#include "Runic2D/Scene/Components/LogicComponents.h"

#include "Runic2D/Systems/System.h"
#include "Runic2D/Systems/Physics/Physics2DSystem.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"
#include "Runic2D/Systems/Render/Render3DSystem.h"
#include "Runic2D/Systems/Render/Particle2DSystem.h"
#include "Runic2D/Systems/Render/Particle3DSystem.h"

#include "Runic2D/Scripting/ScriptEngine.h"

#include "Runic2D/Utils/SceneUtils.h"
#include "Runic2D/Utils/Random.h"

// Asset Management
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Audio/AudioEngine.h"

// Renderer
#include "Runic2D/Renderer/Core/Renderer.h"
#include "Runic2D/Renderer/Core/RenderCommand.h"
#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"
#include "Runic2D/Renderer/3D/Mesh.h"
#include "Runic2D/Renderer/3D/Material.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"

#include "Runic2D/Renderer/Core/Buffer.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/Core/Shader.h"
#include "Runic2D/Renderer/Core/FrameBuffer.h"
#include "Runic2D/Renderer/Core/StorageBuffer.h"
#include "Runic2D/Renderer/Core/Texture.h"
#include "Runic2D/Renderer/2D/SubTexture2D.h"
#include "Runic2D/Renderer/2D/Animation2D.h"
// --------


