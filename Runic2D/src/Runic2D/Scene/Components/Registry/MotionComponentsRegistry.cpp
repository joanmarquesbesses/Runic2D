#include "R2Dpch.h"
#include "ComponentRegistryInternal.h"
#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"

#include <yaml-cpp/yaml.h>
#include <glm/gtc/type_ptr.hpp>
#include <filesystem>
#include <cstring>

#ifndef R2D_DIST
#include <imgui.h>
#endif

namespace Runic2D {

	void RegisterMotionComponents()
	{
		ComponentRegistry::Register({
			"Animation2DComponent", "Motion",
			[](Entity e) { if (!e.HasComponent<Animation2DComponent>()) e.AddComponent<Animation2DComponent>(); },
			[](Entity e) { return e.HasComponent<Animation2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<Animation2DComponent>();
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
							if (component.Animations.find(profile.Name) != component.Animations.end())
								component.CurrentAnimation = component.Animations[profile.Name];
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
								profile.EmissiveTexturePath = path;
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
						if (dirty) component.Animations.clear();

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
			[](Entity e) { e.RemoveComponent<Animation2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<Animation2DComponent>(src.GetComponent<Animation2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& ac = e.GetComponent<Animation2DComponent>();
				out << YAML::Key << "Playing" << YAML::Value << ac.Playing;
				out << YAML::Key << "Loop" << YAML::Value << ac.Loop;
				out << YAML::Key << "Profiles" << YAML::Value << YAML::BeginSeq;
				for (auto& profile : ac.Profiles)
				{
					out << YAML::BeginMap;
					out << YAML::Key << "Name" << YAML::Value << profile.Name;
					out << YAML::Key << "TexturePath" << YAML::Value << profile.TexturePath;
					out << YAML::Key << "EmissiveTexturePath" << YAML::Value << profile.EmissiveTexturePath;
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
				auto& ac = e.AddComponent<Animation2DComponent>();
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
							if (std::filesystem::exists(path))
								profile.AtlasTexture = ResourceManager::Get<Texture2D>(profile.TexturePath);
							else
								R2D_CORE_WARN("Animation Texture not found: {0}", path.string());
						}
						if (profileNode["EmissiveTexturePath"])
						{
							profile.EmissiveTexturePath = profileNode["EmissiveTexturePath"].as<std::string>();
							if (!profile.EmissiveTexturePath.empty()) {
								std::filesystem::path ePath = Project::GetAssetFileSystemPath(profile.EmissiveTexturePath);
								if (!std::filesystem::exists(ePath) && std::filesystem::exists(profile.EmissiveTexturePath)) ePath = profile.EmissiveTexturePath;
								if (std::filesystem::exists(ePath))
									profile.EmissiveTexture = ResourceManager::Get<Texture2D>(profile.EmissiveTexturePath);
							}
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
							e.GetComponent<SpriteRendererComponent>().EmissiveTexture = profile.EmissiveTexture;
							e.GetComponent<SpriteRendererComponent>().Color = glm::vec4(1.0f);
						}
					}
				}
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& ac = e.GetComponent<Animation2DComponent>();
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
				Animation2DComponent ac;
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
				e.AddOrReplaceComponent<Animation2DComponent>(ac);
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
						e.GetComponent<SpriteRendererComponent>().EmissiveTexture = profile.EmissiveTexture;
						e.GetComponent<SpriteRendererComponent>().Color = glm::vec4(1.0f);
					}
				}
			},
			true
			});

		ComponentRegistry::Register({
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
									if (selected) ImGui::SetItemDefaultFocus();
								}
								ImGui::EndCombo();
							}

							float maxDur = std::max(skel.Clips[safeIdx].Duration, 0.001f);
							ImGui::SliderFloat("Time", &c.CurrentTime, 0.0f, maxDur, "%.2f s");
						}
						else
						{
							ImGui::TextDisabled("Model sense clips d'animaci� (nom�s Bind Pose).");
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
			});

		ComponentRegistry::Register({
			"MovementComponent", "Motion",
			[](Entity e) { if (!e.HasComponent<MovementComponent>()) e.AddComponent<MovementComponent>(); },
			[](Entity e) { return e.HasComponent<MovementComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<MovementComponent>();
				ImGui::DragFloat("Speed", &c.speed, 0.1f, 0.0f, 50.0f);
				ImGui::Checkbox("Auto Flip Visuals", &c.AutoFlipVisuals);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<MovementComponent>(); },
			[](Entity src, Entity dst) {
				dst.AddOrReplaceComponent<MovementComponent>(src.GetComponent<MovementComponent>());
			},
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<MovementComponent>();
				out << YAML::Key << "Speed" << YAML::Value << c.speed;
				out << YAML::Key << "Auto Flip Visuals" << YAML::Value << c.AutoFlipVisuals;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<MovementComponent>();
				if (node["Speed"]) c.speed = node["Speed"].as<float>();
				if (node["Auto Flip Visuals"]) c.AutoFlipVisuals = node["Auto Flip Visuals"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				out.WriteRaw(e.GetComponent<MovementComponent>());
			},
			[](BufferStreamReader& in, Entity e) {
				MovementComponent c;
				in.ReadRaw(c);
				e.AddOrReplaceComponent<MovementComponent>(c);
			},
			true
			});
	}

}