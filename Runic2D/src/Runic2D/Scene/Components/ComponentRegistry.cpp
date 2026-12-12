#include "R2Dpch.h"

#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Renderer/Renderer2D.h"
#include "Runic2D/Utils/TiledParser.h"

#include "ComponentRegistry.h"
#include "CoreComponents.h"
#include "LogicComponents.h" 
#include "MotionComponents.h"
#include "PhysicsComponents.h"
#include "RenderComponents.h"
#include "ScriptingComponents.h"
#include "UIComponents.h"
#include "AudioComponents.h"
#include "AIComponents.h"

#include "Runic2D/Systems/Physics/Physics2DSystem.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"

#include <yaml-cpp/yaml.h>
#include <glm/gtc/type_ptr.hpp>

#ifndef R2D_DIST
#include <imgui.h>
#endif

namespace Runic2D {

	// Inicialització de la variable estàtica
	std::vector<ComponentDescriptor> ComponentRegistry::s_Descriptors;

	void ComponentRegistry::Register(ComponentDescriptor&& descriptor)
	{
		auto it = std::find_if(s_Descriptors.begin(), s_Descriptors.end(),
			[&descriptor](const ComponentDescriptor& d) { return d.Name == descriptor.Name; });

		if (it != s_Descriptors.end())
		{
			R2D_CORE_WARN("ComponentRegistry: '{}' ja registrat, sobreescrivint.", descriptor.Name);
			*it = std::move(descriptor);
			return;
		}

		// Afegim el descriptor a la llista (fem servir std::move per eficiència)
		s_Descriptors.push_back(std::move(descriptor));
		R2D_CORE_TRACE("ComponentRegistry: Component registrat '{0}' [{1}]", s_Descriptors.back().Name, s_Descriptors.back().Category);
	}

	void ComponentRegistry::Clear()
	{
		s_Descriptors.erase(std::remove_if(s_Descriptors.begin(), s_Descriptors.end(),
			[](const ComponentDescriptor& desc) { return !desc.IsEngineComponent; }), s_Descriptors.end());
		R2D_CORE_TRACE("ComponentRegistry: S'han netejat els components registrats del joc.");
	}

	const std::vector<ComponentDescriptor>& ComponentRegistry::GetAll()
	{
		return s_Descriptors;
	}

	std::vector<const ComponentDescriptor*> ComponentRegistry::GetPresentOn(Entity entity)
	{
		std::vector<const ComponentDescriptor*> presentComponents;

		// Recorrem tots els components registrats
		for (const auto& desc : s_Descriptors)
		{
			// Si l'entitat té aquest component, guardem el punter al descriptor
			if (desc.HasOnEntity(entity))
			{
				presentComponents.push_back(&desc);
			}
		}

		return presentComponents;
	}

#ifndef R2D_DIST
	template<typename TComponent>
	static void DrawCollisionLayersUI(TComponent& component)
	{
		const auto& layerNames = Physics2DSystem::GetLayerNames();
		if (layerNames.empty()) return;
		// 1. Selector de Capa (Category)
		int currentCategoryIdx = 0;
		for (int i = 0; i < (int)layerNames.size(); i++)
		{
			if (component.CategoryBits & (1 << i))
			{
				currentCategoryIdx = i;
				break;
			}
		}
		if (ImGui::BeginCombo("Layer", layerNames[currentCategoryIdx].c_str()))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isSelected = (currentCategoryIdx == i);
				if (ImGui::Selectable(layerNames[i].c_str(), isSelected))
				{
					component.CategoryBits = (1 << i);
				}
				if (isSelected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		// 2. Checkboxes de Màscara de Col·lisió (Mask)
		if (ImGui::TreeNodeEx("Collision Mask", ImGuiTreeNodeFlags_Framed))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isChecked = (component.MaskBits & (1 << i)) != 0;
				if (ImGui::Checkbox(layerNames[i].c_str(), &isChecked))
				{
					if (isChecked)
						component.MaskBits |= (1 << i);
					else
						component.MaskBits &= ~(1 << i);
				}
			}
			ImGui::TreePop();
		}
	}

	static void DrawCollisionLayers3DUI(Rigidbody3DComponent& component)
	{
		const auto& layerNames = Physics3DSystem::GetLayerNames();
		if (layerNames.empty()) return;

		int currentCategoryIdx = 0;
		for (int i = 0; i < (int)layerNames.size(); i++)
		{
			if (component.CategoryBits & (1u << i))
			{
				currentCategoryIdx = i;
				break;
			}
		}
		if (ImGui::BeginCombo("Layer", layerNames[currentCategoryIdx].c_str()))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isSelected = (currentCategoryIdx == i);
				if (ImGui::Selectable(layerNames[i].c_str(), isSelected))
					component.CategoryBits = (1u << i);
				if (isSelected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		if (ImGui::TreeNodeEx("Collision Mask", ImGuiTreeNodeFlags_Framed))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isChecked = (component.MaskBits & (1u << i)) != 0;
				if (ImGui::Checkbox(layerNames[i].c_str(), &isChecked))
				{
					if (isChecked) component.MaskBits |= (1u << i);
					else           component.MaskBits &= ~(1u << i);
				}
			}
			ImGui::TreePop();
		}
	}
