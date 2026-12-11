#include "R2Dpch.h"
#include "ModelImporter.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#define TINYOBJLOADER_IMPLEMENTATION
#define TINYOBJLOADER_DISABLE_FAST_FLOAT
#include <tinyobjloader.h>

#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include "stb_image.h"

#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <filesystem>
#include <unordered_map>

namespace Runic2D {

	namespace Utils {

		static void ComputeNormals(std::vector<MeshVertex>& vertices, const std::vector<uint32_t>& indices)
		{
			for (auto& v : vertices)
				v.Normal = glm::vec3(0.0f);

			for (size_t i = 0; i + 2 < indices.size(); i += 3)
			{
				uint32_t i0 = indices[i];
				uint32_t i1 = indices[i + 1];
				uint32_t i2 = indices[i + 2];

				const glm::vec3& p0 = vertices[i0].Position;
				const glm::vec3& p1 = vertices[i1].Position;
				const glm::vec3& p2 = vertices[i2].Position;

				glm::vec3 faceNormal = glm::cross(p1 - p0, p2 - p0);
				vertices[i0].Normal += faceNormal;
				vertices[i1].Normal += faceNormal;
				vertices[i2].Normal += faceNormal;
			}

			for (auto& v : vertices)
			{
				if (glm::length(v.Normal) > 0.0001f)
					v.Normal = glm::normalize(v.Normal);
				else
					v.Normal = glm::vec3(0.0f, 1.0f, 0.0f);
			}
		}

		static void ComputeTangents(std::vector<MeshVertex>& vertices, const std::vector<uint32_t>& indices)
		{
			std::vector<glm::vec3> tanAccum(vertices.size(), glm::vec3(0.0f));
			std::vector<glm::vec3> bitanAccum(vertices.size(), glm::vec3(0.0f));

			for (size_t i = 0; i + 2 < indices.size(); i += 3)
			{
				uint32_t i0 = indices[i];
				uint32_t i1 = indices[i + 1];
				uint32_t i2 = indices[i + 2];

				const MeshVertex& v0 = vertices[i0];
				const MeshVertex& v1 = vertices[i1];
				const MeshVertex& v2 = vertices[i2];

				glm::vec3 edge1 = v1.Position - v0.Position;
				glm::vec3 edge2 = v2.Position - v0.Position;
				glm::vec2 deltaUV1 = v1.TexCoord - v0.TexCoord;
				glm::vec2 deltaUV2 = v2.TexCoord - v0.TexCoord;

				float denom = (deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y);
				if (std::abs(denom) < 1e-6f)
					continue;

				float f = 1.0f / denom;
				glm::vec3 tangent = f * (deltaUV2.y * edge1 - deltaUV1.y * edge2);
				glm::vec3 bitangent = f * (-deltaUV2.x * edge1 + deltaUV1.x * edge2);

				tanAccum[i0] += tangent;   bitanAccum[i0] += bitangent;
				tanAccum[i1] += tangent;   bitanAccum[i1] += bitangent;
				tanAccum[i2] += tangent;   bitanAccum[i2] += bitangent;
			}

			for (size_t i = 0; i < vertices.size(); ++i)
			{
				const glm::vec3& n = vertices[i].Normal;
				const glm::vec3& t = tanAccum[i];
				glm::vec3 orthoT = t - n * glm::dot(n, t);
				if (glm::length(orthoT) > 0.0001f)
				{
					orthoT = glm::normalize(orthoT);
					float handedness = (glm::dot(glm::cross(n, orthoT), bitanAccum[i]) < 0.0f) ? -1.0f : 1.0f;
					vertices[i].Tangent = glm::vec4(orthoT, handedness);
				}
				else
				{
					vertices[i].Tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
				}
			}
		}

		static ImportedTextureData DecodeImageFromMemory(const uint8_t* buffer, size_t size)
		{
			ImportedTextureData tex;
			if (!buffer || size == 0)
				return tex;

			int w = 0, h = 0, channels = 0;
			stbi_set_flip_vertically_on_load(true);
			stbi_uc* pixels = stbi_load_from_memory(buffer, (int)size, &w, &h, &channels, 4);
			if (!pixels)
				return tex;

			tex.Width = (uint32_t)w;
			tex.Height = (uint32_t)h;
			tex.Pixels.assign(pixels, pixels + (size_t)w * h * 4);
			stbi_image_free(pixels);
			return tex;
		}

