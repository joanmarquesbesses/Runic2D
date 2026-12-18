#include "R2Dpch.h"
#include "ComponentRegistryInternal.h"
#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/AssetRegistry.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Scene/Components/RenderComponents.h"

#include <yaml-cpp/yaml.h>
#include <glm/gtc/type_ptr.hpp>
#include <filesystem>
#include <algorithm>
#include <cctype>

#ifndef R2D_DIST
#include <imgui.h>
#endif

namespace Runic2D {

	void RegisterRender3DComponents()
	{
		ComponentRegistry::Register({
			"MeshComponent", "Renderer 3D",
			[](Entity e) { if (!e.HasComponent<MeshComponent>()) e.AddComponent<MeshComponent>(); },
			[](Entity e) { return e.HasComponent<MeshComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<MeshComponent>();
				ImGui::Checkbox("Visible", &component.Visible);
				ImGui::SameLine();
				ImGui::Checkbox("Cast Shadows", &component.CastShadows);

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
								component.ClearMaterialOverrides();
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
							component.ClearMaterialOverrides();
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
									const auto& materials = component.MeshAsset->GetMaterials();
									for (size_t i = 0; i < materials.size(); ++i)
									{
										const auto& baseMat = materials[i];
										if (!baseMat) continue;

										uint32_t matIdx = (uint32_t)i;
										const MaterialOverride* existingOv = component.FindMaterialOverride(matIdx);

										glm::vec4 albedo = existingOv ? existingOv->AlbedoColor : baseMat->AlbedoColor;
										float metallic = existingOv ? existingOv->Metallic : baseMat->Metallic;
										float roughness = existingOv ? existingOv->Roughness : baseMat->Roughness;
										glm::vec3 emissive = existingOv ? existingOv->EmissiveColor : baseMat->EmissiveColor;
										float emissiveInt = existingOv ? existingOv->EmissiveIntensity : baseMat->EmissiveIntensity;
										bool twoSided = existingOv ? existingOv->TwoSided : baseMat->TwoSided;
										MaterialAlphaMode alphaMode = existingOv ? existingOv->AlphaMode : baseMat->AlphaMode;
										float alphaCutoff = existingOv ? existingOv->AlphaCutoff : baseMat->AlphaCutoff;

										ImGui::PushID((int)i);
										std::string nodeLabel = existingOv ? (baseMat->Name + " *") : baseMat->Name;
										if (ImGui::TreeNode(nodeLabel.c_str()))
										{
											bool changed = false;
											changed |= ImGui::ColorEdit4("Albedo", glm::value_ptr(albedo));
											changed |= ImGui::SliderFloat("Metallic", &metallic, 0.0f, 1.0f);
											changed |= ImGui::SliderFloat("Roughness", &roughness, 0.0f, 1.0f);
											changed |= ImGui::ColorEdit3("Emissive", glm::value_ptr(emissive));
											changed |= ImGui::DragFloat("Emissive Intensity", &emissiveInt, 0.1f, 0.0f, 50.0f);
											changed |= ImGui::Checkbox("Two Sided", &twoSided);

											const char* alphaModes[] = { "Opaque", "Mask", "Blend" };
											int alphaModeIdx = (int)alphaMode;
											if (ImGui::Combo("Alpha Mode", &alphaModeIdx, alphaModes, 3))
											{
												alphaMode = (MaterialAlphaMode)alphaModeIdx;
												changed = true;
											}
											if (alphaMode != MaterialAlphaMode::Opaque)
												changed |= ImGui::SliderFloat("Alpha Cutoff", &alphaCutoff, 0.01f, 1.0f);

											if (changed)
											{
												MaterialOverride& ov = component.GetOrCreateMaterialOverride(matIdx, baseMat);
												ov.AlbedoColor = albedo;
												ov.Metallic = metallic;
												ov.Roughness = roughness;
												ov.EmissiveColor = emissive;
												ov.EmissiveIntensity = emissiveInt;
												ov.TwoSided = twoSided;
												ov.AlphaMode = alphaMode;
												ov.AlphaCutoff = alphaCutoff;
												component.SyncRuntimeMaterialInstance(matIdx, baseMat);
											}

											if (existingOv && ImGui::Button("Reset Material"))
												component.RemoveMaterialOverride(matIdx);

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
			[](Entity src, Entity dst) {
				MeshComponent copy = src.GetComponent<MeshComponent>();
				copy.RuntimeMaterialInstances.clear();
				dst.AddOrReplaceComponent<MeshComponent>(std::move(copy));
			},
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<MeshComponent>();
				out << YAML::Key << "Type" << YAML::Value << (int)c.Type;
				out << YAML::Key << "MeshHandle" << YAML::Value << (uint64_t)c.MeshHandle;
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << c.Color.a << YAML::EndSeq;
				out << YAML::Key << "Visible" << YAML::Value << c.Visible;
				out << YAML::Key << "CastShadows" << YAML::Value << c.CastShadows;
				if (!c.MaterialOverrides.empty())
				{
					out << YAML::Key << "MaterialOverrides" << YAML::Value << YAML::BeginSeq;
					for (const auto& ov : c.MaterialOverrides)
					{
						out << YAML::BeginMap;
						out << YAML::Key << "MaterialIndex" << YAML::Value << ov.MaterialIndex;
						out << YAML::Key << "AlbedoColor" << YAML::Value << YAML::Flow << YAML::BeginSeq << ov.AlbedoColor.r << ov.AlbedoColor.g << ov.AlbedoColor.b << ov.AlbedoColor.a << YAML::EndSeq;
						out << YAML::Key << "Metallic" << YAML::Value << ov.Metallic;
						out << YAML::Key << "Roughness" << YAML::Value << ov.Roughness;
						out << YAML::Key << "EmissiveColor" << YAML::Value << YAML::Flow << YAML::BeginSeq << ov.EmissiveColor.r << ov.EmissiveColor.g << ov.EmissiveColor.b << YAML::EndSeq;
						out << YAML::Key << "EmissiveIntensity" << YAML::Value << ov.EmissiveIntensity;
						out << YAML::Key << "TwoSided" << YAML::Value << ov.TwoSided;
						out << YAML::Key << "AlphaMode" << YAML::Value << (int)ov.AlphaMode;
						out << YAML::Key << "AlphaCutoff" << YAML::Value << ov.AlphaCutoff;
						out << YAML::EndMap;
					}
					out << YAML::EndSeq;
				}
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
				if (node["CastShadows"]) c.CastShadows = node["CastShadows"].as<bool>();
				if (auto overridesNode = node["MaterialOverrides"])
				{
					for (auto ovNode : overridesNode)
					{
						MaterialOverride ov;
						if (ovNode["MaterialIndex"]) ov.MaterialIndex = ovNode["MaterialIndex"].as<uint32_t>();
						if (ovNode["AlbedoColor"]) {
							ov.AlbedoColor.r = ovNode["AlbedoColor"][0].as<float>();
							ov.AlbedoColor.g = ovNode["AlbedoColor"][1].as<float>();
							ov.AlbedoColor.b = ovNode["AlbedoColor"][2].as<float>();
							ov.AlbedoColor.a = ovNode["AlbedoColor"][3].as<float>();
						}
						if (ovNode["Metallic"]) ov.Metallic = ovNode["Metallic"].as<float>();
						if (ovNode["Roughness"]) ov.Roughness = ovNode["Roughness"].as<float>();
						if (ovNode["EmissiveColor"]) {
							ov.EmissiveColor.r = ovNode["EmissiveColor"][0].as<float>();
							ov.EmissiveColor.g = ovNode["EmissiveColor"][1].as<float>();
							ov.EmissiveColor.b = ovNode["EmissiveColor"][2].as<float>();
						}
						if (ovNode["EmissiveIntensity"]) ov.EmissiveIntensity = ovNode["EmissiveIntensity"].as<float>();
						if (ovNode["TwoSided"]) ov.TwoSided = ovNode["TwoSided"].as<bool>();
						if (ovNode["AlphaMode"]) ov.AlphaMode = (MaterialAlphaMode)ovNode["AlphaMode"].as<int>();
						if (ovNode["AlphaCutoff"]) ov.AlphaCutoff = ovNode["AlphaCutoff"].as<float>();
						c.MaterialOverrides.push_back(ov);
					}
				}
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<MeshComponent>();
				out.WriteRaw(c.Type);
				out.WriteRaw((uint64_t)c.MeshHandle);
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Visible);
				out.WriteRaw(c.CastShadows);
				uint32_t ovCount = (uint32_t)c.MaterialOverrides.size();
				out.WriteRaw(ovCount);
				for (const auto& ov : c.MaterialOverrides)
				{
					out.WriteRaw(ov.MaterialIndex);
					out.WriteRaw(ov.AlbedoColor);
					out.WriteRaw(ov.Metallic);
					out.WriteRaw(ov.Roughness);
					out.WriteRaw(ov.EmissiveColor);
					out.WriteRaw(ov.EmissiveIntensity);
					out.WriteRaw(ov.TwoSided);
					out.WriteRaw(ov.AlphaMode);
					out.WriteRaw(ov.AlphaCutoff);
				}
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
				in.ReadRaw(c.CastShadows);
				uint32_t ovCount = 0;
				in.ReadRaw(ovCount);
				c.MaterialOverrides.reserve(ovCount);
				for (uint32_t i = 0; i < ovCount; ++i)
				{
					MaterialOverride ov;
					in.ReadRaw(ov.MaterialIndex);
					in.ReadRaw(ov.AlbedoColor);
					in.ReadRaw(ov.Metallic);
					in.ReadRaw(ov.Roughness);
					in.ReadRaw(ov.EmissiveColor);
					in.ReadRaw(ov.EmissiveIntensity);
					in.ReadRaw(ov.TwoSided);
					in.ReadRaw(ov.AlphaMode);
					in.ReadRaw(ov.AlphaCutoff);
					c.MaterialOverrides.push_back(ov);
				}
				e.AddOrReplaceComponent<MeshComponent>(std::move(c));
			},
			true
			});

		ComponentRegistry::Register({
			"DirectionalLightComponent", "Renderer 3D",
			[](Entity e) { if (!e.HasComponent<DirectionalLightComponent>()) e.AddComponent<DirectionalLightComponent>(); },
			[](Entity e) { return e.HasComponent<DirectionalLightComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<DirectionalLightComponent>();
				ImGui::Checkbox("Enabled", &c.Enabled);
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
				out << YAML::Key << "Enabled" << YAML::Value << c.Enabled;
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << YAML::EndSeq;
				out << YAML::Key << "Intensity" << YAML::Value << c.Intensity;
				out << YAML::Key << "CastShadows" << YAML::Value << c.CastShadows;
				out << YAML::Key << "ShadowDistance" << YAML::Value << c.ShadowDistance;
				out << YAML::Key << "ShadowBias" << YAML::Value << c.ShadowBias;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<DirectionalLightComponent>();
				if (node["Enabled"]) c.Enabled = node["Enabled"].as<bool>();
				if (node["Color"]) { c.Color.r = node["Color"][0].as<float>(); c.Color.g = node["Color"][1].as<float>(); c.Color.b = node["Color"][2].as<float>(); }
				if (node["Intensity"]) c.Intensity = node["Intensity"].as<float>();
				if (node["CastShadows"]) c.CastShadows = node["CastShadows"].as<bool>();
				if (node["ShadowDistance"]) c.ShadowDistance = node["ShadowDistance"].as<float>();
				if (node["ShadowBias"]) c.ShadowBias = node["ShadowBias"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<DirectionalLightComponent>();
				out.WriteRaw(c.Enabled);
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Intensity);
				out.WriteRaw(c.CastShadows);
				out.WriteRaw(c.ShadowDistance);
				out.WriteRaw(c.ShadowBias);
			},
			[](BufferStreamReader& in, Entity e) {
				DirectionalLightComponent c;
				in.ReadRaw(c.Enabled);
				in.ReadRaw(c.Color);
				in.ReadRaw(c.Intensity);
				in.ReadRaw(c.CastShadows);
				in.ReadRaw(c.ShadowDistance);
				in.ReadRaw(c.ShadowBias);
				e.AddOrReplaceComponent<DirectionalLightComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"PointLight3DComponent", "Renderer 3D",
			[](Entity e) { if (!e.HasComponent<PointLight3DComponent>()) e.AddComponent<PointLight3DComponent>(); },
			[](Entity e) { return e.HasComponent<PointLight3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<PointLight3DComponent>();
				ImGui::Checkbox("Enabled", &c.Enabled);
				ImGui::ColorEdit3("Color", glm::value_ptr(c.Color));
				ImGui::DragFloat("Intensity", &c.Intensity, 0.1f, 0.0f, 100.0f);
				ImGui::DragFloat("Radius", &c.Radius, 0.2f, 0.1f, 200.0f);
				ImGui::DragFloat("Falloff", &c.Falloff, 0.05f, 0.1f, 5.0f);
				ImGui::Checkbox("Cast Shadows", &c.CastShadows);
				if (c.CastShadows)
					ImGui::DragFloat("Shadow Bias", &c.ShadowBias, 0.002f, 0.001f, 0.25f, "%.4f");
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<PointLight3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<PointLight3DComponent>(src.GetComponent<PointLight3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<PointLight3DComponent>();
				out << YAML::Key << "Enabled" << YAML::Value << c.Enabled;
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << YAML::EndSeq;
				out << YAML::Key << "Intensity" << YAML::Value << c.Intensity;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Falloff" << YAML::Value << c.Falloff;
				out << YAML::Key << "CastShadows" << YAML::Value << c.CastShadows;
				out << YAML::Key << "ShadowBias" << YAML::Value << c.ShadowBias;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<PointLight3DComponent>();
				if (node["Enabled"]) c.Enabled = node["Enabled"].as<bool>();
				if (node["Color"]) { c.Color.r = node["Color"][0].as<float>(); c.Color.g = node["Color"][1].as<float>(); c.Color.b = node["Color"][2].as<float>(); }
				if (node["Intensity"]) c.Intensity = node["Intensity"].as<float>();
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Falloff"]) c.Falloff = node["Falloff"].as<float>();
				if (node["CastShadows"]) c.CastShadows = node["CastShadows"].as<bool>();
				if (node["ShadowBias"]) c.ShadowBias = node["ShadowBias"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<PointLight3DComponent>();
				out.WriteRaw(c.Enabled);
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Intensity);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Falloff);
				out.WriteRaw(c.CastShadows);
				out.WriteRaw(c.ShadowBias);
			},
			[](BufferStreamReader& in, Entity e) {
				PointLight3DComponent c;
				in.ReadRaw(c.Enabled);
				in.ReadRaw(c.Color);
				in.ReadRaw(c.Intensity);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Falloff);
				in.ReadRaw(c.CastShadows);
				in.ReadRaw(c.ShadowBias);
				e.AddOrReplaceComponent<PointLight3DComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"SpotLight3DComponent", "Renderer 3D",
			[](Entity e) { if (!e.HasComponent<SpotLight3DComponent>()) e.AddComponent<SpotLight3DComponent>(); },
			[](Entity e) { return e.HasComponent<SpotLight3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<SpotLight3DComponent>();
				ImGui::Checkbox("Enabled", &c.Enabled);
				ImGui::ColorEdit3("Color", glm::value_ptr(c.Color));
				ImGui::DragFloat("Intensity", &c.Intensity, 0.25f, 0.0f, 500.0f);
				ImGui::DragFloat("Range", &c.Range, 0.25f, 0.5f, 200.0f);
				ImGui::DragFloat("Falloff", &c.Falloff, 0.05f, 0.1f, 5.0f);
				if (ImGui::SliderFloat("Inner Cone (deg)", &c.InnerConeAngle, 1.0f, 88.0f))
					c.OuterConeAngle = std::max(c.OuterConeAngle, c.InnerConeAngle);
				if (ImGui::SliderFloat("Outer Cone (deg)", &c.OuterConeAngle, 1.0f, 89.0f))
					c.InnerConeAngle = std::min(c.InnerConeAngle, c.OuterConeAngle);
				ImGui::Checkbox("Cast Shadows", &c.CastShadows);
				if (c.CastShadows)
					ImGui::DragFloat("Shadow Bias", &c.ShadowBias, 0.0001f, 0.0f, 0.02f, "%.5f");
				ImGui::DragFloat("Volumetric Intensity", &c.VolumetricIntensity, 0.05f, 0.0f, 10.0f);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<SpotLight3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<SpotLight3DComponent>(src.GetComponent<SpotLight3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<SpotLight3DComponent>();
				out << YAML::Key << "Enabled" << YAML::Value << c.Enabled;
				out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Color.r << c.Color.g << c.Color.b << YAML::EndSeq;
				out << YAML::Key << "Intensity" << YAML::Value << c.Intensity;
				out << YAML::Key << "Range" << YAML::Value << c.Range;
				out << YAML::Key << "Falloff" << YAML::Value << c.Falloff;
				out << YAML::Key << "InnerConeAngle" << YAML::Value << c.InnerConeAngle;
				out << YAML::Key << "OuterConeAngle" << YAML::Value << c.OuterConeAngle;
				out << YAML::Key << "CastShadows" << YAML::Value << c.CastShadows;
				out << YAML::Key << "ShadowBias" << YAML::Value << c.ShadowBias;
				out << YAML::Key << "VolumetricIntensity" << YAML::Value << c.VolumetricIntensity;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<SpotLight3DComponent>();
				if (node["Enabled"]) c.Enabled = node["Enabled"].as<bool>();
				if (node["Color"]) { c.Color.r = node["Color"][0].as<float>(); c.Color.g = node["Color"][1].as<float>(); c.Color.b = node["Color"][2].as<float>(); }
				if (node["Intensity"]) c.Intensity = node["Intensity"].as<float>();
				if (node["Range"]) c.Range = node["Range"].as<float>();
				if (node["Falloff"]) c.Falloff = node["Falloff"].as<float>();
				if (node["InnerConeAngle"]) c.InnerConeAngle = node["InnerConeAngle"].as<float>();
				if (node["OuterConeAngle"]) c.OuterConeAngle = node["OuterConeAngle"].as<float>();
				if (node["CastShadows"]) c.CastShadows = node["CastShadows"].as<bool>();
				if (node["ShadowBias"]) c.ShadowBias = node["ShadowBias"].as<float>();
				if (node["VolumetricIntensity"]) c.VolumetricIntensity = node["VolumetricIntensity"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<SpotLight3DComponent>();
				out.WriteRaw(c.Enabled);
				out.WriteRaw(c.Color);
				out.WriteRaw(c.Intensity);
				out.WriteRaw(c.Range);
				out.WriteRaw(c.Falloff);
				out.WriteRaw(c.InnerConeAngle);
				out.WriteRaw(c.OuterConeAngle);
				out.WriteRaw(c.CastShadows);
				out.WriteRaw(c.ShadowBias);
				out.WriteRaw(c.VolumetricIntensity);
			},
			[](BufferStreamReader& in, Entity e) {
				SpotLight3DComponent c;
				in.ReadRaw(c.Enabled);
				in.ReadRaw(c.Color);
				in.ReadRaw(c.Intensity);
				in.ReadRaw(c.Range);
				in.ReadRaw(c.Falloff);
				in.ReadRaw(c.InnerConeAngle);
				in.ReadRaw(c.OuterConeAngle);
				in.ReadRaw(c.CastShadows);
				in.ReadRaw(c.ShadowBias);
				in.ReadRaw(c.VolumetricIntensity);
				e.AddOrReplaceComponent<SpotLight3DComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"ParticleEmitter3DComponent", "Renderer 3D",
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
				ImGui::DragInt("Sort Order", &c.SortOrder, 1, -100, 100);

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
				out << YAML::Key << "SortOrder" << YAML::Value << c.SortOrder;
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
				if (node["SortOrder"]) c.SortOrder = node["SortOrder"].as<int>();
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
				out.WriteRaw(c.SortOrder);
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
				in.ReadRaw(c.SortOrder);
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
			});
	}

}