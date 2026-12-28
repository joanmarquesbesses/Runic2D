#include "R2Dpch.h"
#include "Runic2D/Renderer/3D/Mesh.h"

#include "Runic2D/Assets/ModelImporter.h"
#include "Runic2D/Renderer/Core/Buffer.h"
#include "Runic2D/Renderer/Core/Texture.h"
#include "Runic2D/Renderer/3D/Renderer3D.h"
#include "Runic2D/Core/Threading/BackgroundTaskSystem.h"
#include "Runic2D/Core/App/Application.h"

namespace Runic2D {

	Mesh::Mesh(const std::string& filepath)
		: m_Filepath(filepath)
	{
	}

	Ref<Mesh> Mesh::Create(const std::string& filepath)
	{
		Ref<Mesh> mesh = CreateRef<Mesh>(filepath);
		mesh->LoadAsync();
		return mesh;
	}

	void Mesh::LoadAsync()
	{
		m_LoadState = AssetLoadState::Loading;

		std::weak_ptr<Mesh> weakSelf = shared_from_this();
		std::string pathCopy = m_Filepath;

		BackgroundTaskSystem::Execute([weakSelf, pathCopy]()
			{
				if (weakSelf.expired())
					return;

				auto importedPtr = std::make_shared<ImportedModelData>(ModelImporter::Import(pathCopy));

				Application::Get().SubmitToMainThread([weakSelf, importedPtr, pathCopy]()
					{
						Ref<Mesh> self = weakSelf.lock();
						if (!self)
							return;

						if (!importedPtr->Success)
						{
							R2D_CORE_ERROR("Mesh: No s'ha pogut carregar '{0}'", pathCopy);
							self->m_LoadState = AssetLoadState::Failed;
							return;
						}

						// 1. Pujar textures a la GPU
						std::vector<Ref<Texture2D>> gpuTextures;
						gpuTextures.reserve(importedPtr->Textures.size());
						for (auto& texData : importedPtr->Textures)
						{
							if (!texData.IsValid())
							{
								gpuTextures.push_back(nullptr);
								continue;
							}

							TextureSpecification spec;
							spec.Width = texData.Width;
							spec.Height = texData.Height;
							spec.Format = ImageFormat::RGBA8;
							spec.Filter = texData.Filter;
							spec.Wrap = texData.Wrap;
							spec.GenerateMips = true;

							Ref<Texture2D> gpuTex = Texture2D::Create(spec);
							gpuTex->SetData(texData.Pixels.data(), (uint32_t)texData.Pixels.size());
							gpuTextures.push_back(gpuTex);
						}

						// 2. Crear Materials
						self->m_Materials.clear();
						self->m_Materials.reserve(importedPtr->Materials.size());
						for (const auto& matData : importedPtr->Materials)
						{
							Ref<Material> mat = CreateRef<Material>(matData.Name);
							mat->AlbedoColor = matData.AlbedoColor;
							mat->Metallic = matData.Metallic;
							mat->Roughness = matData.Roughness;
							mat->EmissiveColor = matData.EmissiveColor;
							mat->EmissiveIntensity = matData.EmissiveIntensity;
							mat->TwoSided = matData.TwoSided;
							mat->AlphaMode = matData.AlphaMode;
							mat->AlphaCutoff = matData.AlphaCutoff;

							if (matData.AlbedoTextureIndex >= 0 && matData.AlbedoTextureIndex < (int)gpuTextures.size())
								mat->AlbedoMap = gpuTextures[matData.AlbedoTextureIndex];

							if (matData.NormalTextureIndex >= 0 && matData.NormalTextureIndex < (int)gpuTextures.size())
								mat->NormalMap = gpuTextures[matData.NormalTextureIndex];

							if (matData.MetallicRoughnessTextureIndex >= 0 && matData.MetallicRoughnessTextureIndex < (int)gpuTextures.size())
								mat->MetallicRoughnessMap = gpuTextures[matData.MetallicRoughnessTextureIndex];

							if (matData.EmissiveTextureIndex >= 0 && matData.EmissiveTextureIndex < (int)gpuTextures.size())
								mat->EmissiveMap = gpuTextures[matData.EmissiveTextureIndex];

							self->m_Materials.push_back(mat);
						}

						// 3. Crear VAOs compartits per geometria única (VBO / IBO)
						std::vector<Ref<VertexArray>> gpuVAOs(importedPtr->Geometries.size(), nullptr);
						std::vector<std::vector<glm::vec3>> collisionPositionsCache(importedPtr->Geometries.size());

						for (size_t g = 0; g < importedPtr->Geometries.size(); ++g)
						{
							const auto& geom = importedPtr->Geometries[g];
							if (geom.Vertices.empty() || geom.Indices.empty())
								continue;

							Ref<VertexArray> vao = VertexArray::Create();
							Ref<VertexBuffer> vb = VertexBuffer::Create(
								geom.Vertices.data(),
								(uint32_t)(geom.Vertices.size() * sizeof(MeshVertex))
							);

							vb->SetLayout({
								{ ShaderDataType::Float3, "a_Position"    },
								{ ShaderDataType::Float3, "a_Normal"      },
								{ ShaderDataType::Float2, "a_TexCoord"    },
								{ ShaderDataType::Float4, "a_Tangent"     },
								{ ShaderDataType::Int4,   "a_BoneIDs"     },
								{ ShaderDataType::Float4, "a_BoneWeights" }
								});

							vao->AddVertexBuffer(vb);
							if (auto instanceVB = Renderer3D::GetInstanceVertexBuffer())
								vao->AddVertexBuffer(instanceVB);

							Ref<IndexBuffer> ib = IndexBuffer::Create(geom.Indices.data(), (uint32_t)geom.Indices.size());
							vao->SetIndexBuffer(ib);

							gpuVAOs[g] = vao;

							collisionPositionsCache[g].reserve(geom.Vertices.size());
							for (const auto& v : geom.Vertices)
								collisionPositionsCache[g].push_back(v.Position);
						}

						// 4. Instanciar els Submeshes apuntant als VAOs compartits
						self->m_Submeshes.clear();
						self->m_Submeshes.reserve(importedPtr->Submeshes.size());
						self->m_BoundingBox = AABB();

						for (const auto& subData : importedPtr->Submeshes)
						{
							if (subData.GeometryIndex < 0 || subData.GeometryIndex >= (int)importedPtr->Geometries.size())
								continue;

							const auto& geom = importedPtr->Geometries[subData.GeometryIndex];
							const Ref<VertexArray>& vao = gpuVAOs[subData.GeometryIndex];
							if (!vao)
								continue;

							Submesh sub;
							sub.Name = subData.Name;
							sub.VAO = vao;
							sub.MaterialIndex = subData.MaterialIndex;
							sub.VertexCount = (uint32_t)geom.Vertices.size();
							sub.IndexCount = (uint32_t)geom.Indices.size();
							sub.LocalTransform = subData.LocalTransform;
							sub.BoundingBox = geom.BoundingBox;
							sub.IsSkinned = subData.IsSkinned;
							sub.NodeIndex = subData.NodeIndex;
							sub.CollisionPositions = collisionPositionsCache[subData.GeometryIndex];
							sub.CollisionIndices = geom.Indices;

							if (sub.BoundingBox.IsValid())
							{
								glm::vec3 minW = glm::vec3(sub.LocalTransform * glm::vec4(sub.BoundingBox.Min, 1.0f));
								glm::vec3 maxW = glm::vec3(sub.LocalTransform * glm::vec4(sub.BoundingBox.Max, 1.0f));
								self->m_BoundingBox.Expand(minW);
								self->m_BoundingBox.Expand(maxW);
							}

							self->m_Submeshes.push_back(std::move(sub));
						}

						self->m_Skeleton = std::move(importedPtr->Skeleton);
						self->m_LoadState = AssetLoadState::Loaded;
						R2D_CORE_INFO("Mesh carregat: '{0}' ({1} submeshes, {2} VAOs únics, {3} materials)", pathCopy, self->m_Submeshes.size(), importedPtr->Geometries.size(), self->m_Materials.size());
				});
		});
	}

}