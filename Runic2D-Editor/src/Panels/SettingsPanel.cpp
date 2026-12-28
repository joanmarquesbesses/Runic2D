#include "R2Dpch.h"
#include "SettingsPanel.h"

#include "Runic2D/Scene/Scene.h"

#include "Runic2D/Core/App/Application.h"
#include "Runic2D/Core/Threading/JobSystem.h"
#include "Runic2D/Core/Threading/BackgroundTaskSystem.h"

#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"
#include "Runic2D/Renderer/2D/Renderer2D.h"

#include "Runic2D/Systems/Render/DebugSystem.h"
#include "Runic2D/Systems/Render/Render2DSystem.h"
#include "Runic2D/Systems/Render/Render3DSystem.h"
#include "Runic2D/Systems/Render/Particle3DSystem.h"
#include "Runic2D/Systems/Motion/Animation3DSystem.h"
#include "Runic2D/Systems/AI/PathfindingSystem.h"
#include "Runic2D/Systems/AI/NavMesh3DSystem.h"

#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/AssetRegistry.h"

#include <imgui/imgui.h>
#include "ImGuizmo.h"
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace Runic2D {

	namespace {

		void DrawTooltip(const char* text)
		{
			if (!text || !text[0])
				return;

			if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
			{
				ImGui::BeginTooltip();
				ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
				ImGui::TextUnformatted(text);
				ImGui::PopTextWrapPos();
				ImGui::EndTooltip();
			}
		}

		void HelpMarker(const char* text)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");
			DrawTooltip(text);
		}

		bool BeginStatsTable(const char* id)
		{
			constexpr ImGuiTableFlags flags = ImGuiTableFlags_BordersInnerV
				| ImGuiTableFlags_RowBg
				| ImGuiTableFlags_SizingStretchProp;
			if (!ImGui::BeginTable(id, 2, flags))
				return false;

			ImGui::TableSetupColumn("Metric", ImGuiTableColumnFlags_WidthStretch, 0.65f);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.35f);
			return true;
		}

		void DrawStatRowText(const char* label, const char* value, const char* tooltip = nullptr, const ImVec4* valueColor = nullptr)
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(label);
			if (tooltip)
				DrawTooltip(tooltip);

			ImGui::TableSetColumnIndex(1);
			if (valueColor)
				ImGui::TextColored(*valueColor, "%s", value);
			else
				ImGui::TextUnformatted(value);
		}

		void DrawStatRowU32(const char* label, uint32_t value, const char* tooltip = nullptr)
		{
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%u", value);
			DrawStatRowText(label, buf, tooltip);
		}

		void DrawStatRowInt(const char* label, int value, const char* tooltip = nullptr)
		{
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%d", value);
			DrawStatRowText(label, buf, tooltip);
		}

		void DrawEditorTab(EditorCamera& camera, ContentBrowserPanel& contentBrowser, int& gizmoType, int& gizmoMode)
		{
			ImGui::SeparatorText("Gizmo");
			ImGui::TextUnformatted("Type");
			if (ImGui::RadioButton("Translate", gizmoType == ImGuizmo::TRANSLATE))
				gizmoType = ImGuizmo::TRANSLATE;
			DrawTooltip("Move the selected entity along the active coordinate axes.");
			ImGui::SameLine();
			if (ImGui::RadioButton("Rotate", gizmoType == ImGuizmo::ROTATE))
				gizmoType = ImGuizmo::ROTATE;
			DrawTooltip("Rotate the selected entity around its pivot.");
			ImGui::SameLine();
			if (ImGui::RadioButton("Scale", gizmoType == ImGuizmo::SCALE))
				gizmoType = ImGuizmo::SCALE;
			DrawTooltip("Scale the selected entity along its axes.");

			ImGui::Spacing();
			ImGui::TextUnformatted("Space");
			if (ImGui::RadioButton("Local", gizmoMode == ImGuizmo::LOCAL))
				gizmoMode = ImGuizmo::LOCAL;
			DrawTooltip("Align gizmo axes with the entity's own rotation.");
			ImGui::SameLine();
			if (ImGui::RadioButton("World", gizmoMode == ImGuizmo::WORLD))
				gizmoMode = ImGuizmo::WORLD;
			DrawTooltip("Align gizmo axes with global world coordinates.");

			ImGui::Spacing();
			ImGui::SeparatorText("Editor Camera");
			EditorCamera::ProjectionType currentProjection = camera.GetProjectionType();

			if (ImGui::RadioButton("Perspective", currentProjection == EditorCamera::ProjectionType::Perspective))
			{
				camera.SetProjectionType(EditorCamera::ProjectionType::Perspective);
				camera.SetRotationLocked(false);
			}
			DrawTooltip("3D perspective viewport camera with depth foreshortening.");

			ImGui::SameLine();
			if (ImGui::RadioButton("Orthographic", currentProjection == EditorCamera::ProjectionType::Orthographic))
			{
				camera.SetProjectionType(EditorCamera::ProjectionType::Orthographic);
				camera.SetRotationLocked(true);
			}
			DrawTooltip("Flat orthographic viewport camera (ideal for 2D layout and tilemaps).");

			bool isLocked = camera.IsRotationLocked();
			if (ImGui::Checkbox("Lock Rotation", &isLocked))
				camera.SetRotationLocked(isLocked);
			DrawTooltip("Prevents orbiting the editor camera while panning or zooming.");

			if (camera.GetProjectionType() == EditorCamera::ProjectionType::Perspective)
			{
				float fov = camera.GetFOV();
				if (ImGui::DragFloat("Vertical FOV", &fov, 1.0f, 1.0f, 179.0f))
					camera.SetFOV(fov);
				DrawTooltip("Vertical field of view in degrees for the editor camera.");

				float nearClip = camera.GetNearClip();
				if (ImGui::DragFloat("Near Clip", &nearClip, 0.1f, 0.001f, 10000.0f))
					camera.SetNearClip(nearClip);
				DrawTooltip("Closest distance rendered by the editor camera. Avoid setting this too small to prevent Z-fighting.");

				float farClip = camera.GetFarClip();
				if (ImGui::DragFloat("Far Clip", &farClip, 10.0f, nearClip, 100000.0f))
					camera.SetFarClip(farClip);
				DrawTooltip("Maximum view distance rendered by the editor camera.");
			}
			else
			{
				float orthoSize = camera.GetOrthographicSize();
				if (ImGui::DragFloat("Size (Zoom)", &orthoSize, 0.1f, 0.1f, 1000.0f))
					camera.SetOrthographicSize(orthoSize);
				DrawTooltip("Vertical world units visible in orthographic mode (controls zoom level).");

				float orthoNear = camera.GetOrthographicNearClip();
				if (ImGui::DragFloat("Near Clip", &orthoNear, 0.1f, -100.0f, 100.0f))
					camera.SetOrthographicNearClip(orthoNear);
				DrawTooltip("Near clipping plane distance in orthographic mode.");

				float orthoFar = camera.GetOrthographicFarClip();
				if (ImGui::DragFloat("Far Clip", &orthoFar, 0.1f, orthoNear, 10000.0f))
					camera.SetOrthographicFarClip(orthoFar);
				DrawTooltip("Far clipping plane distance in orthographic mode.");
			}

			ImGui::Spacing();
			ImGui::SeparatorText("Content Browser");
			ImGui::SliderFloat("Thumbnail Size", &contentBrowser.GetThumbnailSize(), 16.0f, 512.0f);
			DrawTooltip("Icon and thumbnail size in pixels inside the Content Browser panel.");
			ImGui::SliderFloat("Padding", &contentBrowser.GetPadding(), 0.0f, 32.0f);
			DrawTooltip("Spacing in pixels between Content Browser items.");

			ImGui::Spacing();
			ImGui::SeparatorText("Engine & Threading");
			bool jobEnabled = JobSystem::IsEnabled();
			if (ImGui::Checkbox("Multithreading (JobSystem)", &jobEnabled))
				JobSystem::SetEnabled(jobEnabled);
			HelpMarker("Distributes parallel engine workloads (frustum culling, physics transform sync, animations, pathfinding) across worker threads.");

			bool bgEnabled = BackgroundTaskSystem::IsEnabled();
			if (ImGui::Checkbox("Async Asset Loading", &bgEnabled))
				BackgroundTaskSystem::SetEnabled(bgEnabled);
			HelpMarker("Loads heavy assets such as 3D models on background threads so the editor stays responsive.");

			Window& window = Application::Get().GetWindow();
			bool vsync = window.IsVSync();
			if (ImGui::Checkbox("VSync", &vsync))
				window.SetVSync(vsync);
			HelpMarker("Locks frame rate to the monitor refresh rate to prevent screen tearing. Disable to benchmark uncapped FPS.");
		}

		void DrawRenderTab(Scene* scene)
		{
			if (!scene)
			{
				ImGui::TextDisabled("No active scene loaded.");
				return;
			}

			ImGui::PushItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x * 0.48f));

			if (auto render3DSys = scene->GetSystem<Render3DSystem>())
			{
				if (ImGui::CollapsingHeader("3D Pipeline", ImGuiTreeNodeFlags_DefaultOpen))
				{
					bool culling = render3DSys->IsFrustumCullingEnabled();
					if (ImGui::Checkbox("Frustum Culling", &culling))
						render3DSys->SetFrustumCullingEnabled(culling);
					HelpMarker("Skips submitting 3D submeshes whose bounding boxes lie outside the active camera frustum.");

					bool instancing = render3DSys->IsInstancingEnabled();
					if (ImGui::Checkbox("GPU Instancing", &instancing))
						render3DSys->SetInstancingEnabled(instancing);
					HelpMarker("Batches identical submeshes and materials into single instanced draw calls to reduce CPU overhead.");

					bool depthPrepass = render3DSys->IsDepthPrepassEnabled();
					if (ImGui::Checkbox("Depth Pre-Pass (Z-Prepass)", &depthPrepass))
						render3DSys->SetDepthPrepassEnabled(depthPrepass);
					HelpMarker("Renders opaque geometry depth first so the PBR color pass skips occluded pixels (reduces overdraw).");

					if (auto anim3DSys = scene->GetSystem<Animation3DSystem>())
					{
						bool animLOD = anim3DSys->IsLODEnabled();
						if (ImGui::Checkbox("Animation 3D LOD & Culling", &animLOD))
							anim3DSys->SetLODEnabled(animLOD);
						HelpMarker("Reduces skeletal bone update rate with distance and skips bone evaluation for far off-screen skeletons while keeping timers running.");
					}

					float spotShadowDist = render3DSys->GetSpotShadowMaxDistance();
					if (ImGui::SliderFloat("Spot Shadow Distance", &spotShadowDist, 5.0f, 150.0f, "%.1f m"))
						render3DSys->SetSpotShadowMaxDistance(spotShadowDist);
					DrawTooltip("Maximum distance from the active camera at which shadow-casting spotlights render shadow maps.");

					float spotShadowFade = render3DSys->GetSpotShadowFadeStart();
					if (ImGui::SliderFloat("Spot Shadow Fade Start", &spotShadowFade, 0.10f, 0.95f, "%.2f"))
						render3DSys->SetSpotShadowFadeStart(spotShadowFade);
					DrawTooltip("Fraction of Spot Shadow Distance where spotlight shadows begin fading out smoothly.");

					float pointShadowDist = render3DSys->GetPointShadowMaxDistance();
					if (ImGui::SliderFloat("Point Shadow Distance", &pointShadowDist, 5.0f, 150.0f, "%.1f m"))
						render3DSys->SetPointShadowMaxDistance(pointShadowDist);
					DrawTooltip("Maximum distance from the active camera at which shadow-casting point lights render cubemap shadows.");

					float pointShadowFade = render3DSys->GetPointShadowFadeStart();
					if (ImGui::SliderFloat("Point Shadow Fade Start", &pointShadowFade, 0.10f, 0.95f, "%.2f"))
						render3DSys->SetPointShadowFadeStart(pointShadowFade);
					DrawTooltip("Fraction of Point Shadow Distance where point light shadows begin fading out smoothly.");
				}
			}

			if (auto sceneRenderer = scene->GetSceneRenderer())
			{
				if (ImGui::CollapsingHeader("3D Environment & IBL"))
				{
					auto& env = sceneRenderer->GetEnvironmentSettings();
					ImGui::ColorEdit3("Ambient Color", glm::value_ptr(env.AmbientColor));
					DrawTooltip("Base fallback ambient light tint applied to 3D PBR surfaces.");

					ImGui::SliderFloat("Ambient Intensity", &env.AmbientIntensity, 0.0f, 3.0f);
					DrawTooltip("Intensity of the fallback ambient light term.");

					const char* skyModes[] = { "None", "Procedural", "Equirectangular HDR" };
					int currentSky = (int)env.SkyMode;
					if (ImGui::Combo("Skybox Mode", &currentSky, skyModes, 3))
						env.SkyMode = (SkyboxMode)currentSky;
					DrawTooltip("Selects how the 3D background sky and environment lighting (IBL) are generated.");

					if (env.SkyMode != SkyboxMode::None)
					{
						ImGui::SliderFloat("IBL Intensity", &env.IBLIntensity, 0.0f, 3.0f);
						HelpMarker("Strength of Image-Based Lighting (diffuse irradiance + specular reflections) baked from the active skybox.");

						ImGui::TextDisabled("IBL Status: %s", sceneRenderer->HasActiveIBL() ? "Active" : "Pending / Inactive");
					}

					if (env.SkyMode == SkyboxMode::Procedural)
					{
						ImGui::ColorEdit3("Zenith Color", glm::value_ptr(env.SkyZenithColor));
						DrawTooltip("Top color of the procedural sky gradient.");
						ImGui::ColorEdit3("Horizon Color", glm::value_ptr(env.SkyHorizonColor));
						DrawTooltip("Horizon color where sky and ground meet.");
						ImGui::ColorEdit3("Ground Color", glm::value_ptr(env.SkyGroundColor));
						DrawTooltip("Lower hemisphere color below the horizon.");
						ImGui::SliderFloat("Sky Exposure", &env.SkyExposure, 0.1f, 5.0f);
						DrawTooltip("Brightness multiplier applied to the skybox.");
					}
					else if (env.SkyMode == SkyboxMode::EquirectangularHDR)
					{
						std::string hdrLabel = "Drop .hdr Here";
						if (env.SkyboxHDRHandle != 0)
						{
							auto p = AssetRegistry::GetFilepath(env.SkyboxHDRHandle);
							hdrLabel = p.empty() ? std::to_string((uint64_t)env.SkyboxHDRHandle) : p.filename().string();
						}

						ImGui::Button(hdrLabel.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
						DrawTooltip("Drag and drop an equirectangular .hdr texture from the Content Browser.");
						if (ImGui::BeginDragDropTarget())
						{
							if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
							{
								const char* path = (const char*)payload->Data;
								std::filesystem::path relPath(path);
								std::string ext = relPath.extension().string();
								std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
								if (ext == ".hdr")
								{
									std::filesystem::path absPath = Project::GetAssetFileSystemPath(relPath);
									UUID uuid = AssetRegistry::GetUUID(absPath);
									if (uuid == 0)
									{
										uuid = UUID();
										AssetRegistry::RegisterAsset(uuid, absPath);
									}
									env.SkyboxHDRHandle = uuid;
									env.SkyboxHDRTexture = Texture2D::CreateHDR(absPath.string());
								}
							}
							ImGui::EndDragDropTarget();
						}

						if (env.SkyboxHDRHandle != 0 && ImGui::Button("Clear HDR"))
						{
							env.SkyboxHDRHandle = 0;
							env.SkyboxHDRTexture = nullptr;
						}

						ImGui::SliderFloat("Sky Exposure", &env.SkyExposure, 0.1f, 5.0f);
						DrawTooltip("Brightness multiplier applied to the HDR environment map.");
					}
				}

				auto& pp = sceneRenderer->GetPostProcessSettings();

				std::string bloomHeader = std::string("Bloom [") + (pp.BloomEnabled ? "ON" : "OFF") + "]###BloomHeader";
				if (ImGui::CollapsingHeader(bloomHeader.c_str()))
				{
					ImGui::Checkbox("Enable Bloom", &pp.BloomEnabled);
					DrawTooltip("Adds a soft glow halo around bright HDR pixels exceeding the threshold.");

					if (pp.BloomEnabled)
					{
						const char* bloomResLabels[] = { "Full (1x)", "Half (1/2)", "Quarter (1/4)" };
						int resIdx = (pp.BloomDownsample == 4) ? 2 : ((pp.BloomDownsample == 1) ? 0 : 1);
						if (ImGui::Combo("Bloom Resolution", &resIdx, bloomResLabels, 3))
							pp.BloomDownsample = (resIdx == 2) ? 4 : ((resIdx == 0) ? 1 : 2);
						HelpMarker("Resolution used by the Bloom blur passes. Half or Quarter saves significant GPU time at high resolutions with minimal visual difference.");

						ImGui::SliderInt("Bloom Iterations", &pp.BloomIterations, 1, 30);
						DrawTooltip("Number of downsample/blur passes. Higher values create a wider glow at higher GPU cost.");
						ImGui::SliderFloat("Bloom Intensity", &pp.BloomIntensity, 0.0f, 10.0f);
						DrawTooltip("Final blend strength of the bloom effect.");
						ImGui::SliderFloat("Bloom Threshold", &pp.BloomThreshold, 0.0f, 2.0f);
						DrawTooltip("Minimum HDR luminance required for a pixel to contribute to bloom.");
					}
				}

				const char* aaModes[] = { "None", "FXAA", "SMAA" };
				int currentAA = std::clamp((int)pp.AAMode, 0, 2);
				std::string aaHeader = std::string("Anti-Aliasing [") + aaModes[currentAA] + "]###AAHeader";
				if (ImGui::CollapsingHeader(aaHeader.c_str()))
				{
					if (ImGui::Combo("Anti-Aliasing", &currentAA, aaModes, 3))
						pp.AAMode = (AntiAliasingMode)currentAA;
					HelpMarker("FXAA: fast single-pass smoothing. SMAA: sharper 3-pass morphological edge anti-aliasing.");

					if (pp.AAMode != AntiAliasingMode::None)
					{
						ImGui::SliderFloat("AA Edge Threshold", &pp.AAEdgeThreshold, 0.02f, 0.25f, "%.3f");
						DrawTooltip("Lower values detect more subtle edges; higher values keep sharper detail and skip low-contrast areas.");
						ImGui::SliderFloat("AA Subpixel Blend", &pp.AASubpixelBlend, 0.0f, 1.0f, "%.2f");
						DrawTooltip("Controls smoothing strength along detected jagged edges.");
					}
				}

				std::string volHeader = std::string("Volumetric Lighting [") + (pp.VolumetricEnabled ? "ON" : "OFF") + "]###VolumetricHeader";
				if (ImGui::CollapsingHeader(volHeader.c_str()))
				{
					ImGui::Checkbox("Enable Volumetric Lights", &pp.VolumetricEnabled);
					HelpMarker("Renders half-resolution volumetric light beams for SpotLights and DirectionalLight using shadow maps and depth-aware bilateral blur.");

					if (pp.VolumetricEnabled)
					{
						ImGui::SliderFloat("Volumetric Intensity", &pp.VolumetricIntensity, 0.0f, 3.0f, "%.2f");
						DrawTooltip("Global brightness multiplier for volumetric light beams.");
						ImGui::SliderFloat("Scattering (Anisotropy)", &pp.VolumetricScattering, -0.8f, 0.9f, "%.2f");
						DrawTooltip("Henyey-Greenstein phase anisotropy. Higher positive values make beams glow brighter when looking toward the light.");
						ImGui::SliderFloat("Volumetric Max Distance", &pp.VolumetricMaxDistance, 5.0f, 150.0f, "%.1f m");
						DrawTooltip("Maximum raymarch distance from the camera for volumetric light scattering.");
						ImGui::SliderInt("Raymarch Steps", &pp.VolumetricSteps, 8, 48);
						DrawTooltip("Number of raymarching samples per ray. Higher values reduce noise at higher GPU cost.");
					}
				}

				std::string ssaoHeader = std::string("SSAO [") + (pp.SSAOEnabled ? "ON" : "OFF") + "]###SSAOHeader";
				if (ImGui::CollapsingHeader(ssaoHeader.c_str()))
				{
					ImGui::Checkbox("Enable SSAO", &pp.SSAOEnabled);
					HelpMarker("Adds soft contact shadows in corners, crevices, and object bases. Automatically ensures Depth Pre-Pass runs when enabled.");

					if (pp.SSAOEnabled)
					{
						ImGui::SliderFloat("SSAO Radius", &pp.SSAORadius, 0.1f, 2.5f, "%.2f m");
						DrawTooltip("World-space sampling hemisphere radius for ambient occlusion.");
						ImGui::SliderFloat("SSAO Bias", &pp.SSAOBias, 0.001f, 0.1f, "%.3f");
						DrawTooltip("Depth bias to avoid self-occlusion banding on flat surfaces.");
						ImGui::SliderFloat("SSAO Strength", &pp.SSAOStrength, 0.1f, 3.0f, "%.2f");
						DrawTooltip("Contrast exponent applied to the occlusion factor.");
						ImGui::SliderFloat("Direct Light AO", &pp.SSAODirectInfluence, 0.0f, 1.0f, "%.2f");
						DrawTooltip("How much SSAO also darkens direct Point/Spot lights (helpful in dark interiors with low ambient light).");
						ImGui::SliderInt("SSAO Samples", &pp.SSAOSamples, 8, 32);
						DrawTooltip("Number of hemisphere samples per pixel.");
					}
				}

				std::string contactHeader = std::string("Contact Shadows [") + (pp.ContactShadowsEnabled ? "ON" : "OFF") + "]###ContactShadowsHeader";
				if (ImGui::CollapsingHeader(contactHeader.c_str()))
				{
					ImGui::Checkbox("Enable Contact Shadows", &pp.ContactShadowsEnabled);
					HelpMarker("Short screen-space shadows toward shadow-casting lights to fix small contact gaps. Automatically ensures Depth Pre-Pass runs when enabled.");

					if (pp.ContactShadowsEnabled)
					{
						ImGui::SliderFloat("Contact Shadow Length", &pp.ContactShadowLength, 0.1f, 1.0f, "%.2f m");
						DrawTooltip("World-space raymarch length toward each light.");
						ImGui::SliderFloat("Contact Shadow Thickness", &pp.ContactShadowBias, 0.01f, 0.25f, "%.3f m");
						DrawTooltip("Depth thickness threshold for occluders; higher values bridge gaps between steps.");
						ImGui::SliderFloat("Contact Shadow Intensity", &pp.ContactShadowIntensity, 0.0f, 1.0f, "%.2f");
						DrawTooltip("Darkening strength of screen-space contact shadows.");
						ImGui::SliderInt("Contact Shadow Steps", &pp.ContactShadowSteps, 4, 24);
						DrawTooltip("Raymarch steps per shadow-casting light.");
					}
				}
			}

			if (auto render2DSys = scene->GetSystem<Render2DSystem>())
			{
				bool lighting = render2DSys->IsLightingEnabled();
				std::string light2DHeader = std::string("2D Lighting & Shadows [") + (lighting ? "ON" : "OFF") + "]###Lighting2DHeader";
				if (ImGui::CollapsingHeader(light2DHeader.c_str()))
				{
					if (ImGui::Checkbox("Enable 2D Lighting", &lighting))
						render2DSys->SetLightingEnabled(lighting);
					DrawTooltip("Enables dynamic 2D lightmap composition over 2D sprites and tilemaps.");

					if (lighting)
					{
						bool shadows = render2DSys->IsShadowsEnabled();
						if (ImGui::Checkbox("Enable 2D Shadows", &shadows))
							render2DSys->SetShadowsEnabled(shadows);
						DrawTooltip("Projects 2D shadows from 2D shadow caster entities onto the 2D lightmap.");

						if (shadows)
						{
							int blurIters = render2DSys->GetShadowBlurIterations();
							if (ImGui::SliderInt("2D Shadow Blur", &blurIters, 0, 20))
								render2DSys->SetShadowBlurIterations(blurIters);
							DrawTooltip("Number of blur iterations applied to soften 2D lightmap shadow edges.");
						}
					}
				}
			}

			ImGui::PopItemWidth();
		}

		void DrawDebugTab(Scene* scene, bool& showColliders, bool& showFlockingGrid)
		{
			auto debugSys = scene ? scene->GetSystem<DebugSystem>() : nullptr;

			ImGui::SeparatorText("Viewport Overlays");
			if (debugSys)
			{
				bool debugOverlay = debugSys->GetShowStats();
				if (ImGui::Checkbox("Show Debug Overlay", &debugOverlay))
					debugSys->SetShowStats(debugOverlay);
				DrawTooltip("Displays live FPS and basic 2D/scene counters directly inside the viewport.");
			}

			ImGui::Checkbox("Show Physics Colliders", &showColliders);
			DrawTooltip("Draws wireframe debug shapes for active 2D/3D physics colliders and character controllers.");

			if (debugSys)
			{
				bool show3DBounds = debugSys->GetShow3DBounds();
				if (ImGui::Checkbox("Show 3D AABB Bounds", &show3DBounds))
					debugSys->SetShow3DBounds(show3DBounds);
				DrawTooltip("Draws world-space Axis-Aligned Bounding Boxes used for 3D frustum culling.");

				bool showEditorGizmos = debugSys->GetShowEditorGizmos();
				if (ImGui::Checkbox("Show Light & Camera Gizmos", &showEditorGizmos))
					debugSys->SetShowEditorGizmos(showEditorGizmos);
				DrawTooltip("Draws clickable light and camera gizmo icons inside the Edit viewport.");
			}

			ImGui::Spacing();
			ImGui::SeparatorText("AI & Navigation (2D)");
			ImGui::Checkbox("Show Flocking Grid", &showFlockingGrid);
			DrawTooltip("Visualizes the spatial partition grid used by 2D flocking behaviors.");

			if (debugSys)
			{
				bool showNav = debugSys->GetShowNavGrid();
				if (ImGui::Checkbox("Show Nav Grid", &showNav))
					debugSys->SetShowNavGrid(showNav);
				DrawTooltip("Visualizes walkable and blocked cells of the 2D navigation grid.");
			}

			if (scene)
			{
				if (auto pathfindingSystem = scene->GetSystem<PathfindingSystem>())
				{
					float interval = pathfindingSystem->GetFlowFieldUpdateInterval();
					if (ImGui::SliderFloat("FlowField Interval", &interval, 0.01f, 1.0f, "%.2f s"))
						pathfindingSystem->SetFlowFieldUpdateInterval(interval);
					DrawTooltip("Time interval between recalculations of the 2D pathfinding flow field.");
				}
			}

			ImGui::Spacing();
			ImGui::SeparatorText("AI & Navigation (3D NavMesh)");
			if (debugSys)
			{
				bool showNav3D = debugSys->GetShowNavMesh3D();
				if (ImGui::Checkbox("Show NavMesh 3D", &showNav3D))
					debugSys->SetShowNavMesh3D(showNav3D);
				DrawTooltip("Visualizes baked 3D Recast/Detour walkable polygons and boundary edges.");
			}

			if (scene)
			{
				if (auto nav3DSys = scene->GetSystem<NavMesh3DSystem>())
				{
					auto& cfg = nav3DSys->GetSettings();
					ImGui::DragFloat("Agent Radius", &cfg.AgentRadius, 0.01f, 0.1f, 2.0f, "%.2f m");
					DrawTooltip("Minimum walkable clearance radius from walls and static obstacles.");
					ImGui::DragFloat("Agent Height", &cfg.AgentHeight, 0.05f, 0.5f, 4.0f, "%.2f m");
					DrawTooltip("Minimum ceiling clearance height required for walkable areas.");
					ImGui::SliderFloat("Max Slope", &cfg.MaxSlopeDeg, 5.0f, 80.0f, "%.1f deg");
					DrawTooltip("Maximum surface slope angle considered walkable.");
					ImGui::DragFloat("Max Climb", &cfg.MaxClimb, 0.01f, 0.05f, 1.5f, "%.2f m");
					DrawTooltip("Maximum step-up ledge height (stairs and curbs).");
					ImGui::DragFloat("Cell Size", &cfg.CellSize, 0.01f, 0.08f, 1.0f, "%.2f m");
					DrawTooltip("Horizontal voxel resolution. Smaller values capture tighter doorways at higher bake cost.");
					ImGui::DragFloat("Cell Height", &cfg.CellHeight, 0.01f, 0.05f, 0.5f, "%.2f m");
					DrawTooltip("Vertical voxel resolution for stairs and floor steps.");
					ImGui::Checkbox("Auto-Bake on Play", &cfg.AutoBakeOnPlay);
					DrawTooltip("Automatically bakes the NavMesh on Play/Dist start if not already baked.");

					if (ImGui::Button("Bake NavMesh"))
					{
						if (nav3DSys->Bake(scene) && debugSys)
							debugSys->SetShowNavMesh3D(true);
					}
					DrawTooltip("Generates the 3D navigation mesh from all static 3D physics colliders.");

					if (nav3DSys->IsBaked())
					{
						ImGui::SameLine();
						if (ImGui::Button("Clear NavMesh"))
							nav3DSys->Clear();

						ImGui::TextColored(ImVec4(0.35f, 0.90f, 0.55f, 1.0f),
							"Baked: %u polys, %u verts (%.1f ms)",
							nav3DSys->GetPolygonCount(),
							nav3DSys->GetVertexCount(),
							nav3DSys->GetLastBakeTimeMs());
					}
					else
					{
						ImGui::TextDisabled("Status: Not baked");
					}
				}
			}

			ImGui::Spacing();
			ImGui::SeparatorText("Profiling");
			static bool s_Profiling = false;
			if (ImGui::Button(s_Profiling ? "Stop Profiling" : "Start Profiling"))
			{
				if (s_Profiling)
					R2D_PROFILE_END_SESSION();
				else
					R2D_PROFILE_BEGIN_SESSION("Runtime", "Profiling_Result.json");
				s_Profiling = !s_Profiling;
			}
			DrawTooltip("Captures CPU instrumentation scopes to Profiling_Result.json for Chrome Tracing / Perfetto.");

			if (s_Profiling)
			{
				ImGui::SameLine();
				ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.35f, 1.0f), "Recording...");
			}
		}

		void DrawStatsTab(Scene* scene)
		{
			// 1. Performance
			ImGui::SeparatorText("Performance");
			if (BeginStatsTable("StatsPerformance"))
			{
				float fps = Application::Get().GetAverageFPS();
				ImVec4 fpsColor = ImVec4(0.35f, 0.90f, 0.45f, 1.0f);
				if (fps < 30.0f)
					fpsColor = ImVec4(0.95f, 0.35f, 0.35f, 1.0f);
				else if (fps < 55.0f)
					fpsColor = ImVec4(0.95f, 0.80f, 0.30f, 1.0f);

				char fpsBuf[32];
				std::snprintf(fpsBuf, sizeof(fpsBuf), "%.1f", fps);
				DrawStatRowText("Average FPS", fpsBuf, "Smoothed frames per second over recent frames.", &fpsColor);

				char msBuf[32];
				if (fps > 0.001f)
					std::snprintf(msBuf, sizeof(msBuf), "%.2f ms", 1000.0f / fps);
				else
					std::snprintf(msBuf, sizeof(msBuf), "-- ms");
				DrawStatRowText("Frame Time", msBuf, "Average total CPU/GPU frame time in milliseconds.");

				ImGui::EndTable();
			}

			// 2. Scene & ECS
			ImGui::Spacing();
			ImGui::SeparatorText("Scene & ECS");
			if (scene)
			{
				auto debugSys = scene->GetSystem<DebugSystem>();
				auto p3dSys = scene->GetSystem<Particle3DSystem>();

				if (BeginStatsTable("StatsSceneECS"))
				{
					if (debugSys)
					{
						auto debugStats = debugSys->GetStats(scene);
						DrawStatRowInt("Total Entities", debugStats.TotalEntities, "Total entities currently alive in the active scene registry.");
						DrawStatRowInt("Script Updates", debugStats.ScriptUpdates, "Entities with active C++ NativeScript components updated this frame.");
						DrawStatRowInt("Active 2D Particles", debugStats.ActiveParticles, "Live CPU-simulated 2D particles currently active.");
					}
					if (p3dSys)
					{
						DrawStatRowU32("Active 3D Emitters", p3dSys->GetActiveEmitterCount(), "Active GPU-simulated 3D particle emitters currently running or fading out.");
					}
					if (auto anim3DSys = scene->GetSystem<Animation3DSystem>())
					{
						char animBuf[48];
						std::snprintf(animBuf, sizeof(animBuf), "%u eval / %u skipped",
							anim3DSys->GetEvaluatedCount(),
							anim3DSys->GetSkippedCount());
						DrawStatRowText("3D Animations", animBuf, "Skeletal animators evaluated vs LOD-throttled or frustum-culled this frame.");
					}
					ImGui::EndTable();
				}
			}
			else
			{
				ImGui::TextDisabled("No active scene loaded.");
			}

			// 3. 2D Renderer
			ImGui::Spacing();
			ImGui::SeparatorText("2D Renderer");
			auto stats2D = Renderer2D::GetStats();
			if (BeginStatsTable("StatsRenderer2D"))
			{
				DrawStatRowU32("Draw Calls", stats2D.DrawCalls, "Total 2D batches submitted (sprites, UI quads, lines, text).");
				DrawStatRowU32("Quads", stats2D.QuadCount, "Total 2D quads rendered this frame.");
				DrawStatRowU32("Vertices", stats2D.GetTotalVertexCount(), "Total 2D vertices submitted across all 2D batches.");
				DrawStatRowU32("Indices", stats2D.GetTotalIndexCount(), "Total 2D indices submitted across all 2D batches.");
				ImGui::EndTable();
			}

			if (ImGui::TreeNode("Flush Reasons"))
			{
				static const char* reasons[] = {
					"Scene End",
					"Vertex/Index Limit",
					"Texture Limit",
					"Primitive Change",
					"UI ZIndex Change",
					"Shader Change"
				};
				for (int i = 0; i < (int)Renderer2D::FlushReason::Count; i++)
				{
					if (stats2D.FlushReasons[i] > 0)
						ImGui::BulletText("%s: %u", reasons[i], stats2D.FlushReasons[i]);
					else
						ImGui::TextDisabled("  %s: 0", reasons[i]);
				}
				ImGui::TreePop();
			}
			HelpMarker("Explains why Renderer2D had to flush a batch to the GPU this frame (e.g. texture slots full or shader/Z-index change).");

			// 4. 3D Renderer
			ImGui::Spacing();
			ImGui::SeparatorText("3D Renderer");
			auto stats3D = Renderer3D::GetStats();
			if (BeginStatsTable("StatsRenderer3D"))
			{
				DrawStatRowU32("Color Draw Calls", stats3D.DrawCalls, "Draw calls emitted during the 3D PBR color pass (single + instanced batches).");
				DrawStatRowU32("Instanced Batches", stats3D.InstancedDrawCalls, "Color pass draw calls batched using GPU instancing.");
				DrawStatRowU32("Submeshes Drawn", stats3D.MeshCount, "Visible 3D submesh instances rendered after frustum culling.");
				DrawStatRowU32("Vertices", stats3D.VertexCount, "Total vertices processed in the 3D PBR color pass.");
				DrawStatRowU32("Indices", stats3D.IndexCount, "Total indices processed in the 3D PBR color pass.");
				DrawStatRowU32("Frustum Culled", stats3D.CulledCount, "3D submeshes skipped because their bounding box was outside the camera frustum.");
				DrawStatRowU32("Depth Pre-Pass Calls", stats3D.DepthPrepassDrawCalls, "Draw calls submitted during the opaque Z-prepass.");
				DrawStatRowU32("Shadow Pass Calls", stats3D.ShadowDrawCalls, "Draw calls submitted across directional CSM cascades and spotlight shadow maps.");
				DrawStatRowU32("Shadow Culled", stats3D.ShadowCulledCount, "Shadow-caster submeshes skipped by shadow frustum culling.");
				ImGui::EndTable();
			}

			// 5. 3D Lights
			ImGui::Spacing();
			ImGui::SeparatorText("3D Lights (Clustered Forward+)");
			if (BeginStatsTable("StatsLights3D"))
			{
				char dirBuf[48];
				std::snprintf(dirBuf, sizeof(dirBuf), "%u (%s)",
					stats3D.DirectionalLightCount,
					stats3D.HasDirectionalShadow ? "CSM Shadows" : "No Shadows");
				DrawStatRowText("Directional Lights", dirBuf, "Active directional sun lights in scene (only the first enabled one casts 4-cascade CSM shadows).");

				char spotBuf[48];
				std::snprintf(spotBuf, sizeof(spotBuf), "%u (%u / %u shadows)",
					stats3D.SpotLightCount,
					stats3D.SpotShadowCount,
					MAX_SPOT_SHADOWS);
				DrawStatRowText("Spot Lights", spotBuf, "Active 3D spotlights in the clustered light grid and closest frustum-visible shadow maps (up to MAX_SPOT_SHADOWS).");

				char pointBuf[48];
				std::snprintf(pointBuf, sizeof(pointBuf), "%u (%u / %u shadows)",
					stats3D.PointLightCount,
					stats3D.PointShadowCount,
					MAX_POINT_SHADOWS);
				DrawStatRowText("Point Lights", pointBuf, "Active 3D point lights in the clustered light grid and closest frustum-visible cubemap shadows (up to MAX_POINT_SHADOWS).");

				uint32_t clusteredUsed = stats3D.PointLightCount + stats3D.SpotLightCount;
				char clusterBuf[48];
				std::snprintf(clusterBuf, sizeof(clusterBuf), "%u / %u", clusteredUsed, MAX_CLUSTER_POINT_LIGHTS);
				DrawStatRowText("Clustered Budget", clusterBuf, "Combined point + spot lights uploaded against MAX_CLUSTER_POINT_LIGHTS.");

				ImGui::EndTable();
			}
		}

	}

	void SettingsPanel::OnImGuiRender(Ref<Scene> activeScene, EditorCamera& camera, ContentBrowserPanel& contentBrowser, int& gizmoType, int& gizmoMode, bool& showColliders, bool& showFlockingGrid)
	{
		ImGui::Begin("Settings");

		if (ImGui::BeginTabBar("SettingsTabs"))
		{
			if (ImGui::BeginTabItem("Editor"))
			{
				DrawEditorTab(camera, contentBrowser, gizmoType, gizmoMode);
				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("Render"))
			{
				DrawRenderTab(activeScene.get());
				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("Debug"))
			{
				DrawDebugTab(activeScene.get(), showColliders, showFlockingGrid);
				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("Stats"))
			{
				DrawStatsTab(activeScene.get());
				ImGui::EndTabItem();
			}

			ImGui::EndTabBar();
		}

		ImGui::End();
	}
}