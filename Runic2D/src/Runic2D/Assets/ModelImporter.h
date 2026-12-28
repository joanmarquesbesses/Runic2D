#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Renderer/3D/Mesh.h"
#include "Runic2D/Renderer/Core/Texture.h"

#include <glm/glm.hpp>
#include <vector>
#include <string>
#include <cstdint>

namespace Runic2D {

	struct ImportedTextureData
	{
		uint32_t Width = 0;
		uint32_t Height = 0;
		std::vector<uint8_t> Pixels; // RGBA8
		TextureFilter Filter = TextureFilter::Linear;
		TextureWrap Wrap = TextureWrap::Repeat;
		bool IsValid() const { return Width > 0 && Height > 0 && !Pixels.empty(); }
	};

	struct ImportedMaterialData
	{
		std::string Name = "Material";
		glm::vec4 AlbedoColor = { 1.0f, 1.0f, 1.0f, 1.0f };
		float Metallic = 0.0f;
		float Roughness = 0.5f;
		glm::vec3 EmissiveColor = { 0.0f, 0.0f, 0.0f };
		float EmissiveIntensity = 1.0f;
		bool TwoSided = false;
		MaterialAlphaMode AlphaMode = MaterialAlphaMode::Opaque;
		float AlphaCutoff = 0.5f;

		int AlbedoTextureIndex = -1;
		int NormalTextureIndex = -1;
		int MetallicRoughnessTextureIndex = -1;
		int EmissiveTextureIndex = -1;
	};

	struct ImportedGeometryData
	{
		std::vector<MeshVertex> Vertices;
		std::vector<uint32_t> Indices;
		AABB BoundingBox;
		bool HasSkinData = false;
	};

	struct ImportedSubmeshData
	{
		std::string Name;
		int GeometryIndex = -1;
		uint32_t MaterialIndex = 0;
		glm::mat4 LocalTransform = glm::mat4(1.0f);
		bool IsSkinned = false;
		int NodeIndex = -1;
	};

	struct ImportedModelData
	{
		bool Success = false;
		std::vector<ImportedGeometryData> Geometries;
		std::vector<ImportedSubmeshData> Submeshes;
		std::vector<ImportedMaterialData> Materials;
		std::vector<ImportedTextureData> Textures;
		SkeletonData Skeleton;
	};

	class RUNIC_API ModelImporter
	{
	public:
		static ImportedModelData Import(const std::string& filepath);
	};

}