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
#include "Runic2D/Systems/AI/PathfindingSystem.h"

#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/AssetRegistry.h"

#include <imgui/imgui.h>
#include "ImGuizmo.h"
#include <glm/gtc/type_ptr.hpp>

namespace Runic2D {

	void SettingsPanel::OnImGuiRender(Ref<Scene> activeScene, EditorCamera& camera, ContentBrowserPanel& contentBrowser, int& gizmoType, int& gizmoMode, bool& showColliders, bool& showFlockingGrid)
	{
		ImGui::Begin("Settings");

		// --- GIZMOS ---
		if (ImGui::CollapsingHeader("Gizmo", ImGuiTreeNodeFlags_CollapsingHeader)) {
			ImGui::Text("Type");
			if (ImGui::RadioButton("Translate", gizmoType == ImGuizmo::TRANSLATE)) gizmoType = ImGuizmo::TRANSLATE;
			ImGui::SameLine();
			if (ImGui::RadioButton("Rotate", gizmoType == ImGuizmo::ROTATE)) gizmoType = ImGuizmo::ROTATE;
			ImGui::SameLine();
			if (ImGui::RadioButton("Scale", gizmoType == ImGuizmo::SCALE)) gizmoType = ImGuizmo::SCALE;

			ImGui::Separator();
			ImGui::Text("Mode");
			if (ImGui::RadioButton("Local", gizmoMode == ImGuizmo::LOCAL)) gizmoMode = ImGuizmo::LOCAL;
			ImGui::SameLine();
			if (ImGui::RadioButton("World", gizmoMode == ImGuizmo::WORLD)) gizmoMode = ImGuizmo::WORLD;
		}

		// --- EDITOR CAMERA ---
        if (ImGui::CollapsingHeader("Editor Camera", ImGuiTreeNodeFlags_CollapsingHeader))
        {
            EditorCamera::ProjectionType currentProjection = camera.GetProjectionType();

            if (ImGui::RadioButton("Perspective", currentProjection == EditorCamera::ProjectionType::Perspective))
            {
                camera.SetProjectionType(EditorCamera::ProjectionType::Perspective);
				camera.SetRotationLocked(false);
            }

            ImGui::SameLine();

            if (ImGui::RadioButton("Orthographic", currentProjection == EditorCamera::ProjectionType::Orthographic))
            {
                camera.SetProjectionType(EditorCamera::ProjectionType::Orthographic);
                camera.SetRotationLocked(true);
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            bool isLocked = camera.IsRotationLocked();
            if (ImGui::Checkbox("Lock Rotation", &isLocked))
                camera.SetRotationLocked(isLocked);

            if (camera.GetProjectionType() == EditorCamera::ProjectionType::Perspective)
            {
                float fov = camera.GetFOV();
                if (ImGui::DragFloat("Vertical FOV", &fov, 1.0f, 1.0f, 179.0f))
                    camera.SetFOV(fov);

                float nearClip = camera.GetNearClip();
                if (ImGui::DragFloat("Near Clip", &nearClip, 0.1f, 0.001f, 10000.0f))
                    camera.SetNearClip(nearClip);

                float farClip = camera.GetFarClip();
                if (ImGui::DragFloat("Far Clip", &farClip, 10.0f, nearClip, 100000.0f))
                    camera.SetFarClip(farClip);
            }
            else
            {
                float orthoSize = camera.GetOrthographicSize();
                if (ImGui::DragFloat("Size (Zoom)", &orthoSize, 0.1f, 0.1f, 1000.0f))
                    camera.SetOrthographicSize(orthoSize);

                float orthoNear = camera.GetOrthographicNearClip();
                if (ImGui::DragFloat("Near Clip", &orthoNear, 0.1f, -100.0f, 100.0f))
                    camera.SetOrthographicNearClip(orthoNear);

                float orthoFar = camera.GetOrthographicFarClip();
                if (ImGui::DragFloat("Far Clip", &orthoFar, 0.1f, orthoNear, 10000.0f))
                    camera.SetOrthographicFarClip(orthoFar);

                ImGui::TextDisabled("(In Ortho mode, 'Size' controls the Zoom level)");
            }
        }

		// --- CONTENT BROWSER SETTINGS (NOU) ---
		if (ImGui::CollapsingHeader("Content Browser", ImGuiTreeNodeFlags_CollapsingHeader))
		{
			ImGui::SliderFloat("Thumbnail Size", &contentBrowser.GetThumbnailSize(), 16, 512);
			ImGui::SliderFloat("Padding", &contentBrowser.GetPadding(), 0, 32);
		}

		// --- STATS ---
		if (ImGui::CollapsingHeader("Stats", ImGuiTreeNodeFlags_CollapsingHeader)) {
			auto stats = Renderer2D::GetStats();
			ImGui::Text("Draw Calls: %d", stats.DrawCalls);
			ImGui::Text("Quads: %d", stats.QuadCount);
			ImGui::Text("Vertices: %d", stats.GetTotalVertexCount());
			ImGui::Text("Indices: %d", stats.GetTotalIndexCount());
			ImGui::Text("FPS: %.1f", Application::Get().GetAverageFPS());

			ImGui::Separator();
			auto stats3D = Renderer3D::GetStats();
			ImGui::Text("3D Draw Calls: %d", stats3D.DrawCalls);
			ImGui::Text("3D Meshes: %d", stats3D.MeshCount);
			ImGui::Text("3D Vertices: %d", stats3D.VertexCount);
			ImGui::Text("3D Indices: %d", stats3D.IndexCount);
			ImGui::Text("3D Culled: %d", stats3D.CulledCount);
			ImGui::Text("3D Shadow Culled: %d", stats3D.ShadowCulledCount);
			ImGui::Text("3D Point Lights: %d", stats3D.PointLightCount);

			ImGui::Separator();
			ImGui::Text("Flush Reasons:");
			static const char* reasons[] = { "Scene End", "Vertex/Index Limit", "Texture Limit", "Primitive Change", "UI ZIndex Change", "Shader Change" };
			for (int i = 0; i < (int)Renderer2D::FlushReason::Count; i++)
			{
				if (stats.FlushReasons[i] > 0)
					ImGui::BulletText("%s: %d", reasons[i], stats.FlushReasons[i]);
				else
					ImGui::TextDisabled("  %s: 0", reasons[i]);
			}

			ImGui::Separator();
			ImGui::Text("Scene Stats:");
			auto debugSys = activeScene->GetSystem<DebugSystem>();
			if (debugSys)
			{
				auto stats = debugSys->GetStats(activeScene.get());
				ImGui::BulletText("Total Entities: %d", stats.TotalEntities);
				ImGui::BulletText("Script Updates: %d", stats.ScriptUpdates);
				ImGui::BulletText("Active 2D Particles: %d", stats.ActiveParticles);
				if (auto p3dSys = activeScene->GetSystem<Particle3DSystem>())
					ImGui::BulletText("3D Particle Emitters: %d", p3dSys->GetActiveEmitterCount());
			}

			ImGui::Separator();
			bool debugOverlay = debugSys->GetShowStats();
			if (ImGui::Checkbox("Show Debug Overlay", &debugOverlay))
				debugSys->SetShowStats(debugOverlay);

			ImGui::Separator();
			ImGui::Text("Toggle Threading Systems:");
			bool jobEnabled = JobSystem::IsEnabled();
			if (ImGui::Checkbox("Enable Multithreading (JobSystem)", &jobEnabled))
				JobSystem::SetEnabled(jobEnabled);
			bool bgEnabled = BackgroundTaskSystem::IsEnabled();
			if (ImGui::Checkbox("Enable Async Loading (Background)", &bgEnabled))
				BackgroundTaskSystem::SetEnabled(bgEnabled);
		}

        // --- Physics ---
        if (ImGui::CollapsingHeader("Physics", ImGuiTreeNodeFlags_CollapsingHeader))
        {
            ImGui::Checkbox("Show Physics Colliders", &showColliders);
		}

		// --- AI ---
		if (ImGui::CollapsingHeader("AI", ImGuiTreeNodeFlags_CollapsingHeader))
		{
			ImGui::Checkbox("Show Flocking Grid", &showFlockingGrid);

			auto debugSystem = activeScene->GetSystem<DebugSystem>();
			if (debugSystem) {
				bool showNav = debugSystem->GetShowNavGrid();
				if (ImGui::Checkbox("Show Nav Grid", &showNav)) {
					debugSystem->SetShowNavGrid(showNav);
				}
			}

			auto pathfindingSystem = activeScene->GetSystem<PathfindingSystem>();
			if (pathfindingSystem) {
				float interval = pathfindingSystem->GetFlowFieldUpdateInterval();
				if (ImGui::SliderFloat("FlowField Interval", &interval, 0.01f, 1.0f, "%.2f s")) {
					pathfindingSystem->SetFlowFieldUpdateInterval(interval);
				}
			}
		}

		// --- Render ---
		if (ImGui::CollapsingHeader("Render", ImGuiTreeNodeFlags_CollapsingHeader))
		{
			auto renderSystem = activeScene->GetSystem<Render2DSystem>();
			if (renderSystem) {
				bool lighting = renderSystem->IsLightingEnabled();
				if (ImGui::Checkbox("Enable Lighting", &lighting))
					renderSystem->SetLightingEnabled(lighting);

				if (lighting)
				{
					ImGui::Indent();

					bool shadows = renderSystem->IsShadowsEnabled();
					if (ImGui::Checkbox("Enable Shadows", &shadows))
						renderSystem->SetShadowsEnabled(shadows);

					if (shadows)
					{
						int blurIters = renderSystem->GetShadowBlurIterations();
						if (ImGui::SliderInt("Shadow Blur", &blurIters, 0, 20))
							renderSystem->SetShadowBlurIterations(blurIters);
					}

					ImGui::Unindent();
				}
			}

			ImGui::Separator();

			auto sceneRenderer = activeScene->GetSceneRenderer();
			if (sceneRenderer)
			{
				auto& pp = sceneRenderer->GetPostProcessSettings();
				ImGui::Checkbox("Enable Bloom", &pp.BloomEnabled);

				if (pp.BloomEnabled)
				{
					ImGui::Indent();
					ImGui::SliderInt("Bloom Iterations", &pp.BloomIterations, 1, 30);
					ImGui::SliderFloat("Bloom Intensity", &pp.BloomIntensity, 0.0f, 10.0f);
					ImGui::SliderFloat("Bloom Threshold", &pp.BloomThreshold, 0.0f, 2.0f);
					ImGui::Unindent();
				}

				ImGui::Separator();
				ImGui::Text("3D Environment");
				auto& env = sceneRenderer->GetEnvironmentSettings();
				ImGui::ColorEdit3("3D Ambient Color", glm::value_ptr(env.AmbientColor));
				ImGui::SliderFloat("3D Ambient Intensity", &env.AmbientIntensity, 0.0f, 3.0f);

				const char* skyModes[] = { "None", "Procedural", "Equirectangular HDR" };
				int currentSky = (int)env.SkyMode;
				if (ImGui::Combo("Skybox Mode", &currentSky, skyModes, 3))
					env.SkyMode = (SkyboxMode)currentSky;

				if (env.SkyMode != SkyboxMode::None)
					ImGui::SliderFloat("IBL Intensity", &env.IBLIntensity, 0.0f, 3.0f);

				if (env.SkyMode == SkyboxMode::Procedural)
				{
					ImGui::ColorEdit3("Zenith Color", glm::value_ptr(env.SkyZenithColor));
					ImGui::ColorEdit3("Horizon Color", glm::value_ptr(env.SkyHorizonColor));
					ImGui::ColorEdit3("Ground Color", glm::value_ptr(env.SkyGroundColor));
					ImGui::SliderFloat("Sky Exposure", &env.SkyExposure, 0.1f, 5.0f);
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
					if (ImGui::BeginDragDropTarget())
					{
						if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
						{
							const char* path = (const char*)payload->Data;
							std::filesystem::path relPath(path);
							std::string ext = relPath.extension().string();
							std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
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
				}

				ImGui::Separator();
				if (auto render3DSys = activeScene->GetSystem<Render3DSystem>())
				{
					bool culling = render3DSys->IsFrustumCullingEnabled();
					if (ImGui::Checkbox("Enable Frustum Culling", &culling))
						render3DSys->SetFrustumCullingEnabled(culling);

					bool instancing = render3DSys->IsInstancingEnabled();
					if (ImGui::Checkbox("Enable GPU Instancing", &instancing))
						render3DSys->SetInstancingEnabled(instancing);

					bool depthPrepass = render3DSys->IsDepthPrepassEnabled();
					if (ImGui::Checkbox("Enable Depth Pre-Pass", &depthPrepass))
						render3DSys->SetDepthPrepassEnabled(depthPrepass);
				}
				if (auto debugSys = activeScene->GetSystem<DebugSystem>())
				{
					bool show3DBounds = debugSys->GetShow3DBounds();
					if (ImGui::Checkbox("Show 3D AABB Bounds", &show3DBounds))
						debugSys->SetShow3DBounds(show3DBounds);
				}

			}
		}

		// --- Profiling ---
		if (ImGui::CollapsingHeader("Profiling", ImGuiTreeNodeFlags_CollapsingHeader))
		{
			static bool s_Profiling = false;
			if (ImGui::Button(s_Profiling ? "Aturar Profiling" : "Iniciar Profiling"))
			{
				if (s_Profiling)
					R2D_PROFILE_END_SESSION();
				else
					R2D_PROFILE_BEGIN_SESSION("Runtime", "Profiling_Result.json");
				s_Profiling = !s_Profiling;
			}
		}

		ImGui::End();
	}
}
