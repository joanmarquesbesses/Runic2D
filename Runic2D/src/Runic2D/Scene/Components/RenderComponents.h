#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Core/Base/UUID.h"
#include "Runic2D/Scene/SceneCamera.h"
#include "Runic2D/Renderer/Core/Texture.h"
#include "Runic2D/Renderer/2D/SubTexture2D.h"
#include "Runic2D/Renderer/2D/Font.h"
#include "Runic2D/Renderer/3D/Mesh.h"

#include <glm/glm.hpp>

#include <vector>

namespace Runic2D {

	struct RUNIC_API SpriteRendererComponent {
		glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
		UUID TextureUUID = 0;
		Ref<Texture2D> Texture;
		Ref<SubTexture2D> SubTexture;
		float TilingFactor = 1.0f;
		bool FlipX = false;
		bool FlipY = false;

		UUID EmissiveTextureUUID = 0;
		Ref<Texture2D> EmissiveTexture;
		float Emission = 1.0f;

		SpriteRendererComponent() = default;
		SpriteRendererComponent(const SpriteRendererComponent&) = default;
		SpriteRendererComponent(const glm::vec4& color)
			: Color(color) {}
	};

	struct RUNIC_API CircleRendererComponent
	{
		glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
		float Thickness = 1.0f;
		float Fade = 0.005f;

		CircleRendererComponent() = default;
		CircleRendererComponent(const CircleRendererComponent&) = default;
	};

	struct RUNIC_API CameraComponent {
		SceneCamera Camera;
		bool Primary = true; //TODO: think about moving to scene
		bool FixedAspectRatio = false;

		CameraComponent() = default;
		CameraComponent(const CameraComponent&) = default;
	};

	struct RUNIC_API TextComponent
	{
		enum class Alignment { Left = 0, Center, Right };

	private:
		std::string m_TextString = "";
		mutable float m_CachedWidth = 0.0f;
		mutable bool m_IsDirty = true;

	public:
		glm::vec4 Color = { 1.0f, 1.0f, 1.0f, 1.0f };
		UUID FontUUID = 0;
		Ref<Font> FontAsset = Font::GetDefault();
		float Kerning = 0.0f;
		float LineSpacing = 0.0f;
		bool Visible = true;

		Alignment TextAlignment = Alignment::Center;

		TextComponent() = default;
		TextComponent(const TextComponent&) = default;
		TextComponent(const std::string& text) { SetText(text); }

		void SetText(const std::string& text)
		{
			if (m_TextString != text)
			{
				m_TextString = text;
				m_IsDirty = true;
			}
		}

		const std::string& GetText() const { return m_TextString; }

		float GetTextWidth() const
		{
			if (m_IsDirty && FontAsset)
			{
				m_CachedWidth = FontAsset->GetStringWidth(m_TextString, Kerning);
			}
			return m_CachedWidth;
		}

		void MarkDirty() { m_IsDirty = true; }
	};

	struct RUNIC_API PointLight2DComponent {
		glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
		float Intensity = 1.0f;
		float Radius = 5.0f;
		float Falloff = 1.0f; // How quickly the edge of the circle blurs

		PointLight2DComponent() = default;
		PointLight2DComponent(const PointLight2DComponent&) = default;
	};

	struct RUNIC_API AmbientLightComponent
	{
		glm::vec4 Color = { 0.1f, 0.1f, 0.15f, 1.0f };
		AmbientLightComponent() = default;
		AmbientLightComponent(const AmbientLightComponent&) = default;
	};

	struct RUNIC_API ShadowCaster2DComponent
	{
		bool CastShadows = true;
		std::vector<glm::vec2> CustomShape;
	};

	struct RUNIC_API TilemapComponent
	{
		AssetHandle MapHandle = 0;

		TilemapComponent() = default;
		TilemapComponent(const TilemapComponent&) = default;
		TilemapComponent(AssetHandle handle) : MapHandle(handle) {}
	};


	// 3D
	struct RUNIC_API MaterialOverride
	{
		uint32_t MaterialIndex = 0;

