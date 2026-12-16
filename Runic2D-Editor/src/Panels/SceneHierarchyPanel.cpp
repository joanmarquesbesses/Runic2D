#include "SceneHierarchyPanel.h"

#include <Imgui/imgui.h>
#include <Imgui/imgui_internal.h>

#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Runic2D/Assets/AssetRegistry.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Utils/TiledParser.h"

#include "Runic2D/Scene/Components/UIComponents.h"
#include "Runic2D/Scene/SceneSerializer.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"

#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/AudioComponents.h"

#include "Runic2D/Renderer/2D/Renderer2D.h"
#include "Runic2D/Project/Project.h"
#include "Runic2D/Scripting/ScriptEngine.h"

#include <algorithm>
#include <cctype>
#include <cstring>

/* The Microsoft C++ compiler is non-compliant with the C++ standard and needs
 * the following definition to disable a security warning on std::strncpy().
 */
#ifdef _MSVC_LANG
#define _CRT_SECURE_NO_WARNINGS
#endif

namespace Runic2D
{

	template<typename T, typename UIFunction>
	static void DrawNativeComponent(const std::string& name, Entity entity, UIFunction uiFunction, bool canBeDeleted = true)
	{
		const ImGuiTreeNodeFlags treeNodeFlags = ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowItemOverlap | ImGuiTreeNodeFlags_FramePadding;

		if (entity.HasComponent<T>())
		{
			auto& component = entity.GetComponent<T>();
			ImVec2 contentRegionAvailable = ImGui::GetContentRegionAvail();

			ImGui::PushID((void*)typeid(T).hash_code());

			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ 4, 4 });
			float lineHeight = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2.0f;

