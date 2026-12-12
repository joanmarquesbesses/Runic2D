#include "R2Dpch.h"
#include "SceneViewportPanel.h"

#include "Runic2D/Core/App/Application.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Core/Input/Input.h"
#include "Runic2D/Math/Math.h" 
#include "Runic2D/Project/Project.h"
#include "Runic2D/Core/Input/InputManager.h"
#include "Runic2D/Scene/SceneSerializer.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Assets/AssetRegistry.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Renderer/3D/Mesh.h"

#include <imgui/imgui.h>
#include "ImGuizmo.h"
#include <glm/gtc/type_ptr.hpp>

namespace Runic2D {

	void SceneViewportPanel::OnImGuiRender(Ref<FrameBuffer> framebuffer, Ref<Scene> scene, EditorCamera& camera, Entity& selectedEntity, int& gizmoType, int& gizmoMode)
	{
		ImGuizmo::BeginFrame();
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{ 0, 0 });
		ImGuiWindowClass window_class;
		window_class.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_AutoHideTabBar;
		ImGui::SetNextWindowClass(&window_class);
		ImGui::Begin("Viewport");

		if (m_FocusNextFrame)
		{
			ImGui::SetWindowFocus();
			m_FocusNextFrame = false;
		}

		auto viewportMinRegion = ImGui::GetWindowContentRegionMin();
		auto viewportMaxRegion = ImGui::GetWindowContentRegionMax();
		auto viewportOffset = ImGui::GetWindowPos();
		m_ViewportBounds[0] = { viewportMinRegion.x + viewportOffset.x, viewportMinRegion.y + viewportOffset.y };
		m_ViewportBounds[1] = { viewportMaxRegion.x + viewportOffset.x, viewportMaxRegion.y + viewportOffset.y };

		m_ViewportFocused = ImGui::IsWindowFocused();
		m_ViewportHovered = ImGui::IsWindowHovered();

#ifndef R2D_DIST
		bool cursorLocked = (Input::GetCursorMode() == CursorMode::Locked);
		if (cursorLocked)
		{
			ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouse;
			if (!m_ViewportFocused)
			{
				ImGui::SetWindowFocus();
				m_ViewportFocused = true;
			}
		}
		else
		{
			ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
		}

		Application::Get().GetImGuiLayer()->SetBlockEvents(!m_ViewportFocused && !m_ViewportHovered);
		InputManager::SetViewportFocused(cursorLocked ? m_ViewportFocused : (m_ViewportFocused && m_ViewportHovered));
#endif

		ImVec2 viewportSize = ImGui::GetContentRegionAvail();
		m_ViewportSize = { viewportSize.x, viewportSize.y };

		uint32_t textureID = framebuffer->GetColorAttachmentRendererID();
		ImGui::Image((void*)(uintptr_t)textureID, ImVec2{ m_ViewportSize.x, m_ViewportSize.y }, ImVec2{ 0, 1 }, ImVec2{ 1, 0 });

		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
			{
				const char* path = (const char*)payload->Data;
				std::filesystem::path assetPath = Project::GetAssetFileSystemPath(path);

				if (assetPath.extension().string() == ".r2dscene" && m_OnSceneOpenCallback)
				{
					m_OnSceneOpenCallback(assetPath.string());
				}
				else if (assetPath.extension().string() == ".r2dprefab")
				{
					// Instanciem el Prefab a l'Escena actual!
					Entity instancedEntity = SceneSerializer::DeserializePrefabToScene(assetPath, scene.get());
					if (instancedEntity)
					{
						selectedEntity = instancedEntity; // Seleccionem la nova instància
					}
				}
				else
				{
					std::string ext = assetPath.extension().string();
					std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
					if (ext == ".obj" || ext == ".gltf" || ext == ".glb")
					{
						UUID uuid = AssetRegistry::GetUUID(assetPath);
						if (uuid == 0)
						{
							uuid = UUID();
							AssetRegistry::RegisterAsset(uuid, assetPath);
						}

						Entity newEntity = scene->CreateEntity(assetPath.stem().string());
						auto& mc = newEntity.AddComponent<MeshComponent>();
						mc.Type = MeshComponent::PrimitiveType::Model;
						mc.MeshHandle = uuid;
						mc.MeshAsset = ResourceManager::Get<Mesh>(uuid);
						selectedEntity = newEntity;
					}
				}
			}
			ImGui::EndDragDropTarget();
		}

		// Gizmos
		if (selectedEntity && gizmoType != -1 && !m_IsPlayMode)
		{
			bool isOrthographic = (camera.GetProjectionType() == EditorCamera::ProjectionType::Orthographic);
			ImGuizmo::SetOrthographic(isOrthographic);
			ImGuizmo::SetDrawlist();
			ImGuizmo::SetRect(m_ViewportBounds[0].x, m_ViewportBounds[0].y, m_ViewportBounds[1].x - m_ViewportBounds[0].x, m_ViewportBounds[1].y - m_ViewportBounds[0].y);

			const glm::mat4& cameraProjection = camera.GetProjection();
			glm::mat4 cameraView = camera.GetViewMatrix();

			auto& tc = selectedEntity.GetComponent<TransformComponent>();
			glm::mat4 transform = selectedEntity.GetWorldTransform();

			// Snapping
			bool snap = Input::IsKeyPressed(KeyCode::LeftControl);
			float snapValue = 0.5f; 
			if (gizmoType == ImGuizmo::OPERATION::ROTATE)
				snapValue = 45.0f;

			float snapValues[3] = { snapValue, snapValue, snapValue };

			ImGuizmo::Manipulate(glm::value_ptr(cameraView), glm::value_ptr(cameraProjection),
				(ImGuizmo::OPERATION)gizmoType, (ImGuizmo::MODE)gizmoMode, glm::value_ptr(transform),
				nullptr, snap ? snapValues : nullptr);

			if (ImGuizmo::IsUsing())
			{
				glm::mat4 localTransform = transform;

				if (selectedEntity.HasComponent<RelationshipComponent>())
				{
					auto& rc = selectedEntity.GetComponent<RelationshipComponent>();
					if (rc.Parent != entt::null)
					{
						Entity parent = { rc.Parent, scene.get() };
						glm::mat4 parentWorldTransform = parent.GetWorldTransform();

						if (glm::epsilonNotEqual(glm::determinant(parentWorldTransform), 0.0f, glm::epsilon<float>()))
						{
							localTransform = glm::inverse(parentWorldTransform) * transform;
						}
						else
						{
							ImGui::End();
							ImGui::PopStyleVar();
							return;
						}
					}
				}

				glm::vec3 translation, rotation, scale;
				Math::DecomposeTransform(localTransform, translation, rotation, scale);

				glm::vec3 deltaRotation = rotation - tc.GetRotation();
				tc.SetTranslation(translation);
				tc.SetRotation(tc.GetRotation() + deltaRotation);

				auto checkScale = [](float& s) {
					if (std::isnan(s)) s = 1.0f;
					else if (std::abs(s) < 0.001f) s = 0.001f;
					};

				if (std::abs(scale.x) < 0.001f) scale.x = 0.001f;
				if (std::abs(scale.y) < 0.001f) scale.y = 0.001f;
				if (std::abs(scale.z) < 0.001f) scale.z = 0.001f;

				tc.SetScale(scale);
				selectedEntity.InvalidateTransform();
			}
		}

		ImGui::End();
		ImGui::PopStyleVar();
	}
}

