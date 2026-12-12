#include "Test3DPCH.h"
#include "ScriptRegistry.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scripting/ScriptEngine.h"
#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Core/Input/InputManager.h"

#include <yaml-cpp/yaml.h>

#ifndef R2D_DIST
#include <imgui/imgui.h>
#endif

namespace Test3D
{
	extern "C" {
		__declspec(dllexport) void InitRuntimeModule() {
			Runic2D::ScriptEngine::SetScriptBinder(ScriptRegistry::BindScript);

			Runic2D::InputManager::BindAction("MoveForward", Runic2D::KeyCode::W, 0);
			Runic2D::InputManager::BindAction("MoveBackward", Runic2D::KeyCode::S, 0);
			Runic2D::InputManager::BindAction("MoveLeft", Runic2D::KeyCode::A, 0);
			Runic2D::InputManager::BindAction("MoveRight", Runic2D::KeyCode::D, 0);
			Runic2D::InputManager::BindAction("Jump", Runic2D::KeyCode::Space, 0);
			Runic2D::InputManager::BindAction("Sprint", Runic2D::KeyCode::LeftShift, 0);
			Runic2D::InputManager::BindAction("Fire", Runic2D::MouseButton::Left, 0);
			Runic2D::InputManager::BindAction("Reload", Runic2D::KeyCode::R, 0);
			Runic2D::InputManager::BindAction("Interact", Runic2D::KeyCode::E, 0);

#ifndef R2D_DIST
			Runic2D::ScriptEngine::SetScriptNamesGetter(ScriptRegistry::GetScriptNames);
#endif

			Runic2D::ComponentRegistry::Register({
				"Player Movement", "Gameplay",
				[](Runic2D::Entity e) { if (!e.HasComponent<PlayerMovementComponent>()) e.AddComponent<PlayerMovementComponent>(); },
				[](Runic2D::Entity e) { return e.HasComponent<PlayerMovementComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<PlayerMovementComponent>();
					ImGui::DragFloat("Walk Speed", &c.WalkSpeed, 0.1f, 0.1f, 50.0f);
					ImGui::DragFloat("Sprint Speed", &c.SprintSpeed, 0.1f, 0.1f, 50.0f);
					ImGui::DragFloat("Jump Speed", &c.JumpSpeed, 0.1f, 0.1f, 30.0f);
					ImGui::DragFloat("Ground Accel", &c.GroundAcceleration, 0.5f, 1.0f, 200.0f);
					ImGui::DragFloat("Ground Decel", &c.GroundDeceleration, 0.5f, 1.0f, 200.0f);
					ImGui::DragFloat("Air Control", &c.AirControl, 0.02f, 0.0f, 1.0f);
					ImGui::DragFloat("Max Pitch Deg", &c.MaxPitchDeg, 0.5f, 10.0f, 89.5f);
					ImGui::DragFloat("Ground Check Margin", &c.GroundCheckMargin, 0.01f, 0.02f, 1.0f);
					ImGui::Text("Is Grounded: %s", c.IsGrounded ? "Yes" : "No");
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<PlayerMovementComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					auto c = src.GetComponent<PlayerMovementComponent>();
					c.IsGrounded = false;
					c.CameraEntityHandle = entt::null;
					dst.AddOrReplaceComponent<PlayerMovementComponent>(c);
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<PlayerMovementComponent>();
					out << YAML::Key << "WalkSpeed" << YAML::Value << c.WalkSpeed;
					out << YAML::Key << "SprintSpeed" << YAML::Value << c.SprintSpeed;
					out << YAML::Key << "JumpSpeed" << YAML::Value << c.JumpSpeed;
					out << YAML::Key << "GroundAcceleration" << YAML::Value << c.GroundAcceleration;
					out << YAML::Key << "GroundDeceleration" << YAML::Value << c.GroundDeceleration;
					out << YAML::Key << "AirControl" << YAML::Value << c.AirControl;
					out << YAML::Key << "MaxPitchDeg" << YAML::Value << c.MaxPitchDeg;
					out << YAML::Key << "GroundCheckMargin" << YAML::Value << c.GroundCheckMargin;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<PlayerMovementComponent>();
					if (node["WalkSpeed"]) c.WalkSpeed = node["WalkSpeed"].as<float>();
					if (node["SprintSpeed"]) c.SprintSpeed = node["SprintSpeed"].as<float>();
					if (node["JumpSpeed"]) c.JumpSpeed = node["JumpSpeed"].as<float>();
					if (node["GroundAcceleration"]) c.GroundAcceleration = node["GroundAcceleration"].as<float>();
					if (node["GroundDeceleration"]) c.GroundDeceleration = node["GroundDeceleration"].as<float>();
					if (node["AirControl"]) c.AirControl = node["AirControl"].as<float>();
					if (node["MaxPitchDeg"]) c.MaxPitchDeg = node["MaxPitchDeg"].as<float>();
					if (node["GroundCheckMargin"]) c.GroundCheckMargin = node["GroundCheckMargin"].as<float>();
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					out.WriteRaw(e.GetComponent<PlayerMovementComponent>());
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					PlayerMovementComponent c;
					in.ReadRaw(c);
					c.IsGrounded = false;
					c.CameraEntityHandle = entt::null;
					e.AddOrReplaceComponent<PlayerMovementComponent>(c);
				},
				false
				});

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