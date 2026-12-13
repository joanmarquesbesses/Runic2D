#include "R2Dpch.h"
#include "Runic2D/Renderer/3D/Material.h"

namespace Runic2D {

	void Material::Bind(const Ref<Shader>& shader, const Ref<Texture2D>& defaultWhiteTexture, const glm::vec4& tintColor) const
	{
		if (!shader)
			return;

		Ref<Texture2D> albedoTex = AlbedoMap ? AlbedoMap : defaultWhiteTexture;
		if (albedoTex)
			albedoTex->Bind(0);

		bool hasNormalMap = (NormalMap != nullptr);
		if (hasNormalMap)
			NormalMap->Bind(1);
		else if (defaultWhiteTexture)
			defaultWhiteTexture->Bind(1);

		bool hasEmissiveMap = (EmissiveMap != nullptr);
		if (hasEmissiveMap)
			EmissiveMap->Bind(2);
		else if (defaultWhiteTexture)
			defaultWhiteTexture->Bind(2);

		bool hasMetallicRoughnessMap = (MetallicRoughnessMap != nullptr);
		if (hasMetallicRoughnessMap)
			MetallicRoughnessMap->Bind(3);
		else if (defaultWhiteTexture)
			defaultWhiteTexture->Bind(3);

		shader->SetFloat4("u_AlbedoColor", AlbedoColor * tintColor);
		shader->SetFloat("u_Metallic", Metallic);
		shader->SetFloat("u_Roughness", Roughness);
		shader->SetFloat3("u_EmissiveColor", EmissiveColor);
		shader->SetFloat("u_EmissiveIntensity", EmissiveIntensity);
		shader->SetFloat("u_AlphaCutoff", (AlphaMode == MaterialAlphaMode::Mask) ? AlphaCutoff : 0.0f);
		shader->SetInt("u_HasNormalMap", hasNormalMap ? 1 : 0);
		shader->SetInt("u_HasEmissiveMap", hasEmissiveMap ? 1 : 0);
		shader->SetInt("u_HasMetallicRoughnessMap", hasMetallicRoughnessMap ? 1 : 0);
	}

}