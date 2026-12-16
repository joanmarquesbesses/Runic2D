#include "R2Dpch.h"
#include "ComponentRegistryInternal.h"
#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/AssetRegistry.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"
#include "Runic2D/Utils/TiledParser.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"

#include <yaml-cpp/yaml.h>
#include <glm/gtc/type_ptr.hpp>
#include <filesystem>
#include <cstring>

#ifndef R2D_DIST
#include <imgui.h>
#endif

namespace Runic2D {

	void RegisterRender2DComponents()
	{
		ComponentRegistry::Register({
			"SpriteRendererComponent", "Renderer 2D",
			[](Entity e) { if (!e.HasComponent<SpriteRendererComponent>()) e.AddComponent<SpriteRendererComponent>(); },
			[](Entity e) { return e.HasComponent<SpriteRendererComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<SpriteRendererComponent>();
				ImGui::ColorEdit4("Color", glm::value_ptr(component.Color));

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
					out << YAML::Key << "TextureUUID" << YAML::Value << (uint64_t)spriteRenderer.Texture->Handle;
				if (spriteRenderer.EmissiveTexture)
					out << YAML::Key << "EmissiveTextureUUID" << YAML::Value << (uint64_t)spriteRenderer.EmissiveTexture->Handle;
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

		ComponentRegistry::Register({
			"CircleRendererComponent", "Renderer 2D",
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
				out.WriteRaw(src.Thickness);
				out.WriteRaw(src.Fade);
			},
			[](BufferStreamReader& in, Entity e) {
				CircleRendererComponent src;
				in.ReadRaw(src.Color);
				in.ReadRaw(src.Thickness);
				in.ReadRaw(src.Fade);
				e.AddOrReplaceComponent<CircleRendererComponent>(src);
			},
			true
			});

		ComponentRegistry::Register({
			"TextComponent", "Renderer 2D",
			[](Entity e) { if (!e.HasComponent<TextComponent>()) e.AddComponent<TextComponent>(); },
			[](Entity e) { return e.HasComponent<TextComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<TextComponent>();
				char buffer[256];
				memset(buffer, 0, sizeof(buffer));
				std::strncpy(buffer, component.GetText().c_str(), sizeof(buffer));
				if (ImGui::InputTextMultiline("Text String", buffer, sizeof(buffer)))
					component.SetText(std::string(buffer));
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

				if (tc.FontUUID != 0)
					tc.FontAsset = ResourceManager::Get<Font>(tc.FontUUID);
				if (!tc.FontAsset)
					tc.FontAsset = Font::GetDefault();
			},
			true
			});

		ComponentRegistry::Register({
			"PointLight2DComponent", "Renderer 2D",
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

		ComponentRegistry::Register({
			"AmbientLightComponent", "Renderer 2D",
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

		ComponentRegistry::Register({
			"ShadowCaster2DComponent", "Renderer 2D",
			[](Entity e) { if (!e.HasComponent<ShadowCaster2DComponent>()) e.AddComponent<ShadowCaster2DComponent>(); },
			[](Entity e) { return e.HasComponent<ShadowCaster2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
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
							i--;
						}
						ImGui::PopID();
					}
					ImGui::TreePop();
				}
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<ShadowCaster2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<ShadowCaster2DComponent>(src.GetComponent<ShadowCaster2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<ShadowCaster2DComponent>();
				out << YAML::Key << "Cast Shadows" << YAML::Value << c.CastShadows;
				out << YAML::Key << "CustomShape" << YAML::Value << YAML::BeginSeq;
				for (const auto& pt : c.CustomShape)
					out << YAML::Flow << YAML::BeginSeq << pt.x << pt.y << YAML::EndSeq;
				out << YAML::EndSeq;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<ShadowCaster2DComponent>();
				if (node["Cast Shadows"]) c.CastShadows = node["Cast Shadows"].as<bool>();
				if (node["CustomShape"] && node["CustomShape"].IsSequence()) {
					for (auto ptNode : node["CustomShape"]) {
						if (ptNode.IsSequence() && ptNode.size() >= 2)
							c.CustomShape.push_back({ ptNode[0].as<float>(), ptNode[1].as<float>() });
					}
				}
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<ShadowCaster2DComponent>();
				out.WriteRaw<bool>(c.CastShadows);
				uint32_t shapeSize = (uint32_t)c.CustomShape.size();
				out.WriteRaw<uint32_t>(shapeSize);
				for (const auto& pt : c.CustomShape)
					out.WriteRaw<glm::vec2>(pt);
			},
			[](BufferStreamReader& in, Entity e) {
				ShadowCaster2DComponent c;
				in.ReadRaw<bool>(c.CastShadows);
				uint32_t shapeSize;
				in.ReadRaw<uint32_t>(shapeSize);
				c.CustomShape.resize(shapeSize);
				for (uint32_t i = 0; i < shapeSize; i++)
					in.ReadRaw<glm::vec2>(c.CustomShape[i]);
				e.AddOrReplaceComponent<ShadowCaster2DComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"TilemapComponent", "Renderer 2D",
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
				if (node["MapHandle"]) c.MapHandle = node["MapHandle"].as<uint64_t>();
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
			});
	}

}