#endif

	void ComponentRegistry::InitEngineComponents()
	{
		Register({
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

		Register({
			"SpriteRendererComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<SpriteRendererComponent>()) e.AddComponent<SpriteRendererComponent>(); },
			[](Entity e) { return e.HasComponent<SpriteRendererComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<SpriteRendererComponent>();
				ImGui::ColorEdit4("Color", glm::value_ptr(component.Color));

				// --- BASE TEXTURE ---
				ImGui::Text("Texture");
				ImGui::SameLine();
				Ref<Texture2D> textureToShow = component.Texture ? component.Texture : Renderer2D::GetWhiteTexture();
				ImGui::ImageButton("TexturePreview", (ImTextureID)textureToShow->GetRendererID(), ImVec2(64, 64), ImVec2(0, 1), ImVec2(1, 0));
				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
					{
						const char* path = (const char*)payload->Data;
						std::filesystem::path texturePath = Project::GetAssetFileSystemPath(path);
						component.Texture = ResourceManager::Get<Texture2D>(texturePath.string());
					}
					ImGui::EndDragDropTarget();
				}
				if (ImGui::Button("Clear Texture")) component.Texture = nullptr;
				// --- EMISSIVE TEXTURE ---
				ImGui::Text("Emissive");
				ImGui::SameLine();
				Ref<Texture2D> emissiveToShow = component.EmissiveTexture ? component.EmissiveTexture : Renderer2D::GetWhiteTexture();
				ImGui::ImageButton("EmissiveTexturePreview", (ImTextureID)emissiveToShow->GetRendererID(), ImVec2(64, 64), ImVec2(0, 1), ImVec2(1, 0));
				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
					{
						const char* path = (const char*)payload->Data;
						std::filesystem::path texturePath = Project::GetAssetFileSystemPath(path);
						component.EmissiveTexture = ResourceManager::Get<Texture2D>(texturePath.string());
					}
					ImGui::EndDragDropTarget();
				}
				if (ImGui::Button("Clear Emissive")) component.EmissiveTexture = nullptr;
				// --- PARAMS ---
				ImGui::DragFloat("Tiling Factor", &component.TilingFactor, 0.1f, 0.0f, 100.0f);
				ImGui::Checkbox("Flip X", &component.FlipX);
				ImGui::SameLine();
				ImGui::Checkbox("Flip Y", &component.FlipY);
				ImGui::DragFloat("Emission", &component.Emission, 0.1f, 0.0f, 100.0f);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<SpriteRendererComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<SpriteRendererComponent>(src.GetComponent<SpriteRendererComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& spriteRenderer = e.GetComponent<SpriteRendererComponent>();
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << spriteRenderer.Color.r << spriteRenderer.Color.g << spriteRenderer.Color.b << spriteRenderer.Color.a << YAML::EndSeq;
				if (spriteRenderer.Texture)
				{
					out << YAML::Key << "TextureUUID" << YAML::Value << (uint64_t)spriteRenderer.Texture->Handle;
				}
				if (spriteRenderer.EmissiveTexture)
				{
					out << YAML::Key << "EmissiveTextureUUID" << YAML::Value << (uint64_t)spriteRenderer.EmissiveTexture->Handle;
				}
				out << YAML::Key << "TilingFactor" << YAML::Value << spriteRenderer.TilingFactor;
				out << YAML::Key << "FlipX" << YAML::Value << spriteRenderer.FlipX;
				out << YAML::Key << "FlipY" << YAML::Value << spriteRenderer.FlipY;
				out << YAML::Key << "Emission" << YAML::Value << spriteRenderer.Emission;
			},
			[](YAML::Node& node, Entity e) {
				auto& src = e.AddComponent<SpriteRendererComponent>();
				if (node["Color"]) { src.Color.r = node["Color"][0].as<float>(); src.Color.g = node["Color"][1].as<float>(); src.Color.b = node["Color"][2].as<float>(); src.Color.a = node["Color"][3].as<float>(); }

				if (node["TextureUUID"]) {
					uint64_t uuid = node["TextureUUID"].as<uint64_t>(); if (uuid != 0) src.Texture = ResourceManager::Get<Texture2D>(uuid);
				}
				else if (node["TexturePath"]) {
					std::string texturePathString = node["TexturePath"].as<std::string>();
					std::filesystem::path path = Project::GetAssetFileSystemPath(texturePathString);
					if (!std::filesystem::exists(path) && std::filesystem::exists(texturePathString)) path = texturePathString;
					if (std::filesystem::exists(path)) src.Texture = ResourceManager::Get<Texture2D>(path);
					else R2D_CORE_WARN("Texture not found: {0}", path.string());
				}
				if (node["EmissiveTextureUUID"]) {
					uint64_t uuid = node["EmissiveTextureUUID"].as<uint64_t>(); if (uuid != 0) src.EmissiveTexture = ResourceManager::Get<Texture2D>(uuid);
				}
				if (node["TilingFactor"]) src.TilingFactor = node["TilingFactor"].as<float>();
				if (node["FlipX"]) src.FlipX = node["FlipX"].as<bool>();
				if (node["FlipY"]) src.FlipY = node["FlipY"].as<bool>();
				if (node["Emission"]) src.Emission = node["Emission"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& src = e.GetComponent<SpriteRendererComponent>();
				out.WriteRaw(src.Color);

				uint64_t uuid = src.Texture ? (uint64_t)src.Texture->Handle : 0;
				out.WriteRaw(uuid);

				uint64_t emissiveUuid = src.EmissiveTexture ? (uint64_t)src.EmissiveTexture->Handle : 0;
				out.WriteRaw(emissiveUuid);

				out.WriteRaw(src.TilingFactor);
				out.WriteRaw(src.FlipX);
				out.WriteRaw(src.FlipY);
				out.WriteRaw(src.Emission);
			},
			[](BufferStreamReader& in, Entity e) {
				SpriteRendererComponent src;
				in.ReadRaw(src.Color);

				in.ReadRaw(src.TextureUUID);
				if (src.TextureUUID != 0) src.Texture = ResourceManager::Get<Texture2D>(src.TextureUUID);

				in.ReadRaw(src.EmissiveTextureUUID);
				if (src.EmissiveTextureUUID != 0) src.EmissiveTexture = ResourceManager::Get<Texture2D>(src.EmissiveTextureUUID);

				in.ReadRaw(src.TilingFactor);
				in.ReadRaw(src.FlipX);
				in.ReadRaw(src.FlipY);
				in.ReadRaw(src.Emission);
				e.AddOrReplaceComponent<SpriteRendererComponent>(src);
			},
			true
		});

		Register({
			"CircleRendererComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<CircleRendererComponent>()) e.AddComponent<CircleRendererComponent>(); },
			[](Entity e) { return e.HasComponent<CircleRendererComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<CircleRendererComponent>();
				ImGui::ColorEdit4("Color", glm::value_ptr(component.Color));
				ImGui::DragFloat("Thickness", &component.Thickness, 0.025f, 0.0f, 1.0f);
				ImGui::DragFloat("Fade", &component.Fade, 0.00025f, 0.0f, 1.0f);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<CircleRendererComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<CircleRendererComponent>(src.GetComponent<CircleRendererComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& circleRendererComponent = e.GetComponent<CircleRendererComponent>();
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << circleRendererComponent.Color.r << circleRendererComponent.Color.g << circleRendererComponent.Color.b << circleRendererComponent.Color.a << YAML::EndSeq;
				out << YAML::Key << "Thickness" << YAML::Value << circleRendererComponent.Thickness;
				out << YAML::Key << "Fade" << YAML::Value << circleRendererComponent.Fade;
			},
			[](YAML::Node& node, Entity e) {
				auto& crc = e.AddComponent<CircleRendererComponent>();
				if (node["Color"]) { crc.Color.r = node["Color"][0].as<float>(); crc.Color.g = node["Color"][1].as<float>(); crc.Color.b = node["Color"][2].as<float>(); crc.Color.a = node["Color"][3].as<float>(); }
				if (node["Thickness"]) crc.Thickness = node["Thickness"].as<float>();
				if (node["Fade"]) crc.Fade = node["Fade"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& src = e.GetComponent<CircleRendererComponent>();
				out.WriteRaw(src.Color);
				out.WriteRaw(src.Thickness); // Guardem l'UUID, no el punter!
				out.WriteRaw(src.Fade);
			},
			[](BufferStreamReader& in, Entity e) {
				CircleRendererComponent src;
				in.ReadRaw(src.Color);
				in.ReadRaw(src.Thickness);
				in.ReadRaw(src.Fade);
				// El punter Ref<Texture> el deixem null. Quan el joc arrenqui, el Scene ja buscarà la textura usant l'UUID!
				e.AddOrReplaceComponent<CircleRendererComponent>(src);
			},
			true
		});

		Register({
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
				{
					component.ClassName = std::string(buffer);
				}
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

		Register({
			"Rigidbody2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<Rigidbody2DComponent>()) e.AddComponent<Rigidbody2DComponent>(); },
			[](Entity e) { return e.HasComponent<Rigidbody2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<Rigidbody2DComponent>();
				const char* bodyTypeStrings[] = { "Static", "Dynamic", "Kinematic" };
				const char* currentBodyTypeString = bodyTypeStrings[(int)component.Type];
				if (ImGui::BeginCombo("Body Type", currentBodyTypeString))
				{
					for (int i = 0; i < 3; i++)
					{
						bool isSelected = currentBodyTypeString == bodyTypeStrings[i];
						if (ImGui::Selectable(bodyTypeStrings[i], isSelected))
						{
							currentBodyTypeString = bodyTypeStrings[i];
							component.Type = (Rigidbody2DComponent::BodyType)i;
						}
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}
				ImGui::Checkbox("Fixed Rotation", &component.FixedRotation);
				ImGui::DragFloat("Gravity Scale", &component.GravityScale, 0.01f);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<Rigidbody2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<Rigidbody2DComponent>(src.GetComponent<Rigidbody2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& rb2dComponent = e.GetComponent<Rigidbody2DComponent>();
				auto typeToString = [](Rigidbody2DComponent::BodyType type) {
					switch (type) { case Rigidbody2DComponent::BodyType::Static: return "Static"; case Rigidbody2DComponent::BodyType::Dynamic: return "Dynamic"; case Rigidbody2DComponent::BodyType::Kinematic: return "Kinematic"; } return "Static";
				};
				out << YAML::Key << "BodyType" << YAML::Value << typeToString(rb2dComponent.Type);
				out << YAML::Key << "FixedRotation" << YAML::Value << rb2dComponent.FixedRotation;
				out << YAML::Key << "GravityScale" << YAML::Value << rb2dComponent.GravityScale;
			},
			[](YAML::Node& node, Entity e) {
				auto& rb2d = e.AddComponent<Rigidbody2DComponent>();
				auto stringToType = [](const std::string& type) {
					if (type == "Static") return Rigidbody2DComponent::BodyType::Static;
					if (type == "Dynamic") return Rigidbody2DComponent::BodyType::Dynamic;
					if (type == "Kinematic") return Rigidbody2DComponent::BodyType::Kinematic;
					return Rigidbody2DComponent::BodyType::Static;
				};
				if (node["BodyType"]) rb2d.Type = stringToType(node["BodyType"].as<std::string>());
				if (node["FixedRotation"]) rb2d.FixedRotation = node["FixedRotation"].as<bool>();
				if (node["GravityScale"]) rb2d.GravityScale = node["GravityScale"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& rbc = e.GetComponent<Rigidbody2DComponent>();
				out.WriteRaw(rbc.Type);
				out.WriteRaw(rbc.FixedRotation); 
				out.WriteRaw(rbc.GravityScale);
			},
			[](BufferStreamReader& in, Entity e) {
				Rigidbody2DComponent rbc;
				in.ReadRaw(rbc.Type);
				in.ReadRaw(rbc.FixedRotation);
				in.ReadRaw(rbc.GravityScale);
				e.AddOrReplaceComponent<Rigidbody2DComponent>(rbc);
			},
			true
		});

		Register({
			"BoxCollider2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<BoxCollider2DComponent>()) e.AddComponent<BoxCollider2DComponent>(); },
			[](Entity e) { return e.HasComponent<BoxCollider2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<BoxCollider2DComponent>();
				ImGui::DragFloat2("Offset", glm::value_ptr(component.Offset), 0.05f);
				ImGui::DragFloat2("Size", glm::value_ptr(component.Size), 0.05f);
				ImGui::DragFloat("Density", &component.Density, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Friction", &component.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &component.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution Threshold", &component.RestitutionThreshold, 0.01f, 0.0f);
				ImGui::Checkbox("Is Sensor", &component.IsSensor);
				ImGui::Checkbox("Enable Contact Events", &component.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &component.EnableSensorEvents);
				DrawCollisionLayersUI(component);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<BoxCollider2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<BoxCollider2DComponent>(src.GetComponent<BoxCollider2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& bc2dComponent = e.GetComponent<BoxCollider2DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << bc2dComponent.Offset.x << bc2dComponent.Offset.y << YAML::EndSeq;
				out << YAML::Key << "Size" << YAML::Value << YAML::Flow << YAML::BeginSeq << bc2dComponent.Size.x << bc2dComponent.Size.y << YAML::EndSeq;
				out << YAML::Key << "Density" << YAML::Value << bc2dComponent.Density;
				out << YAML::Key << "Friction" << YAML::Value << bc2dComponent.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << bc2dComponent.Restitution;
				out << YAML::Key << "RestitutionThreshold" << YAML::Value << bc2dComponent.RestitutionThreshold;
				out << YAML::Key << "IsSensor" << YAML::Value << bc2dComponent.IsSensor;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << bc2dComponent.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << bc2dComponent.EnableSensorEvents;
				out << YAML::Key << "CategoryBits" << YAML::Value << bc2dComponent.CategoryBits;
				out << YAML::Key << "MaskBits" << YAML::Value << bc2dComponent.MaskBits;
			},
			[](YAML::Node& node, Entity e) {
				auto& bc2d = e.AddComponent<BoxCollider2DComponent>();
				if (node["Offset"]) { bc2d.Offset.x = node["Offset"][0].as<float>(); bc2d.Offset.y = node["Offset"][1].as<float>(); }
				if (node["Size"]) { bc2d.Size.x = node["Size"][0].as<float>(); bc2d.Size.y = node["Size"][1].as<float>(); }
				if (node["Density"]) bc2d.Density = node["Density"].as<float>();
				if (node["Friction"]) bc2d.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) bc2d.Restitution = node["Restitution"].as<float>();
				if (node["RestitutionThreshold"]) bc2d.RestitutionThreshold = node["RestitutionThreshold"].as<float>();
				if (node["IsSensor"]) bc2d.IsSensor = node["IsSensor"].as<bool>();
				if (node["EnableContactEvents"]) bc2d.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) bc2d.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
				if (node["CategoryBits"]) bc2d.CategoryBits = node["CategoryBits"].as<uint32_t>();
				if (node["MaskBits"]) bc2d.MaskBits = node["MaskBits"].as<uint32_t>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& bcc = e.GetComponent<BoxCollider2DComponent>();
				out.WriteRaw(bcc.Offset);
				out.WriteRaw(bcc.Size);
				out.WriteRaw(bcc.Density);
				out.WriteRaw(bcc.Friction);
				out.WriteRaw(bcc.Restitution);
				out.WriteRaw(bcc.RestitutionThreshold);
				out.WriteRaw(bcc.CategoryBits);
				out.WriteRaw(bcc.MaskBits);
				out.WriteRaw(bcc.GroupIndex);
				out.WriteRaw(bcc.IsSensor);
				out.WriteRaw(bcc.EnableContactEvents);
				out.WriteRaw(bcc.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				BoxCollider2DComponent bcc;
				in.ReadRaw(bcc.Offset);
				in.ReadRaw(bcc.Size);
				in.ReadRaw(bcc.Density);
				in.ReadRaw(bcc.Friction);
				in.ReadRaw(bcc.Restitution);
				in.ReadRaw(bcc.RestitutionThreshold);
				in.ReadRaw(bcc.CategoryBits);
				in.ReadRaw(bcc.MaskBits);
				in.ReadRaw(bcc.GroupIndex);
				in.ReadRaw(bcc.IsSensor);
				in.ReadRaw(bcc.EnableContactEvents);
				in.ReadRaw(bcc.EnableSensorEvents);
				e.AddOrReplaceComponent<BoxCollider2DComponent>(bcc);
			},
			true
			}
		);

		Register({
			"CircleCollider2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<CircleCollider2DComponent>()) e.AddComponent<CircleCollider2DComponent>(); },
			[](Entity e) { return e.HasComponent<CircleCollider2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<CircleCollider2DComponent>();
				ImGui::DragFloat2("Offset", glm::value_ptr(component.Offset));
				ImGui::DragFloat("Radius", &component.Radius);
				ImGui::DragFloat("Density", &component.Density, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Friction", &component.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &component.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution Threshold", &component.RestitutionThreshold, 0.01f, 0.0f);
				ImGui::Checkbox("Is Sensor", &component.IsSensor);
				ImGui::Checkbox("Enable Contact Events", &component.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &component.EnableSensorEvents);
				DrawCollisionLayersUI(component);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<CircleCollider2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<CircleCollider2DComponent>(src.GetComponent<CircleCollider2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& cc2dComponent = e.GetComponent<CircleCollider2DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << cc2dComponent.Offset.x << cc2dComponent.Offset.y << YAML::EndSeq;
				out << YAML::Key << "Radius" << YAML::Value << cc2dComponent.Radius;
				out << YAML::Key << "Density" << YAML::Value << cc2dComponent.Density;
				out << YAML::Key << "Friction" << YAML::Value << cc2dComponent.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << cc2dComponent.Restitution;
				out << YAML::Key << "RestitutionThreshold" << YAML::Value << cc2dComponent.RestitutionThreshold;
				out << YAML::Key << "IsSensor" << YAML::Value << cc2dComponent.IsSensor;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << cc2dComponent.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << cc2dComponent.EnableSensorEvents;
				out << YAML::Key << "CategoryBits" << YAML::Value << cc2dComponent.CategoryBits;
				out << YAML::Key << "MaskBits" << YAML::Value << cc2dComponent.MaskBits;
			},
			[](YAML::Node& node, Entity e) {
				auto& cc2d = e.AddComponent<CircleCollider2DComponent>();
				if (node["Offset"]) { cc2d.Offset.x = node["Offset"][0].as<float>(); cc2d.Offset.y = node["Offset"][1].as<float>(); }
				if (node["Radius"]) cc2d.Radius = node["Radius"].as<float>();
				if (node["Density"]) cc2d.Density = node["Density"].as<float>();
				if (node["Friction"]) cc2d.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) cc2d.Restitution = node["Restitution"].as<float>();
				if (node["RestitutionThreshold"]) cc2d.RestitutionThreshold = node["RestitutionThreshold"].as<float>();
				if (node["IsSensor"]) cc2d.IsSensor = node["IsSensor"].as<bool>();
				if (node["EnableContactEvents"]) cc2d.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) cc2d.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
				if (node["CategoryBits"]) cc2d.CategoryBits = node["CategoryBits"].as<uint32_t>();
				if (node["MaskBits"]) cc2d.MaskBits = node["MaskBits"].as<uint32_t>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& ccc = e.GetComponent<CircleCollider2DComponent>();
				out.WriteRaw(ccc.Offset);
				out.WriteRaw(ccc.Radius);
				out.WriteRaw(ccc.Density);
				out.WriteRaw(ccc.Friction);
				out.WriteRaw(ccc.Restitution);
				out.WriteRaw(ccc.RestitutionThreshold);
				out.WriteRaw(ccc.CategoryBits);
				out.WriteRaw(ccc.MaskBits);
				out.WriteRaw(ccc.GroupIndex);
				out.WriteRaw(ccc.IsSensor);
				out.WriteRaw(ccc.EnableContactEvents);
				out.WriteRaw(ccc.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				CircleCollider2DComponent ccc;
				in.ReadRaw(ccc.Offset);
				in.ReadRaw(ccc.Radius);
				in.ReadRaw(ccc.Density);
				in.ReadRaw(ccc.Friction);
				in.ReadRaw(ccc.Restitution);
				in.ReadRaw(ccc.RestitutionThreshold);
				in.ReadRaw(ccc.CategoryBits);
				in.ReadRaw(ccc.MaskBits);
				in.ReadRaw(ccc.GroupIndex);
				in.ReadRaw(ccc.IsSensor);
				in.ReadRaw(ccc.EnableContactEvents);
				in.ReadRaw(ccc.EnableSensorEvents);
				e.AddOrReplaceComponent<CircleCollider2DComponent>(ccc);
			},
			true
			}
		);

		Register({
			"PolygonCollider2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<PolygonCollider2DComponent>()) e.AddComponent<PolygonCollider2DComponent>(); },
			[](Entity e) { return e.HasComponent<PolygonCollider2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<PolygonCollider2DComponent>();

				// Llista de punts desplegable
				if (ImGui::TreeNode("Polygon Vertices"))
				{
					if (ImGui::Button("Add Vertex"))
						component.Vertices.push_back({ 0.0f, 0.0f });
					for (size_t i = 0; i < component.Vertices.size(); i++)
					{
						ImGui::PushID((int)i);
						ImGui::DragFloat2("##vertex", glm::value_ptr(component.Vertices[i]), 0.05f);
						ImGui::SameLine();
						if (ImGui::Button("-"))
						{
							component.Vertices.erase(component.Vertices.begin() + i);
							i--;
						}
						ImGui::PopID();
					}
					ImGui::TreePop();
				}
				ImGui::DragFloat2("Offset", glm::value_ptr(component.Offset));
				ImGui::DragFloat("Density", &component.Density, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Friction", &component.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &component.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution Threshold", &component.RestitutionThreshold, 0.01f, 0.0f);
				ImGui::Checkbox("Is Sensor", &component.IsSensor);
				ImGui::Checkbox("Enable Contact Events", &component.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &component.EnableSensorEvents);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<PolygonCollider2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<PolygonCollider2DComponent>(src.GetComponent<PolygonCollider2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& component = e.GetComponent<PolygonCollider2DComponent>();

				// Guardem el vector de punts 1 per 1
				out << YAML::Key << "Vertices" << YAML::Value << YAML::BeginSeq;
				for (const auto& pt : component.Vertices) {
					out << YAML::Flow << YAML::BeginSeq << pt.x << pt.y << YAML::EndSeq;
				}
				out << YAML::EndSeq;
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << component.Offset.x << component.Offset.y << YAML::EndSeq;
				out << YAML::Key << "Density" << YAML::Value << component.Density;
				out << YAML::Key << "Friction" << YAML::Value << component.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << component.Restitution;
				out << YAML::Key << "RestitutionThreshold" << YAML::Value << component.RestitutionThreshold;
				out << YAML::Key << "IsSensor" << YAML::Value << component.IsSensor;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << component.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << component.EnableSensorEvents;
			},
			[](YAML::Node& node, Entity e) {
				auto& component = e.AddComponent<PolygonCollider2DComponent>();

				// Llegim el vector de punts
				if (node["Vertices"] && node["Vertices"].IsSequence()) {
					for (auto ptNode : node["Vertices"]) {
						if (ptNode.IsSequence() && ptNode.size() >= 2) {
							component.Vertices.push_back({ ptNode[0].as<float>(), ptNode[1].as<float>() });
						}
					}
				}
				if (node["Offset"]) { component.Offset.x = node["Offset"][0].as<float>(); component.Offset.y = node["Offset"][1].as<float>(); }
				if (node["Density"]) component.Density = node["Density"].as<float>();
				if (node["Friction"]) component.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) component.Restitution = node["Restitution"].as<float>();
				if (node["RestitutionThreshold"]) component.RestitutionThreshold = node["RestitutionThreshold"].as<float>();
				if (node["IsSensor"]) component.IsSensor = node["IsSensor"].as<bool>();
				if (node["EnableContactEvents"]) component.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) component.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& component = e.GetComponent<PolygonCollider2DComponent>();

				// Escriptura segura de std::vector
				uint32_t vertSize = (uint32_t)component.Vertices.size();
				out.WriteRaw<uint32_t>(vertSize);
				for (const auto& pt : component.Vertices) {
					out.WriteRaw<glm::vec2>(pt);
				}
				out.WriteRaw(component.Offset);
				out.WriteRaw(component.Density);
				out.WriteRaw(component.Friction);
				out.WriteRaw(component.Restitution);
				out.WriteRaw(component.RestitutionThreshold);
				out.WriteRaw(component.CategoryBits);
				out.WriteRaw(component.MaskBits);
				out.WriteRaw(component.GroupIndex);
				out.WriteRaw(component.IsSensor);
				out.WriteRaw(component.EnableContactEvents);
				out.WriteRaw(component.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				PolygonCollider2DComponent component;

				// Lectura segura de std::vector
				uint32_t vertSize;
				in.ReadRaw<uint32_t>(vertSize);
				component.Vertices.resize(vertSize);
				for (uint32_t i = 0; i < vertSize; i++) {
					in.ReadRaw<glm::vec2>(component.Vertices[i]);
				}
				in.ReadRaw(component.Offset);
				in.ReadRaw(component.Density);
				in.ReadRaw(component.Friction);
				in.ReadRaw(component.Restitution);
				in.ReadRaw(component.RestitutionThreshold);
				in.ReadRaw(component.CategoryBits);
				in.ReadRaw(component.MaskBits);
				in.ReadRaw(component.GroupIndex);
				in.ReadRaw(component.IsSensor);
				in.ReadRaw(component.EnableContactEvents);
				in.ReadRaw(component.EnableSensorEvents);
				e.AddOrReplaceComponent<PolygonCollider2DComponent>(component);
			},
			true
			}
		);

		Register({
			"TextComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<TextComponent>()) e.AddComponent<TextComponent>(); },
			[](Entity e) { return e.HasComponent<TextComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<TextComponent>();
				char buffer[256];
				memset(buffer, 0, sizeof(buffer));
				std::strncpy(buffer, component.GetText().c_str(), sizeof(buffer));
				if (ImGui::InputTextMultiline("Text String", buffer, sizeof(buffer)))
				{
					component.SetText(std::string(buffer));
				}
				ImGui::ColorEdit4("Color", glm::value_ptr(component.Color));
				if (ImGui::DragFloat("Kerning", &component.Kerning, 0.025f))
					component.MarkDirty();
				ImGui::DragFloat("Line Spacing", &component.LineSpacing, 0.025f);

				const char* alignmentStrings[] = { "Left", "Center", "Right" };
				const char* currentAlignmentString = alignmentStrings[(int)component.TextAlignment];

				if (ImGui::BeginCombo("Alignment", currentAlignmentString))
				{
					for (int i = 0; i < 3; i++)
					{
						bool isSelected = (currentAlignmentString == alignmentStrings[i]);
						if (ImGui::Selectable(alignmentStrings[i], isSelected))
						{
							currentAlignmentString = alignmentStrings[i];
							component.TextAlignment = (TextComponent::Alignment)i;
						}
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<TextComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<TextComponent>(src.GetComponent<TextComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& tc = e.GetComponent<TextComponent>();
				out << YAML::Key << "TextString" << YAML::Value << tc.GetText();
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << tc.Color.r << tc.Color.g << tc.Color.b << tc.Color.a << YAML::EndSeq;
				out << YAML::Key << "Kerning" << YAML::Value << tc.Kerning;
				out << YAML::Key << "LineSpacing" << YAML::Value << tc.LineSpacing;
				out << YAML::Key << "Alignment" << YAML::Value << (int)tc.TextAlignment;
			},
			[](YAML::Node& node, Entity e) {
				auto& tc = e.AddComponent<TextComponent>();
				if (node["TextString"]) tc.SetText(node["TextString"].as<std::string>());
				if (node["Color"]) { tc.Color.r = node["Color"][0].as<float>(); tc.Color.g = node["Color"][1].as<float>(); tc.Color.b = node["Color"][2].as<float>(); tc.Color.a = node["Color"][3].as<float>(); }
				if (node["Kerning"]) tc.Kerning = node["Kerning"].as<float>();
				if (node["LineSpacing"]) tc.LineSpacing = node["LineSpacing"].as<float>();
				if (node["Alignment"]) tc.TextAlignment = (TextComponent::Alignment)node["Alignment"].as<int>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& tc = e.GetComponent<TextComponent>();
				out.WriteRaw(tc.Color);
				out.WriteRaw(tc.FontUUID);
				out.WriteRaw(tc.Kerning);
				out.WriteRaw(tc.LineSpacing);
				out.WriteRaw(tc.Visible);
				out.WriteRaw(tc.TextAlignment);
				out.WriteString(tc.GetText());
			},
			[](BufferStreamReader& in, Entity e) {
				TextComponent tc;
				in.ReadRaw(tc.Color);
				in.ReadRaw(tc.FontUUID);
				in.ReadRaw(tc.Kerning);
				in.ReadRaw(tc.LineSpacing);
				in.ReadRaw(tc.Visible);
				in.ReadRaw(tc.TextAlignment);
				std::string text;
				in.ReadString(text);
				tc.SetText(text);
				e.AddOrReplaceComponent<TextComponent>(tc);

				if (tc.FontUUID != 0) {
					tc.FontAsset = ResourceManager::Get<Font>(tc.FontUUID);
				}
				if (!tc.FontAsset) {
					tc.FontAsset = Font::GetDefault();
				}
			},
			true
		});

		Register({
			"AnimationComponent", "Motion",
			[](Entity e) { if (!e.HasComponent<AnimationComponent>()) e.AddComponent<AnimationComponent>(); },
			[](Entity e) { return e.HasComponent<AnimationComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<AnimationComponent>();
				ImGui::Checkbox("Playing", &component.Playing);
				ImGui::Checkbox("Loop All", &component.Loop);

				if (ImGui::Button("Add Animation Profile"))
				{
					AnimationProfile newProfile;
					newProfile.Name = "New Animation";
					component.Profiles.push_back(newProfile);
				}
				if (ImGui::BeginCombo("Current State", component.CurrentStateName.c_str()))
				{
					for (auto& profile : component.Profiles)
					{
						bool isSelected = (component.CurrentStateName == profile.Name);
						if (ImGui::Selectable(profile.Name.c_str(), isSelected))
						{
							component.CurrentStateName = profile.Name;
							component.TimeAccumulator = 0.0f;
							component.CurrentFrameIndex = 0;
							if (component.Animations.find(profile.Name) != component.Animations.end()) {
								component.CurrentAnimation = component.Animations[profile.Name];
							}
						}
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}
				for (size_t i = 0; i < component.Profiles.size(); i++)
				{
					auto& profile = component.Profiles[i];
					ImGui::PushID((int)i);
					if (ImGui::TreeNodeEx((void*)(intptr_t)i, ImGuiTreeNodeFlags_Framed, "%s", profile.Name.c_str()))
					{
						char buffer[256];
						memset(buffer, 0, sizeof(buffer));
						std::strncpy(buffer, profile.Name.c_str(), sizeof(buffer));
						if (ImGui::InputText("Name", buffer, sizeof(buffer))) profile.Name = std::string(buffer);

						// --- BASE SHEET ---
						ImGui::Text("Sprite Sheet");
						ImGui::SameLine();
						Ref<Texture2D> textureToShow = profile.AtlasTexture ? profile.AtlasTexture : Renderer2D::GetWhiteTexture();
						ImGui::ImageButton("TexturePreview", (ImTextureID)textureToShow->GetRendererID(), ImVec2(64, 64), ImVec2(0, 1), ImVec2(1, 0));
						if (ImGui::BeginDragDropTarget())
						{
							if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
							{
								const char* path = (const char*)payload->Data;
								std::filesystem::path texturePath = Project::GetAssetFileSystemPath(path);
								profile.AtlasTexture = ResourceManager::Get<Texture2D>(texturePath.string());
								profile.TexturePath = path;
								if (profile.TileSize.x > 0)
									profile.FramesPerRow = (int)(profile.AtlasTexture->GetWidth() / profile.TileSize.x);
							}
							ImGui::EndDragDropTarget();
						}
						// --- EMISSIVE SHEET ---
						ImGui::Text("Emissive Sheet");
						ImGui::SameLine();
						Ref<Texture2D> emissiveToShow = profile.EmissiveTexture ? profile.EmissiveTexture : Renderer2D::GetWhiteTexture();
						ImGui::ImageButton("EmissivePreview", (ImTextureID)emissiveToShow->GetRendererID(), ImVec2(64, 64), ImVec2(0, 1), ImVec2(1, 0));
						if (ImGui::BeginDragDropTarget())
						{
							if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
							{
								const char* path = (const char*)payload->Data;
								std::filesystem::path texturePath = Project::GetAssetFileSystemPath(path);
								profile.EmissiveTexture = ResourceManager::Get<Texture2D>(texturePath.string());
								profile.EmissiveTexturePath = path; // NOU
							}
							ImGui::EndDragDropTarget();
						}
						bool dirty = false;
						dirty |= ImGui::DragFloat2("Tile Size", glm::value_ptr(profile.TileSize));
						dirty |= ImGui::DragInt("Start Frame", &profile.StartFrame);
						dirty |= ImGui::DragInt("Frame Count", &profile.FrameCount);
						dirty |= ImGui::DragInt("Frames Per Row", &profile.FramesPerRow, 0.1f, 1, 100);
						if (ImGui::IsItemHovered()) ImGui::SetTooltip("0 = Auto-detect (Single Row)");
						dirty |= ImGui::DragFloat("Speed", &profile.FrameTime, 0.01f, 0.01f, 10.0f);
						if (dirty) {
							component.Animations.clear();
						}
						if (profile.AtlasTexture && ImGui::Button("Auto-Calc Size from Rows"))
						{
							if (profile.FramesPerRow > 0)
							{
								float width = (float)profile.AtlasTexture->GetWidth();
								float height = (float)profile.AtlasTexture->GetHeight();
								profile.TileSize.x = width / (float)profile.FramesPerRow;
								int numRows = (profile.FrameCount / profile.FramesPerRow) + (profile.FrameCount % profile.FramesPerRow > 0 ? 1 : 0);
								if (numRows < 1) numRows = 1;
								profile.TileSize.y = height / (float)numRows;
								component.Animations.clear();
							}
						}
						if (ImGui::Checkbox("Loop", &profile.Loop))
						{
							if (component.CurrentStateName == profile.Name) component.Loop = profile.Loop;
						}
						ImGui::TreePop();
					}
					ImGui::PopID();
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<AnimationComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<AnimationComponent>(src.GetComponent<AnimationComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& ac = e.GetComponent<AnimationComponent>();
				out << YAML::Key << "Playing" << YAML::Value << ac.Playing;
				out << YAML::Key << "Loop" << YAML::Value << ac.Loop;
				out << YAML::Key << "Profiles" << YAML::Value << YAML::BeginSeq;
				for (auto& profile : ac.Profiles)
				{
					out << YAML::BeginMap;
					out << YAML::Key << "Name" << YAML::Value << profile.Name;
					out << YAML::Key << "TexturePath" << YAML::Value << profile.TexturePath;
					out << YAML::Key << "EmissiveTexturePath" << YAML::Value << profile.EmissiveTexturePath; // NOU
					out << YAML::Key << "TileSize" << YAML::Value << YAML::Flow << YAML::BeginSeq << profile.TileSize.x << profile.TileSize.y << YAML::EndSeq;
					out << YAML::Key << "StartFrame" << YAML::Value << profile.StartFrame;
					out << YAML::Key << "FrameCount" << YAML::Value << profile.FrameCount;
					out << YAML::Key << "FramesPerRow" << YAML::Value << profile.FramesPerRow;
					out << YAML::Key << "FrameTime" << YAML::Value << profile.FrameTime;
					out << YAML::Key << "Loop" << YAML::Value << profile.Loop;
					out << YAML::EndMap;
				}
				out << YAML::EndSeq;
			},
			[](YAML::Node& node, Entity e) {
				auto& ac = e.AddComponent<AnimationComponent>();
				if (node["Playing"]) ac.Playing = node["Playing"].as<bool>();
				if (node["Loop"]) ac.Loop = node["Loop"].as<bool>();

				auto profilesNode = node["Profiles"];
				if (profilesNode)
				{
					for (auto profileNode : profilesNode)
					{
						AnimationProfile profile;
						profile.Name = profileNode["Name"].as<std::string>();
						if (profileNode["TexturePath"])
						{
							profile.TexturePath = profileNode["TexturePath"].as<std::string>();
							std::filesystem::path path = Project::GetAssetFileSystemPath(profile.TexturePath);
							if (!std::filesystem::exists(path) && std::filesystem::exists(profile.TexturePath)) path = profile.TexturePath;
							if (std::filesystem::exists(path)) {
								profile.AtlasTexture = ResourceManager::Get<Texture2D>(profile.TexturePath);
							}
							else {
							  R2D_CORE_WARN("Animation Texture not found: {0}", path.string());
							}
						}
						if (profileNode["EmissiveTexturePath"])
						{
							profile.EmissiveTexturePath = profileNode["EmissiveTexturePath"].as<std::string>();
							if (!profile.EmissiveTexturePath.empty()) { std::filesystem::path ePath = Project::GetAssetFileSystemPath(profile.EmissiveTexturePath); if (!std::filesystem::exists(ePath) && std::filesystem::exists(profile.EmissiveTexturePath)) ePath = profile.EmissiveTexturePath; if (std::filesystem::exists(ePath)) { profile.EmissiveTexture = ResourceManager::Get<Texture2D>(profile.EmissiveTexturePath); } }
						}
						if (profileNode["TileSize"]) { profile.TileSize.x = profileNode["TileSize"][0].as<float>(); profile.TileSize.y = profileNode["TileSize"][1].as<float>(); }
						if (profileNode["StartFrame"]) profile.StartFrame = profileNode["StartFrame"].as<int>();
						if (profileNode["FrameCount"]) profile.FrameCount = profileNode["FrameCount"].as<int>();
						if (profileNode["FramesPerRow"]) profile.FramesPerRow = profileNode["FramesPerRow"].as<int>();
						if (profileNode["FrameTime"]) profile.FrameTime = profileNode["FrameTime"].as<float>();
						if (profileNode["Loop"]) profile.Loop = profileNode["Loop"].as<bool>();
						ac.Profiles.push_back(profile);
					}

					if (!ac.Profiles.empty())
					{
						auto& profile = ac.Profiles[0];
						if (ac.CurrentStateName.empty()) ac.CurrentStateName = profile.Name;

						if (profile.AtlasTexture && e.HasComponent<SpriteRendererComponent>())
						{
							int numCols = (int)(profile.AtlasTexture->GetWidth() / profile.TileSize.x);
							int frameIndex = profile.StartFrame;
							int col = frameIndex % numCols;
							int row = frameIndex / numCols;
							auto subtex = SubTexture2D::CreateFromPixelCoords(
								profile.AtlasTexture,
								col * profile.TileSize.x, row * profile.TileSize.y,
								profile.TileSize.x, profile.TileSize.y
							);
							e.GetComponent<SpriteRendererComponent>().SubTexture = subtex;
							e.GetComponent<SpriteRendererComponent>().EmissiveTexture = profile.EmissiveTexture; // NOU
							e.GetComponent<SpriteRendererComponent>().Color = glm::vec4(1.0f);
						}
					}
				}
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& ac = e.GetComponent<AnimationComponent>();
				out.WriteString(ac.CurrentStateName);
				out.WriteRaw(ac.Playing);
				out.WriteRaw(ac.Loop);
				uint32_t profileCount = (uint32_t)ac.Profiles.size();
				out.WriteRaw(profileCount);
				for (auto& profile : ac.Profiles) {
					out.WriteString(profile.Name);
					if (profile.AtlasTexture) profile.AtlasTextureUUID = profile.AtlasTexture->Handle;
					out.WriteRaw(profile.AtlasTextureUUID);
					if (profile.EmissiveTexture) profile.EmissiveTextureUUID = profile.EmissiveTexture->Handle;
					out.WriteRaw(profile.EmissiveTextureUUID);
					out.WriteRaw(profile.TileSize);
					out.WriteRaw(profile.StartFrame);
					out.WriteRaw(profile.FrameCount);
					out.WriteRaw(profile.FramesPerRow);
					out.WriteRaw(profile.FrameTime);
					out.WriteRaw(profile.Loop);
				}
			},
			[](BufferStreamReader& in, Entity e) {
				AnimationComponent ac;
				in.ReadString(ac.CurrentStateName);
				in.ReadRaw(ac.Playing);
				in.ReadRaw(ac.Loop);
				uint32_t profileCount;
				in.ReadRaw(profileCount);
				for (uint32_t i = 0; i < profileCount; i++) {
					AnimationProfile profile;
					in.ReadString(profile.Name);
					in.ReadRaw(profile.AtlasTextureUUID);
					if (profile.AtlasTextureUUID != 0) profile.AtlasTexture = ResourceManager::Get<Texture2D>(profile.AtlasTextureUUID);
					in.ReadRaw(profile.EmissiveTextureUUID);
					if (profile.EmissiveTextureUUID != 0) profile.EmissiveTexture = ResourceManager::Get<Texture2D>(profile.EmissiveTextureUUID);
					in.ReadRaw(profile.TileSize);
					in.ReadRaw(profile.StartFrame);
					in.ReadRaw(profile.FrameCount);
					in.ReadRaw(profile.FramesPerRow);
					in.ReadRaw(profile.FrameTime);
					in.ReadRaw(profile.Loop);
					ac.Profiles.push_back(profile);
				}
				e.AddOrReplaceComponent<AnimationComponent>(ac);
				if (!ac.Profiles.empty())
				{
					auto& profile = ac.Profiles[0];
					if (ac.CurrentStateName.empty()) ac.CurrentStateName = profile.Name;
					if (profile.AtlasTexture && e.HasComponent<SpriteRendererComponent>())
					{
						int numCols = (int)(profile.AtlasTexture->GetWidth() / profile.TileSize.x);
						int frameIndex = profile.StartFrame;
						int col = frameIndex % numCols;
						int row = frameIndex / numCols;
						auto subtex = SubTexture2D::CreateFromPixelCoords(
							profile.AtlasTexture,
							col * profile.TileSize.x, row * profile.TileSize.y,
							profile.TileSize.x, profile.TileSize.y
						);
						e.GetComponent<SpriteRendererComponent>().SubTexture = subtex;
						e.GetComponent<SpriteRendererComponent>().EmissiveTexture = profile.EmissiveTexture; // NOU
						e.GetComponent<SpriteRendererComponent>().Color = glm::vec4(1.0f);
					}
				}
			},
			true
		});

		Register({
			"Animator3DComponent", "Motion",
			[](Entity e) { if (!e.HasComponent<Animator3DComponent>()) e.AddComponent<Animator3DComponent>(); },
			[](Entity e) { return e.HasComponent<Animator3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<Animator3DComponent>();
				ImGui::Checkbox("Playing", &c.Playing);
				ImGui::SameLine();
				ImGui::Checkbox("Loop", &c.Loop);
				ImGui::DragFloat("Speed", &c.Speed, 0.05f, -5.0f, 5.0f);

				if (e.HasComponent<MeshComponent>())
				{
					auto& mc = e.GetComponent<MeshComponent>();
					if (mc.MeshAsset && mc.MeshAsset->IsLoaded() && mc.MeshAsset->HasSkeleton())
					{
						const auto& skel = mc.MeshAsset->GetSkeleton();
						ImGui::TextDisabled("Bones: %d | Clips: %d", (int)skel.Bones.size(), (int)skel.Clips.size());

						if (!skel.Clips.empty())
						{
							int safeIdx = std::clamp(c.ClipIndex, 0, (int)skel.Clips.size() - 1);
							if (ImGui::BeginCombo("Clip", skel.Clips[safeIdx].Name.c_str()))
							{
								for (int i = 0; i < (int)skel.Clips.size(); ++i)
								{
									bool selected = (i == safeIdx);
									if (ImGui::Selectable(skel.Clips[i].Name.c_str(), selected))
									{
										c.ClipIndex = i;
										c.ClipName.clear();
										c.CurrentTime = 0.0f;
									}
									if (selected)
										ImGui::SetItemDefaultFocus();
								}
								ImGui::EndCombo();
							}

							float maxDur = std::max(skel.Clips[safeIdx].Duration, 0.001f);
							ImGui::SliderFloat("Time", &c.CurrentTime, 0.0f, maxDur, "%.2f s");
						}
						else
						{
							ImGui::TextDisabled("Model sense clips d'animació (només Bind Pose).");
						}
					}
					else
					{
						ImGui::TextDisabled("Assigna un MeshComponent (.gltf/.glb) amb esquelet.");
					}
				}
				else
				{
					ImGui::TextDisabled("Afegeix un MeshComponent a l'entitat.");
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<Animator3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<Animator3DComponent>(src.GetComponent<Animator3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<Animator3DComponent>();
				out << YAML::Key << "ClipIndex" << YAML::Value << c.ClipIndex;
				out << YAML::Key << "ClipName" << YAML::Value << c.ClipName;
				out << YAML::Key << "Speed" << YAML::Value << c.Speed;
				out << YAML::Key << "Playing" << YAML::Value << c.Playing;
				out << YAML::Key << "Loop" << YAML::Value << c.Loop;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<Animator3DComponent>();
				if (node["ClipIndex"]) c.ClipIndex = node["ClipIndex"].as<int>();
				if (node["ClipName"]) c.ClipName = node["ClipName"].as<std::string>();
				if (node["Speed"]) c.Speed = node["Speed"].as<float>();
				if (node["Playing"]) c.Playing = node["Playing"].as<bool>();
				if (node["Loop"]) c.Loop = node["Loop"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<Animator3DComponent>();
				out.WriteRaw(c.ClipIndex);
				out.WriteString(c.ClipName);
				out.WriteRaw(c.Speed);
				out.WriteRaw(c.Playing);
				out.WriteRaw(c.Loop);
			},
			[](BufferStreamReader& in, Entity e) {
				Animator3DComponent c;
				in.ReadRaw(c.ClipIndex);
				in.ReadString(c.ClipName);
				in.ReadRaw(c.Speed);
				in.ReadRaw(c.Playing);
				in.ReadRaw(c.Loop);
				e.AddOrReplaceComponent<Animator3DComponent>(c);
			},
			true
			}
		);

		Register({
			"RectTransform", "UI",
			[](Entity e) { if (!e.HasComponent<RectTransformComponent>()) e.AddComponent<RectTransformComponent>(); },
			[](Entity e) { return e.HasComponent<RectTransformComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<RectTransformComponent>();
				glm::vec2 pos = c.GetPosition();
				if (ImGui::DragFloat2("Position", &pos[0], 0.1f)) {
					c.SetPosition(pos); e.InvalidateTransform();
				}
				glm::vec2 size = c.GetSize();
				if (ImGui::DragFloat2("Size", &size[0], 0.1f)) {
					c.SetSize(size); e.InvalidateTransform();
				}
				glm::vec2 anchorMin = c.GetAnchorMin();
				if(ImGui::DragFloat2("Anchor Min", &anchorMin[0], 0.05f, 0.0f, 1.0f)) {
					c.SetAnchorMin(anchorMin); e.InvalidateTransform();
				}
				glm::vec2 anchorMax = c.GetAnchorMax();
				if(ImGui::DragFloat2("Anchor Max", &anchorMax[0], 0.05f, 0.0f, 1.0f)) {
					c.SetAnchorMax(anchorMax); e.InvalidateTransform();
				}
				glm::vec2 pivot = c.GetPivot();
				if(ImGui::DragFloat2("Pivot", &pivot[0], 0.05f, 0.0f, 1.0f)) {
					c.SetPivot(pivot); e.InvalidateTransform();
				}
				float rotation = c.GetRotation();
				if(ImGui::DragFloat("Rotation", &rotation, 0.05f)) {
					c.SetRotation(rotation); e.InvalidateTransform();
				}
				glm::vec2 scale = c.GetScale();
				if(ImGui::DragFloat2("Scale", &scale[0], 0.05f)) {
					c.SetScale(scale); e.InvalidateTransform();
				}
				if(ImGui::DragInt("Z Index", &c.ZIndex)) {
					c.ZIndex = c.ZIndex;
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<RectTransformComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<RectTransformComponent>(src.GetComponent<RectTransformComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<RectTransformComponent>();
				out << YAML::Key << "Position" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.GetPosition().x << c.GetPosition().y << YAML::EndSeq;
				out << YAML::Key << "Size" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.GetSize().x << c.GetSize().y << YAML::EndSeq;
				out << YAML::Key << "AnchorMin" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.GetAnchorMin().x << c.GetAnchorMin().y << YAML::EndSeq;
				out << YAML::Key << "AnchorMax" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.GetAnchorMax().x << c.GetAnchorMax().y << YAML::EndSeq;
				out << YAML::Key << "Pivot" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.GetPivot().x << c.GetPivot().y << YAML::EndSeq;
				out << YAML::Key << "Rotation" << YAML::Value << c.GetRotation();
				out << YAML::Key << "Scale" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.GetScale().x << c.GetScale().y << YAML::EndSeq;
				out << YAML::Key << "ZIndex" << YAML::Value << c.ZIndex;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<RectTransformComponent>();
				if (node["Position"]) { c.SetPosition({node["Position"][0].as<float>(), node["Position"][1].as<float>()}); }
				if (node["Size"]) { c.SetSize({node["Size"][0].as<float>(), node["Size"][1].as<float>()}); }
				if (node["AnchorMin"]) { c.SetAnchorMin({node["AnchorMin"][0].as<float>(), node["AnchorMin"][1].as<float>()}); }
				if (node["AnchorMax"]) { c.SetAnchorMax({node["AnchorMax"][0].as<float>(), node["AnchorMax"][1].as<float>()}); }
				if (node["Pivot"]) { c.SetPivot({node["Pivot"][0].as<float>(), node["Pivot"][1].as<float>()}); }
				if (node["Rotation"]) c.SetRotation(node["Rotation"].as<float>());
				if (node["Scale"]) { c.SetScale({node["Scale"][0].as<float>(), node["Scale"][1].as<float>()}); }
				if (node["ZIndex"]) c.ZIndex = node["ZIndex"].as<int>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& rtc = e.GetComponent<RectTransformComponent>();
				out.WriteRaw(rtc.GetPosition());
				out.WriteRaw(rtc.GetSize());
				out.WriteRaw(rtc.GetScale());
				out.WriteRaw(rtc.GetRotation());
				out.WriteRaw(rtc.GetAnchorMin());
				out.WriteRaw(rtc.GetAnchorMax());
				out.WriteRaw(rtc.GetPivot());
				out.WriteRaw(rtc.ZIndex);
			},
			[](BufferStreamReader& in, Entity e) {
				RectTransformComponent rtc;

				glm::vec2 Position;
				glm::vec2 Size;
				glm::vec2 Scale;
				float Rotation;
				glm::vec2 AnchorMin;
				glm::vec2 AnchorMax;
				glm::vec2 Pivot;

				in.ReadRaw(Position);
				in.ReadRaw(Size);
				in.ReadRaw(Scale);
				in.ReadRaw(Rotation);
				in.ReadRaw(AnchorMin);
				in.ReadRaw(AnchorMax);
				in.ReadRaw(Pivot);
				in.ReadRaw(rtc.ZIndex);

				rtc.SetPosition(Position);
				rtc.SetSize(Size);
				rtc.SetScale(Scale);
				rtc.SetRotation(Rotation);
				rtc.SetAnchorMin(AnchorMin);
				rtc.SetAnchorMax(AnchorMax);
				rtc.SetPivot(Pivot);

				e.AddOrReplaceComponent<RectTransformComponent>(rtc);
			},
			true
		});

		Register({
			"Button", "UI",
			[](Entity e) { if (!e.HasComponent<ButtonComponent>()) e.AddComponent<ButtonComponent>(); },
			[](Entity e) { return e.HasComponent<ButtonComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<ButtonComponent>();
				// Utilitzem &c.Color[0] per consistència i evitar problemes d'includes de GLM
				ImGui::ColorEdit4("Normal Color", &c.NormalColor[0]);
				ImGui::ColorEdit4("Hovered Color", &c.HoveredColor[0]);
				ImGui::ColorEdit4("Pressed Color", &c.PressedColor[0]);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<ButtonComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<ButtonComponent>(src.GetComponent<ButtonComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<ButtonComponent>();
				out << YAML::Key << "NormalColor" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.NormalColor.r << c.NormalColor.g << c.NormalColor.b << c.NormalColor.a << YAML::EndSeq;
				out << YAML::Key << "HoveredColor" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.HoveredColor.r << c.HoveredColor.g << c.HoveredColor.b << c.HoveredColor.a << YAML::EndSeq;
				out << YAML::Key << "PressedColor" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.PressedColor.r << c.PressedColor.g << c.PressedColor.b << c.PressedColor.a << YAML::EndSeq;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<ButtonComponent>();
				if (node["NormalColor"]) { c.NormalColor.r = node["NormalColor"][0].as<float>(); c.NormalColor.g = node["NormalColor"][1].as<float>(); c.NormalColor.b = node["NormalColor"][2].as<float>(); c.NormalColor.a = node["NormalColor"][3].as<float>(); }
				if (node["HoveredColor"]) { c.HoveredColor.r = node["HoveredColor"][0].as<float>(); c.HoveredColor.g = node["HoveredColor"][1].as<float>(); c.HoveredColor.b = node["HoveredColor"][2].as<float>(); c.HoveredColor.a = node["HoveredColor"][3].as<float>(); }
				if (node["PressedColor"]) { c.PressedColor.r = node["PressedColor"][0].as<float>(); c.PressedColor.g = node["PressedColor"][1].as<float>(); c.PressedColor.b = node["PressedColor"][2].as<float>(); c.PressedColor.a = node["PressedColor"][3].as<float>(); }
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& bc = e.GetComponent<ButtonComponent>();
				out.WriteRaw(bc.NormalColor);
				out.WriteRaw(bc.HoveredColor);
				out.WriteRaw(bc.PressedColor);
			},
			[](BufferStreamReader& in, Entity e) {
				ButtonComponent bc;
				in.ReadRaw(bc.NormalColor);
				in.ReadRaw(bc.HoveredColor);
				in.ReadRaw(bc.PressedColor);
				e.AddOrReplaceComponent<ButtonComponent>(bc);
			},
			true
		});

		Register({
			"AudioSourceComponent", "Audio",
			[](Entity e) { if (!e.HasComponent<AudioSourceComponent>()) e.AddComponent<AudioSourceComponent>(); },
			[](Entity e) { return e.HasComponent<AudioSourceComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<AudioSourceComponent>();
				
				ImGui::DragFloat("Volume", &component.Volume, 0.05f, 0.0f, 10.0f);
				ImGui::DragFloat("Pitch", &component.Pitch, 0.05f, 0.1f, 5.0f);
				ImGui::Checkbox("Looping", &component.Looping);
				ImGui::Checkbox("PlayOnAwake", &component.PlayOnAwake);
				
				ImGui::Text("Audio Clip UUID: %llu", component.AudioClipUUID);
				
				// Drag & Drop per Asset d'Audio
				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
					{
						const char* path = (const char*)payload->Data;
						std::filesystem::path filepath = path;

						if (filepath.extension() == ".wav" || filepath.extension() == ".mp3")
						{
							Ref<AudioClip> clip = ResourceManager::Get<AudioClip>(filepath);
							if (clip)
							{
								component.AudioClipUUID = clip->Handle;
								component.Clip = clip;
							}
						}
					}
					ImGui::EndDragDropTarget();
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<AudioSourceComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<AudioSourceComponent>(src.GetComponent<AudioSourceComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& ac = e.GetComponent<AudioSourceComponent>();
				out << YAML::Key << "AudioClipUUID" << YAML::Value << (uint64_t)ac.AudioClipUUID;
				out << YAML::Key << "Volume" << YAML::Value << ac.Volume;
				out << YAML::Key << "Pitch" << YAML::Value << ac.Pitch;
				out << YAML::Key << "Looping" << YAML::Value << ac.Looping;
				out << YAML::Key << "PlayOnAwake" << YAML::Value << ac.PlayOnAwake;
			},
			[](YAML::Node& node, Entity e) {
				auto& ac = e.AddComponent<AudioSourceComponent>();
				if (node["AudioClipUUID"]) ac.AudioClipUUID = node["AudioClipUUID"].as<uint64_t>();
				if (node["Volume"]) ac.Volume = node["Volume"].as<float>();
				if (node["Pitch"]) ac.Pitch = node["Pitch"].as<float>();
				if (node["Looping"]) ac.Looping = node["Looping"].as<bool>();
				if (node["PlayOnAwake"]) ac.PlayOnAwake = node["PlayOnAwake"].as<bool>();

				if (ac.AudioClipUUID != 0) {
					ac.Clip = ResourceManager::Get<AudioClip>(ac.AudioClipUUID);
				}
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& ac = e.GetComponent<AudioSourceComponent>();
				out.WriteRaw(ac.AudioClipUUID);
				out.WriteRaw(ac.Volume);
				out.WriteRaw(ac.Pitch);
				out.WriteRaw(ac.Looping);
				out.WriteRaw(ac.PlayOnAwake);
			},
			[](BufferStreamReader& in, Entity e) {
				AudioSourceComponent ac;
				in.ReadRaw(ac.AudioClipUUID);
				in.ReadRaw(ac.Volume);
				in.ReadRaw(ac.Pitch);
				in.ReadRaw(ac.Looping);
				in.ReadRaw(ac.PlayOnAwake);

				if (ac.AudioClipUUID != 0) {
					ac.Clip = ResourceManager::Get<AudioClip>(ac.AudioClipUUID);
				}
				e.AddOrReplaceComponent<AudioSourceComponent>(ac);
			},
			true
		});

		Register({
			"PointLight2DComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<PointLight2DComponent>()) e.AddComponent<PointLight2DComponent>(); },
			[](Entity e) { return e.HasComponent<PointLight2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<PointLight2DComponent>();
				ImGui::ColorEdit3("Color", &component.Color[0]);
				ImGui::DragFloat("Intensity", &component.Intensity, 0.01f, 0.0f, 10.0f, "%.2f");
				ImGui::DragFloat("Radius", &component.Radius, 0.01f, 0.1f, 20.0f, "%.2f");
				ImGui::DragFloat("Falloff", &component.Falloff, 0.01f, 0.1f, 5.0f, "%.2f");
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<PointLight2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<PointLight2DComponent>(src.GetComponent<PointLight2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<PointLight2DComponent>();
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << YAML::EndSeq;
				out << YAML::Key << "Intensity" << YAML::Value << c.Intensity;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Falloff" << YAML::Value << c.Falloff;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<PointLight2DComponent>();
				if (node["Color"]) { c.Color.r = node["Color"][0].as<float>(); c.Color.g = node["Color"][1].as<float>(); c.Color.b = node["Color"][2].as<float>(); }
				if (node["Intensity"]) c.Intensity = node["Intensity"].as<float>();
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Falloff"]) c.Falloff = node["Falloff"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<PointLight2DComponent>();
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Intensity);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Falloff);
			},
			[](BufferStreamReader& in, Entity e) {
				PointLight2DComponent c;
				in.ReadRaw(c.Color);
				in.ReadRaw(c.Intensity);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Falloff);

				e.AddOrReplaceComponent<PointLight2DComponent>(c);
			},
			true
			});

		Register({
			"AmbientLightComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<AmbientLightComponent>()) e.AddComponent<AmbientLightComponent>(); },
			[](Entity e) { return e.HasComponent<AmbientLightComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<AmbientLightComponent>();
				ImGui::ColorEdit4("Color", &component.Color[0]);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<AmbientLightComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<AmbientLightComponent>(src.GetComponent<AmbientLightComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<AmbientLightComponent>();
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << c.Color.a << YAML::EndSeq;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<AmbientLightComponent>();
				if (node["Color"]) { c.Color.r = node["Color"][0].as<float>(); c.Color.g = node["Color"][1].as<float>(); c.Color.b = node["Color"][2].as<float>(); c.Color.a = node["Color"][3].as<float>(); }
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<AmbientLightComponent>();
				out.WriteRaw(c.Color);
			},
			[](BufferStreamReader& in, Entity e) {
				AmbientLightComponent c;
				in.ReadRaw(c.Color);

				e.AddOrReplaceComponent<AmbientLightComponent>(c);
			},
			true
			});

		Runic2D::ComponentRegistry::Register({
			"MovementComponent", "Motion",
			[](Runic2D::Entity e) { if (!e.HasComponent<MovementComponent>()) e.AddComponent<MovementComponent>(); },
			[](Runic2D::Entity e) { return e.HasComponent<MovementComponent>(); },
#ifndef R2D_DIST
			[](Runic2D::Entity e) {
				auto& c = e.GetComponent<MovementComponent>();
				ImGui::DragFloat("Speed", &c.speed, 0.1f, 0.0f, 50.0f);
				ImGui::Checkbox("Auto Flip Visuals", &c.AutoFlipVisuals);
			},
#else
			nullptr,
#endif
			[](Runic2D::Entity e) { e.RemoveComponent<MovementComponent>(); },
			[](Runic2D::Entity src, Runic2D::Entity dst) {
				dst.AddOrReplaceComponent<MovementComponent>(src.GetComponent<MovementComponent>());
			},
			// SERIALITZA YAML
			[](YAML::Emitter& out, Runic2D::Entity e) {
				auto& c = e.GetComponent<MovementComponent>();
				out << YAML::Key << "Speed" << YAML::Value << c.speed;
				out << YAML::Key << "Auto Flip Visuals" << YAML::Value << c.AutoFlipVisuals;
			},
			// DESERIALITZA YAML
			[](YAML::Node& node, Runic2D::Entity e) {
				auto& c = e.AddComponent<MovementComponent>();
				if (node["Speed"]) c.speed = node["Speed"].as<float>();
				if (node["Auto Flip Visuals"]) c.AutoFlipVisuals = node["Auto Flip Visuals"].as<bool>();
			},
			// SERIALITZA BINARI
			[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
				out.WriteRaw(e.GetComponent<MovementComponent>());
			},
			// DESERIALITZA BINARI
			[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
				MovementComponent c;
				in.ReadRaw(c);
				e.AddOrReplaceComponent<MovementComponent>(c);
			},
			true 
			}
		);

		Runic2D::ComponentRegistry::Register({
			"LifetimeComponent", "Core",
			[](Runic2D::Entity e) { if (!e.HasComponent<LifetimeComponent>()) e.AddComponent<LifetimeComponent>(); },
			[](Runic2D::Entity e) { return e.HasComponent<LifetimeComponent>(); },
#ifndef R2D_DIST
			[](Runic2D::Entity e) {
				auto& c = e.GetComponent<LifetimeComponent>();
				ImGui::DragFloat("LifeTime", &c.TimeRemaining, 0.1f, 0.0f, 50.0f);
			},
#else
			nullptr,
#endif
			[](Runic2D::Entity e) { e.RemoveComponent<LifetimeComponent>(); },
			[](Runic2D::Entity src, Runic2D::Entity dst) {
				dst.AddOrReplaceComponent<LifetimeComponent>(src.GetComponent<LifetimeComponent>());
			},
			// SERIALITZA YAML
			[](YAML::Emitter& out, Runic2D::Entity e) {
				auto& c = e.GetComponent<LifetimeComponent>();
				out << YAML::Key << "LifeTime" << YAML::Value << c.TimeRemaining;
			},
			// DESERIALITZA YAML
			[](YAML::Node& node, Runic2D::Entity e) {
				auto& c = e.AddComponent<LifetimeComponent>();
				if (node["LifeTime"]) c.TimeRemaining = node["LifeTime"].as<float>();
			},
			// SERIALITZA BINARI
			[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
				out.WriteRaw(e.GetComponent<LifetimeComponent>());
			},
			// DESERIALITZA BINARI
			[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
				LifetimeComponent c;
				in.ReadRaw(c);
				e.AddOrReplaceComponent<LifetimeComponent>(c);
			},
			true
			}
		);

		Runic2D::ComponentRegistry::Register({
			"FlockingComponent", "AI",
			[](Runic2D::Entity e) { if (!e.HasComponent<FlockingComponent>()) e.AddComponent<FlockingComponent>(); },
			[](Runic2D::Entity e) { return e.HasComponent<FlockingComponent>(); },
#ifndef R2D_DIST
			[](Runic2D::Entity e) {
				auto& c = e.GetComponent<FlockingComponent>();
				ImGui::DragFloat("Neighbor Radius", &c.NeighborRadius, 0.1f, 0.0f, 15.0f);
				ImGui::DragFloat("Separation Weight", &c.SeparationWeight, 0.1f, 0.0f, 10.0f);
				ImGui::DragFloat("Alignment Weight", &c.AlignmentWeight, 0.1f, 0.0f, 10.0f);
				ImGui::DragFloat("Cohesion Weight", &c.CohesionWeight, 0.1f, 0.0f, 10.0f);
				ImGui::DragFloat("Target Weight", &c.TargetWeight, 0.1f, 0.0f, 10.0f);
			},
#else
			nullptr,
#endif
			[](Runic2D::Entity e) { e.RemoveComponent<FlockingComponent>(); },
			[](Runic2D::Entity src, Runic2D::Entity dst) {
				dst.AddOrReplaceComponent<FlockingComponent>(src.GetComponent<FlockingComponent>());
			},
			// SERIALITZA YAML
			[](YAML::Emitter& out, Runic2D::Entity e) {
				auto& c = e.GetComponent<FlockingComponent>();
				out << YAML::Key << "Neighbor Radius" << YAML::Value << c.NeighborRadius;
				out << YAML::Key << "Separation Weight" << YAML::Value << c.SeparationWeight;
				out << YAML::Key << "Alignment Weight" << YAML::Value << c.AlignmentWeight;
				out << YAML::Key << "Cohesion Weight" << YAML::Value << c.CohesionWeight;
				out << YAML::Key << "Target Weight" << YAML::Value << c.TargetWeight;
			},
			// DESERIALITZA YAML
			[](YAML::Node& node, Runic2D::Entity e) {
				auto& c = e.AddComponent<FlockingComponent>();
				if (node["Neighbor Radius"]) c.NeighborRadius = node["Neighbor Radius"].as<float>();
				if (node["Separation Weight"]) c.SeparationWeight = node["Separation Weight"].as<float>();
				if (node["Alignment Weight"]) c.AlignmentWeight = node["Alignment Weight"].as<float>();
				if (node["Cohesion Weight"]) c.CohesionWeight = node["Cohesion Weight"].as<float>();
				if (node["Target Weight"]) c.TargetWeight = node["Target Weight"].as<float>();
			},
			// SERIALITZA BINARI
			[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
				out.WriteRaw(e.GetComponent<FlockingComponent>());
			},
			// DESERIALITZA BINARI
			[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
				FlockingComponent c;
				in.ReadRaw(c);
				e.AddOrReplaceComponent<FlockingComponent>(c);
			},
			true
			}
		);

		Runic2D::ComponentRegistry::Register({
			"ShadowCaster2DComponent", "Renderer",
			[](Runic2D::Entity e) { if (!e.HasComponent<ShadowCaster2DComponent>()) e.AddComponent<ShadowCaster2DComponent>(); },
			[](Runic2D::Entity e) { return e.HasComponent<ShadowCaster2DComponent>(); },
#ifndef R2D_DIST
			[](Runic2D::Entity e) {
				auto& c = e.GetComponent<ShadowCaster2DComponent>();
				ImGui::Checkbox("Cast Shadows", &c.CastShadows);
				if (ImGui::TreeNode("Custom Shape Polygon"))
				{
					if (ImGui::Button("Add Point"))
						c.CustomShape.push_back({ 0.0f, 0.0f });
					for (size_t i = 0; i < c.CustomShape.size(); i++)
					{
						ImGui::PushID((int)i);
						ImGui::DragFloat2("##point", glm::value_ptr(c.CustomShape[i]), 0.05f);
						ImGui::SameLine();
						if (ImGui::Button("-"))
						{
							c.CustomShape.erase(c.CustomShape.begin() + i);
							i--; // Ajustem l'índex per compensar l'esborrat
						}
						ImGui::PopID();
					}
					ImGui::TreePop();
				}
			},
#else
			nullptr,
#endif
			[](Runic2D::Entity e) { e.RemoveComponent<ShadowCaster2DComponent>(); },
			[](Runic2D::Entity src, Runic2D::Entity dst) {
				dst.AddOrReplaceComponent<ShadowCaster2DComponent>(src.GetComponent<ShadowCaster2DComponent>());
			},
			// SERIALITZA YAML
			[](YAML::Emitter& out, Runic2D::Entity e) {
				auto& c = e.GetComponent<ShadowCaster2DComponent>();
				out << YAML::Key << "Cast Shadows" << YAML::Value << c.CastShadows;

				out << YAML::Key << "CustomShape" << YAML::Value << YAML::BeginSeq;
				for (const auto& pt : c.CustomShape) {
					out << YAML::Flow << YAML::BeginSeq << pt.x << pt.y << YAML::EndSeq;
				}
				out << YAML::EndSeq;
			},
			// DESERIALITZA YAML
			[](YAML::Node& node, Runic2D::Entity e) {
				auto& c = e.AddComponent<ShadowCaster2DComponent>();
				if (node["Cast Shadows"]) c.CastShadows = node["Cast Shadows"].as<bool>();

				if (node["CustomShape"] && node["CustomShape"].IsSequence()) {
					for (auto ptNode : node["CustomShape"]) {
						if (ptNode.IsSequence() && ptNode.size() >= 2) {
							c.CustomShape.push_back({ ptNode[0].as<float>(), ptNode[1].as<float>() });
						}
					}
				}
			},
			// SERIALITZA BINARI
			[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
				auto& c = e.GetComponent<ShadowCaster2DComponent>();
				out.WriteRaw<bool>(c.CastShadows);

				uint32_t shapeSize = (uint32_t)c.CustomShape.size();
				out.WriteRaw<uint32_t>(shapeSize);
				for (const auto& pt : c.CustomShape) {
					out.WriteRaw<glm::vec2>(pt);
				}
			},
			// DESERIALITZA BINARI
			[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
				ShadowCaster2DComponent c;
				in.ReadRaw<bool>(c.CastShadows);

				uint32_t shapeSize;
				in.ReadRaw<uint32_t>(shapeSize);
				c.CustomShape.resize(shapeSize);
				for (uint32_t i = 0; i < shapeSize; i++) {
					in.ReadRaw<glm::vec2>(c.CustomShape[i]);
				}

				e.AddOrReplaceComponent<ShadowCaster2DComponent>(c);
			},
			true
			}
		);

		Register({
			"PathfindingComponent", "AI",
			[](Entity e) { if (!e.HasComponent<PathfindingComponent>()) e.AddComponent<PathfindingComponent>(); },
			[](Entity e) { return e.HasComponent<PathfindingComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<PathfindingComponent>();

				ImGui::Checkbox("Enabled", &component.Enabled);
				ImGui::DragFloat("Repath Interval", &component.RepathInterval, 0.01f, 0.1f, 5.0f, "%.2f");

				uint64_t targetUUID = component.TargetEntity;

				ImGui::Text("Target Entity");
				ImGui::SameLine();
				std::string buttonText = targetUUID == 0 ? "Drop Entity Here" : std::to_string(targetUUID);
				ImGui::Button(buttonText.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_HIERARCHY_ENTITY"))
					{
						Entity droppedEntity = *(const Entity*)payload->Data;
						if (droppedEntity)
						{
							component.TargetEntity = droppedEntity.GetUUID();
							targetUUID = component.TargetEntity;
						}
					}
					ImGui::EndDragDropTarget();
				}

				if (ImGui::InputScalar("UUID Manual", ImGuiDataType_U64, &targetUUID)) {
					component.TargetEntity = targetUUID;
				}

				ImGui::Spacing();
				ImGui::TextDisabled("--- Runtime Info ---");
				ImGui::TextDisabled("Path Nodes: %d", (int)component.Path.size());
				ImGui::TextDisabled("Current Waypoint: %d", (int)component.CurrentWaypointIndex);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<PathfindingComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<PathfindingComponent>(src.GetComponent<PathfindingComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<PathfindingComponent>();
				out << YAML::Key << "Enabled" << YAML::Value << c.Enabled;
				out << YAML::Key << "TargetEntity" << YAML::Value << (uint64_t)c.TargetEntity;
				out << YAML::Key << "RepathInterval" << YAML::Value << c.RepathInterval;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<PathfindingComponent>();
				if (node["Enabled"]) c.Enabled = node["Enabled"].as<bool>();
				if (node["TargetEntity"]) c.TargetEntity = node["TargetEntity"].as<uint64_t>();
				if (node["RepathInterval"]) c.RepathInterval = node["RepathInterval"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<PathfindingComponent>();
				out.WriteRaw(c.Enabled);
				out.WriteRaw((uint64_t)c.TargetEntity);
				out.WriteRaw(c.RepathInterval);
			},
			[](BufferStreamReader& in, Entity e) {
				PathfindingComponent c;
				in.ReadRaw(c.Enabled);
				uint64_t uuid;
				in.ReadRaw(uuid);
				c.TargetEntity = uuid;
				in.ReadRaw(c.RepathInterval);

				e.AddOrReplaceComponent<PathfindingComponent>(c);
			},
			true
			}
		);

		Register({
			"TilemapComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<TilemapComponent>()) e.AddComponent<TilemapComponent>(); },
			[](Entity e) { return e.HasComponent<TilemapComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<TilemapComponent>();
				uint64_t targetUUID = component.MapHandle;

				ImGui::Text("Map Asset");
				ImGui::SameLine();

				std::string buttonText = targetUUID == 0 ? "Drop .tmj Here" : std::to_string(targetUUID);
				ImGui::Button(buttonText.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));

				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
					{
						const char* path = (const char*)payload->Data;
						std::filesystem::path relativePath(path);

						if (relativePath.extension() == ".tmj") {
							std::filesystem::path absolutePath = Project::GetAssetFileSystemPath(relativePath);

							UUID uuid = AssetRegistry::GetUUID(absolutePath);

							if (uuid == 0) {
								uuid = UUID();
								AssetRegistry::RegisterAsset(uuid, absolutePath);
							}

							component.MapHandle = uuid;

							ResourceManager::Get<TiledMapAsset>(component.MapHandle);
						}
					}
					ImGui::EndDragDropTarget();
				}

				ImGui::Spacing();
				ImGui::TextDisabled("--- Map Data ---");

				if (component.MapHandle != 0)
				{
					auto mapAsset = ResourceManager::Get<TiledMapAsset>(component.MapHandle);
					if (mapAsset)
					{
						ImGui::TextDisabled("Size: %d x %d", mapAsset->MapWidth, mapAsset->MapHeight);
						ImGui::TextDisabled("Layers Loaded: %d", (int)mapAsset->TileLayers.size());

						ImGui::Spacing();
						if (ImGui::Button("Reload Map", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f)))
						{
							std::filesystem::path filepath = AssetRegistry::GetFilepath(component.MapHandle);
							std::filesystem::path absolutePath = Project::GetAssetFileSystemPath(filepath);

							mapAsset->TileCache.clear();
							mapAsset->TileLayers.clear();
							mapAsset->Colliders.clear();

							TiledParser::LoadMap(absolutePath.string(), nullptr, mapAsset.get());
						}
					}
					else
					{
						ImGui::TextDisabled("Error: Asset no trobat");
					}
					if (ImGui::Button("Generar Colliders a l'Escena", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f)))
					{
						if (mapAsset && !mapAsset->Colliders.empty())
						{
							auto scene = e.GetScene();
							Entity parentEntity = scene->CreateEntity("Map Colliders");
							parentEntity.SetParent(e);
							for (int i = 0; i < mapAsset->Colliders.size(); i++)
							{
								const auto& colData = mapAsset->Colliders[i];

								Entity colliderEntity = scene->CreateEntity("Collider_" + std::to_string(i));
								colliderEntity.SetParent(parentEntity);

								float wUnits = colData.Width / (float)mapAsset->TileWidth;
								float hUnits = colData.Height / (float)mapAsset->TileHeight;
								float xTopLeft = colData.X / (float)mapAsset->TileWidth;
								float yTopLeft = colData.Y / (float)mapAsset->TileHeight;

								float centerX = (xTopLeft + (wUnits / 2.0f)) - 0.5f;
								float centerY = -((yTopLeft + (hUnits / 2.0f)) - 0.5f);

								auto& tc = colliderEntity.GetComponent<TransformComponent>();
								tc.SetTranslation(glm::vec3{ centerX, centerY, 0.0f });

								auto& rb = colliderEntity.AddComponent<Rigidbody2DComponent>();
								rb.Type = Rigidbody2DComponent::BodyType::Static;

								auto& bc = colliderEntity.AddComponent<BoxCollider2DComponent>();
								bc.Size = { wUnits, hUnits };
							}
						}
					}
				}
				else
				{
					ImGui::TextDisabled("No map assigned.");
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<TilemapComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<TilemapComponent>(src.GetComponent<TilemapComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<TilemapComponent>();
				out << YAML::Key << "MapHandle" << YAML::Value << (uint64_t)c.MapHandle;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<TilemapComponent>();
				if (node["MapHandle"]) {
					c.MapHandle = node["MapHandle"].as<uint64_t>();
				}
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<TilemapComponent>();
				out.WriteRaw((uint64_t)c.MapHandle);
			},
			[](BufferStreamReader& in, Entity e) {
				TilemapComponent c;
				uint64_t uuid;
				in.ReadRaw(uuid);
				c.MapHandle = uuid;
				e.AddOrReplaceComponent<TilemapComponent>(c);
			},
			true
			}
		);

		Register({
			"MeshComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<MeshComponent>()) e.AddComponent<MeshComponent>(); },
			[](Entity e) { return e.HasComponent<MeshComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<MeshComponent>();
				ImGui::Checkbox("Visible", &component.Visible);

				const char* typeStrings[] = { "Cube", "Model" };
				const char* currentType = typeStrings[(int)component.Type];
				if (ImGui::BeginCombo("Type", currentType))
				{
					for (int i = 0; i < 2; i++)
					{
						bool isSelected = (currentType == typeStrings[i]);
						if (ImGui::Selectable(typeStrings[i], isSelected))
							component.Type = (MeshComponent::PrimitiveType)i;
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}

				ImGui::ColorEdit4(component.Type == MeshComponent::PrimitiveType::Cube ? "Color" : "Tint Color", glm::value_ptr(component.Color));

				if (component.Type == MeshComponent::PrimitiveType::Model)
				{
					ImGui::Spacing();
					ImGui::Text("Mesh Asset");
					ImGui::SameLine();

					std::string buttonLabel = "Drop .gltf / .glb / .obj Here";
					if (component.MeshHandle != 0)
					{
						auto assetPath = AssetRegistry::GetFilepath(component.MeshHandle);
						buttonLabel = assetPath.empty() ? std::to_string((uint64_t)component.MeshHandle) : assetPath.filename().string();
					}

					ImGui::Button(buttonLabel.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));

					if (ImGui::BeginDragDropTarget())
					{
						if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
						{
							const char* path = (const char*)payload->Data;
							std::filesystem::path relativePath(path);
							std::string ext = relativePath.extension().string();
							std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

							if (ext == ".obj" || ext == ".gltf" || ext == ".glb")
							{
								std::filesystem::path absolutePath = Project::GetAssetFileSystemPath(relativePath);
								UUID uuid = AssetRegistry::GetUUID(absolutePath);
								if (uuid == 0)
								{
									uuid = UUID();
									AssetRegistry::RegisterAsset(uuid, absolutePath);
								}
								component.MeshHandle = uuid;
								component.MeshAsset = ResourceManager::Get<Mesh>(uuid);
							}
						}
						ImGui::EndDragDropTarget();
					}

					if (component.MeshHandle != 0)
					{
						if (ImGui::Button("Clear Mesh"))
						{
							component.MeshHandle = 0;
							component.MeshAsset = nullptr;
						}

						if (!component.MeshAsset)
							component.MeshAsset = ResourceManager::Get<Mesh>(component.MeshHandle);

						if (component.MeshAsset)
						{
							if (component.MeshAsset->IsLoading())
								ImGui::TextDisabled("Status: Loading...");
							else if (component.MeshAsset->HasFailed())
								ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Status: Failed to load!");
							else if (component.MeshAsset->IsLoaded())
							{
								ImGui::TextDisabled("Submeshes: %d | Materials: %d",
									(int)component.MeshAsset->GetSubmeshes().size(),
									(int)component.MeshAsset->GetMaterials().size());

								if (ImGui::TreeNode("Materials"))
								{
									auto& materials = component.MeshAsset->GetMaterials();
									for (size_t i = 0; i < materials.size(); ++i)
									{
										auto& mat = materials[i];
										if (!mat) continue;

										ImGui::PushID((int)i);
										if (ImGui::TreeNode(mat->Name.c_str()))
										{
											ImGui::ColorEdit4("Albedo", glm::value_ptr(mat->AlbedoColor));
											ImGui::SliderFloat("Metallic", &mat->Metallic, 0.0f, 1.0f);
											ImGui::SliderFloat("Roughness", &mat->Roughness, 0.0f, 1.0f);
											ImGui::ColorEdit3("Emissive", glm::value_ptr(mat->EmissiveColor));
											ImGui::DragFloat("Emissive Intensity", &mat->EmissiveIntensity, 0.1f, 0.0f, 50.0f);
											ImGui::Checkbox("Two Sided", &mat->TwoSided);
											ImGui::TreePop();
										}
										ImGui::PopID();
									}
									ImGui::TreePop();
								}
							}
						}
					}
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<MeshComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<MeshComponent>(src.GetComponent<MeshComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<MeshComponent>();
				out << YAML::Key << "Type" << YAML::Value << (int)c.Type;
				out << YAML::Key << "MeshHandle" << YAML::Value << (uint64_t)c.MeshHandle;
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << c.Color.a << YAML::EndSeq;
				out << YAML::Key << "Visible" << YAML::Value << c.Visible;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<MeshComponent>();
				if (node["Type"]) c.Type = (MeshComponent::PrimitiveType)node["Type"].as<int>();
				if (node["MeshHandle"])
				{
					uint64_t uuid = node["MeshHandle"].as<uint64_t>();
					c.MeshHandle = uuid;
					if (uuid != 0)
						c.MeshAsset = ResourceManager::Get<Mesh>(uuid);
				}
				if (node["Color"]) {
					c.Color.r = node["Color"][0].as<float>();
					c.Color.g = node["Color"][1].as<float>();
					c.Color.b = node["Color"][2].as<float>();
					c.Color.a = node["Color"][3].as<float>();
				}
				if (node["Visible"]) c.Visible = node["Visible"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<MeshComponent>();
				out.WriteRaw(c.Type);
				out.WriteRaw((uint64_t)c.MeshHandle);
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Visible);
			},
			[](BufferStreamReader& in, Entity e) {
				MeshComponent c;
				in.ReadRaw(c.Type);
				uint64_t uuid = 0;
				in.ReadRaw(uuid);
				c.MeshHandle = uuid;
				if (uuid != 0)
					c.MeshAsset = ResourceManager::Get<Mesh>(uuid);
				in.ReadRaw(c.Color);
				in.ReadRaw(c.Visible);
				e.AddOrReplaceComponent<MeshComponent>(c);
			},
			true
			}
		);

		Register({
			"DirectionalLightComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<DirectionalLightComponent>()) e.AddComponent<DirectionalLightComponent>(); },
			[](Entity e) { return e.HasComponent<DirectionalLightComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<DirectionalLightComponent>();
				ImGui::ColorEdit3("Color", glm::value_ptr(c.Color));
				ImGui::DragFloat("Intensity", &c.Intensity, 0.1f, 0.0f, 50.0f);
				glm::vec3 dir = -glm::normalize(glm::vec3(e.GetWorldTransform()[2]));
				ImGui::TextDisabled("Direction: (%.2f, %.2f, %.2f)", dir.x, dir.y, dir.z);
				ImGui::Checkbox("Cast Shadows", &c.CastShadows);
				if (c.CastShadows)
				{
					ImGui::DragFloat("Shadow Distance", &c.ShadowDistance, 0.5f, 5.0f, 200.0f);
					ImGui::SliderFloat("Shadow Bias", &c.ShadowBias, 0.0005f, 0.05f, "%.4f");
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<DirectionalLightComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<DirectionalLightComponent>(src.GetComponent<DirectionalLightComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<DirectionalLightComponent>();
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << YAML::EndSeq;
				out << YAML::Key << "Intensity" << YAML::Value << c.Intensity;
				out << YAML::Key << "CastShadows" << YAML::Value << c.CastShadows;
				out << YAML::Key << "ShadowDistance" << YAML::Value << c.ShadowDistance;
				out << YAML::Key << "ShadowBias" << YAML::Value << c.ShadowBias;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<DirectionalLightComponent>();
				if (node["Color"]) { c.Color.r = node["Color"][0].as<float>(); c.Color.g = node["Color"][1].as<float>(); c.Color.b = node["Color"][2].as<float>(); }
				if (node["Intensity"]) c.Intensity = node["Intensity"].as<float>();
				if (node["CastShadows"]) c.CastShadows = node["CastShadows"].as<bool>();
				if (node["ShadowDistance"]) c.ShadowDistance = node["ShadowDistance"].as<float>();
				if (node["ShadowBias"]) c.ShadowBias = node["ShadowBias"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<DirectionalLightComponent>();
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Intensity);
				out.WriteRaw(c.CastShadows);
				out.WriteRaw(c.ShadowDistance);
				out.WriteRaw(c.ShadowBias);
			},
			[](BufferStreamReader& in, Entity e) {
				DirectionalLightComponent c;
				in.ReadRaw(c.Color);
				in.ReadRaw(c.Intensity);
				in.ReadRaw(c.CastShadows);
				in.ReadRaw(c.ShadowDistance);
				in.ReadRaw(c.ShadowBias);
				e.AddOrReplaceComponent<DirectionalLightComponent>(c);
			},
			true
			}
		);

		Register({
			"PointLight3DComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<PointLight3DComponent>()) e.AddComponent<PointLight3DComponent>(); },
			[](Entity e) { return e.HasComponent<PointLight3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<PointLight3DComponent>();
				ImGui::ColorEdit3("Color", glm::value_ptr(c.Color));
				ImGui::DragFloat("Intensity", &c.Intensity, 0.1f, 0.0f, 100.0f);
				ImGui::DragFloat("Radius", &c.Radius, 0.2f, 0.1f, 200.0f);
				ImGui::DragFloat("Falloff", &c.Falloff, 0.05f, 0.1f, 5.0f);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<PointLight3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<PointLight3DComponent>(src.GetComponent<PointLight3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<PointLight3DComponent>();
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << YAML::EndSeq;
				out << YAML::Key << "Intensity" << YAML::Value << c.Intensity;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Falloff" << YAML::Value << c.Falloff;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<PointLight3DComponent>();
				if (node["Color"]) { c.Color.r = node["Color"][0].as<float>(); c.Color.g = node["Color"][1].as<float>(); c.Color.b = node["Color"][2].as<float>(); }
				if (node["Intensity"]) c.Intensity = node["Intensity"].as<float>();
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Falloff"]) c.Falloff = node["Falloff"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<PointLight3DComponent>();
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Intensity);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Falloff);
			},
			[](BufferStreamReader& in, Entity e) {
				PointLight3DComponent c;
				in.ReadRaw(c.Color);
				in.ReadRaw(c.Intensity);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Falloff);
				e.AddOrReplaceComponent<PointLight3DComponent>(c);
			},
			true
			}
		);

		Register({
			"ParticleEmitter3DComponent", "Renderer",
			[](Entity e) { if (!e.HasComponent<ParticleEmitter3DComponent>()) e.AddComponent<ParticleEmitter3DComponent>(); },
			[](Entity e) { return e.HasComponent<ParticleEmitter3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<ParticleEmitter3DComponent>();
				ImGui::Checkbox("Playing", &c.Playing);
				ImGui::SameLine();
				ImGui::Checkbox("Looping", &c.Looping);
				ImGui::SameLine();
				ImGui::Checkbox("Additive", &c.AdditiveBlend);

				if (ImGui::Button("Emit Burst (50)"))
					c.EmitBurst(50);

				int maxP = (int)c.MaxParticles;
				if (ImGui::DragInt("Max Particles", &maxP, 100, 1, 100000))
					c.MaxParticles = (uint32_t)std::max(1, maxP);
				ImGui::DragFloat("Emission Rate", &c.EmissionRate, 2.0f, 0.0f, 20000.0f);

				const char* shapes[] = { "Point", "Sphere", "Box", "Cone" };
				int shapeIdx = (int)c.Shape;
				if (ImGui::Combo("Shape", &shapeIdx, shapes, 4))
					c.Shape = (ParticleEmitter3DComponent::EmitterShape)shapeIdx;

				if (c.Shape != ParticleEmitter3DComponent::EmitterShape::Point)
					ImGui::DragFloat3("Shape Extents", glm::value_ptr(c.ShapeExtents), 0.05f, 0.0f, 50.0f);

				ImGui::DragFloat3("Velocity Min", glm::value_ptr(c.VelocityMin), 0.1f, -100.0f, 100.0f);
				ImGui::DragFloat3("Velocity Max", glm::value_ptr(c.VelocityMax), 0.1f, -100.0f, 100.0f);
				ImGui::DragFloat3("Gravity", glm::value_ptr(c.Gravity), 0.1f, -100.0f, 100.0f);

				ImGui::DragFloat("Life Min", &c.LifeTimeMin, 0.05f, 0.05f, 60.0f);
				ImGui::DragFloat("Life Max", &c.LifeTimeMax, 0.05f, 0.05f, 60.0f);

				ImGui::DragFloat("Size Begin", &c.SizeBegin, 0.02f, 0.0f, 20.0f);
				ImGui::DragFloat("Size End", &c.SizeEnd, 0.02f, 0.0f, 20.0f);
				ImGui::DragFloat("Rotation Speed", &c.RotationSpeed, 0.1f, -20.0f, 20.0f);

				ImGui::ColorEdit4("Color Begin", glm::value_ptr(c.ColorBegin));
				ImGui::ColorEdit4("Color End", glm::value_ptr(c.ColorEnd));
				ImGui::DragFloat("Emissive Intensity", &c.EmissiveIntensity, 0.1f, 0.0f, 50.0f);

				ImGui::Checkbox("Soft Circle Fallback", &c.SoftCircleFallback);
				ImGui::Text("Texture");
				ImGui::SameLine();
				Ref<Texture2D> texShow = c.Texture ? c.Texture : Renderer2D::GetWhiteTexture();
				ImGui::ImageButton("Particle3DTex", (ImTextureID)texShow->GetRendererID(), ImVec2(48, 48), ImVec2(0, 1), ImVec2(1, 0));
				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
					{
						const char* path = (const char*)payload->Data;
						std::filesystem::path texturePath = Project::GetAssetFileSystemPath(path);
						c.Texture = ResourceManager::Get<Texture2D>(texturePath.string());
						if (c.Texture)
							c.TextureUUID = c.Texture->Handle;
					}
					ImGui::EndDragDropTarget();
				}
				if (c.Texture && ImGui::Button("Clear Texture##P3D"))
				{
					c.Texture = nullptr;
					c.TextureUUID = 0;
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<ParticleEmitter3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<ParticleEmitter3DComponent>(src.GetComponent<ParticleEmitter3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<ParticleEmitter3DComponent>();
				out << YAML::Key << "Playing" << YAML::Value << c.Playing;
				out << YAML::Key << "Looping" << YAML::Value << c.Looping;
				out << YAML::Key << "AdditiveBlend" << YAML::Value << c.AdditiveBlend;
				out << YAML::Key << "MaxParticles" << YAML::Value << c.MaxParticles;
				out << YAML::Key << "EmissionRate" << YAML::Value << c.EmissionRate;
				out << YAML::Key << "Shape" << YAML::Value << (int)c.Shape;
				out << YAML::Key << "ShapeExtents" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.ShapeExtents.x << c.ShapeExtents.y << c.ShapeExtents.z << YAML::EndSeq;
				out << YAML::Key << "VelocityMin" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.VelocityMin.x << c.VelocityMin.y << c.VelocityMin.z << YAML::EndSeq;
				out << YAML::Key << "VelocityMax" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.VelocityMax.x << c.VelocityMax.y << c.VelocityMax.z << YAML::EndSeq;
				out << YAML::Key << "Gravity" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Gravity.x << c.Gravity.y << c.Gravity.z << YAML::EndSeq;
				out << YAML::Key << "LifeTimeMin" << YAML::Value << c.LifeTimeMin;
				out << YAML::Key << "LifeTimeMax" << YAML::Value << c.LifeTimeMax;
				out << YAML::Key << "SizeBegin" << YAML::Value << c.SizeBegin;
				out << YAML::Key << "SizeEnd" << YAML::Value << c.SizeEnd;
				out << YAML::Key << "RotationSpeed" << YAML::Value << c.RotationSpeed;
				out << YAML::Key << "ColorBegin" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.ColorBegin.r << c.ColorBegin.g << c.ColorBegin.b << c.ColorBegin.a << YAML::EndSeq;
				out << YAML::Key << "ColorEnd" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.ColorEnd.r << c.ColorEnd.g << c.ColorEnd.b << c.ColorEnd.a << YAML::EndSeq;
				out << YAML::Key << "EmissiveIntensity" << YAML::Value << c.EmissiveIntensity;
				out << YAML::Key << "SoftCircleFallback" << YAML::Value << c.SoftCircleFallback;
				uint64_t texUUID = c.Texture ? (uint64_t)c.Texture->Handle : (uint64_t)c.TextureUUID;
				out << YAML::Key << "TextureUUID" << YAML::Value << texUUID;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<ParticleEmitter3DComponent>();
				if (node["Playing"]) c.Playing = node["Playing"].as<bool>();
				if (node["Looping"]) c.Looping = node["Looping"].as<bool>();
				if (node["AdditiveBlend"]) c.AdditiveBlend = node["AdditiveBlend"].as<bool>();
				if (node["MaxParticles"]) c.MaxParticles = node["MaxParticles"].as<uint32_t>();
				if (node["EmissionRate"]) c.EmissionRate = node["EmissionRate"].as<float>();
				if (node["Shape"]) c.Shape = (ParticleEmitter3DComponent::EmitterShape)node["Shape"].as<int>();
				if (node["ShapeExtents"]) c.ShapeExtents = { node["ShapeExtents"][0].as<float>(), node["ShapeExtents"][1].as<float>(), node["ShapeExtents"][2].as<float>() };
				if (node["VelocityMin"]) c.VelocityMin = { node["VelocityMin"][0].as<float>(), node["VelocityMin"][1].as<float>(), node["VelocityMin"][2].as<float>() };
				if (node["VelocityMax"]) c.VelocityMax = { node["VelocityMax"][0].as<float>(), node["VelocityMax"][1].as<float>(), node["VelocityMax"][2].as<float>() };
				if (node["Gravity"]) c.Gravity = { node["Gravity"][0].as<float>(), node["Gravity"][1].as<float>(), node["Gravity"][2].as<float>() };
				if (node["LifeTimeMin"]) c.LifeTimeMin = node["LifeTimeMin"].as<float>();
				if (node["LifeTimeMax"]) c.LifeTimeMax = node["LifeTimeMax"].as<float>();
				if (node["SizeBegin"]) c.SizeBegin = node["SizeBegin"].as<float>();
				if (node["SizeEnd"]) c.SizeEnd = node["SizeEnd"].as<float>();
				if (node["RotationSpeed"]) c.RotationSpeed = node["RotationSpeed"].as<float>();
				if (node["ColorBegin"]) c.ColorBegin = { node["ColorBegin"][0].as<float>(), node["ColorBegin"][1].as<float>(), node["ColorBegin"][2].as<float>(), node["ColorBegin"][3].as<float>() };
				if (node["ColorEnd"]) c.ColorEnd = { node["ColorEnd"][0].as<float>(), node["ColorEnd"][1].as<float>(), node["ColorEnd"][2].as<float>(), node["ColorEnd"][3].as<float>() };
				if (node["EmissiveIntensity"]) c.EmissiveIntensity = node["EmissiveIntensity"].as<float>();
				if (node["SoftCircleFallback"]) c.SoftCircleFallback = node["SoftCircleFallback"].as<bool>();
				if (node["TextureUUID"]) {
					c.TextureUUID = node["TextureUUID"].as<uint64_t>();
					if (c.TextureUUID != 0) c.Texture = ResourceManager::Get<Texture2D>(c.TextureUUID);
				}
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<ParticleEmitter3DComponent>();
				out.WriteRaw(c.Playing);
				out.WriteRaw(c.Looping);
				out.WriteRaw(c.AdditiveBlend);
				out.WriteRaw(c.MaxParticles);
				out.WriteRaw(c.EmissionRate);
				out.WriteRaw(c.Shape);
				out.WriteRaw(c.ShapeExtents);
				out.WriteRaw(c.VelocityMin);
				out.WriteRaw(c.VelocityMax);
				out.WriteRaw(c.Gravity);
				out.WriteRaw(c.LifeTimeMin);
				out.WriteRaw(c.LifeTimeMax);
				out.WriteRaw(c.SizeBegin);
				out.WriteRaw(c.SizeEnd);
				out.WriteRaw(c.RotationSpeed);
				out.WriteRaw(c.ColorBegin);
				out.WriteRaw(c.ColorEnd);
				out.WriteRaw(c.EmissiveIntensity);
				out.WriteRaw(c.SoftCircleFallback);
				uint64_t texUUID = c.Texture ? (uint64_t)c.Texture->Handle : (uint64_t)c.TextureUUID;
				out.WriteRaw(texUUID);
			},
			[](BufferStreamReader& in, Entity e) {
				ParticleEmitter3DComponent c;
				in.ReadRaw(c.Playing);
				in.ReadRaw(c.Looping);
				in.ReadRaw(c.AdditiveBlend);
				in.ReadRaw(c.MaxParticles);
				in.ReadRaw(c.EmissionRate);
				in.ReadRaw(c.Shape);
				in.ReadRaw(c.ShapeExtents);
				in.ReadRaw(c.VelocityMin);
				in.ReadRaw(c.VelocityMax);
				in.ReadRaw(c.Gravity);
				in.ReadRaw(c.LifeTimeMin);
				in.ReadRaw(c.LifeTimeMax);
				in.ReadRaw(c.SizeBegin);
				in.ReadRaw(c.SizeEnd);
				in.ReadRaw(c.RotationSpeed);
				in.ReadRaw(c.ColorBegin);
				in.ReadRaw(c.ColorEnd);
				in.ReadRaw(c.EmissiveIntensity);
				in.ReadRaw(c.SoftCircleFallback);
				in.ReadRaw(c.TextureUUID);
				if (c.TextureUUID != 0) c.Texture = ResourceManager::Get<Texture2D>(c.TextureUUID);
				e.AddOrReplaceComponent<ParticleEmitter3DComponent>(c);
			},
			true
			}
		);

		Register({
			"Rigidbody3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<Rigidbody3DComponent>()) e.AddComponent<Rigidbody3DComponent>(); },
			[](Entity e) { return e.HasComponent<Rigidbody3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<Rigidbody3DComponent>();
				const char* bodyTypeStrings[] = { "Static", "Dynamic", "Kinematic" };
				const char* currentBodyTypeString = bodyTypeStrings[(int)c.Type];
				if (ImGui::BeginCombo("Body Type", currentBodyTypeString))
				{
					for (int i = 0; i < 3; i++)
					{
						bool isSelected = (currentBodyTypeString == bodyTypeStrings[i]);
						if (ImGui::Selectable(bodyTypeStrings[i], isSelected))
							c.Type = (Rigidbody3DComponent::BodyType)i;
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}

				if (c.Type == Rigidbody3DComponent::BodyType::Dynamic)
				{
					ImGui::DragFloat("Mass", &c.Mass, 0.1f, 0.001f, 10000.0f);
					ImGui::DragFloat("Linear Damping", &c.LinearDamping, 0.01f, 0.0f, 10.0f);
					ImGui::DragFloat("Angular Damping", &c.AngularDamping, 0.01f, 0.0f, 10.0f);
					ImGui::DragFloat("Gravity Factor", &c.GravityFactor, 0.05f, -10.0f, 10.0f);
					ImGui::Checkbox("Continuous (CCD)", &c.IsContinuous);
					ImGui::Checkbox("Allow Sleeping", &c.AllowSleeping);
				}

				if (c.Type != Rigidbody3DComponent::BodyType::Static)
				{
					if (ImGui::TreeNode("Constraints"))
					{
						ImGui::Text("Freeze Position:");
						ImGui::SameLine(); ImGui::Checkbox("X##PosX", &c.LockPositionX);
						ImGui::SameLine(); ImGui::Checkbox("Y##PosY", &c.LockPositionY);
						ImGui::SameLine(); ImGui::Checkbox("Z##PosZ", &c.LockPositionZ);

						ImGui::Text("Freeze Rotation:");
						ImGui::SameLine(); ImGui::Checkbox("X##RotX", &c.LockRotationX);
						ImGui::SameLine(); ImGui::Checkbox("Y##RotY", &c.LockRotationY);
						ImGui::SameLine(); ImGui::Checkbox("Z##RotZ", &c.LockRotationZ);
						ImGui::TreePop();
					}
				}

				ImGui::Checkbox("Enable Contact Events", &c.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &c.EnableSensorEvents);
				DrawCollisionLayers3DUI(c);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<Rigidbody3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<Rigidbody3DComponent>(src.GetComponent<Rigidbody3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<Rigidbody3DComponent>();
				out << YAML::Key << "Type" << YAML::Value << (int)c.Type;
				out << YAML::Key << "Mass" << YAML::Value << c.Mass;
				out << YAML::Key << "LinearDamping" << YAML::Value << c.LinearDamping;
				out << YAML::Key << "AngularDamping" << YAML::Value << c.AngularDamping;
				out << YAML::Key << "GravityFactor" << YAML::Value << c.GravityFactor;
				out << YAML::Key << "LockPositionX" << YAML::Value << c.LockPositionX;
				out << YAML::Key << "LockPositionY" << YAML::Value << c.LockPositionY;
				out << YAML::Key << "LockPositionZ" << YAML::Value << c.LockPositionZ;
				out << YAML::Key << "LockRotationX" << YAML::Value << c.LockRotationX;
				out << YAML::Key << "LockRotationY" << YAML::Value << c.LockRotationY;
				out << YAML::Key << "LockRotationZ" << YAML::Value << c.LockRotationZ;
				out << YAML::Key << "AllowSleeping" << YAML::Value << c.AllowSleeping;
				out << YAML::Key << "IsContinuous" << YAML::Value << c.IsContinuous;
				out << YAML::Key << "CategoryBits" << YAML::Value << c.CategoryBits;
				out << YAML::Key << "MaskBits" << YAML::Value << c.MaskBits;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << c.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << c.EnableSensorEvents;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<Rigidbody3DComponent>();
				if (node["Type"]) c.Type = (Rigidbody3DComponent::BodyType)node["Type"].as<int>();
				if (node["Mass"]) c.Mass = node["Mass"].as<float>();
				if (node["LinearDamping"]) c.LinearDamping = node["LinearDamping"].as<float>();
				if (node["AngularDamping"]) c.AngularDamping = node["AngularDamping"].as<float>();
				if (node["GravityFactor"]) c.GravityFactor = node["GravityFactor"].as<float>();
				if (node["LockPositionX"]) c.LockPositionX = node["LockPositionX"].as<bool>();
				if (node["LockPositionY"]) c.LockPositionY = node["LockPositionY"].as<bool>();
				if (node["LockPositionZ"]) c.LockPositionZ = node["LockPositionZ"].as<bool>();
				if (node["LockRotationX"]) c.LockRotationX = node["LockRotationX"].as<bool>();
				if (node["LockRotationY"]) c.LockRotationY = node["LockRotationY"].as<bool>();
				if (node["LockRotationZ"]) c.LockRotationZ = node["LockRotationZ"].as<bool>();
				if (node["AllowSleeping"]) c.AllowSleeping = node["AllowSleeping"].as<bool>();
				if (node["IsContinuous"]) c.IsContinuous = node["IsContinuous"].as<bool>();
				if (node["CategoryBits"]) c.CategoryBits = node["CategoryBits"].as<uint32_t>();
				if (node["MaskBits"]) c.MaskBits = node["MaskBits"].as<uint32_t>();
				if (node["EnableContactEvents"]) c.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) c.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<Rigidbody3DComponent>();
				out.WriteRaw(c.Type);
				out.WriteRaw(c.Mass);
				out.WriteRaw(c.LinearDamping);
				out.WriteRaw(c.AngularDamping);
				out.WriteRaw(c.GravityFactor);
				out.WriteRaw(c.LockPositionX);
				out.WriteRaw(c.LockPositionY);
				out.WriteRaw(c.LockPositionZ);
				out.WriteRaw(c.LockRotationX);
				out.WriteRaw(c.LockRotationY);
				out.WriteRaw(c.LockRotationZ);
				out.WriteRaw(c.AllowSleeping);
				out.WriteRaw(c.IsContinuous);
				out.WriteRaw(c.CategoryBits);
				out.WriteRaw(c.MaskBits);
				out.WriteRaw(c.EnableContactEvents);
				out.WriteRaw(c.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				Rigidbody3DComponent c;
				in.ReadRaw(c.Type);
				in.ReadRaw(c.Mass);
				in.ReadRaw(c.LinearDamping);
				in.ReadRaw(c.AngularDamping);
				in.ReadRaw(c.GravityFactor);
				in.ReadRaw(c.LockPositionX);
				in.ReadRaw(c.LockPositionY);
				in.ReadRaw(c.LockPositionZ);
				in.ReadRaw(c.LockRotationX);
				in.ReadRaw(c.LockRotationY);
				in.ReadRaw(c.LockRotationZ);
				in.ReadRaw(c.AllowSleeping);
				in.ReadRaw(c.IsContinuous);
				in.ReadRaw(c.CategoryBits);
				in.ReadRaw(c.MaskBits);
				in.ReadRaw(c.EnableContactEvents);
				in.ReadRaw(c.EnableSensorEvents);
				e.AddOrReplaceComponent<Rigidbody3DComponent>(c);
			},
			true
			});

		Register({
			"BoxCollider3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<BoxCollider3DComponent>()) e.AddComponent<BoxCollider3DComponent>(); },
			[](Entity e) { return e.HasComponent<BoxCollider3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (!e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextDisabled("Afegeix un Rigidbody3DComponent per simular.");
				auto& c = e.GetComponent<BoxCollider3DComponent>();
				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::DragFloat3("Size", glm::value_ptr(c.Size), 0.05f, 0.01f, 1000.0f);
				ImGui::DragFloat("Friction", &c.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &c.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::Checkbox("Is Trigger", &c.IsTrigger);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<BoxCollider3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<BoxCollider3DComponent>(src.GetComponent<BoxCollider3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<BoxCollider3DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Size" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Size.x << c.Size.y << c.Size.z << YAML::EndSeq;
				out << YAML::Key << "Friction" << YAML::Value << c.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << c.Restitution;
				out << YAML::Key << "IsTrigger" << YAML::Value << c.IsTrigger;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<BoxCollider3DComponent>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Size"]) c.Size = { node["Size"][0].as<float>(), node["Size"][1].as<float>(), node["Size"][2].as<float>() };
				if (node["Friction"]) c.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) c.Restitution = node["Restitution"].as<float>();
				if (node["IsTrigger"]) c.IsTrigger = node["IsTrigger"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<BoxCollider3DComponent>();
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Size);
				out.WriteRaw(c.Friction);
				out.WriteRaw(c.Restitution);
				out.WriteRaw(c.IsTrigger);
			},
			[](BufferStreamReader& in, Entity e) {
				BoxCollider3DComponent c;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Size);
				in.ReadRaw(c.Friction);
				in.ReadRaw(c.Restitution);
				in.ReadRaw(c.IsTrigger);
				e.AddOrReplaceComponent<BoxCollider3DComponent>(c);
			},
			true
			});

		Register({
			"SphereCollider3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<SphereCollider3DComponent>()) e.AddComponent<SphereCollider3DComponent>(); },
			[](Entity e) { return e.HasComponent<SphereCollider3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (!e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextDisabled("Afegeix un Rigidbody3DComponent per simular.");
				auto& c = e.GetComponent<SphereCollider3DComponent>();
				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::DragFloat("Radius", &c.Radius, 0.05f, 0.01f, 1000.0f);
				ImGui::DragFloat("Friction", &c.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &c.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::Checkbox("Is Trigger", &c.IsTrigger);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<SphereCollider3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<SphereCollider3DComponent>(src.GetComponent<SphereCollider3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<SphereCollider3DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Friction" << YAML::Value << c.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << c.Restitution;
				out << YAML::Key << "IsTrigger" << YAML::Value << c.IsTrigger;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<SphereCollider3DComponent>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Friction"]) c.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) c.Restitution = node["Restitution"].as<float>();
				if (node["IsTrigger"]) c.IsTrigger = node["IsTrigger"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<SphereCollider3DComponent>();
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Friction);
				out.WriteRaw(c.Restitution);
				out.WriteRaw(c.IsTrigger);
			},
			[](BufferStreamReader& in, Entity e) {
				SphereCollider3DComponent c;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Friction);
				in.ReadRaw(c.Restitution);
				in.ReadRaw(c.IsTrigger);
				e.AddOrReplaceComponent<SphereCollider3DComponent>(c);
			},
			true
			}
		);

		Register({
			"CapsuleCollider3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<CapsuleCollider3DComponent>()) e.AddComponent<CapsuleCollider3DComponent>(); },
			[](Entity e) { return e.HasComponent<CapsuleCollider3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (!e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextDisabled("Afegeix un Rigidbody3DComponent per simular.");
				auto& c = e.GetComponent<CapsuleCollider3DComponent>();
				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::DragFloat("Radius", &c.Radius, 0.05f, 0.01f, 500.0f);
				ImGui::DragFloat("Height", &c.Height, 0.05f, 0.02f, 1000.0f);
				ImGui::DragFloat("Friction", &c.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &c.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::Checkbox("Is Trigger", &c.IsTrigger);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<CapsuleCollider3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<CapsuleCollider3DComponent>(src.GetComponent<CapsuleCollider3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<CapsuleCollider3DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Height" << YAML::Value << c.Height;
				out << YAML::Key << "Friction" << YAML::Value << c.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << c.Restitution;
				out << YAML::Key << "IsTrigger" << YAML::Value << c.IsTrigger;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<CapsuleCollider3DComponent>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Height"]) c.Height = node["Height"].as<float>();
				if (node["Friction"]) c.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) c.Restitution = node["Restitution"].as<float>();
				if (node["IsTrigger"]) c.IsTrigger = node["IsTrigger"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<CapsuleCollider3DComponent>();
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Height);
				out.WriteRaw(c.Friction);
				out.WriteRaw(c.Restitution);
				out.WriteRaw(c.IsTrigger);
			},
			[](BufferStreamReader& in, Entity e) {
				CapsuleCollider3DComponent c;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Height);
				in.ReadRaw(c.Friction);
				in.ReadRaw(c.Restitution);
				in.ReadRaw(c.IsTrigger);
				e.AddOrReplaceComponent<CapsuleCollider3DComponent>(c);
			},
			true
			}
		);

	}
}



