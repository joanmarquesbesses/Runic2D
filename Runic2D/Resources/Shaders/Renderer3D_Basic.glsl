#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in vec4 a_Tangent;

layout(location = 4) in vec4 a_InstanceCol0;
layout(location = 5) in vec4 a_InstanceCol1;
layout(location = 6) in vec4 a_InstanceCol2;
layout(location = 7) in vec4 a_InstanceCol3;
layout(location = 8) in vec4 a_InstanceColor;
layout(location = 9) in int  a_InstanceEntityID;

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
	vec4 u_CameraPosition;
};

struct PointLightData
{
	vec4 PositionRadius;
	vec4 ColorIntensity;
	vec4 Params;
};

layout(std140, binding = 2) uniform Lights3D
{
	vec4 u_AmbientColorIntensity;
	vec4 u_DirLightDirection;
	vec4 u_DirLightColorIntensity;
	mat4 u_LightSpaceMatrix;
	vec4 u_ShadowParams;
	ivec4 u_LightCounts;
	PointLightData u_PointLights[16];
};

uniform mat4 u_Transform;
uniform int u_UseInstancing;

out vec3 v_WorldPos;
out vec3 v_Normal;
out vec4 v_Tangent;
out vec2 v_TexCoord;
out vec4 v_LightSpacePos;
out vec4 v_InstanceColor;
out flat int v_InstanceEntityID;

void main()
{
	mat4 model = (u_UseInstancing == 1)
		? mat4(a_InstanceCol0, a_InstanceCol1, a_InstanceCol2, a_InstanceCol3)
		: u_Transform;

	vec4 worldPos = model * vec4(a_Position, 1.0);
	v_WorldPos = worldPos.xyz;
	v_LightSpacePos = u_LightSpaceMatrix * worldPos;

	mat3 normalMatrix = transpose(inverse(mat3(model)));
	v_Normal = normalize(normalMatrix * a_Normal);
	vec3 worldTan = length(a_Tangent.xyz) > 0.001 ? normalize(normalMatrix * a_Tangent.xyz) : vec3(0.0);
	v_Tangent = vec4(worldTan, a_Tangent.w);
	v_TexCoord = a_TexCoord;

	v_InstanceColor = (u_UseInstancing == 1) ? a_InstanceColor : vec4(1.0);
	v_InstanceEntityID = (u_UseInstancing == 1) ? a_InstanceEntityID : -1;

	gl_Position = u_ViewProjection * worldPos;
}

#type fragment
#version 450 core

layout(location = 0) out vec4 o_Color;
layout(location = 1) out int o_EntityID;

in vec3 v_WorldPos;
in vec3 v_Normal;
in vec4 v_Tangent;
in vec2 v_TexCoord;
in vec4 v_LightSpacePos;
in vec4 v_InstanceColor;
in flat int v_InstanceEntityID;

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
	vec4 u_CameraPosition;
};

struct PointLightData
{
	vec4 PositionRadius;
	vec4 ColorIntensity;
	vec4 Params;
};

layout(std140, binding = 2) uniform Lights3D
{
	vec4 u_AmbientColorIntensity;
	vec4 u_DirLightDirection;
	vec4 u_DirLightColorIntensity;
	mat4 u_LightSpaceMatrix;
	vec4 u_ShadowParams;
	ivec4 u_LightCounts;
	PointLightData u_PointLights[16];
};

uniform sampler2D u_AlbedoMap;
uniform sampler2D u_NormalMap;
uniform sampler2D u_EmissiveMap;
uniform sampler2D u_MetallicRoughnessMap;
uniform sampler2D u_ShadowMap;
uniform samplerCube u_IrradianceMap;
uniform samplerCube u_PrefilterMap;
uniform sampler2D u_BrdfLUT;

uniform vec4 u_AlbedoColor;
uniform float u_Metallic;
uniform float u_Roughness;
uniform vec3 u_EmissiveColor;
uniform float u_EmissiveIntensity;
uniform float u_AlphaCutoff;
uniform int u_HasNormalMap;
uniform int u_HasEmissiveMap;
uniform int u_HasMetallicRoughnessMap;
uniform int u_UseInstancing;
uniform int u_EntityID;

const float PI = 3.14159265359;

float DistributionGGX(vec3 N, vec3 H, float roughness)
{
	float a = roughness * roughness;
	float a2 = a * a;
	float NdotH = max(dot(N, H), 0.0);
	float NdotH2 = NdotH * NdotH;

	float denom = (NdotH2 * (a2 - 1.0) + 1.0);
	denom = PI * denom * denom;
	return a2 / max(denom, 0.0000001);
}