		static ImportedTextureData DecodeImageFromFile(const std::string& path)
		{
			ImportedTextureData tex;
			if (path.empty() || !std::filesystem::exists(path))
				return tex;

			int w = 0, h = 0, channels = 0;
			stbi_set_flip_vertically_on_load(true);
			stbi_uc* pixels = stbi_load(path.c_str(), &w, &h, &channels, 4);
			if (!pixels)
				return tex;

			tex.Width = (uint32_t)w;
			tex.Height = (uint32_t)h;
			tex.Pixels.assign(pixels, pixels + (size_t)w * h * 4);
			stbi_image_free(pixels);
			return tex;
		}

		static std::vector<uint8_t> DecodeBase64(const char* input)
		{
			static const int T[256] = {
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
				52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
				-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
				15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
				-1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
				41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
				-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
			};

			std::vector<uint8_t> out;
			int val = 0, valb = -8;
			for (const unsigned char* p = (const unsigned char*)input; *p; ++p)
			{
				int d = T[*p];
				if (d == -1) continue;
				val = (val << 6) + d;
				valb += 6;
				if (valb >= 0)
				{
					out.push_back((uint8_t)((val >> valb) & 0xFF));
					valb -= 8;
				}
			}
			return out;
		}

	} // namespace Utils

	static ImportedModelData ImportGLTF(const std::string& filepath)
	{
		ImportedModelData result;

		cgltf_options options = {};
		cgltf_data* data = nullptr;
		cgltf_result res = cgltf_parse_file(&options, filepath.c_str(), &data);
		if (res != cgltf_result_success)
		{
			R2D_CORE_ERROR("ModelImporter: Error parsejant glTF '{0}'", filepath);
			return result;
		}

		res = cgltf_load_buffers(&options, data, filepath.c_str());
		if (res != cgltf_result_success)
		{
			R2D_CORE_ERROR("ModelImporter: Error carregant buffers glTF '{0}'", filepath);
			cgltf_free(data);
			return result;
		}

		std::filesystem::path baseDir = std::filesystem::path(filepath).parent_path();
		std::unordered_map<const cgltf_image*, int> imageCache;

		auto getOrLoadTexture = [&](const cgltf_texture_view& view) -> int
			{
				if (!view.texture || !view.texture->image)
					return -1;

				const cgltf_image* img = view.texture->image;
				auto it = imageCache.find(img);
				if (it != imageCache.end())
					return it->second;

				ImportedTextureData texData;
				if (img->buffer_view)
				{
					const uint8_t* ptr = cgltf_buffer_view_data(img->buffer_view);
					texData = Utils::DecodeImageFromMemory(ptr, img->buffer_view->size);
				}
				else if (img->uri)
				{
					if (std::strncmp(img->uri, "data:", 5) == 0)
					{
						const char* comma = std::strchr(img->uri, ',');
						if (comma)
						{
							std::vector<uint8_t> rawBytes = Utils::DecodeBase64(comma + 1);
							texData = Utils::DecodeImageFromMemory(rawBytes.data(), rawBytes.size());
						}
					}
					else
					{
						std::string uriCopy = img->uri;
						cgltf_decode_uri(uriCopy.data());
						std::filesystem::path texPath = baseDir / std::string(uriCopy.c_str());
						texData = Utils::DecodeImageFromFile(texPath.string());
					}
				}

				if (view.texture->sampler)
				{
					if (view.texture->sampler->mag_filter == cgltf_filter_type_nearest)
						texData.Filter = TextureFilter::Nearest;
					if (view.texture->sampler->wrap_s == cgltf_wrap_mode_clamp_to_edge)
						texData.Wrap = TextureWrap::ClampToEdge;
				}

				if (!texData.IsValid())
				{
					imageCache[img] = -1;
					return -1;
				}

				int texIndex = (int)result.Textures.size();
				result.Textures.push_back(std::move(texData));
				imageCache[img] = texIndex;
				return texIndex;
			};

		std::unordered_map<const cgltf_material*, uint32_t> materialCache;
		auto getOrCreateMaterial = [&](const cgltf_material* mat) -> uint32_t
			{
				if (!mat)
				{
					if (result.Materials.empty())
						result.Materials.emplace_back();
					return 0;
				}

				auto it = materialCache.find(mat);
				if (it != materialCache.end())
					return it->second;

				ImportedMaterialData matData;
				matData.Name = mat->name ? mat->name : "Material";
				matData.TwoSided = (mat->double_sided != 0);
				matData.AlphaCutoff = (mat->alpha_mode == cgltf_alpha_mode_mask) ? mat->alpha_cutoff : 0.0f;

				if (mat->has_pbr_metallic_roughness)
				{
					const auto& pbr = mat->pbr_metallic_roughness;
					matData.AlbedoColor = { pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2], pbr.base_color_factor[3] };
					matData.Metallic = pbr.metallic_factor;
					matData.Roughness = pbr.roughness_factor;
					matData.AlbedoTextureIndex = getOrLoadTexture(pbr.base_color_texture);
					matData.MetallicRoughnessTextureIndex = getOrLoadTexture(pbr.metallic_roughness_texture);
				}

				matData.NormalTextureIndex = getOrLoadTexture(mat->normal_texture);
				matData.EmissiveTextureIndex = getOrLoadTexture(mat->emissive_texture);
				matData.EmissiveColor = { mat->emissive_factor[0], mat->emissive_factor[1], mat->emissive_factor[2] };
				if (mat->has_emissive_strength)
					matData.EmissiveIntensity = mat->emissive_strength.emissive_strength;

				uint32_t matIdx = (uint32_t)result.Materials.size();
				result.Materials.push_back(std::move(matData));
				materialCache[mat] = matIdx;
				return matIdx;
			};

