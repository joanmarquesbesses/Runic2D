#include "R2Dpch.h"
#include "ComponentRegistryInternal.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/ScriptingComponents.h"
#include "Runic2D/Scene/Components/LogicComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"

#include <yaml-cpp/yaml.h>
#include <cstring>

#ifndef R2D_DIST
#include <imgui.h>
#endif

namespace Runic2D {

	void RegisterCoreComponents()
	{
		ComponentRegistry::Register({
			"CameraComponent", "Core",
			[](Entity e) { if (!e.HasComponent<CameraComponent>()) e.AddComponent<CameraComponent>(); },
			[](Entity e) { return e.HasComponent<CameraComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<CameraComponent>();
				auto& camera = component.Camera;
				ImGui::Checkbox("Primary", &component.Primary);
				const char* projectionTypeStrings[] = { "Perspective", "Orthographic" };
				const char* currentProjectionTypeString = projectionTypeStrings[(int)camera.GetProjectionType()];
				if (ImGui::BeginCombo("Projection", currentProjectionTypeString))
				{
					for (int i = 0; i < 2; i++)
					{
						bool isSelected = currentProjectionTypeString == projectionTypeStrings[i];
						if (ImGui::Selectable(projectionTypeStrings[i], isSelected))
						{
							currentProjectionTypeString = projectionTypeStrings[i];
							camera.SetProjectionType((SceneCamera::ProjectionType)i);
						}
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}
				if (camera.GetProjectionType() == SceneCamera::ProjectionType::Orthographic)
				{
					float orthoSize = camera.GetOrthographicSize();
					if (ImGui::DragFloat("Size", &orthoSize)) camera.SetOrthographicSize(orthoSize);
					float orthoNear = camera.GetOrthographicNearClip();
					if (ImGui::DragFloat("Near Clip", &orthoNear)) camera.SetOrthographicNearClip(orthoNear);
					float orthoFar = camera.GetOrthographicFarClip();
					if (ImGui::DragFloat("Far Clip", &orthoFar)) camera.SetOrthographicFarClip(orthoFar);
					ImGui::Checkbox("Fixed Aspect Ratio", &component.FixedAspectRatio);
				}
				if (camera.GetProjectionType() == SceneCamera::ProjectionType::Perspective)
				{
					float verticalFov = glm::degrees(camera.GetPerspectiveVerticalFOV());
					if (ImGui::DragFloat("Vertical FOV", &verticalFov)) camera.SetPerspectiveVerticalFOV(glm::radians(verticalFov));
					float perspNear = camera.GetPerspectiveNearClip();
					if (ImGui::DragFloat("Near Clip", &perspNear)) camera.SetPerspectiveNearClip(perspNear);
					float perspFar = camera.GetPerspectiveFarClip();
					if (ImGui::DragFloat("Far Clip", &perspFar)) camera.SetPerspectiveFarClip(perspFar);
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<CameraComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<CameraComponent>(src.GetComponent<CameraComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& cameraComponent = e.GetComponent<CameraComponent>();
				auto& camera = cameraComponent.Camera;
				out << YAML::Key << "Camera";
				out << YAML::BeginMap;
				out << YAML::Key << "ProjectionType" << YAML::Value << static_cast<int>(camera.GetProjectionType());
				out << YAML::Key << "PerspectiveFOV" << YAML::Value << camera.GetPerspectiveVerticalFOV();
				out << YAML::Key << "PerspectiveNear" << YAML::Value << camera.GetPerspectiveNearClip();
				out << YAML::Key << "PerspectiveFar" << YAML::Value << camera.GetPerspectiveFarClip();
				out << YAML::Key << "OrthographicSize" << YAML::Value << camera.GetOrthographicSize();
				out << YAML::Key << "OrthographicNear" << YAML::Value << camera.GetOrthographicNearClip();
				out << YAML::Key << "OrthographicFar" << YAML::Value << camera.GetOrthographicFarClip();
				out << YAML::EndMap;
				out << YAML::Key << "Primary" << YAML::Value << cameraComponent.Primary;
				out << YAML::Key << "FixedAspectRatio" << YAML::Value << cameraComponent.FixedAspectRatio;
			},
			[](YAML::Node& node, Entity e) {
				auto& cc = e.AddComponent<CameraComponent>();
				auto cameraProps = node["Camera"];
				cc.Camera.SetProjectionType((SceneCamera::ProjectionType)cameraProps["ProjectionType"].as<int>());
				cc.Camera.SetPerspectiveVerticalFOV(cameraProps["PerspectiveFOV"].as<float>());
				cc.Camera.SetPerspectiveNearClip(cameraProps["PerspectiveNear"].as<float>());
				cc.Camera.SetPerspectiveFarClip(cameraProps["PerspectiveFar"].as<float>());
				cc.Camera.SetOrthographicSize(cameraProps["OrthographicSize"].as<float>());
				cc.Camera.SetOrthographicNearClip(cameraProps["OrthographicNear"].as<float>());
				cc.Camera.SetOrthographicFarClip(cameraProps["OrthographicFar"].as<float>());
				cc.Primary = node["Primary"].as<bool>();
				cc.FixedAspectRatio = node["FixedAspectRatio"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& cc = e.GetComponent<CameraComponent>();
				out.WriteRaw(cc.Primary);
				out.WriteRaw(cc.FixedAspectRatio);
				out.WriteRaw(cc.Camera.GetProjectionType());
				out.WriteRaw(cc.Camera.GetPerspectiveVerticalFOV());
				out.WriteRaw(cc.Camera.GetPerspectiveNearClip());
				out.WriteRaw(cc.Camera.GetPerspectiveFarClip());
				out.WriteRaw(cc.Camera.GetOrthographicSize());
				out.WriteRaw(cc.Camera.GetOrthographicNearClip());
				out.WriteRaw(cc.Camera.GetOrthographicFarClip());
			},
			[](BufferStreamReader& in, Entity e) {
				CameraComponent cc;
				in.ReadRaw(cc.Primary);
				in.ReadRaw(cc.FixedAspectRatio);

				SceneCamera::ProjectionType projType;
				float pFov, pNear, pFar;
				float oSize, oNear, oFar;
				in.ReadRaw(projType);
				in.ReadRaw(pFov);
				in.ReadRaw(pNear);
				in.ReadRaw(pFar);
				in.ReadRaw(oSize);
				in.ReadRaw(oNear);
				in.ReadRaw(oFar);

				cc.Camera.SetProjectionType(projType);
				cc.Camera.SetPerspective(pFov, pNear, pFar);
				cc.Camera.SetOrthographic(oSize, oNear, oFar);
				e.AddOrReplaceComponent<CameraComponent>(cc);
			},
			true
			});

		ComponentRegistry::Register({
			"NativeScriptComponent", "Core",
			[](Entity e) { if (!e.HasComponent<NativeScriptComponent>()) e.AddComponent<NativeScriptComponent>(); },
			[](Entity e) { return e.HasComponent<NativeScriptComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<NativeScriptComponent>();
				char buffer[256];
				memset(buffer, 0, sizeof(buffer));
				std::strncpy(buffer, component.ClassName.c_str(), sizeof(buffer));
				if (ImGui::InputText("Class Name", buffer, sizeof(buffer)))
					component.ClassName = std::string(buffer);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<NativeScriptComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<NativeScriptComponent>(src.GetComponent<NativeScriptComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& nsc = e.GetComponent<NativeScriptComponent>();
				out << YAML::Key << "ClassName" << YAML::Value << nsc.ClassName;
			},
			[](YAML::Node& node, Entity e) {
				auto& nsc = e.AddComponent<NativeScriptComponent>();
				if (node["ClassName"]) nsc.ClassName = node["ClassName"].as<std::string>();
			},
			[](BufferStreamWriter& out, Entity e) {
				out.WriteString(e.GetComponent<NativeScriptComponent>().ClassName);
			},
			[](BufferStreamReader& in, Entity e) {
				NativeScriptComponent nsc;
				in.ReadString(nsc.ClassName);
				e.AddOrReplaceComponent<NativeScriptComponent>(nsc);
			},
			true
			});

		ComponentRegistry::Register({
			"LifetimeComponent", "Core",
			[](Entity e) { if (!e.HasComponent<LifetimeComponent>()) e.AddComponent<LifetimeComponent>(); },
			[](Entity e) { return e.HasComponent<LifetimeComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<LifetimeComponent>();
				ImGui::DragFloat("LifeTime", &c.TimeRemaining, 0.1f, 0.0f, 50.0f);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<LifetimeComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<LifetimeComponent>(src.GetComponent<LifetimeComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<LifetimeComponent>();
				out << YAML::Key << "LifeTime" << YAML::Value << c.TimeRemaining;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<LifetimeComponent>();
				if (node["LifeTime"]) c.TimeRemaining = node["LifeTime"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				out.WriteRaw(e.GetComponent<LifetimeComponent>());
			},
			[](BufferStreamReader& in, Entity e) {
				LifetimeComponent c;
				in.ReadRaw(c);
				e.AddOrReplaceComponent<LifetimeComponent>(c);
			},
			true
			});
	}

}