float GeometrySchlickGGX(float NdotV, float roughness)
{
	float r = (roughness + 1.0);
	float k = (r * r) / 8.0;
	return NdotV / (NdotV * (1.0 - k) + k);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
{
	float NdotV = max(dot(N, V), 0.0);
	float NdotL = max(dot(N, L), 0.0);
	return GeometrySchlickGGX(NdotV, roughness) * GeometrySchlickGGX(NdotL, roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0)
{
	return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 FresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness)
{
	return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 CalculatePBR(vec3 L, vec3 radiance, vec3 N, vec3 V, vec3 albedo, float metallic, float roughness, vec3 F0)
{
	vec3 H = normalize(V + L);
	float NDF = DistributionGGX(N, H, roughness);
	float G = GeometrySmith(N, V, L, roughness);
	vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

	vec3 numerator = NDF * G * F;
	float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
	vec3 specular = numerator / denominator;

	vec3 kS = F;
	vec3 kD = (vec3(1.0) - kS) * (1.0 - metallic);

	float NdotL = max(dot(N, L), 0.0);
	return (kD * albedo / PI + specular) * radiance * NdotL;
}

float CalculateShadow(vec4 lightSpacePos, vec3 N, vec3 L)
{
	vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
	projCoords = projCoords * 0.5 + 0.5;

	if (projCoords.z > 1.0)
		return 0.0;

	float bias = max(u_ShadowParams.y * (1.0 - dot(N, L)), 0.0005);

	float shadow = 0.0;
	vec2 texelSize = 1.0 / textureSize(u_ShadowMap, 0);
	for (int x = -1; x <= 1; ++x)
	{
		for (int y = -1; y <= 1; ++y)
		{
			float pcfDepth = texture(u_ShadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
			shadow += (projCoords.z - bias) > pcfDepth ? 1.0 : 0.0;
		}
	}
	shadow /= 9.0;
	return shadow;
}

void main()
{
	vec4 albedoSample = texture(u_AlbedoMap, v_TexCoord) * u_AlbedoColor * v_InstanceColor;
	if (u_AlphaCutoff > 0.0 && albedoSample.a < u_AlphaCutoff)
		discard;

	vec3 albedo = pow(max(albedoSample.rgb, vec3(0.0)), vec3(2.2));

	float metallic = u_Metallic;
	float roughness = u_Roughness;
	if (u_HasMetallicRoughnessMap == 1)
	{
		vec4 mr = texture(u_MetallicRoughnessMap, v_TexCoord);
		roughness *= mr.g;
		metallic *= mr.b;
	}
	roughness = clamp(roughness, 0.04, 1.0);
	metallic = clamp(metallic, 0.0, 1.0);

		vec3 N = normalize(v_Normal);
	if (u_HasNormalMap == 1 && length(v_Tangent.xyz) > 0.001)
	{
		vec3 T = normalize(v_Tangent.xyz);
		vec3 orthoT = T - dot(T, N) * N;
		if (length(orthoT) > 0.001)
		{
			T = normalize(orthoT);
			vec3 B = cross(N, T) * v_Tangent.w;
			mat3 TBN = mat3(T, B, N);
			vec3 tangentNormal = texture(u_NormalMap, v_TexCoord).xyz * 2.0 - 1.0;
			N = normalize(TBN * tangentNormal);
		}
	}

	vec3 V = normalize(u_CameraPosition.xyz - v_WorldPos);
	vec3 F0 = mix(vec3(0.04), albedo, metallic);

	vec3 Lo = vec3(0.0);

	// 1. Directional Light + Ombres
	if (u_DirLightDirection.w > 0.5)
	{
		vec3 L = normalize(-u_DirLightDirection.xyz);
		vec3 radiance = u_DirLightColorIntensity.rgb * u_DirLightColorIntensity.w;
		float shadow = (u_ShadowParams.x > 0.5) ? CalculateShadow(v_LightSpacePos, N, L) : 0.0;
		Lo += (1.0 - shadow) * CalculatePBR(L, radiance, N, V, albedo, metallic, roughness, F0);
	}

	// 2. Point Lights 3D
	int pointCount = min(u_LightCounts.x, 16);
	for (int i = 0; i < pointCount; ++i)
	{
		vec3 lightVec = u_PointLights[i].PositionRadius.xyz - v_WorldPos;
		float distance = length(lightVec);
		float radius = max(u_PointLights[i].PositionRadius.w, 0.001);

		if (distance < radius)
		{
			vec3 L = lightVec / max(distance, 0.0001);
			float falloff = max(u_PointLights[i].Params.x, 0.01);
			float window = clamp(1.0 - pow(distance / radius, 4.0), 0.0, 1.0);
			float attenuation = (window * window) / (1.0 + falloff * distance * distance);

			vec3 radiance = u_PointLights[i].ColorIntensity.rgb * u_PointLights[i].ColorIntensity.w * attenuation;
			Lo += CalculatePBR(L, radiance, N, V, albedo, metallic, roughness, F0);
		}
	}

	// 3. Ambient 3D / IBL
	vec3 ambient = u_AmbientColorIntensity.rgb * u_AmbientColorIntensity.w * albedo * (1.0 - metallic * 0.5);
	if (u_ShadowParams.z > 0.5)
	{
		float NdotV = max(dot(N, V), 0.0);
		vec3 F = FresnelSchlickRoughness(NdotV, F0, roughness);
		vec3 kS = F;
		vec3 kD = (1.0 - kS) * (1.0 - metallic);

		vec3 irradiance = texture(u_IrradianceMap, N).rgb;
		vec3 diffuseIBL = irradiance * albedo;

		vec3 R = reflect(-V, N);
		const float MAX_REFLECTION_LOD = 4.0;
		vec3 prefilteredColor = textureLod(u_PrefilterMap, R, roughness * MAX_REFLECTION_LOD).rgb;
		vec2 envBRDF = texture(u_BrdfLUT, vec2(NdotV, roughness)).rg;
		vec3 specularIBL = prefilteredColor * (F * envBRDF.x + envBRDF.y);

		ambient = (kD * diffuseIBL + specularIBL) * u_ShadowParams.w;
	}
	vec3 color = ambient + Lo;

	// Tone mapping Reinhard + correcció gamma per al PBR
	color = color / (color + vec3(1.0));
	color = pow(color, vec3(1.0 / 2.2));

	// Emissive en espai HDR directe perquè activi el Bloom
	vec3 emissive = u_EmissiveColor * u_EmissiveIntensity;
	if (u_HasEmissiveMap == 1)
		emissive *= texture(u_EmissiveMap, v_TexCoord).rgb;

	o_Color = vec4(color + emissive, albedoSample.a);
	o_EntityID = (u_UseInstancing == 1) ? v_InstanceEntityID : u_EntityID;
}