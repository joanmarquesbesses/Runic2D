#pragma once

#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Assets/Asset.h"
#include "Runic2D/Renderer/Core/Texture.h"
#include "Runic2D/Renderer/Core/Shader.h"

#include <glm/glm.hpp>
#include <string>

namespace Runic2D {

	enum class MaterialAlphaMode : uint8_t
	{
		Opaque = 0,
		Mask = 1,
		Blend = 2
	};

	class RUNIC_API Material : public Asset
	{
	public:
		Material() = default;
		Material(const std::string& name) : Name(name) {}
		virtual ~Material() = default;

		void Bind(const Ref<Shader>& shader, const Ref<Texture2D>& defaultWhiteTexture, const glm::vec4& tintColor = glm::vec4(1.0f)) const;

	public:
		std::string Name = "Default Material";

		glm::vec4 AlbedoColor = { 1.0f, 1.0f, 1.0f, 1.0f };
		Ref<Texture2D> AlbedoMap = nullptr;

		Ref<Texture2D> NormalMap = nullptr;
		Ref<Texture2D> MetallicRoughnessMap = nullptr; // G = Roughness, B = Metallic (glTF)

		float Metallic = 0.0f;
		float Roughness = 0.5f;

		glm::vec3 EmissiveColor = { 0.0f, 0.0f, 0.0f };
		float EmissiveIntensity = 1.0f;
		Ref<Texture2D> EmissiveMap = nullptr;

		bool TwoSided = false;
		MaterialAlphaMode AlphaMode = MaterialAlphaMode::Opaque;
		float AlphaCutoff = 0.5f;
	};

}