		glm::vec4 AlbedoColor{ 1.0f, 1.0f, 1.0f, 1.0f };
		float Metallic = 0.0f;
		float Roughness = 0.5f;
		glm::vec3 EmissiveColor{ 0.0f, 0.0f, 0.0f };
		float EmissiveIntensity = 1.0f;
		bool TwoSided = false;
		MaterialAlphaMode AlphaMode = MaterialAlphaMode::Opaque;
		float AlphaCutoff = 0.5f;
	};

	struct RUNIC_API MeshComponent
	{
		enum class PrimitiveType { Cube = 0, Model = 1 };

		PrimitiveType Type = PrimitiveType::Cube;
		AssetHandle MeshHandle = 0;
		Ref<Mesh> MeshAsset = nullptr;

		glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
		bool Visible = true;
		bool CastShadows = true;

		std::vector<MaterialOverride> MaterialOverrides;
		std::vector<Ref<Material>> RuntimeMaterialInstances; // Caché local no serialitzada

		MeshComponent() = default;
		MeshComponent(const MeshComponent&) = default;
		MeshComponent(const glm::vec4& color)
			: Color(color) {
		}

		const MaterialOverride* FindMaterialOverride(uint32_t matIndex) const
		{
			for (const auto& ov : MaterialOverrides)
			{
				if (ov.MaterialIndex == matIndex)
					return &ov;
			}
			return nullptr;
		}

		MaterialOverride& GetOrCreateMaterialOverride(uint32_t matIndex, const Ref<Material>& baseMat)
		{
			for (auto& ov : MaterialOverrides)
			{
				if (ov.MaterialIndex == matIndex)
					return ov;
			}

			MaterialOverride ov;
			ov.MaterialIndex = matIndex;
			if (baseMat)
			{
				ov.AlbedoColor = baseMat->AlbedoColor;
				ov.Metallic = baseMat->Metallic;
				ov.Roughness = baseMat->Roughness;
				ov.EmissiveColor = baseMat->EmissiveColor;
				ov.EmissiveIntensity = baseMat->EmissiveIntensity;
				ov.TwoSided = baseMat->TwoSided;
				ov.AlphaMode = baseMat->AlphaMode;
				ov.AlphaCutoff = baseMat->AlphaCutoff;
			}
			MaterialOverrides.push_back(ov);
			return MaterialOverrides.back();
		}

		void SyncRuntimeMaterialInstance(uint32_t matIndex, const Ref<Material>& baseMat)
		{
			const MaterialOverride* ov = FindMaterialOverride(matIndex);
			if (!ov || !baseMat)
				return;

			if (RuntimeMaterialInstances.size() <= matIndex)
				RuntimeMaterialInstances.resize(matIndex + 1);

			if (!RuntimeMaterialInstances[matIndex])
				RuntimeMaterialInstances[matIndex] = CreateRef<Material>(*baseMat);

			auto& inst = RuntimeMaterialInstances[matIndex];
			inst->AlbedoColor = ov->AlbedoColor;
			inst->Metallic = ov->Metallic;
			inst->Roughness = ov->Roughness;
			inst->EmissiveColor = ov->EmissiveColor;
			inst->EmissiveIntensity = ov->EmissiveIntensity;
			inst->TwoSided = ov->TwoSided;
			inst->AlphaMode = ov->AlphaMode;
			inst->AlphaCutoff = ov->AlphaCutoff;
		}

		void RemoveMaterialOverride(uint32_t matIndex)
		{
			for (size_t i = 0; i < MaterialOverrides.size(); ++i)
			{
				if (MaterialOverrides[i].MaterialIndex == matIndex)
				{
					MaterialOverrides.erase(MaterialOverrides.begin() + i);
					break;
				}
			}
			if (matIndex < RuntimeMaterialInstances.size())
				RuntimeMaterialInstances[matIndex] = nullptr;
		}

		void ClearMaterialOverrides()
		{
			MaterialOverrides.clear();
			RuntimeMaterialInstances.clear();
		}

