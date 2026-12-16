#pragma once

#include "Runic2D/Core/Base/Log.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"

#include <filesystem>
#include <vector>

namespace Runic2D
{
	class SceneHierarchyPanel
	{
	public:
		SceneHierarchyPanel() = default;
		SceneHierarchyPanel(const Ref<Scene>& context);
		void SetContext(const Ref<Scene>& context);
		void OnImGuiRender();
		Entity GetSelectedEntity() const { return m_SelectionContext; }
		void SetSelectedEntity(Entity entity);
		bool IsFocused() const { return m_IsFocused; }
		bool DrawCreateEntityMenu(Entity parent = {});

		static Entity InstantiateAssetToScene(const std::filesystem::path& assetPath, Scene* scene, Entity parent = {});

	private:
		struct DeferredReorder
		{
			bool Active = false;
			Entity Source = {};
			Entity TargetSibling = {};
			Entity TargetParent = {};
			bool InsertAfter = false;
		};

		void DrawEntityNode(Entity entity);
		void DrawComponents(Entity entity);
		void DrawReorderGap(const char* gapID, Entity targetSibling, Entity targetParent, bool insertAfter);
		void ApplyDeferredReorder();
		void MoveSiblingStep(Entity entity, int direction);
		void CollectSortedSiblings(Entity parent, std::vector<Entity>& outSiblings, Entity exclude = {}) const;

	private:
		Ref<Scene> m_Context;
		Entity m_SelectionContext;
		Entity m_DeferredUnparentEntity = {};
		Entity m_DeferredDeleteEntity = {};
		DeferredReorder m_DeferredReorder;
		bool m_IsFocused = false;
		bool m_SortAlphabetical = false;
		char m_SearchFilter[128] = "";
	};
}