#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Assets/Asset.h"
#include "Runic2D/Renderer/Core/VertexArray.h"
#include "Runic2D/Renderer/3D/Material.h"
#include "Runic2D/Renderer/3D/Animation3D.h"

#include <glm/glm.hpp>
#include <vector>
#include <string>
#include <atomic>
#include <memory>
#include <cfloat>

namespace Runic2D {

	struct MeshVertex
	{
		glm::vec3 Position{ 0.0f };
		glm::vec3 Normal{ 0.0f, 1.0f, 0.0f };
		glm::vec2 TexCoord{ 0.0f };
		glm::vec4 Tangent{ 1.0f, 0.0f, 0.0f, 1.0f };
		glm::ivec4 BoneIDs{ -1, -1, -1, -1 };
		glm::vec4 BoneWeights{ 0.0f };
	};

	struct AABB
	{
		glm::vec3 Min{ FLT_MAX };
		glm::vec3 Max{ -FLT_MAX };

		void Expand(const glm::vec3& p)
		{
			Min = glm::min(Min, p);
			Max = glm::max(Max, p);
		}

		bool IsValid() const
		{
			return Min.x <= Max.x && Min.y <= Max.y && Min.z <= Max.z;
		}
	};

	struct Submesh
	{
		std::string Name;
		Ref<VertexArray> VAO;
		uint32_t MaterialIndex = 0;
		uint32_t VertexCount = 0;
		uint32_t IndexCount = 0;
		glm::mat4 LocalTransform = glm::mat4(1.0f);
		AABB BoundingBox;
		bool IsSkinned = false;
		int NodeIndex = -1;
	};

	enum class AssetLoadState
	{
		Unloaded = 0,
		Loading,
		Loaded,
		Failed
	};

	class RUNIC_API Mesh : public Asset, public std::enable_shared_from_this<Mesh>
	{
	public:
		Mesh() = default;
		Mesh(const std::string& filepath);
		virtual ~Mesh() = default;

		static Ref<Mesh> Create(const std::string& filepath);

		AssetLoadState GetLoadState() const { return m_LoadState.load(); }
		bool IsLoaded() const { return m_LoadState.load() == AssetLoadState::Loaded; }
		bool IsLoading() const { return m_LoadState.load() == AssetLoadState::Loading; }
		bool HasFailed() const { return m_LoadState.load() == AssetLoadState::Failed; }

		const std::string& GetFilepath() const { return m_Filepath; }
		const std::vector<Submesh>& GetSubmeshes() const { return m_Submeshes; }
		const std::vector<Ref<Material>>& GetMaterials() const { return m_Materials; }
		std::vector<Ref<Material>>& GetMaterials() { return m_Materials; }
		const AABB& GetBoundingBox() const { return m_BoundingBox; }

		const SkeletonData& GetSkeleton() const { return m_Skeleton; }
		bool HasSkeleton() const { return m_Skeleton.IsValid(); }

	private:
		void LoadAsync();

	private:
		std::string m_Filepath;
		std::atomic<AssetLoadState> m_LoadState{ AssetLoadState::Unloaded };

		std::vector<Submesh> m_Submeshes;
		std::vector<Ref<Material>> m_Materials;
		AABB m_BoundingBox;

		SkeletonData m_Skeleton;
	};

}