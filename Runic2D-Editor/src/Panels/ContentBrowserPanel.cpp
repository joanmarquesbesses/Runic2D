#include "R2Dpch.h"
#include "ContentBrowserPanel.h"

#include <imgui/imgui.h>

#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/AssetRegistry.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Scene/SceneSerializer.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace Runic2D {

	namespace {

		std::string ToLowerCopy(std::string str)
		{
			std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return str;
		}

		bool ContainsCaseInsensitive(const std::string& haystack, const char* needle)
		{
			if (!needle || needle[0] == '\0')
				return true;
			return ToLowerCopy(haystack).find(ToLowerCopy(needle)) != std::string::npos;
		}

	}

	ContentBrowserPanel::ContentBrowserPanel()
		: m_FirstFrame(true)
	{
		m_DirectoryIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/folder.png");
		m_FileIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/document.png");
		m_SceneIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/scene.png");
		m_PrefabIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/prefab.png");
		m_CodeIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/code.png");
		m_FontIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/ttf.png");
		m_AudioIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/audio.png");
		m_ImageIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/image.png");
		m_MapIcon = ResourceManager::Get<Texture2D>("../Runic2D-Editor/Resources/Icons/ContentBrowser/map.png");
	}

	void ContentBrowserPanel::SetRootDirectory(const std::filesystem::path& path)
	{
		m_CurrentDirectory = path;
		Refresh();
	}

	void ContentBrowserPanel::ResetToDefault()
	{
		if (Project::GetActive())
		{
			m_CurrentDirectory = Project::GetAssetFileSystemPath("");
			Refresh();
		}
	}

	void ContentBrowserPanel::Refresh()
	{
		RefreshTree();
		RefreshDirectoryEntries();
	}

	void ContentBrowserPanel::RefreshDirectoryEntries()
	{
		m_DirectoryEntries.clear();
		if (m_CurrentDirectory.empty() || !std::filesystem::exists(m_CurrentDirectory))
		{
			m_HasDirWriteTime = false;
			return;
		}

		std::error_code ec;
		for (auto& directoryEntry : std::filesystem::directory_iterator(m_CurrentDirectory, ec))
		{
			if (directoryEntry.path().extension() == ".meta")
				continue;
			m_DirectoryEntries.push_back(directoryEntry);
		}

		std::sort(m_DirectoryEntries.begin(), m_DirectoryEntries.end(), [](const auto& a, const auto& b)
			{
				std::error_code ecA, ecB;
				bool dirA = a.is_directory(ecA);
				bool dirB = b.is_directory(ecB);
				if (dirA != dirB)
					return dirA > dirB;
				return ToLowerCopy(a.path().filename().string()) < ToLowerCopy(b.path().filename().string());
			});

		auto writeTime = std::filesystem::last_write_time(m_CurrentDirectory, ec);
		if (!ec)
		{
			m_LastDirWriteTime = writeTime;
			m_HasDirWriteTime = true;
		}
		else
		{
			m_HasDirWriteTime = false;
		}
	}

	void ContentBrowserPanel::RefreshTree()
	{
		m_TreeNodes.clear();
		if (Project::GetActive())
			BuildTreeNodes(Project::GetAssetFileSystemPath(""), m_TreeNodes);
	}

	void ContentBrowserPanel::BuildTreeNodes(const std::filesystem::path& path, std::vector<FileNode>& nodes)
	{
		if (path.empty() || !std::filesystem::exists(path) || !std::filesystem::is_directory(path))
			return;

		std::error_code ec;
		for (auto& entry : std::filesystem::directory_iterator(path, ec))
		{
			std::error_code dirEc;
			if (!entry.is_directory(dirEc))
				continue;

			FileNode node;
			node.Path = entry.path();
			node.Name = entry.path().filename().string();
			node.IsDirectory = true;
			node.IsExpanded = false;

			BuildTreeNodes(node.Path, node.Children);
			nodes.push_back(std::move(node));
		}

		std::sort(nodes.begin(), nodes.end(), [](const FileNode& a, const FileNode& b)
			{
				return ToLowerCopy(a.Name) < ToLowerCopy(b.Name);
			});
	}

	void ContentBrowserPanel::DrawTreeRecursive(std::vector<FileNode>& nodes)
	{
		for (auto& node : nodes)
		{
			ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;

			std::error_code ec;
			if (std::filesystem::equivalent(m_CurrentDirectory, node.Path, ec))
				flags |= ImGuiTreeNodeFlags_Selected;

			if (node.Children.empty())
				flags |= ImGuiTreeNodeFlags_Leaf;

			bool opened = ImGui::TreeNodeEx(node.Path.string().c_str(), flags, "%s", node.Name.c_str());

			if (ImGui::IsItemClicked())
			{
				m_CurrentDirectory = node.Path;
				RefreshDirectoryEntries();
			}

			if (opened)
			{
				if (!node.Children.empty())
					DrawTreeRecursive(node.Children);

				ImGui::TreePop();
			}
		}
	}

	void ContentBrowserPanel::DrawModals()
	{
		if (m_OpenNewFolderPopup)
		{
			std::snprintf(m_NewFolderName, sizeof(m_NewFolderName), "New Folder");
			ImGui::OpenPopup("New Folder");
			m_OpenNewFolderPopup = false;
		}

		if (ImGui::BeginPopupModal("New Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextUnformatted("Folder name:");
			bool enterPressed = ImGui::InputText("##NewFolderName", m_NewFolderName, sizeof(m_NewFolderName), ImGuiInputTextFlags_EnterReturnsTrue);

			if (ImGui::Button("Create") || enterPressed)
			{
				if (m_NewFolderName[0] != '\0')
				{
					std::error_code ec;
					std::filesystem::path target = m_CurrentDirectory / m_NewFolderName;
					if (std::filesystem::create_directory(target, ec))
						Refresh();
					else if (ec)
						R2D_CORE_WARN("ContentBrowser: could not create folder '{}': {}", target.string(), ec.message());
				}
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
				ImGui::CloseCurrentPopup();

			ImGui::EndPopup();
		}

		if (m_OpenRenamePopup)
		{
			ImGui::OpenPopup("Rename Asset");
			m_OpenRenamePopup = false;
		}

		if (ImGui::BeginPopupModal("Rename Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextUnformatted("New name:");
			bool enterPressed = ImGui::InputText("##RenameInput", m_RenameBuffer, sizeof(m_RenameBuffer), ImGuiInputTextFlags_EnterReturnsTrue);

			if (ImGui::Button("Rename") || enterPressed)
			{
				if (m_RenameBuffer[0] != '\0' && std::filesystem::exists(m_RenameTargetPath))
				{
					std::filesystem::path newPath = m_RenameTargetPath.parent_path() / m_RenameBuffer;
					if (newPath != m_RenameTargetPath)
					{
						std::error_code ec;
						std::filesystem::rename(m_RenameTargetPath, newPath, ec);
						if (!ec)
						{
							std::filesystem::path oldMeta = m_RenameTargetPath.string() + ".meta";
							std::filesystem::path newMeta = newPath.string() + ".meta";
							if (std::filesystem::exists(oldMeta))
								std::filesystem::rename(oldMeta, newMeta, ec);

							AssetRegistry::RenameAsset(m_RenameTargetPath, newPath);
							Refresh();
						}
						else
						{
							R2D_CORE_WARN("ContentBrowser: could not rename '{}' -> '{}': {}", m_RenameTargetPath.string(), newPath.string(), ec.message());
						}
					}
				}
				m_RenameTargetPath.clear();
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
			{
				m_RenameTargetPath.clear();
				ImGui::CloseCurrentPopup();
			}

			ImGui::EndPopup();
		}

		if (m_OpenDeletePopup)
		{
			ImGui::OpenPopup("Delete Asset");
			m_OpenDeletePopup = false;
		}

		if (ImGui::BeginPopupModal("Delete Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			bool isDir = std::filesystem::is_directory(m_DeleteTargetPath);
			ImGui::Text("Delete %s '%s'?", isDir ? "folder (and all contents)" : "file", m_DeleteTargetPath.filename().string().c_str());
			ImGui::TextDisabled("This removes it from disk.");

			if (ImGui::Button("Delete"))
			{
				if (std::filesystem::exists(m_DeleteTargetPath))
				{
					std::error_code ec;
					AssetRegistry::UnregisterAsset(m_DeleteTargetPath);

					if (isDir)
					{
						std::filesystem::remove_all(m_DeleteTargetPath, ec);
					}
					else
					{
						std::filesystem::remove(m_DeleteTargetPath, ec);
						std::filesystem::path metaPath = m_DeleteTargetPath.string() + ".meta";
						if (std::filesystem::exists(metaPath))
							std::filesystem::remove(metaPath, ec);
					}

					if (ec)
						R2D_CORE_WARN("ContentBrowser: delete failed for '{}': {}", m_DeleteTargetPath.string(), ec.message());
					else
						Refresh();
				}
				m_DeleteTargetPath.clear();
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
			{
				m_DeleteTargetPath.clear();
				ImGui::CloseCurrentPopup();
			}

			ImGui::EndPopup();
		}
	}

	void ContentBrowserPanel::OnImGuiRender(bool isPlayMode)
	{
		ImGui::Begin("Content Browser");

		if (!Project::GetActive())
		{
			ImGui::TextDisabled("No active project.");
			ImGui::End();
			return;
		}

		std::filesystem::path assetPath = Project::GetAssetFileSystemPath("");

		if (m_CurrentDirectory.empty() || !std::filesystem::exists(m_CurrentDirectory))
		{
			m_CurrentDirectory = assetPath;
			Refresh();
		}
		else if (!isPlayMode)
		{
			double now = ImGui::GetTime();
			if (now - m_LastRefreshCheckTime >= 1.0)
			{
				m_LastRefreshCheckTime = now;
				std::error_code ec;
				auto writeTime = std::filesystem::last_write_time(m_CurrentDirectory, ec);
				if (!ec && (!m_HasDirWriteTime || writeTime != m_LastDirWriteTime))
				{
					Refresh();
				}
			}
		}

		ImGui::Columns(2);

		if (m_FirstFrame)
		{
			ImGui::SetColumnWidth(0, 200.0f);
			m_FirstFrame = false;
		}

		ImGui::BeginChild("FolderTree");

		ImGuiTreeNodeFlags rootFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;
		std::error_code eqEc;
		if (std::filesystem::equivalent(m_CurrentDirectory, assetPath, eqEc))
			rootFlags |= ImGuiTreeNodeFlags_Selected;

		bool rootOpen = ImGui::TreeNodeEx("Assets", rootFlags, "Assets");
		if (ImGui::IsItemClicked())
		{
			m_CurrentDirectory = assetPath;
			RefreshDirectoryEntries();
		}

		if (rootOpen)
		{
			DrawTreeRecursive(m_TreeNodes);
			ImGui::TreePop();
		}

		ImGui::EndChild();

		ImGui::NextColumn();

		ImGui::BeginChild("FileGrid");

		// Barra superior d'eines
		bool atRoot = std::filesystem::equivalent(m_CurrentDirectory, assetPath, eqEc);
		ImGui::BeginDisabled(atRoot);
		if (ImGui::Button("<-"))
		{
			std::filesystem::path parentPath = m_CurrentDirectory.parent_path();
			m_CurrentDirectory = std::filesystem::equivalent(parentPath, assetPath, eqEc) ? assetPath : parentPath;
			RefreshDirectoryEntries();
		}
		ImGui::EndDisabled();

		ImGui::SameLine();
		if (ImGui::Button("Refresh"))
			Refresh();

		ImGui::SameLine();
		if (ImGui::Button("+ Folder"))
			m_OpenNewFolderPopup = true;

		ImGui::SameLine();
		std::filesystem::path relDir = std::filesystem::relative(m_CurrentDirectory, assetPath, eqEc);
		std::string breadcrumb = (atRoot || relDir.empty() || relDir == ".") ? "Assets" : ("Assets/" + relDir.string());
		std::replace(breadcrumb.begin(), breadcrumb.end(), '\\', '/');
		ImGui::TextDisabled("%s", breadcrumb.c_str());

		ImGui::SameLine();
		ImGui::SetNextItemWidth(160.0f);
		ImGui::InputTextWithHint("##CBSearch", "Search...", m_SearchFilter, sizeof(m_SearchFilter));

		ImGui::Separator();

		float cellSize = m_ThumbnailSize + m_Padding;
		float panelWidth = ImGui::GetContentRegionAvail().x;
		int columnCount = (int)(panelWidth / cellSize);
		if (columnCount < 1) columnCount = 1;

		ImGui::Columns(columnCount, 0, false);

		std::filesystem::path pendingDirectoryChange;
		int i = 0;
		for (auto& directoryEntry : m_DirectoryEntries)
		{
			const auto& path = directoryEntry.path();
			std::string filenameString = path.filename().string();

			if (!ContainsCaseInsensitive(filenameString, m_SearchFilter))
				continue;

			auto relativePath = std::filesystem::relative(path, assetPath, eqEc);
			std::string itemPathString = relativePath.string();
			std::replace(itemPathString.begin(), itemPathString.end(), '\\', '/');

			std::string absolutePathString = path.string();
			std::replace(absolutePathString.begin(), absolutePathString.end(), '\\', '/');

			ImGui::PushID(i++);

			std::error_code dirEc;
			bool isDir = directoryEntry.is_directory(dirEc);

			Ref<Texture2D> icon = m_FileIcon;
			if (isDir)
			{
				icon = m_DirectoryIcon;
			}
			else
			{
				std::string extension = ToLowerCopy(path.extension().string());
				if (extension == ".r2dscene") icon = m_SceneIcon;
				else if (extension == ".r2dprefab") icon = m_PrefabIcon;
				else if (extension == ".h" || extension == ".cpp") icon = m_CodeIcon;
				else if (extension == ".ttf" || extension == ".otf") icon = m_FontIcon;
				else if (extension == ".wav" || extension == ".mp3" || extension == ".ogg") icon = m_AudioIcon;
				else if (extension == ".png" || extension == ".jpg" || extension == ".jpeg") icon = m_ImageIcon;
				else if (extension == ".tmj") icon = m_MapIcon;
			}

			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));

			float columnWidth = ImGui::GetColumnWidth();
			float imageButtonWidth = m_ThumbnailSize;
			float imageCursorPosX = ImGui::GetCursorPosX() + (columnWidth - imageButtonWidth) * 0.5f;
			if (imageCursorPosX < ImGui::GetCursorPosX()) imageCursorPosX = ImGui::GetCursorPosX();
			ImGui::SetCursorPosX(imageCursorPosX);

			ImGui::ImageButton("btn", (ImTextureID)icon->GetRendererID(), { m_ThumbnailSize, m_ThumbnailSize }, { 0, 1 }, { 1, 0 });

			if (ImGui::BeginDragDropSource())
			{
				const char* itemPath = itemPathString.c_str();
				ImGui::SetDragDropPayload("CONTENT_BROWSER_ITEM", itemPath, itemPathString.size() + 1);
				ImGui::Text("%s", filenameString.c_str());
				ImGui::EndDragDropSource();
			}

			ImGui::PopStyleColor();

			if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			{
				if (isDir)
					pendingDirectoryChange = path;
				else if (m_OnFileOpenCallback)
					m_OnFileOpenCallback(std::filesystem::path(absolutePathString));
			}

			if (ImGui::BeginPopupContextItem("CB_ItemContext"))
			{
				if (ImGui::MenuItem("Open"))
				{
					if (isDir)
						pendingDirectoryChange = path;
					else if (m_OnFileOpenCallback)
						m_OnFileOpenCallback(std::filesystem::path(absolutePathString));
				}
				if (ImGui::MenuItem("Rename"))
				{
					m_RenameTargetPath = path;
					std::snprintf(m_RenameBuffer, sizeof(m_RenameBuffer), "%s", filenameString.c_str());
					m_OpenRenamePopup = true;
				}
				if (ImGui::MenuItem("Delete"))
				{
					m_DeleteTargetPath = path;
					m_OpenDeletePopup = true;
				}
				ImGui::EndPopup();
			}

			float textWidth = ImGui::CalcTextSize(filenameString.c_str()).x;
			float textCursorPosX = ImGui::GetCursorPosX() + (columnWidth - textWidth) * 0.5f;
			if (textCursorPosX < ImGui::GetCursorPosX()) textCursorPosX = ImGui::GetCursorPosX();
			if (textWidth < columnWidth) ImGui::SetCursorPosX(textCursorPosX);

			ImGui::TextWrapped("%s", filenameString.c_str());

			ImGui::NextColumn();
			ImGui::PopID();
		}

		ImGui::Columns(1);

		if (!pendingDirectoryChange.empty())
		{
			m_CurrentDirectory = pendingDirectoryChange;
			RefreshDirectoryEntries();
		}

		if (ImGui::BeginPopupContextWindow("CB_WindowContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		{
			if (ImGui::MenuItem("New Folder"))
				m_OpenNewFolderPopup = true;
			if (ImGui::MenuItem("Refresh"))
				Refresh();
			ImGui::EndPopup();
		}

		ImGui::EndChild();

		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_HIERARCHY_ENTITY"))
			{
				Entity entity = *(Entity*)payload->Data;

				if (entity)
				{
					std::string filename = entity.GetComponent<TagComponent>().Tag + ".r2dprefab";
					std::filesystem::path filepath = m_CurrentDirectory / filename;

					SceneSerializer::SerializeEntityToPrefab(entity, filepath);

					UUID uuid = UUID();
					AssetRegistry::RegisterAsset(uuid, filepath);
					RefreshDirectoryEntries();
				}
			}
			ImGui::EndDragDropTarget();
		}

		ImGui::Columns(1);

		DrawModals();

		ImGui::End();
	}

}