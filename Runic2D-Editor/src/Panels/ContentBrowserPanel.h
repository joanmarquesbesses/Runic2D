#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "Runic2D/Renderer/Core/Texture.h"

struct FileNode
{
	std::filesystem::path Path;
	std::string Name;
	bool IsDirectory;
	std::vector<FileNode> Children;
	bool IsExpanded = false;
};

namespace Runic2D {

	class ContentBrowserPanel
	{
	public:
		ContentBrowserPanel();

		void OnImGuiRender(bool isPlayMode = false);

		float& GetThumbnailSize() { return m_ThumbnailSize; }
		float& GetPadding() { return m_Padding; }

		void SetOnFileOpenCallback(const std::function<void(const std::filesystem::path&)>& callback)
		{
			m_OnFileOpenCallback = callback;
		}

		void SetRootDirectory(const std::filesystem::path& path);
		void ResetToDefault();
		void Refresh();

	private:
		void RefreshDirectoryEntries();
		void RefreshTree();
		void BuildTreeNodes(const std::filesystem::path& path, std::vector<FileNode>& nodes);
		void DrawTreeRecursive(std::vector<FileNode>& nodes);
		void DrawModals();

	private:
		std::filesystem::path m_CurrentDirectory;

		std::vector<std::filesystem::directory_entry> m_DirectoryEntries;
		std::vector<FileNode> m_TreeNodes;

		Ref<Texture2D> m_DirectoryIcon;
		Ref<Texture2D> m_FileIcon;
		Ref<Texture2D> m_SceneIcon;
		Ref<Texture2D> m_PrefabIcon;
		Ref<Texture2D> m_CodeIcon;
		Ref<Texture2D> m_FontIcon;
		Ref<Texture2D> m_AudioIcon;
		Ref<Texture2D> m_ImageIcon;
		Ref<Texture2D> m_MapIcon;

		bool m_FirstFrame = true;

		float m_ThumbnailSize = 128.0f;
		float m_Padding = 16.0f;

		std::filesystem::file_time_type m_LastDirWriteTime{};
		bool m_HasDirWriteTime = false;
		double m_LastRefreshCheckTime = 0.0;

		char m_SearchFilter[128] = "";

		bool m_OpenNewFolderPopup = false;
		char m_NewFolderName[128] = "New Folder";

		bool m_OpenRenamePopup = false;
		std::filesystem::path m_RenameTargetPath;
		char m_RenameBuffer[256] = "";

		bool m_OpenDeletePopup = false;
		std::filesystem::path m_DeleteTargetPath;

		std::function<void(const std::filesystem::path&)> m_OnFileOpenCallback;
	};

}