		auto processMesh = [&](const cgltf_mesh* mesh, const glm::mat4& worldMatrix, const std::string& nodeName)
			{
				for (cgltf_size p = 0; p < mesh->primitives_count; ++p)
				{
					const cgltf_primitive& prim = mesh->primitives[p];
					if (prim.type != cgltf_primitive_type_triangles)
						continue;

					const cgltf_accessor* posAcc = nullptr;
					const cgltf_accessor* normAcc = nullptr;
					const cgltf_accessor* uvAcc = nullptr;
					const cgltf_accessor* tanAcc = nullptr;

					for (cgltf_size a = 0; a < prim.attributes_count; ++a)
					{
						const cgltf_attribute& attr = prim.attributes[a];
						if (attr.type == cgltf_attribute_type_position)
							posAcc = attr.data;
						else if (attr.type == cgltf_attribute_type_normal)
							normAcc = attr.data;
						else if (attr.type == cgltf_attribute_type_texcoord && attr.index == 0)
							uvAcc = attr.data;
						else if (attr.type == cgltf_attribute_type_tangent)
							tanAcc = attr.data;
					}

					if (!posAcc || posAcc->count == 0)
						continue;

					ImportedSubmeshData submesh;
					submesh.Name = mesh->name ? mesh->name : nodeName;
					submesh.LocalTransform = worldMatrix;
					submesh.MaterialIndex = getOrCreateMaterial(prim.material);
					submesh.Vertices.resize(posAcc->count);

					for (cgltf_size v = 0; v < posAcc->count; ++v)
					{
						MeshVertex& vert = submesh.Vertices[v];
						cgltf_accessor_read_float(posAcc, v, glm::value_ptr(vert.Position), 3);
						submesh.BoundingBox.Expand(vert.Position);

						if (normAcc)
							cgltf_accessor_read_float(normAcc, v, glm::value_ptr(vert.Normal), 3);

						if (uvAcc)
						{
							cgltf_accessor_read_float(uvAcc, v, glm::value_ptr(vert.TexCoord), 2);
							// glTF té UV origen a dalt-esquerra; fem flip per coincidir amb stb_image flip=true
							vert.TexCoord.y = 1.0f - vert.TexCoord.y;
						}

						if (tanAcc)
						{
							float t4[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
							cgltf_accessor_read_float(tanAcc, v, t4, 4);
							vert.Tangent = { t4[0], t4[1], t4[2], t4[3] };
						}
					}

					if (prim.indices)
					{
						submesh.Indices.resize(prim.indices->count);
						for (cgltf_size idx = 0; idx < prim.indices->count; ++idx)
							submesh.Indices[idx] = (uint32_t)cgltf_accessor_read_index(prim.indices, idx);
					}
					else
					{
						submesh.Indices.resize(posAcc->count);
						for (cgltf_size idx = 0; idx < posAcc->count; ++idx)
							submesh.Indices[idx] = (uint32_t)idx;
					}

					if (!normAcc)
						Utils::ComputeNormals(submesh.Vertices, submesh.Indices);
					if (!tanAcc)
						Utils::ComputeTangents(submesh.Vertices, submesh.Indices);

					result.Submeshes.push_back(std::move(submesh));
				}
			};

		if (data->nodes_count > 0)
		{
			for (cgltf_size n = 0; n < data->nodes_count; ++n)
			{
				const cgltf_node* node = &data->nodes[n];
				if (!node->mesh)
					continue;

				glm::mat4 worldTransform(1.0f);
				cgltf_node_transform_world(node, glm::value_ptr(worldTransform));
				std::string nodeName = node->name ? node->name : ("Node_" + std::to_string(n));
				processMesh(node->mesh, worldTransform, nodeName);
			}
		}
		else
		{
			for (cgltf_size m = 0; m < data->meshes_count; ++m)
				processMesh(&data->meshes[m], glm::mat4(1.0f), "Mesh_" + std::to_string(m));
		}

		if (result.Materials.empty())
			result.Materials.emplace_back();

		cgltf_free(data);
		result.Success = !result.Submeshes.empty();
		return result;
	}

