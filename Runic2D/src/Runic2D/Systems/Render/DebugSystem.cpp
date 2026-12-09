#include "R2Dpch.h"
#include "DebugSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/ScriptingComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/UIComponents.h"

#include "Runic2D/Renderer/Renderer2D.h"
#include "Runic2D/Renderer/SceneRenderer.h"
#include "Runic2D/Systems/Render/Render2DSystem.h"
#include "Runic2D/Systems/Render/ParticleSystem.h"
#include "Runic2D/Systems/AI/FlockingSystem.h"
#include "Runic2D/Systems/AI/PathfindingSystem.h"

#include "Runic2D/Core/App/Application.h"

namespace Runic2D {

	DebugStats DebugSystem::GetStats(Scene* scene) const
	{
		DebugStats stats;
		stats.TotalEntities = (uint32_t)scene->GetSizeOfAllEntities();
		stats.ScriptUpdates = (uint32_t)scene->GetEntityRegistry().view<NativeScriptComponent>().size();

		if (auto particlesSystem = scene->GetSystem<ParticleSystem>()) {
			stats.ActiveParticles = (uint32_t)particlesSystem->GetActiveParticleCount();
		}
		return stats;
	}

	void DebugSystem::OnRender(Scene* scene)
	{
        if (m_ShowColliders)
        {
			if (m_UseCustomCamera) {
				Renderer2D::BeginScene(m_CustomViewProj);
			}
			else {
				Entity cam = scene->GetPrimaryCameraEntity();
				if (cam) {
					auto& camera = cam.GetComponent<CameraComponent>().Camera;
					auto& tc = cam.GetComponent<TransformComponent>();
					Renderer2D::BeginScene(camera, tc.GetTransform());
				}
			}

			auto& registry = scene->GetEntityRegistry();

			auto viewbc = registry.view<TransformComponent, BoxCollider2DComponent>();
			viewbc.each([&](auto entityID, auto& tc, auto& bc2d)
				{
					Entity e{ entityID, scene };

					glm::mat4 worldTransform = e.GetWorldTransform();

					glm::mat4 colliderTransform = worldTransform
						* glm::translate(glm::mat4(1.0f), glm::vec3(bc2d.Offset, 0.001f))
						* glm::scale(glm::mat4(1.0f), glm::vec3(bc2d.Size, 1.0f));
					Renderer2D::DrawRect(colliderTransform, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f));
				});

			auto viewcc = registry.view<TransformComponent, CircleCollider2DComponent>();
			viewcc.each([&](auto entityID, auto& tc, auto& cc2d)
				{
					Entity e{ entityID, scene };

					glm::mat4 worldTransform = e.GetWorldTransform();

					glm::mat4 colliderTransform = worldTransform
						* glm::translate(glm::mat4(1.0f), glm::vec3(cc2d.Offset, 0.001f))
						* glm::scale(glm::mat4(1.0f), glm::vec3(cc2d.Radius * 2.0f));
					Renderer2D::DrawCircle(colliderTransform, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f), 0.05f, 0.01f, (int)entityID);
				});

			auto viewpc = registry.view<TransformComponent, PolygonCollider2DComponent>();
			viewpc.each([&](auto entityID, auto& tc, auto& pc2d)
				{
					if (pc2d.Vertices.size() < 2) return; 
					Entity e{ entityID, scene };
					glm::mat4 worldTransform = e.GetWorldTransform();

					glm::mat4 colliderTransform = worldTransform
						* glm::translate(glm::mat4(1.0f), glm::vec3(pc2d.Offset, 0.001f));
					glm::vec4 greenColor = { 0.0f, 1.0f, 0.0f, 1.0f }; 
					for (size_t i = 0; i < pc2d.Vertices.size(); i++)
					{
						glm::vec3 p0 = colliderTransform * glm::vec4(pc2d.Vertices[i], 0.0f, 1.0f);
						glm::vec3 p1 = colliderTransform * glm::vec4(pc2d.Vertices[(i + 1) % pc2d.Vertices.size()], 0.0f, 1.0f);
						Renderer2D::DrawLine(p0, p1, greenColor);
					}
				});