		Ref<Material> ResolveMaterial(uint32_t matIndex, const Ref<Material>& fallbackDefault)
		{
			if (!MeshAsset || !MeshAsset->IsLoaded())
				return fallbackDefault;

			const auto& baseMaterials = MeshAsset->GetMaterials();
			Ref<Material> baseMat = (matIndex < baseMaterials.size() && baseMaterials[matIndex])
				? baseMaterials[matIndex]
				: fallbackDefault;

			const MaterialOverride* ov = FindMaterialOverride(matIndex);
			if (!ov)
				return baseMat;

			if (matIndex >= RuntimeMaterialInstances.size() || !RuntimeMaterialInstances[matIndex])
				SyncRuntimeMaterialInstance(matIndex, baseMat);

			return (matIndex < RuntimeMaterialInstances.size() && RuntimeMaterialInstances[matIndex])
				? RuntimeMaterialInstances[matIndex]
				: baseMat;
		}
	};

	struct RUNIC_API DirectionalLightComponent
	{
		bool Enabled = true;
		glm::vec3 Color = { 1.0f, 0.98f, 0.95f };
		float Intensity = 2.0f;
		bool CastShadows = true;
		float ShadowDistance = 25.0f;
		float ShadowBias = 0.005f;

		DirectionalLightComponent() = default;
		DirectionalLightComponent(const DirectionalLightComponent&) = default;
	};

	struct RUNIC_API PointLight3DComponent
	{
		bool Enabled = true;
		glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
		float Intensity = 5.0f;
		float Radius = 10.0f;
		float Falloff = 1.0f;
		bool CastShadows = false;
		float ShadowBias = 0.04f;

		PointLight3DComponent() = default;
		PointLight3DComponent(const PointLight3DComponent&) = default;
	};

	struct RUNIC_API SpotLight3DComponent
	{
		bool Enabled = true;
		glm::vec3 Color = { 1.0f, 0.96f, 0.90f };
		float Intensity = 20.0f;
		float Range = 20.0f;
		float Falloff = 1.0f;
		float InnerConeAngle = 15.0f; // Graus
		float OuterConeAngle = 28.0f; // Graus
		bool CastShadows = false;
		float ShadowBias = 0.0008f;
		float VolumetricIntensity = 1.0f;

		SpotLight3DComponent() = default;
		SpotLight3DComponent(const SpotLight3DComponent&) = default;
	};

	struct RUNIC_API ParticleEmitter3DComponent
	{
		enum class EmitterShape { Point = 0, Sphere = 1, Box = 2, Cone = 3 };

		bool Playing = true;
		bool Looping = true;
		bool AdditiveBlend = true;
		int SortOrder = 0;

		uint32_t MaxParticles = 5000;
		float EmissionRate = 120.0f;
		float SpawnAccumulator = 0.0f;
		uint32_t PendingBurst = 0;

		EmitterShape Shape = EmitterShape::Cone;
		glm::vec3 ShapeExtents{ 0.35f, 0.65f, 0.35f }; // Cone: x = radi base, y = obertura (0..2 ~ 0..90 deg)

		glm::vec3 VelocityMin{ -1.0f, 2.5f, -1.0f };
		glm::vec3 VelocityMax{ 1.0f, 5.0f,  1.0f };
		glm::vec3 Gravity{ 0.0f, -9.81f, 0.0f };

		float LifeTimeMin = 0.8f;
		float LifeTimeMax = 1.6f;

		float SizeBegin = 0.25f;
		float SizeEnd = 0.0f;
		float RotationSpeed = 1.5f;

		glm::vec4 ColorBegin{ 1.0f, 0.5f, 0.15f, 1.0f };
		glm::vec4 ColorEnd{ 1.0f, 0.1f, 0.0f, 0.0f };
		float EmissiveIntensity = 2.5f;

		UUID TextureUUID = 0;
		Ref<Texture2D> Texture = nullptr;
		bool SoftCircleFallback = true;

		ParticleEmitter3DComponent() = default;
		ParticleEmitter3DComponent(const ParticleEmitter3DComponent&) = default;

		void EmitBurst(uint32_t count) { PendingBurst += count; }
	};

}
