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

						// 3. Crear Submeshes (VAO / VBO / IBO)
						self->m_Submeshes.clear();
						self->m_Submeshes.reserve(importedPtr->Submeshes.size());
						self->m_BoundingBox = AABB();

						for (const auto& subData : importedPtr->Submeshes)
						{
							if (subData.Vertices.empty() || subData.Indices.empty())
								continue;

							Submesh sub;
							sub.Name = subData.Name;
							sub.MaterialIndex = subData.MaterialIndex;
							sub.VertexCount = (uint32_t)subData.Vertices.size();
							sub.IndexCount = (uint32_t)subData.Indices.size();
							sub.LocalTransform = subData.LocalTransform;
							sub.BoundingBox = subData.BoundingBox;
							sub.IsSkinned = subData.IsSkinned;
							sub.NodeIndex = subData.NodeIndex;
							sub.CollisionPositions.reserve(subData.Vertices.size());
							for (const auto& v : subData.Vertices)
								sub.CollisionPositions.push_back(v.Position);
							sub.CollisionIndices = subData.Indices;

							sub.VAO = VertexArray::Create();
							Ref<VertexBuffer> vb = VertexBuffer::Create(
								subData.Vertices.data(),
								(uint32_t)(subData.Vertices.size() * sizeof(MeshVertex))
							);

							vb->SetLayout({
								{ ShaderDataType::Float3, "a_Position"    },
								{ ShaderDataType::Float3, "a_Normal"      },
								{ ShaderDataType::Float2, "a_TexCoord"    },
								{ ShaderDataType::Float4, "a_Tangent"     },
								{ ShaderDataType::Int4,   "a_BoneIDs"     },
								{ ShaderDataType::Float4, "a_BoneWeights" }
							});

							sub.VAO->AddVertexBuffer(vb);
							if (auto instanceVB = Renderer3D::GetInstanceVertexBuffer())
								sub.VAO->AddVertexBuffer(instanceVB);

							Ref<IndexBuffer> ib = IndexBuffer::Create(subData.Indices.data(), (uint32_t)subData.Indices.size());
							sub.VAO->SetIndexBuffer(ib);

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
						R2D_CORE_INFO("Mesh carregat: '{0}' ({1} submeshes, {2} materials)", pathCopy, self->m_Submeshes.size(), self->m_Materials.size());
				});
		});
	}

}