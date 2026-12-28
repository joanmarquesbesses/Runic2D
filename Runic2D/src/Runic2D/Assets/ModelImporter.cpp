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
				if (mat->alpha_mode == cgltf_alpha_mode_mask)
				{
					matData.AlphaMode = MaterialAlphaMode::Mask;
					matData.AlphaCutoff = (mat->alpha_cutoff > 0.0f) ? mat->alpha_cutoff : 0.5f;
				}
				else if (mat->alpha_mode == cgltf_alpha_mode_blend)
				{
					matData.AlphaMode = MaterialAlphaMode::Blend;
					matData.AlphaCutoff = 0.5f;
				}
				else
				{
					matData.AlphaMode = MaterialAlphaMode::Opaque;
					matData.AlphaCutoff = 0.5f;
				}

				if (mat->has_pbr_metallic_roughness)
				{
					const auto& pbr = mat->pbr_metallic_roughness;
					matData.AlbedoColor = { pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2], pbr.base_color_factor[3] };
					matData.Metallic = pbr.metallic_factor;
					matData.Roughness = pbr.roughness_factor;
					matData.AlbedoTextureIndex = getOrLoadTexture(pbr.base_color_texture);
					matData.MetallicRoughnessTextureIndex = getOrLoadTexture(pbr.metallic_roughness_texture);
				}
				else if (mat->has_pbr_specular_glossiness)
				{
					const auto& sg = mat->pbr_specular_glossiness;
					matData.AlbedoColor = { sg.diffuse_factor[0], sg.diffuse_factor[1], sg.diffuse_factor[2], sg.diffuse_factor[3] };
					matData.Metallic = 0.0f;
					matData.Roughness = std::clamp(1.0f - sg.glossiness_factor, 0.05f, 1.0f);
					matData.AlbedoTextureIndex = getOrLoadTexture(sg.diffuse_texture);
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

		std::unordered_map<const cgltf_primitive*, int> geometryCache;

		auto getOrCreateGeometry = [&](const cgltf_primitive& prim) -> int
			{
				auto it = geometryCache.find(&prim);
				if (it != geometryCache.end())
					return it->second;

				const cgltf_accessor* posAcc = nullptr;
				const cgltf_accessor* normAcc = nullptr;
				const cgltf_accessor* uvAcc = nullptr;
				const cgltf_accessor* tanAcc = nullptr;
				const cgltf_accessor* jointsAcc = nullptr;
				const cgltf_accessor* weightsAcc = nullptr;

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
					else if (attr.type == cgltf_attribute_type_joints && attr.index == 0)
						jointsAcc = attr.data;
					else if (attr.type == cgltf_attribute_type_weights && attr.index == 0)
						weightsAcc = attr.data;
				}

				if (!posAcc || posAcc->count == 0)
				{
					geometryCache[&prim] = -1;
					return -1;
				}

				ImportedGeometryData geom;
				geom.HasSkinData = (jointsAcc != nullptr && weightsAcc != nullptr);
				geom.Vertices.resize(posAcc->count);

				for (cgltf_size v = 0; v < posAcc->count; ++v)
				{
					MeshVertex& vert = geom.Vertices[v];
					cgltf_accessor_read_float(posAcc, v, glm::value_ptr(vert.Position), 3);
					geom.BoundingBox.Expand(vert.Position);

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

					if (geom.HasSkinData)
					{
						cgltf_uint j4[4] = { 0, 0, 0, 0 };
						float w4[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
						cgltf_accessor_read_uint(jointsAcc, v, j4, 4);
						cgltf_accessor_read_float(weightsAcc, v, w4, 4);

						float wSum = w4[0] + w4[1] + w4[2] + w4[3];
						if (wSum > 0.0001f)
						{
							for (int k = 0; k < 4; ++k)
							{
								w4[k] /= wSum;
								vert.BoneIDs[k] = (w4[k] > 0.0f && j4[k] < MAX_BONES_3D) ? (int)j4[k] : -1;
								vert.BoneWeights[k] = (vert.BoneIDs[k] >= 0) ? w4[k] : 0.0f;
							}
						}
					}
				}

				if (prim.indices)
				{
					geom.Indices.resize(prim.indices->count);
					for (cgltf_size idx = 0; idx < prim.indices->count; ++idx)
						geom.Indices[idx] = (uint32_t)cgltf_accessor_read_index(prim.indices, idx);
				}
				else
				{
					geom.Indices.resize(posAcc->count);
					for (cgltf_size idx = 0; idx < posAcc->count; ++idx)
						geom.Indices[idx] = (uint32_t)idx;
				}

				if (!normAcc)
					Utils::ComputeNormals(geom.Vertices, geom.Indices);
				if (!tanAcc)
					Utils::ComputeTangents(geom.Vertices, geom.Indices);

				int geomIdx = (int)result.Geometries.size();
				result.Geometries.push_back(std::move(geom));
				geometryCache[&prim] = geomIdx;
				return geomIdx;
			};

		auto processMesh = [&](const cgltf_mesh* mesh, const glm::mat4& worldMatrix, const std::string& nodeName, bool isSkinned, int nodeIndex)
			{
				for (cgltf_size p = 0; p < mesh->primitives_count; ++p)
				{
					const cgltf_primitive& prim = mesh->primitives[p];
					if (prim.type != cgltf_primitive_type_triangles)
						continue;

					int geomIdx = getOrCreateGeometry(prim);
					if (geomIdx < 0)
						continue;

					ImportedSubmeshData submesh;
					submesh.Name = mesh->name ? mesh->name : nodeName;
					submesh.GeometryIndex = geomIdx;
					submesh.IsSkinned = isSkinned && result.Geometries[geomIdx].HasSkinData;
					submesh.NodeIndex = nodeIndex;
					submesh.LocalTransform = submesh.IsSkinned ? glm::mat4(1.0f) : worldMatrix;
					submesh.MaterialIndex = getOrCreateMaterial(prim.material);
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
				processMesh(node->mesh, worldTransform, nodeName, node->skin != nullptr, (int)n);
			}
		}
		else
		{
			for (cgltf_size m = 0; m < data->meshes_count; ++m)
				processMesh(&data->meshes[m], glm::mat4(1.0f), "Mesh_" + std::to_string(m), false, -1);
		}

		// Carreguem jerarquia de nodes, skin i clips d'animació si el glTF en té
		if (data->nodes_count > 0 && (data->skins_count > 0 || data->animations_count > 0))
		{
			auto nodeToIndex = [&](const cgltf_node* node) -> int
				{
					if (!node) return -1;
					if (node >= data->nodes && node < data->nodes + data->nodes_count)
						return (int)(node - data->nodes);
					return -1;
				};

			result.Skeleton.Nodes.resize(data->nodes_count);
			for (cgltf_size n = 0; n < data->nodes_count; ++n)
			{
				const cgltf_node* srcNode = &data->nodes[n];
				SkeletonNode& dstNode = result.Skeleton.Nodes[n];
				dstNode.Name = srcNode->name ? srcNode->name : ("Node_" + std::to_string(n));
				dstNode.ParentIndex = nodeToIndex(srcNode->parent);

				dstNode.DefaultTranslation = { srcNode->translation[0], srcNode->translation[1], srcNode->translation[2] };
				dstNode.DefaultRotation = glm::normalize(glm::quat(srcNode->rotation[3], srcNode->rotation[0], srcNode->rotation[1], srcNode->rotation[2]));
				dstNode.DefaultScale = { srcNode->scale[0], srcNode->scale[1], srcNode->scale[2] };

				dstNode.HasMatrix = (srcNode->has_matrix != 0);
				cgltf_node_transform_local(srcNode, glm::value_ptr(dstNode.DefaultLocalMatrix));
			}

			// Ordre topològic (pares sempre abans que fills)
			std::vector<uint8_t> visited(data->nodes_count, 0);
			std::function<void(int)> visitNode = [&](int idx)
				{
					if (idx < 0 || idx >= (int)data->nodes_count || visited[idx])
						return;
					if (result.Skeleton.Nodes[idx].ParentIndex >= 0)
						visitNode(result.Skeleton.Nodes[idx].ParentIndex);
					if (!visited[idx])
					{
						visited[idx] = 1;
						result.Skeleton.TopologicalOrder.push_back(idx);
					}
				};
			for (int i = 0; i < (int)data->nodes_count; ++i)
				visitNode(i);

			if (data->skins_count > 0)
			{
				const cgltf_skin* skin = &data->skins[0];
				if (skin->joints_count > MAX_BONES_3D)
					R2D_CORE_WARN("ModelImporter: '{0}' té {1} ossos (màxim suportat {2})", filepath, skin->joints_count, MAX_BONES_3D);

				cgltf_size boneCount = std::min<cgltf_size>(skin->joints_count, MAX_BONES_3D);
				result.Skeleton.Bones.resize(boneCount);
				for (cgltf_size b = 0; b < boneCount; ++b)
				{
					result.Skeleton.Bones[b].NodeIndex = nodeToIndex(skin->joints[b]);
					if (skin->inverse_bind_matrices && b < skin->inverse_bind_matrices->count)
					{
						cgltf_accessor_read_float(
							skin->inverse_bind_matrices,
							b,
							glm::value_ptr(result.Skeleton.Bones[b].InverseBindMatrix),
							16
						);
					}
				}

				// Precalculem la Bind Pose per defecte (per pintar correctament sense Animator3DComponent)
				std::vector<glm::mat4> globalBindTransforms(data->nodes_count, glm::mat4(1.0f));
				for (int nodeIdx : result.Skeleton.TopologicalOrder)
				{
					int parentIdx = result.Skeleton.Nodes[nodeIdx].ParentIndex;
					if (parentIdx >= 0 && parentIdx < (int)data->nodes_count)
						globalBindTransforms[nodeIdx] = globalBindTransforms[parentIdx] * result.Skeleton.Nodes[nodeIdx].DefaultLocalMatrix;
					else
						globalBindTransforms[nodeIdx] = result.Skeleton.Nodes[nodeIdx].DefaultLocalMatrix;
				}

				result.Skeleton.BindPoseMatrices.resize(boneCount);
				for (size_t b = 0; b < boneCount; ++b)
				{
					int nodeIdx = result.Skeleton.Bones[b].NodeIndex;
					if (nodeIdx >= 0 && nodeIdx < (int)data->nodes_count)
						result.Skeleton.BindPoseMatrices[b] = globalBindTransforms[nodeIdx] * result.Skeleton.Bones[b].InverseBindMatrix;
					else
						result.Skeleton.BindPoseMatrices[b] = glm::mat4(1.0f);
				}

				// Precalculem les AABB locals de cada os (en espai de l'os) i l'AABB de la Bind Pose
				for (const auto& sub : result.Submeshes)
				{
					if (!sub.IsSkinned || sub.GeometryIndex < 0 || sub.GeometryIndex >= (int)result.Geometries.size())
						continue;

					const auto& verts = result.Geometries[sub.GeometryIndex].Vertices;
					for (const auto& vert : verts)
					{
						float totalWeight = 0.0f;
						for (int k = 0; k < 4; ++k)
						{
							int b = vert.BoneIDs[k];
							float w = vert.BoneWeights[k];
							if (b >= 0 && b < (int)boneCount && w > 0.0f)
							{
								glm::vec3 boneLocalPos = glm::vec3(result.Skeleton.Bones[b].InverseBindMatrix * glm::vec4(vert.Position, 1.0f));
								result.Skeleton.Bones[b].LocalBounds.Expand(boneLocalPos);
								totalWeight += w;
							}
						}

						if (totalWeight <= 0.0001f)
							result.Skeleton.UnweightedSkinnedBounds.Expand(vert.Position);
					}
				}

				result.Skeleton.BindPoseBounds = ComputeSkinnedBounds(result.Skeleton, globalBindTransforms);
			}

			// Clips d'animació
			result.Skeleton.Clips.reserve(data->animations_count);
			for (cgltf_size a = 0; a < data->animations_count; ++a)
			{
				const cgltf_animation* anim = &data->animations[a];
				AnimationClip clip;
				clip.Name = (anim->name && anim->name[0] != '\0') ? anim->name : ("Clip_" + std::to_string(a));

				std::unordered_map<int, size_t> nodeToChannelIdx;
				for (cgltf_size c = 0; c < anim->channels_count; ++c)
				{
					const cgltf_animation_channel& ch = anim->channels[c];
					if (!ch.sampler || !ch.sampler->input || !ch.sampler->output || !ch.target_node)
						continue;

					int targetIdx = nodeToIndex(ch.target_node);
					if (targetIdx < 0)
						continue;

					if (ch.target_path != cgltf_animation_path_type_translation
						&& ch.target_path != cgltf_animation_path_type_rotation
						&& ch.target_path != cgltf_animation_path_type_scale)
						continue;

					size_t chIdx = 0;
					auto it = nodeToChannelIdx.find(targetIdx);
					if (it == nodeToChannelIdx.end())
					{
						chIdx = clip.Channels.size();
						clip.Channels.emplace_back();
						clip.Channels.back().TargetNodeIndex = targetIdx;
						nodeToChannelIdx[targetIdx] = chIdx;
					}
					else
					{
						chIdx = it->second;
					}

					AnimationChannel& dstCh = clip.Channels[chIdx];
					cgltf_size keyCount = std::min(ch.sampler->input->count, ch.sampler->output->count);
					bool isCubic = (ch.sampler->interpolation == cgltf_interpolation_type_cubic_spline);

					for (cgltf_size k = 0; k < keyCount; ++k)
					{
						float time = 0.0f;
						cgltf_accessor_read_float(ch.sampler->input, k, &time, 1);
						clip.Duration = std::max(clip.Duration, time);

						// En cubic_spline glTF guarda (inTangent, value, outTangent) = 3 elements per keyframe
						cgltf_size outIdx = isCubic ? (k * 3 + 1) : k;
						if (outIdx >= ch.sampler->output->count)
							break;

						if (ch.target_path == cgltf_animation_path_type_translation)
						{
							float v3[3] = { 0.0f, 0.0f, 0.0f };
							cgltf_accessor_read_float(ch.sampler->output, outIdx, v3, 3);
							dstCh.Translations.push_back({ time, { v3[0], v3[1], v3[2] } });
						}
						else if (ch.target_path == cgltf_animation_path_type_rotation)
						{
							float v4[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
							cgltf_accessor_read_float(ch.sampler->output, outIdx, v4, 4);
							dstCh.Rotations.push_back({ time, glm::normalize(glm::quat(v4[3], v4[0], v4[1], v4[2])) });
						}
						else if (ch.target_path == cgltf_animation_path_type_scale)
						{
							float v3[3] = { 1.0f, 1.0f, 1.0f };
							cgltf_accessor_read_float(ch.sampler->output, outIdx, v3, 3);
							dstCh.Scales.push_back({ time, { v3[0], v3[1], v3[2] } });
						}
					}
				}

				if (!clip.Channels.empty())
					result.Skeleton.Clips.push_back(std::move(clip));
			}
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
				if (m.dissolve < 0.99f)
					mat.AlphaMode = MaterialAlphaMode::Blend;
				mat.Metallic = m.metallic;
				mat.Roughness = m.roughness > 0.0f ? m.roughness : 0.5f;
				mat.EmissiveColor = { m.emission[0], m.emission[1], m.emission[2] };
				mat.AlbedoTextureIndex = loadObjTexture(m.diffuse_texname);
				mat.NormalTextureIndex = loadObjTexture(!m.normal_texname.empty() ? m.normal_texname : m.bump_texname);
				mat.EmissiveTextureIndex = loadObjTexture(m.emissive_texname);
				result.Materials.push_back(std::move(mat));
			}
		}

		struct ObjSubmeshBuild
		{
			std::string Name;
			uint32_t MaterialIndex = 0;
			ImportedGeometryData Geom;
		};

		for (const auto& shape : shapes)
		{
			// Agrupem les cares per material_id per suportar múltiples materials dins d'un mateix shape
			std::unordered_map<int, ObjSubmeshBuild> submeshesByMat;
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

				auto& build = submeshesByMat[resolvedMatID];
				if (build.Name.empty())
				{
					build.Name = shape.name.empty() ? "Submesh" : shape.name;
					build.MaterialIndex = (uint32_t)resolvedMatID;
				}

				auto& uniqueVerts = vertexMaps[resolvedMatID];

				for (size_t v = 0; v < 3; ++v)
				{
					tinyobj::index_t idx = shape.mesh.indices[indexOffset + v];
					ObjIndexKey key{ idx.vertex_index, idx.normal_index, idx.texcoord_index };

					auto found = uniqueVerts.find(key);
					if (found != uniqueVerts.end())
					{
						build.Geom.Indices.push_back(found->second);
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
						build.Geom.BoundingBox.Expand(vert.Position);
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

					uint32_t newIndex = (uint32_t)build.Geom.Vertices.size();
					build.Geom.Vertices.push_back(vert);
					uniqueVerts[key] = newIndex;
					build.Geom.Indices.push_back(newIndex);
				}

				indexOffset += fv;
			}

			for (auto& [matIdx, build] : submeshesByMat)
			{
				if (build.Geom.Indices.empty())
					continue;

				if (!hasNormals)
					Utils::ComputeNormals(build.Geom.Vertices, build.Geom.Indices);
				Utils::ComputeTangents(build.Geom.Vertices, build.Geom.Indices);

				int geomIdx = (int)result.Geometries.size();
				result.Geometries.push_back(std::move(build.Geom));

				ImportedSubmeshData submesh;
				submesh.Name = std::move(build.Name);
				submesh.GeometryIndex = geomIdx;
				submesh.MaterialIndex = build.MaterialIndex;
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