	struct ObjIndexKey
	{
		int v, vn, vt;
		bool operator==(const ObjIndexKey& other) const
		{
			return v == other.v && vn == other.vn && vt == other.vt;
		}
	};

	struct ObjIndexKeyHash
	{
		size_t operator()(const ObjIndexKey& k) const
		{
			size_t h1 = std::hash<int>{}(k.v);
			size_t h2 = std::hash<int>{}(k.vn);
			size_t h3 = std::hash<int>{}(k.vt);
			return h1 ^ (h2 << 1) ^ (h3 << 2);
		}
	};

	static ImportedModelData ImportOBJ(const std::string& filepath)
	{
		ImportedModelData result;

		tinyobj::ObjReaderConfig config;
		config.triangulate = true;
		config.mtl_search_path = std::filesystem::path(filepath).parent_path().string();

		tinyobj::ObjReader reader;
		if (!reader.ParseFromFile(filepath, config))
		{
			if (!reader.Error().empty())
				R2D_CORE_ERROR("ModelImporter OBJ error: {0}", reader.Error());
			return result;
		}
		if (!reader.Warning().empty())
			R2D_CORE_WARN("ModelImporter OBJ warning: {0}", reader.Warning());

		const auto& attrib = reader.GetAttrib();
		const auto& shapes = reader.GetShapes();
		const auto& materials = reader.GetMaterials();

		std::filesystem::path baseDir = std::filesystem::path(filepath).parent_path();
		std::unordered_map<std::string, int> texCache;

		auto loadObjTexture = [&](const std::string& texName) -> int
			{
				if (texName.empty())
					return -1;

				std::filesystem::path fullPath = std::filesystem::path(texName).is_absolute()
					? std::filesystem::path(texName)
					: (baseDir / texName);
				std::string key = fullPath.string();

				auto it = texCache.find(key);
				if (it != texCache.end())
					return it->second;

				ImportedTextureData texData = Utils::DecodeImageFromFile(key);
				if (!texData.IsValid())
				{
					texCache[key] = -1;
					return -1;
				}

				int idx = (int)result.Textures.size();
				result.Textures.push_back(std::move(texData));
				texCache[key] = idx;
				return idx;
			};

		if (materials.empty())
		{
			result.Materials.emplace_back();
		}
		else
		{
			for (const auto& m : materials)
			{
				ImportedMaterialData mat;
				mat.Name = m.name.empty() ? "Material" : m.name;
				mat.AlbedoColor = { m.diffuse[0], m.diffuse[1], m.diffuse[2], m.dissolve };
				mat.Metallic = m.metallic;
				mat.Roughness = m.roughness > 0.0f ? m.roughness : 0.5f;
				mat.EmissiveColor = { m.emission[0], m.emission[1], m.emission[2] };
				mat.AlbedoTextureIndex = loadObjTexture(m.diffuse_texname);
				mat.NormalTextureIndex = loadObjTexture(!m.normal_texname.empty() ? m.normal_texname : m.bump_texname);
				mat.EmissiveTextureIndex = loadObjTexture(m.emissive_texname);
				result.Materials.push_back(std::move(mat));
			}
		}

		for (const auto& shape : shapes)
		{
			// Agrupem les cares per material_id per suportar múltiples materials dins d'un mateix shape
			std::unordered_map<int, ImportedSubmeshData> submeshesByMat;
			std::unordered_map<int, std::unordered_map<ObjIndexKey, uint32_t, ObjIndexKeyHash>> vertexMaps;

			size_t indexOffset = 0;
			bool hasNormals = !attrib.normals.empty();

			for (size_t f = 0; f < shape.mesh.num_face_vertices.size(); ++f)
			{
				size_t fv = shape.mesh.num_face_vertices[f];
				if (fv != 3)
				{
					indexOffset += fv;
					continue;
				}

				int matID = (f < shape.mesh.material_ids.size()) ? shape.mesh.material_ids[f] : -1;
				int resolvedMatID = (matID >= 0 && matID < (int)result.Materials.size()) ? matID : 0;

				auto& submesh = submeshesByMat[resolvedMatID];
				if (submesh.Name.empty())
				{
					submesh.Name = shape.name.empty() ? "Submesh" : shape.name;
					submesh.MaterialIndex = (uint32_t)resolvedMatID;
				}

				auto& uniqueVerts = vertexMaps[resolvedMatID];

				for (size_t v = 0; v < 3; ++v)
				{
					tinyobj::index_t idx = shape.mesh.indices[indexOffset + v];
					ObjIndexKey key{ idx.vertex_index, idx.normal_index, idx.texcoord_index };

					auto found = uniqueVerts.find(key);
					if (found != uniqueVerts.end())
					{
						submesh.Indices.push_back(found->second);
						continue;
					}

					MeshVertex vert;
					if (idx.vertex_index >= 0)
					{
						vert.Position = {
							attrib.vertices[3 * idx.vertex_index + 0],
							attrib.vertices[3 * idx.vertex_index + 1],
							attrib.vertices[3 * idx.vertex_index + 2]
						};
						submesh.BoundingBox.Expand(vert.Position);
					}

					if (idx.normal_index >= 0 && hasNormals)
					{
						vert.Normal = {
							attrib.normals[3 * idx.normal_index + 0],
							attrib.normals[3 * idx.normal_index + 1],
							attrib.normals[3 * idx.normal_index + 2]
						};
					}

					if (idx.texcoord_index >= 0 && !attrib.texcoords.empty())
					{
						vert.TexCoord = {
							attrib.texcoords[2 * idx.texcoord_index + 0],
							attrib.texcoords[2 * idx.texcoord_index + 1]
						};
					}

					uint32_t newIndex = (uint32_t)submesh.Vertices.size();
					submesh.Vertices.push_back(vert);
					uniqueVerts[key] = newIndex;
					submesh.Indices.push_back(newIndex);
				}

				indexOffset += fv;
			}

			for (auto& [matIdx, submesh] : submeshesByMat)
			{
				if (submesh.Indices.empty())
					continue;

				if (!hasNormals)
					Utils::ComputeNormals(submesh.Vertices, submesh.Indices);
				Utils::ComputeTangents(submesh.Vertices, submesh.Indices);

				result.Submeshes.push_back(std::move(submesh));
			}
		}

		result.Success = !result.Submeshes.empty();
		return result;
	}

	ImportedModelData ModelImporter::Import(const std::string& filepath)
	{
		std::filesystem::path path(filepath);
		std::string ext = path.extension().string();
		std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

		if (ext == ".gltf" || ext == ".glb")
			return ImportGLTF(filepath);

		if (ext == ".obj")
			return ImportOBJ(filepath);

		R2D_CORE_ERROR("ModelImporter: Format no suportat '{0}'", ext);
		return {};
	}

}