			// Dibuixar el Header (la fletxa i el nom)
			ImGui::Separator();
			ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);
			bool open = ImGui::TreeNodeEx((void*)typeid(T).hash_code(), treeNodeFlags, name.c_str());
			ImGui::PopFont();
			ImGui::PopStyleVar();

			// Botó de opcions (els tres puntets o "+") a la dreta
			bool removeComponent = false;
			if (canBeDeleted) {
				ImGui::SameLine(contentRegionAvailable.x - lineHeight * 0.5f);
				if (ImGui::Button("+", ImVec2{ lineHeight, lineHeight }))
				{
					ImGui::OpenPopup("ComponentSettings");
				}

				if (ImGui::BeginPopup("ComponentSettings"))
				{
					if (ImGui::MenuItem("Remove component"))
						removeComponent = true;

					ImGui::EndPopup();
				}
			}

			if (open)
			{
				uiFunction(component);
				ImGui::TreePop();
			}

			if (removeComponent && canBeDeleted) {
				entity.RemoveComponent<T>();
			}

			ImGui::PopID();
		}
	}

	static bool DrawVec3Control(const std::string& label, glm::vec3& values, float resetValue = 0.0f, float columnWidth = 100.0f)
	{
		bool changed = false;

		ImGui::PushID(label.c_str());

		ImGui::Columns(2);
		ImGui::SetColumnWidth(0, columnWidth);
		ImGui::Text(label.c_str());
		ImGui::NextColumn();

		ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 0, 0 });

		float lineHeight = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2.0f;
		ImVec2 buttonSize = { lineHeight + 3.0f, lineHeight };

		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.8f, 0.1f, 0.15f, 1.0f });
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.9f, 0.2f, 0.2f, 1.0f });
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.8f, 0.1f, 0.15f, 1.0f });

		ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);

		if (ImGui::Button("X", buttonSize)) {
			values.x = resetValue;
			changed = true;
		}
		ImGui::PopStyleColor(3);

		ImGui::PopFont();

		ImGui::SameLine();
		if (ImGui::DragFloat("##X", &values.x, 0.1f, 0.0f, 0.0f, "%.2f")) changed = true;
		ImGui::PopItemWidth();
		ImGui::SameLine();

		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.2f, 0.7f, 0.2f, 1.0f });
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.3f, 0.8f, 0.3f, 1.0f });
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.2f, 0.7f, 0.2f, 1.0f });

		ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);

		if (ImGui::Button("Y", buttonSize)) {
			values.y = resetValue;
			changed = true;
		}
		ImGui::PopStyleColor(3);

		ImGui::PopFont();

		ImGui::SameLine();
		if (ImGui::DragFloat("##Y", &values.y, 0.1f, 0.0f, 0.0f, "%.2f")) changed = true;
		ImGui::PopItemWidth();
		ImGui::SameLine();

		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.1f, 0.25f, 0.8f, 1.0f });
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.2f, 0.35f, 0.9f, 1.0f });
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.1f, 0.25f, 0.8f, 1.0f });

		ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);

		if (ImGui::Button("Z", buttonSize)) {
			values.z = resetValue;
			changed = true;
		}
		ImGui::PopStyleColor(3);

		ImGui::PopFont();

		ImGui::SameLine();
		if (ImGui::DragFloat("##Z", &values.z, 0.1f, 0.0f, 0.0f, "%.2f")) changed = true;
		ImGui::PopItemWidth();

		ImGui::PopStyleVar();

		ImGui::Columns(1);
		ImGui::PopID();

		return changed; // Retornem si hi ha hagut canvis
	}

	SceneHierarchyPanel::SceneHierarchyPanel(const Ref<Scene>& context)
	{
		SetContext(context);
	}

	void SceneHierarchyPanel::SetContext(const Ref<Scene>& context)
	{
		m_Context = context;
		m_SelectionContext = {};
	}

	namespace {

		std::string ToLowerCopy(std::string str)
		{
			std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return str;
		}

		bool MatchesFilterOrDescendant(Entity entity, const std::string& lowerFilter, Scene* scene)
		{
			if (lowerFilter.empty())
				return true;

			if (entity.HasComponent<TagComponent>())
			{
				if (ToLowerCopy(entity.GetComponent<TagComponent>().Tag).find(lowerFilter) != std::string::npos)
					return true;
			}

			if (entity.HasComponent<RelationshipComponent>())
			{
				entt::entity child = entity.GetComponent<RelationshipComponent>().FirstChild;
				while (child != entt::null)
				{
					Entity childEntity{ child, scene };
					if (MatchesFilterOrDescendant(childEntity, lowerFilter, scene))
						return true;
					child = childEntity.HasComponent<RelationshipComponent>()
						? childEntity.GetComponent<RelationshipComponent>().NextSibling
						: entt::null;
				}
			}

			return false;
		}

		bool IsEntityDescendantOf(Entity candidateDescendant, Entity potentialAncestor, Scene* scene)
		{
			if (!candidateDescendant || !potentialAncestor || !scene)
				return false;

			if (candidateDescendant.HasComponent<RelationshipComponent>())
			{
				entt::entity parentCheck = candidateDescendant.GetComponent<RelationshipComponent>().Parent;
				while (parentCheck != entt::null)
				{
					if (parentCheck == (entt::entity)potentialAncestor)
						return true;
					Entity pEntity{ parentCheck, scene };
					parentCheck = pEntity.HasComponent<RelationshipComponent>()
						? pEntity.GetComponent<RelationshipComponent>().Parent
						: entt::null;
				}
			}
			return false;
		}

	}

	Entity SceneHierarchyPanel::InstantiateAssetToScene(const std::filesystem::path& assetPath, Scene* scene, Entity parent)
	{
		if (!scene || assetPath.empty())
			return {};

		std::string ext = ToLowerCopy(assetPath.extension().string());
		Entity createdEntity = {};

		if (ext == ".r2dprefab")
		{
			createdEntity = SceneSerializer::DeserializePrefabToScene(assetPath, scene);
		}
		else if (ext == ".obj" || ext == ".gltf" || ext == ".glb")
		{
			UUID uuid = AssetRegistry::GetUUID(assetPath);
			if (uuid == 0)
			{
				uuid = UUID();
				AssetRegistry::RegisterAsset(uuid, assetPath);
			}
			createdEntity = scene->CreateEntity(assetPath.stem().string());
			auto& mc = createdEntity.AddComponent<MeshComponent>();
			mc.Type = MeshComponent::PrimitiveType::Model;
			mc.MeshHandle = uuid;
			mc.MeshAsset = ResourceManager::Get<Mesh>(uuid);
		}
		else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg")
		{
			Ref<Texture2D> texture = ResourceManager::Get<Texture2D>(assetPath);
			if (texture)
			{
				createdEntity = scene->CreateEntity(assetPath.stem().string());
				auto& sr = createdEntity.AddComponent<SpriteRendererComponent>();
				sr.Texture = texture;
				sr.TextureUUID = texture->Handle;
			}
		}
		else if (ext == ".wav" || ext == ".mp3" || ext == ".ogg")
		{
			Ref<AudioClip> clip = ResourceManager::Get<AudioClip>(assetPath);
			if (clip)
			{
				createdEntity = scene->CreateEntity(assetPath.stem().string());
				auto& ac = createdEntity.AddComponent<AudioSourceComponent>();
				ac.Clip = clip;
				ac.AudioClipUUID = clip->Handle;
			}
		}
		else if (ext == ".ttf" || ext == ".otf")
		{
			Ref<Font> font = ResourceManager::Get<Font>(assetPath);
			if (font)
			{
				createdEntity = scene->CreateEntity(assetPath.stem().string());
				auto& tc = createdEntity.AddComponent<TextComponent>(assetPath.stem().string());
				tc.FontAsset = font;
				tc.FontUUID = font->Handle;
			}
		}
		else if (ext == ".tmj")
		{
			UUID uuid = AssetRegistry::GetUUID(assetPath);
			if (uuid == 0)
			{
				uuid = UUID();
				AssetRegistry::RegisterAsset(uuid, assetPath);
			}
			createdEntity = scene->CreateEntity(assetPath.stem().string());
			auto& tilemap = createdEntity.AddComponent<TilemapComponent>();
			tilemap.MapHandle = uuid;
			ResourceManager::Get<TiledMapAsset>(uuid);
		}

		if (createdEntity && parent)
			createdEntity.SetParent(parent);

		return createdEntity;
	}

	bool SceneHierarchyPanel::DrawCreateEntityMenu(Entity parent)
	{
		if (!m_Context)
			return false;

		Entity createdEntity = {};
		auto createPreset = [&](const std::string& name) -> Entity
			{
				Entity e = m_Context->CreateEntity(name);
				if (parent)
					e.SetParent(parent);
				m_SelectionContext = e;
				createdEntity = e;
				return e;
			};

		if (ImGui::MenuItem("Create Empty"))
			createPreset("Empty Entity");

		ImGui::Separator();

		if (ImGui::BeginMenu("3D Object"))
		{
			if (ImGui::MenuItem("Cube"))
			{
				Entity e = createPreset("Cube");
				auto& mc = e.AddComponent<MeshComponent>();
				mc.Type = MeshComponent::PrimitiveType::Cube;
			}
			if (ImGui::MenuItem("Model (Empty)"))
			{
				Entity e = createPreset("Model");
				auto& mc = e.AddComponent<MeshComponent>();
				mc.Type = MeshComponent::PrimitiveType::Model;
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("2D Object"))
		{
			if (ImGui::MenuItem("Sprite"))
			{
				Entity e = createPreset("Sprite");
				e.AddComponent<SpriteRendererComponent>();
			}
			if (ImGui::MenuItem("Circle"))
			{
				Entity e = createPreset("Circle");
				e.AddComponent<CircleRendererComponent>();
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Light"))
		{
			if (ImGui::MenuItem("Directional Light"))
			{
				Entity e = createPreset("Directional Light");
				e.GetComponent<TransformComponent>().SetRotation(glm::radians(glm::vec3(-45.0f, 35.0f, 0.0f)));
				e.AddComponent<DirectionalLightComponent>();
			}
			if (ImGui::MenuItem("Point Light 3D"))
			{
				Entity e = createPreset("Point Light 3D");
				e.AddComponent<PointLight3DComponent>();
			}
			if (ImGui::MenuItem("Spot Light 3D"))
			{
				Entity e = createPreset("Spot Light 3D");
				e.AddComponent<SpotLight3DComponent>();
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Point Light 2D"))
			{
				Entity e = createPreset("Point Light 2D");
				e.AddComponent<PointLight2DComponent>();
			}
			if (ImGui::MenuItem("Ambient Light 2D"))
			{
				Entity e = createPreset("Ambient Light 2D");
				e.AddComponent<AmbientLightComponent>();
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Audio"))
		{
			if (ImGui::MenuItem("Audio Source"))
			{
				Entity e = createPreset("Audio Source");
				e.AddComponent<AudioSourceComponent>();
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("UI"))
		{
			if (ImGui::MenuItem("UI Image"))
			{
				Entity e = createPreset("UI Image");
				e.AddComponent<RectTransformComponent>();
				e.AddComponent<SpriteRendererComponent>();
			}
			if (ImGui::MenuItem("UI Text"))
			{
				Entity e = createPreset("UI Text");
				e.AddComponent<RectTransformComponent>();
				e.AddComponent<TextComponent>("New Text");
			}
			if (ImGui::MenuItem("UI Button"))
			{
				Entity e = createPreset("UI Button");
				e.AddComponent<RectTransformComponent>();
				e.AddComponent<SpriteRendererComponent>();
				e.AddComponent<ButtonComponent>();
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Effects"))
		{
			if (ImGui::MenuItem("3D Particle Emitter"))
			{
				Entity e = createPreset("3D Particle Emitter");
				e.AddComponent<ParticleEmitter3DComponent>();
			}
			ImGui::EndMenu();
		}

		if (ImGui::MenuItem("Camera"))
		{
			Entity e = createPreset("Camera");
			auto& cc = e.AddComponent<CameraComponent>();
			cc.Primary = !m_Context->GetPrimaryCameraEntity();
		}

		if (createdEntity) NotifySceneModified();

		return (bool)createdEntity;
	}

	void SceneHierarchyPanel::CollectSortedSiblings(Entity parent, std::vector<Entity>& outSiblings, Entity exclude) const
	{
		outSiblings.clear();
		if (!m_Context)
			return;

		if (parent)
		{
			if (parent.HasComponent<RelationshipComponent>())
			{
				entt::entity currentChild = parent.GetComponent<RelationshipComponent>().FirstChild;
				while (currentChild != entt::null)
				{
					Entity childEntity{ currentChild, m_Context.get() };
					if (childEntity != exclude && childEntity.HasComponent<TagComponent>())
						outSiblings.push_back(childEntity);

					currentChild = childEntity.HasComponent<RelationshipComponent>()
						? childEntity.GetComponent<RelationshipComponent>().NextSibling
						: entt::null;
				}
			}
		}
		else
		{
			auto view = m_Context->m_Registry.view<TagComponent>();
			for (auto entityID : view)
			{
				Entity e{ entityID, m_Context.get() };
				if (e == exclude)
					continue;

				bool isRoot = true;
				if (e.HasComponent<RelationshipComponent>() && e.GetComponent<RelationshipComponent>().Parent != entt::null)
					isRoot = false;

				if (isRoot)
					outSiblings.push_back(e);
			}
		}

		std::sort(outSiblings.begin(), outSiblings.end(), [this](Entity a, Entity b)
			{
				const auto& tagA = a.GetComponent<TagComponent>();
				const auto& tagB = b.GetComponent<TagComponent>();
				if (m_SortAlphabetical)
				{
					std::string la = ToLowerCopy(tagA.Tag);
					std::string lb = ToLowerCopy(tagB.Tag);
					if (la != lb)
						return la < lb;
				}
				if (tagA.HierarchyOrder != tagB.HierarchyOrder)
					return tagA.HierarchyOrder < tagB.HierarchyOrder;
				return (uint32_t)a < (uint32_t)b;
			});
	}

	void SceneHierarchyPanel::DrawReorderGap(const char* gapID, Entity targetSibling, Entity targetParent, bool insertAfter)
	{
		if (m_SortAlphabetical || m_SearchFilter[0] != '\0')
			return;

		ImGui::PushID(gapID);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

		float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
		ImGui::Dummy(ImVec2(width, 4.0f));

		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_HIERARCHY_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery))
			{
				ImVec2 minRect = ImGui::GetItemRectMin();
				ImVec2 maxRect = ImGui::GetItemRectMax();
				float y = (minRect.y + maxRect.y) * 0.5f;
				ImGui::GetWindowDrawList()->AddLine(ImVec2(minRect.x, y), ImVec2(maxRect.x, y), IM_COL32(80, 175, 255, 255), 2.0f);

				if (payload->IsDelivery())
				{
					Entity payloadEntity = *(const Entity*)payload->Data;
					m_DeferredReorder = { true, payloadEntity, targetSibling, targetParent, insertAfter };
				}
			}
			ImGui::EndDragDropTarget();
		}

		ImGui::PopStyleVar();
		ImGui::PopID();
	}

	void SceneHierarchyPanel::ApplyDeferredReorder()
	{
		if (!m_DeferredReorder.Active || !m_Context)
		{
			m_DeferredReorder = {};
			return;
		}

		Entity src = m_DeferredReorder.Source;
		Entity targetSibling = m_DeferredReorder.TargetSibling;
		Entity targetParent = m_DeferredReorder.TargetParent;
		bool insertAfter = m_DeferredReorder.InsertAfter;
		m_DeferredReorder = {};

		if (!src || src == targetSibling || src == targetParent)
			return;

		if (targetParent && IsEntityDescendantOf(targetParent, src, m_Context.get()))
		{
			R2D_CORE_WARN("Cannot parent an entity to its own descendant!");
			return;
		}

		entt::entity currentParentID = src.HasComponent<RelationshipComponent>()
			? src.GetComponent<RelationshipComponent>().Parent
			: entt::null;
		entt::entity desiredParentID = targetParent ? (entt::entity)targetParent : entt::null;

		if (currentParentID != desiredParentID)
		{
			if (targetParent)
				src.SetParent(targetParent);
			else
				src.Unparent(true);
		}

		std::vector<Entity> siblings;
		bool prevAlpha = m_SortAlphabetical;
		m_SortAlphabetical = false;
		CollectSortedSiblings(targetParent, siblings, src);
		m_SortAlphabetical = prevAlpha;

		if (targetSibling)
		{
			auto it = std::find(siblings.begin(), siblings.end(), targetSibling);
			if (it != siblings.end())
				siblings.insert(insertAfter ? (it + 1) : it, src);
			else
				siblings.push_back(src);
		}
		else
		{
			siblings.push_back(src);
		}

		for (size_t i = 0; i < siblings.size(); ++i)
			siblings[i].GetComponent<TagComponent>().HierarchyOrder = (int)i;

		m_Context->SyncHierarchyOrderCounter((int)siblings.size());
		NotifySceneModified();
	}

	void SceneHierarchyPanel::MoveSiblingStep(Entity entity, int direction)
	{
		if (!m_Context || !entity)
			return;

		Entity parent = {};
		if (entity.HasComponent<RelationshipComponent>())
		{
			entt::entity pid = entity.GetComponent<RelationshipComponent>().Parent;
			if (pid != entt::null)
				parent = Entity{ pid, m_Context.get() };
		}

		std::vector<Entity> siblings;
		bool prevAlpha = m_SortAlphabetical;
		m_SortAlphabetical = false;
		CollectSortedSiblings(parent, siblings);
		m_SortAlphabetical = prevAlpha;

		auto it = std::find(siblings.begin(), siblings.end(), entity);
		if (it == siblings.end())
			return;

		int idx = (int)std::distance(siblings.begin(), it);
		int targetIdx = idx + direction;
		if (targetIdx < 0 || targetIdx >= (int)siblings.size())
			return;

		std::swap(siblings[idx], siblings[targetIdx]);
		for (size_t i = 0; i < siblings.size(); ++i)
			siblings[i].GetComponent<TagComponent>().HierarchyOrder = (int)i;
		NotifySceneModified();
	}

	void SceneHierarchyPanel::DrawEntityNode(Entity entity)
	{
		std::string lowerFilter = ToLowerCopy(m_SearchFilter);
		if (!MatchesFilterOrDescendant(entity, lowerFilter, m_Context.get()))
			return;

		auto& tag = entity.GetComponent<TagComponent>().Tag;

		ImGuiTreeNodeFlags flags = ((m_SelectionContext == entity) ? ImGuiTreeNodeFlags_Selected : 0) | ImGuiTreeNodeFlags_OpenOnArrow;
		flags |= ImGuiTreeNodeFlags_SpanAvailWidth;

		bool hasChildren = false;
		if (entity.HasComponent<RelationshipComponent>())
			hasChildren = entity.GetComponent<RelationshipComponent>().ChildrenCount > 0;

		if (!hasChildren)
			flags |= ImGuiTreeNodeFlags_Leaf;

		if (!lowerFilter.empty() && hasChildren)
			flags |= ImGuiTreeNodeFlags_DefaultOpen;

		if (m_SelectionContext == entity)
			ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);

		bool opened = ImGui::TreeNodeEx((void*)(uint64_t)(uint32_t)entity, flags, "%s", tag.c_str());

		if (m_SelectionContext == entity)
			ImGui::PopFont();

		if (ImGui::IsItemClicked())
			m_SelectionContext = entity;

		// Drag Source
		if (ImGui::BeginDragDropSource())
		{
			Entity draggedEntity = entity;
			ImGui::SetDragDropPayload("SCENE_HIERARCHY_ENTITY", &draggedEntity, sizeof(Entity));
			ImGui::Text("%s", tag.c_str());
			ImGui::EndDragDropSource();
		}

		// Drag Target sobre el node (fer fill o instanciar asset dins aquesta entitat)
		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_HIERARCHY_ENTITY"))
			{
				Entity payloadEntity = *(const Entity*)payload->Data;
				bool isDescendant = IsEntityDescendantOf(entity, payloadEntity, m_Context.get());

				if (!isDescendant && payloadEntity != entity) {
					NotifySceneModified();
					payloadEntity.SetParent(entity);
				}
				else if (isDescendant)
					R2D_CORE_WARN("Cannot parent an entity to its own descendant!");
			}
			else if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
			{
				const char* path = (const char*)payload->Data;
				std::filesystem::path assetPath = Project::GetAssetFileSystemPath(path);
				Entity instancedEntity = InstantiateAssetToScene(assetPath, m_Context.get(), entity);
				if (instancedEntity) {
					NotifySceneModified();
					m_SelectionContext = instancedEntity;
				}
			}
			ImGui::EndDragDropTarget();
		}

		if (ImGui::BeginPopupContextItem())
		{
			if (ImGui::BeginMenu("Create Child"))
			{
				DrawCreateEntityMenu(entity);
				ImGui::EndMenu();
			}
			ImGui::Separator();

			if (!m_SortAlphabetical)
			{
				if (ImGui::MenuItem("Move Up"))
					MoveSiblingStep(entity, -1);
				if (ImGui::MenuItem("Move Down"))
					MoveSiblingStep(entity, 1);
				ImGui::Separator();
			}

			bool hasParent = false;
			if (entity.HasComponent<RelationshipComponent>() && entity.GetComponent<RelationshipComponent>().Parent != entt::null)
				hasParent = true;

			if (hasParent)
			{
				if (ImGui::MenuItem("Unparent"))
				{
					m_DeferredUnparentEntity = entity;
					ImGui::CloseCurrentPopup();
				}
				ImGui::Separator();
			}

			if (ImGui::MenuItem("Delete Entity"))
			{
				m_DeferredDeleteEntity = entity;
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		if (opened)
		{
			if (hasChildren)
			{
				std::vector<Entity> children;
				CollectSortedSiblings(entity, children);

				for (size_t i = 0; i < children.size(); ++i)
				{
					Entity child = children[i];
					if (i == 0)
					{
						std::string topGapID = "ChildTop_" + std::to_string((uint32_t)entity);
						DrawReorderGap(topGapID.c_str(), child, entity, false);
					}

					DrawEntityNode(child);

					std::string afterGapID = "ChildAfter_" + std::to_string((uint32_t)child);
					DrawReorderGap(afterGapID.c_str(), child, entity, true);
				}
			}
			ImGui::TreePop();
		}
	}

	void SceneHierarchyPanel::DrawComponents(Entity entity)
	{
		DrawNativeComponent<TagComponent>("Tag", entity, [this](auto& component)
			{
				auto& tag = component.Tag;
				char buffer[256];
				memset(buffer, 0, sizeof(buffer));
				std::strncpy(buffer, tag.c_str(), sizeof(buffer));

				if (ImGui::InputText("Tag", buffer, sizeof(buffer)))
				{
					NotifySceneModified();
					tag = std::string(buffer);
				}
			}, false);

		DrawNativeComponent<TransformComponent>("Transform", entity, [this, entity](auto& component) mutable
			{
				glm::vec3 translation = component.GetTranslation();
				if (DrawVec3Control("Translation", translation))
				{
					NotifySceneModified();
					component.SetTranslation(translation);
					entity.InvalidateTransform();
				}

				glm::vec3 rotation = glm::degrees(component.GetRotation());
				if (DrawVec3Control("Rotation", rotation))
				{
					NotifySceneModified();
					component.SetRotation(glm::radians(rotation));
					entity.InvalidateTransform();
				}

				glm::vec3 scale = component.GetScale();
				if (DrawVec3Control("Scale", scale, 1.0f))
				{
					NotifySceneModified();
					component.SetScale(scale);
					entity.InvalidateTransform();
				}
			}, false);


		for (const auto& desc : ComponentRegistry::GetAll())
			{
				if (desc.HasOnEntity(entity))
				{
					// Utilitzem un estil similar al template DrawComponent per coherència visual
					ImGui::PushID(desc.Name.c_str());

					ImGui::Separator();
					float lineHeight = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2.0f;
					ImVec2 contentRegionAvailable = ImGui::GetContentRegionAvail();

					const ImGuiTreeNodeFlags treeNodeFlags = ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowItemOverlap | ImGuiTreeNodeFlags_FramePadding;

					ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);
					bool open = ImGui::TreeNodeEx((void*)desc.Name.c_str(), treeNodeFlags, desc.Name.c_str());
					ImGui::PopFont();

					// Botó per eliminar el component (el "+" o "X" a la dreta)
					ImGui::SameLine(contentRegionAvailable.x - lineHeight * 0.5f);
					if (ImGui::Button("+", ImVec2{ lineHeight, lineHeight }))
					{
						ImGui::OpenPopup("ComponentSettings");
					}

					bool removeComponent = false;
					if (ImGui::BeginPopup("ComponentSettings"))
					{
						if (ImGui::MenuItem("Remove component"))
							removeComponent = true;
						ImGui::EndPopup();
					}

					if (open)
					{
						if (desc.DrawImGui) 
							desc.DrawImGui(entity);
						ImGui::TreePop();
					}

					if (removeComponent) {
						NotifySceneModified();
						desc.RemoveFromEntity(entity);
					}

					ImGui::PopID();
				}
			}

		// BOTÓ D'AFEGIR COMPONENT
		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		float buttonWidth = 150.0f;
		float buttonHeight = 25.0f;
		float availableWidth = ImGui::GetContentRegionAvail().x;

		ImGui::SetCursorPosX((availableWidth - buttonWidth) * 0.5f);

		ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);

		if (ImGui::Button("Add Component", ImVec2{ buttonWidth, buttonHeight }))
  		{
  			ImGui::OpenPopup("AddComponent");
  		}
		
		ImVec2 buttonMin = ImGui::GetItemRectMin();
		ImVec2 buttonMax = ImGui::GetItemRectMax();
		ImGui::SetNextWindowPos(ImVec2((buttonMin.x + buttonMax.x) * 0.5f, buttonMax.y), ImGuiCond_Appearing, ImVec2(0.5f, 0.0f));

  		ImGui::PopFont();

		if (ImGui::BeginPopup("AddComponent"))
		{
			struct CategoryData {
				std::string Name;
				std::vector<const ComponentDescriptor*> Components;
			};
			std::vector<CategoryData> engineCategories;
			std::vector<CategoryData> gameCategories;

			for (const auto& desc : ComponentRegistry::GetAll()) {
				if (desc.HasOnEntity(entity)) continue;
				
				auto& targetList = desc.IsEngineComponent ? engineCategories : gameCategories;
				bool found = false;
				for (auto& cat : targetList) {
					if (cat.Name == desc.Category) {
						cat.Components.push_back(&desc);
						found = true;
						break;
					}
				}
				if (!found) {
					targetList.push_back({desc.Category, {&desc}});
				}
			}

			auto DrawCategoryMenus = [&](const std::vector<CategoryData>& categories)
			{
				for (const auto& cat : categories)
				{
					std::string catName = cat.Name.empty() ? "General" : cat.Name;
					// Submenú en cascada
					if (ImGui::BeginMenu(catName.c_str()))
					{
						for (const auto* desc : cat.Components)
						{
							if (ImGui::MenuItem(desc->Name.c_str()))
							{
								NotifySceneModified();
								desc->AddToEntity(entity);
								ImGui::CloseCurrentPopup();
							}
						}
						ImGui::EndMenu();
					}
				}
			};
			
			if (!engineCategories.empty()) {
				ImGui::TextDisabled("-- Engine Components --");
				ImGui::PushID("EngineCategories");
				DrawCategoryMenus(engineCategories);
				ImGui::PopID();
			}

			if (!gameCategories.empty()) {
				if (!engineCategories.empty()) ImGui::Separator();
				ImGui::TextDisabled("-- Game Components --");
				ImGui::PushID("GameCategories");
				DrawCategoryMenus(gameCategories);
				ImGui::PopID();
			}
			
			ImGui::EndPopup();
		}

	}

	void SceneHierarchyPanel::OnImGuiRender()
	{
		ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(200.0f, 200.0f));

		ImGui::Begin("Scene Hierarchy");
		m_IsFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

		// Barra de cerca i ordre
		float sortButtonWidth = 54.0f;
		ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - sortButtonWidth - ImGui::GetStyle().ItemSpacing.x));
		ImGui::InputTextWithHint("##HierarchySearch", "Search...", m_SearchFilter, sizeof(m_SearchFilter));
		ImGui::SameLine();
		if (ImGui::Button(m_SortAlphabetical ? "A-Z" : "Order", ImVec2(sortButtonWidth, 0.0f)))
			m_SortAlphabetical = !m_SortAlphabetical;

		ImGui::Separator();

		ImGui::BeginChild("HierarchyTreeRegion");

		if (m_Context)
		{
			std::vector<Entity> roots;
			CollectSortedSiblings({}, roots);

			for (size_t i = 0; i < roots.size(); ++i)
			{
				Entity root = roots[i];
				if (i == 0)
					DrawReorderGap("RootTop", root, {}, false);

				DrawEntityNode(root);

				std::string afterGapID = "RootAfter_" + std::to_string((uint32_t)root);
				DrawReorderGap(afterGapID.c_str(), root, {}, true);
			}
		}

		// Deseleccionar si cliquem al buit
		if (ImGui::IsMouseDown(0) && ImGui::IsWindowHovered())
			m_SelectionContext = {};

		// Right click on empty space
		if (ImGui::BeginPopupContextWindow(0, ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		{
			DrawCreateEntityMenu();
			ImGui::EndPopup();
		}

		ImGui::EndChild();

		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
			{
				const char* path = (const char*)payload->Data;
				std::filesystem::path assetPath = Project::GetAssetFileSystemPath(path);
				Entity instancedEntity = InstantiateAssetToScene(assetPath, m_Context.get());
				if (instancedEntity)
				{
					m_SelectionContext = instancedEntity;
					NotifySceneModified();
				}
			}
			else if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_HIERARCHY_ENTITY"))
			{
				Entity dragged = *(const Entity*)payload->Data;
				m_DeferredReorder = { true, dragged, {}, {}, true };
			}
			ImGui::EndDragDropTarget();
		}

		ImGui::End();

		ImGui::PopStyleVar();

		ApplyDeferredReorder();

		if (m_DeferredUnparentEntity)
		{
			m_DeferredUnparentEntity.Unparent();
			m_DeferredUnparentEntity = {};
			NotifySceneModified();
		}

		if (m_DeferredDeleteEntity)
		{
			if (m_SelectionContext == m_DeferredDeleteEntity)
				m_SelectionContext = {};

			m_Context->DestroyEntity(m_DeferredDeleteEntity);
			m_DeferredDeleteEntity = {};

			NotifySceneModified();
		}

		if (m_SelectionContext)
		{
			if (!m_Context->m_Registry.valid((entt::entity)m_SelectionContext))
				m_SelectionContext = {};
		}

		ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(300.0f, 200.0f));
		ImGui::Begin("Properties");
		if (m_SelectionContext)
			DrawComponents(m_SelectionContext);
		ImGui::End();
		ImGui::PopStyleVar();
	}

	void SceneHierarchyPanel::SetSelectedEntity(Entity entity)
	{
		m_SelectionContext = entity;
	}

}
