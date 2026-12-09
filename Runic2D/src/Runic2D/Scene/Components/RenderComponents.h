#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Core/Base/UUID.h"
#include "Runic2D/Scene/SceneCamera.h"
#include "Runic2D/Renderer/Texture.h"
#include "Runic2D/Renderer/SubTexture2D.h"
#include "Runic2D/Renderer/Font.h"
#include "Runic2D/Renderer/Mesh.h"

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
	struct RUNIC_API MeshComponent
	{
		enum class PrimitiveType { Cube = 0, Model = 1 };

		PrimitiveType Type = PrimitiveType::Cube;
		AssetHandle MeshHandle = 0;
		Ref<Mesh> MeshAsset = nullptr;

		glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
		bool Visible = true;

		MeshComponent() = default;
		MeshComponent(const MeshComponent&) = default;
		MeshComponent(const glm::vec4& color)
			: Color(color) {
		}
	};

	struct RUNIC_API DirectionalLightComponent
	{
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
		glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
		float Intensity = 5.0f;
		float Radius = 10.0f;
		float Falloff = 1.0f;

		PointLight3DComponent() = default;
		PointLight3DComponent(const PointLight3DComponent&) = default;
	};

}
