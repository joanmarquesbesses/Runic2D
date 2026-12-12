#include "R2Dpch.h"
#include "ComponentRegistryInternal.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Scene/Components/UIComponents.h"
#include "Runic2D/Scene/Components/AudioComponents.h"
#include "Runic2D/Scene/Components/AIComponents.h"

#include <yaml-cpp/yaml.h>
#include <filesystem>

#ifndef R2D_DIST
#include <imgui.h>
#endif

namespace Runic2D {

	void RegisterGameplayComponents()
	{
		ComponentRegistry::Register({
			"RectTransform", "UI",
			[](Entity e) { if (!e.HasComponent<RectTransformComponent>()) e.AddComponent<RectTransformComponent>(); },
			[](Entity e) { return e.HasComponent<RectTransformComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<RectTransformComponent>();
				glm::vec2 pos = c.GetPosition();
				if (ImGui::DragFloat2("Position", &pos[0], 0.1f)) { c.SetPosition(pos); e.InvalidateTransform(); }
				glm::vec2 size = c.GetSize();
				if (ImGui::DragFloat2("Size", &size[0], 0.1f)) { c.SetSize(size); e.InvalidateTransform(); }
				glm::vec2 anchorMin = c.GetAnchorMin();
				if (ImGui::DragFloat2("Anchor Min", &anchorMin[0], 0.05f, 0.0f, 1.0f)) { c.SetAnchorMin(anchorMin); e.InvalidateTransform(); }
				glm::vec2 anchorMax = c.GetAnchorMax();
				if (ImGui::DragFloat2("Anchor Max", &anchorMax[0], 0.05f, 0.0f, 1.0f)) { c.SetAnchorMax(anchorMax); e.InvalidateTransform(); }
				glm::vec2 pivot = c.GetPivot();
				if (ImGui::DragFloat2("Pivot", &pivot[0], 0.05f, 0.0f, 1.0f)) { c.SetPivot(pivot); e.InvalidateTransform(); }
				float rotation = c.GetRotation();
				if (ImGui::DragFloat("Rotation", &rotation, 0.05f)) { c.SetRotation(rotation); e.InvalidateTransform(); }
				glm::vec2 scale = c.GetScale();
				if (ImGui::DragFloat2("Scale", &scale[0], 0.05f)) { c.SetScale(scale); e.InvalidateTransform(); }
				if (ImGui::DragInt("Z Index", &c.ZIndex)) { c.ZIndex = c.ZIndex; }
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
				if (node["Position"]) c.SetPosition({ node["Position"][0].as<float>(), node["Position"][1].as<float>() });
				if (node["Size"]) c.SetSize({ node["Size"][0].as<float>(), node["Size"][1].as<float>() });
				if (node["AnchorMin"]) c.SetAnchorMin({ node["AnchorMin"][0].as<float>(), node["AnchorMin"][1].as<float>() });
				if (node["AnchorMax"]) c.SetAnchorMax({ node["AnchorMax"][0].as<float>(), node["AnchorMax"][1].as<float>() });
				if (node["Pivot"]) c.SetPivot({ node["Pivot"][0].as<float>(), node["Pivot"][1].as<float>() });
				if (node["Rotation"]) c.SetRotation(node["Rotation"].as<float>());
				if (node["Scale"]) c.SetScale({ node["Scale"][0].as<float>(), node["Scale"][1].as<float>() });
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
				glm::vec2 Position, Size, Scale, AnchorMin, AnchorMax, Pivot;
				float Rotation;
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

		ComponentRegistry::Register({
			"Button", "UI",
			[](Entity e) { if (!e.HasComponent<ButtonComponent>()) e.AddComponent<ButtonComponent>(); },
			[](Entity e) { return e.HasComponent<ButtonComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<ButtonComponent>();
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

		ComponentRegistry::Register({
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
				if (ac.AudioClipUUID != 0) ac.Clip = ResourceManager::Get<AudioClip>(ac.AudioClipUUID);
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
				if (ac.AudioClipUUID != 0) ac.Clip = ResourceManager::Get<AudioClip>(ac.AudioClipUUID);
				e.AddOrReplaceComponent<AudioSourceComponent>(ac);
			},
			true
			});

		ComponentRegistry::Register({
			"FlockingComponent", "AI",
			[](Entity e) { if (!e.HasComponent<FlockingComponent>()) e.AddComponent<FlockingComponent>(); },
			[](Entity e) { return e.HasComponent<FlockingComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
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
			[](Entity e) { e.RemoveComponent<FlockingComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<FlockingComponent>(src.GetComponent<FlockingComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<FlockingComponent>();
				out << YAML::Key << "Neighbor Radius" << YAML::Value << c.NeighborRadius;
				out << YAML::Key << "Separation Weight" << YAML::Value << c.SeparationWeight;
				out << YAML::Key << "Alignment Weight" << YAML::Value << c.AlignmentWeight;
				out << YAML::Key << "Cohesion Weight" << YAML::Value << c.CohesionWeight;
				out << YAML::Key << "Target Weight" << YAML::Value << c.TargetWeight;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<FlockingComponent>();
				if (node["Neighbor Radius"]) c.NeighborRadius = node["Neighbor Radius"].as<float>();
				if (node["Separation Weight"]) c.SeparationWeight = node["Separation Weight"].as<float>();
				if (node["Alignment Weight"]) c.AlignmentWeight = node["Alignment Weight"].as<float>();
				if (node["Cohesion Weight"]) c.CohesionWeight = node["Cohesion Weight"].as<float>();
				if (node["Target Weight"]) c.TargetWeight = node["Target Weight"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				out.WriteRaw(e.GetComponent<FlockingComponent>());
			},
			[](BufferStreamReader& in, Entity e) {
				FlockingComponent c;
				in.ReadRaw(c);
				e.AddOrReplaceComponent<FlockingComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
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

				if (ImGui::InputScalar("UUID Manual", ImGuiDataType_U64, &targetUUID))
					component.TargetEntity = targetUUID;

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
			});
	}

}