			Renderer2D::EndScene();
        }

        if (m_ShowStats)
        {
			Renderer2D::SetRecordStats(false);

			auto sceneStats = GetStats(scene);
			auto renderStats = Renderer2D::GetStats();
			
			// Overlay virtual viewport (1080p height)
			float aspectRatio = static_cast<float>(scene->GetViewportWidth()) / static_cast<float>(scene->GetViewportHeight());
			float refHeight = 1080.0f;
			float refWidth = refHeight * aspectRatio;

			glm::mat4 projection = glm::ortho(0.0f, refWidth, 0.0f, refHeight, -1.0f, 1.0f);
			Renderer2D::BeginScene(projection);

			std::string debugStr = "FPS: " + std::to_string((int)Application::Get().GetAverageFPS()) + "\n";
			debugStr += "Renderer Stats:\n";
			debugStr += "  Draw Calls: " + std::to_string(renderStats.DrawCalls) + "\n";
			debugStr += "  Quads: " + std::to_string(renderStats.QuadCount) + "\n";

			if (auto renderSystem = scene->GetSystem<Render2DSystem>())
			{
				debugStr += "\nRender Settings:\n";
				debugStr += "  Lighting: " + std::string(renderSystem->IsLightingEnabled() ? "ON" : "OFF") + "\n";
				debugStr += "  Shadows:  " + std::string(renderSystem->IsShadowsEnabled() ? "ON" : "OFF") +
					" (" + std::to_string(renderSystem->GetShadowBlurIterations()) + " blur)\n";
			}
			if (auto sceneRenderer = scene->GetSceneRenderer())
			{
				const auto& pp = sceneRenderer->GetPostProcessSettings();
				debugStr += "  Bloom:    " + std::string(pp.BloomEnabled ? "ON" : "OFF") +
					" (" + std::to_string(pp.BloomIterations) + " iters)\n";
			}

			debugStr += "\nScene Stats:\n";
			debugStr += "  Entities: " + std::to_string(sceneStats.TotalEntities) + "\n";
			debugStr += "  Scripts: " + std::to_string(sceneStats.ScriptUpdates) + "\n";
			debugStr += "  Particles: " + std::to_string(sceneStats.ActiveParticles);

			float fontSize = 32.0f;
			glm::mat4 transform = glm::translate(glm::mat4(1.0f), { 20.0f, refHeight - 100.0f, 0.0f });
			transform = glm::scale(transform, { fontSize, fontSize, 1.0f });

			Renderer2D::DrawString(debugStr, Font::GetDefault(), transform, { 1.0f, 1.0f, 1.0f, 1.0f }, 0.0f, 0.0f, -1, 0);

			Renderer2D::EndScene();
			Renderer2D::SetRecordStats(true);
        }

		if (m_ShowCustomShadowCaster)
		{
			if (m_UseCustomCamera) {
				Renderer2D::BeginScene(m_CustomViewProj);
			}
			else {
				Entity cam = scene->GetPrimaryCameraEntity();
				if (cam) {
					auto& camera = cam.GetComponent<CameraComponent>().Camera;
					auto& tc = cam.GetComponent<TransformComponent>();
					Renderer2D::BeginScene(camera, tc.GetTransform());
				}
			}

			auto& registry = scene->GetEntityRegistry();

			auto viewShadow = registry.view<TransformComponent, ShadowCaster2DComponent>();
			viewShadow.each([&](auto entity, auto& tc, auto& caster)
				{
					if (caster.CustomShape.empty()) return;
					Entity e{ entity, scene };
					glm::mat4 worldTransform = e.GetWorldTransform();
					glm::vec4 magentaColor = { 1.0f, 0.0f, 1.0f, 1.0f };
					for (size_t i = 0; i < caster.CustomShape.size(); i++)
					{
						glm::vec3 p0 = worldTransform * glm::vec4(caster.CustomShape[i], 0.0f, 1.0f);
						glm::vec3 p1 = worldTransform * glm::vec4(caster.CustomShape[(i + 1) % caster.CustomShape.size()], 0.0f, 1.0f);
						Renderer2D::DrawLine(p0, p1, magentaColor);
					}
				});

			Renderer2D::EndScene();
		}

		if (s_ShowFlockingGrid)
		{
			if (m_UseCustomCamera) {
				Renderer2D::BeginScene(m_CustomViewProj);
			}
			else {
				Entity cam = scene->GetPrimaryCameraEntity();
				if (cam) {
					auto& camera = cam.GetComponent<CameraComponent>().Camera;
					auto& tc = cam.GetComponent<TransformComponent>();
					Renderer2D::BeginScene(camera, tc.GetTransform());
				}
			}

			auto flockingSystem = scene->GetSystem<FlockingSystem>();
			if (flockingSystem)
			{
				const auto& spatialHash = flockingSystem->GetSpatialHash();
				float cellSize = spatialHash.GetCellSize();
				for (const auto& [key, entities] : spatialHash.GetGrid())
				{
					if (entities.empty()) continue; 
					int cellX, cellY;
					spatialHash.GetCellCoordinates(key, cellX, cellY);

					glm::vec2 center = { (cellX * cellSize) + (cellSize * 0.5f),
										 (cellY * cellSize) + (cellSize * 0.5f) };

					glm::vec3 pos = { center.x, center.y, 0.5f };

					glm::mat4 transform = glm::translate(glm::mat4(1.0f), pos) * glm::scale(glm::mat4(1.0f), { cellSize, cellSize, 1.0f });
					Renderer2D::DrawRect(transform, glm::vec4(0.0f, 1.0f, 0.0f, 1.0f));
				}
			}

			Renderer2D::EndScene();
		}

		if (m_ShowNavGrid)
		{
			if (m_UseCustomCamera) {
				Renderer2D::BeginScene(m_CustomViewProj);
			}
			else {
				Entity cam = scene->GetPrimaryCameraEntity();
				if (cam) {
					auto& camera = cam.GetComponent<CameraComponent>().Camera;
					auto& tc = cam.GetComponent<TransformComponent>();
					Renderer2D::BeginScene(camera, tc.GetTransform());
				}
			}

			Ref<NavGrid> navGrid = nullptr;
			if (auto pfSystem = scene->GetSystem<PathfindingSystem>()) {
				navGrid = pfSystem->GetNavGrid();
			}

			if (navGrid)
			{
				float cellSize = navGrid->GetCellSize();
				int width = navGrid->GetWidth();
				int height = navGrid->GetHeight();
				
				glm::vec4 redColor = { 1.0f, 0.0f, 0.0f, 0.5f }; 

				for (int y = 0; y < height; y++)
				{
					for (int x = 0; x < width; x++)
					{
						if (!navGrid->IsWalkable(x, y))
						{
							glm::vec2 worldPos = navGrid->GetWorldPosition(x, y);
							glm::mat4 transform = glm::translate(glm::mat4(1.0f), glm::vec3(worldPos, 0.01f)) 
												* glm::scale(glm::mat4(1.0f), glm::vec3(cellSize * 0.9f, cellSize * 0.9f, 1.0f));
							Renderer2D::DrawRect(transform, redColor);
						}
					}
				}
			}

			Renderer2D::EndScene();
		}

		if (m_Show3DBounds)
		{
			if (m_UseCustomCamera) {
				Renderer2D::BeginScene(m_CustomViewProj);
			}
			else {
				Entity cam = scene->GetPrimaryCameraEntity();
				if (cam) {
					auto& camera = cam.GetComponent<CameraComponent>().Camera;
					auto& tc = cam.GetComponent<TransformComponent>();
					Renderer2D::BeginScene(camera, tc.GetTransform());
				}
			}

			auto drawWireAABB = [](const glm::mat4& modelMatrix, const AABB& localBounds, const glm::vec4& color)
				{
					if (!localBounds.IsValid()) return;

					glm::vec3 localCenter = (localBounds.Min + localBounds.Max) * 0.5f;
					glm::vec3 localExtents = (localBounds.Max - localBounds.Min) * 0.5f;
					glm::vec3 worldCenter = glm::vec3(modelMatrix * glm::vec4(localCenter, 1.0f));

					glm::vec3 right = glm::abs(glm::vec3(modelMatrix[0])) * localExtents.x;
					glm::vec3 up = glm::abs(glm::vec3(modelMatrix[1])) * localExtents.y;
					glm::vec3 forward = glm::abs(glm::vec3(modelMatrix[2])) * localExtents.z;
					glm::vec3 e = right + up + forward;

					glm::vec3 mn = worldCenter - e;
					glm::vec3 mx = worldCenter + e;

					glm::vec3 c[8] = {
						{ mn.x, mn.y, mn.z }, { mx.x, mn.y, mn.z },
						{ mx.x, mx.y, mn.z }, { mn.x, mx.y, mn.z },
						{ mn.x, mn.y, mx.z }, { mx.x, mn.y, mx.z },
						{ mx.x, mx.y, mx.z }, { mn.x, mx.y, mx.z }
					};

					Renderer2D::DrawLine(c[0], c[1], color); Renderer2D::DrawLine(c[1], c[2], color);
					Renderer2D::DrawLine(c[2], c[3], color); Renderer2D::DrawLine(c[3], c[0], color);

					Renderer2D::DrawLine(c[4], c[5], color); Renderer2D::DrawLine(c[5], c[6], color);
					Renderer2D::DrawLine(c[6], c[7], color); Renderer2D::DrawLine(c[7], c[4], color);

					Renderer2D::DrawLine(c[0], c[4], color); Renderer2D::DrawLine(c[1], c[5], color);
					Renderer2D::DrawLine(c[2], c[6], color); Renderer2D::DrawLine(c[3], c[7], color);
				};

			static const AABB s_CubeBounds = { glm::vec3(-0.5f), glm::vec3(0.5f) };
			glm::vec4 boundsColor = { 0.2f, 0.9f, 1.0f, 1.0f };

			auto& registry = scene->GetEntityRegistry();
			auto meshView = registry.view<TransformComponent, MeshComponent>(entt::exclude<RectTransformComponent>);
			meshView.each([&](auto entityID, auto& tc, auto& mesh)
				{
					if (!mesh.Visible) return;
					Entity e{ entityID, scene };
					glm::mat4 worldTx = e.GetWorldTransform();

					if (mesh.Type == MeshComponent::PrimitiveType::Cube)
					{
						drawWireAABB(worldTx, s_CubeBounds, boundsColor);
					}
					else if (mesh.Type == MeshComponent::PrimitiveType::Model && mesh.MeshAsset && mesh.MeshAsset->IsLoaded())
					{
						for (const auto& sub : mesh.MeshAsset->GetSubmeshes())
							drawWireAABB(worldTx * sub.LocalTransform, sub.BoundingBox, boundsColor);
					}
				});

			Renderer2D::EndScene();
		}
	}

	void DebugSystem::DrawCameraBounds(Scene* scene)
	{
		if (!m_UseCustomCamera) return;

		Entity cam = scene->GetPrimaryCameraEntity();
		if (!cam) return;
			
		auto& camera = cam.GetComponent<CameraComponent>().Camera;
		auto& tc = cam.GetComponent<TransformComponent>();

		Renderer2D::BeginScene(m_CustomViewProj);

		float orthoSize = camera.GetOrthographicSize();
		float height = orthoSize;

		float aspectRatio = camera.GetAspectRatio();
		float width = height * aspectRatio;

		glm::mat4 debugTransform = tc.GetTransform() * glm::scale(glm::mat4(1.0f), { width, height, 1.0f });

		Renderer2D::DrawRect(debugTransform, { 0.0f, 1.0f, 0.0f, 1.0f });

		Renderer2D::EndScene();
	}
}
