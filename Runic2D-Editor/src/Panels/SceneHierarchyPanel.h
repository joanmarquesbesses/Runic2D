#pragma once

#include "Runic2D/Core/Base/Log.h"
#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"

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
	private:
		void DrawEntityNode(Entity entity);
		void DrawComponents(Entity entity);
	private:
		Ref<Scene> m_Context;
		Entity m_SelectionContext;
		Entity m_DeferredUnparentEntity = {};
		Entity m_DeferredDeleteEntity = {};
		bool m_IsFocused = false;
	};
}

