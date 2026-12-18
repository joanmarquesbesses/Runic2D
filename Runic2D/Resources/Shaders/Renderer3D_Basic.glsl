#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in vec4 a_Tangent;
layout(location = 4) in ivec4 a_BoneIDs;
layout(location = 5) in vec4 a_BoneWeights;

layout(location = 6) in vec4 a_InstanceCol0;
layout(location = 7) in vec4 a_InstanceCol1;
layout(location = 8) in vec4 a_InstanceCol2;
layout(location = 9) in vec4 a_InstanceCol3;
layout(location = 10) in vec4 a_InstanceColor;
layout(location = 11) in int  a_InstanceEntityID;
layout(location = 12) in int  a_InstanceBoneOffset;

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
	mat4 u_ViewMatrix;
	vec4 u_CameraPosition;
	vec4 u_ClusterParams;
	ivec4 u_ClusterGridInfo;
};

layout(std140, binding = 2) uniform Lights3D
{
	vec4 u_AmbientColorIntensity;
	vec4 u_DirLightDirection;
	vec4 u_DirLightColorIntensity;
	mat4 u_LightSpaceMatrices[4];
	vec4 u_CascadePlaneDistances;
	vec4 u_CascadeBiasScales;
	vec4 u_ShadowParams;
	ivec4 u_LightCounts;
	mat4 u_SpotLightSpaceMatrices[4];
	vec4 u_SpotShadowParams[4];
	vec4 u_PointShadowParams[4];
};

layout(std430, binding = 9) readonly buffer BoneMatricesSSBO
{
	mat4 u_BoneMatrices[];
};

uniform mat4 u_Transform;
uniform int u_UseInstancing;
uniform int u_IsSkinned;
uniform int u_BoneOffset;

out vec3 v_WorldPos;
out vec3 v_Normal;
out vec4 v_Tangent;
out vec2 v_TexCoord;
out vec4 v_InstanceColor;
out float v_ViewZ;
out flat int v_InstanceEntityID;

invariant gl_Position;

void main()
{
	vec4 localPos = vec4(a_Position, 1.0);
	vec3 localNormal = a_Normal;
	vec3 localTangent = a_Tangent.xyz;

	int boneOffset = (u_UseInstancing == 1) ? a_InstanceBoneOffset : u_BoneOffset;
	bool isSkinned = (u_UseInstancing == 1) ? (boneOffset >= 0) : (u_IsSkinned == 1);

	if (isSkinned)
	{
		mat4 skinMatrix = mat4(0.0);
		float totalWeight = 0.0;
		for (int i = 0; i < 4; ++i)
		{
			int boneID = a_BoneIDs[i];
			float weight = a_BoneWeights[i];
			if (boneID >= 0 && weight > 0.0)
			{
				skinMatrix += u_BoneMatrices[boneOffset + boneID] * weight;
				totalWeight += weight;
			}
		}

		if (totalWeight > 0.0001)
		{
			localPos = skinMatrix * localPos;
			mat3 skinRot = mat3(skinMatrix);
			localNormal = skinRot * localNormal;
			if (length(localTangent) > 0.001)
				localTangent = skinRot * localTangent;
		}
	}

	mat4 model = (u_UseInstancing == 1)
		? mat4(a_InstanceCol0, a_InstanceCol1, a_InstanceCol2, a_InstanceCol3)
		: u_Transform;

	vec4 worldPos = model * localPos;
	v_WorldPos = worldPos.xyz;

	mat3 normalMatrix = transpose(inverse(mat3(model)));
	v_Normal = normalize(normalMatrix * localNormal);
	vec3 worldTan = length(localTangent) > 0.001 ? normalize(normalMatrix * localTangent) : vec3(0.0);
	v_Tangent = vec4(worldTan, a_Tangent.w);
	v_TexCoord = a_TexCoord;

	v_InstanceColor = (u_UseInstancing == 1) ? a_InstanceColor : vec4(1.0);
	v_InstanceEntityID = (u_UseInstancing == 1) ? a_InstanceEntityID : -1;

	v_ViewZ = (u_ViewMatrix * worldPos).z;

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
in vec4 v_InstanceColor;
in float v_ViewZ;
in flat int v_InstanceEntityID;

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
	mat4 u_ViewMatrix;
	vec4 u_CameraPosition;
	vec4 u_ClusterParams;
	ivec4 u_ClusterGridInfo;
};

layout(std140, binding = 2) uniform Lights3D
{
	vec4 u_AmbientColorIntensity;
	vec4 u_DirLightDirection;
	vec4 u_DirLightColorIntensity;
	mat4 u_LightSpaceMatrices[4];
	vec4 u_CascadePlaneDistances;
	vec4 u_CascadeBiasScales;
	vec4 u_ShadowParams;
	ivec4 u_LightCounts;
	mat4 u_SpotLightSpaceMatrices[4];
	vec4 u_SpotShadowParams[4];
	vec4 u_PointShadowParams[4];
};

struct PointLightData
{
	vec4 PositionRadius;
	vec4 ColorIntensity;
	vec4 Params;
	vec4 DirectionInner;
		vec4 VolumetricParams;
};

layout(std430, binding = 4) readonly buffer PointLightsSSBO
{
	PointLightData u_ClusterPointLights[];
};

layout(std430, binding = 5) readonly buffer ClusterLightGridSSBO
{
	uvec2 u_LightGrid[];
};

layout(std430, binding = 6) readonly buffer ClusterLightIndicesSSBO
{
	uint u_GlobalIndexCount;
	uint u_LightIndices[];
};

uniform sampler2D u_AlbedoMap;
uniform sampler2D u_NormalMap;
uniform sampler2D u_EmissiveMap;
uniform sampler2D u_MetallicRoughnessMap;
uniform sampler2DArray u_ShadowMap;
uniform samplerCube u_IrradianceMap;
uniform samplerCube u_PrefilterMap;
uniform sampler2D u_BrdfLUT;
uniform sampler2DArray u_SpotShadowMap;
uniform samplerCubeArray u_PointShadowMaps;
uniform sampler2D u_SSAOMap;
uniform sampler2D u_ContactDepthMap;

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
uniform vec4 u_SSAOParams;
uniform vec4 u_ContactShadowParams;
uniform int  u_ContactShadowSteps;
uniform mat4 u_InvProj;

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

float SampleShadowCascade(int layer, vec3 worldPos, vec3 N, vec3 L)
{
	vec4 lightSpacePos = u_LightSpaceMatrices[layer] * vec4(worldPos, 1.0);
	vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
	projCoords = projCoords * 0.5 + 0.5;

	if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
		return 0.0;

	float biasScale = u_CascadeBiasScales[layer];
	float bias = max(u_ShadowParams.y * biasScale * (1.0 - dot(N, L)), 0.00015 * biasScale);

	float shadow = 0.0;
	vec2 texelSize = 1.0 / vec2(textureSize(u_ShadowMap, 0).xy);
	for (int x = -1; x <= 1; ++x)
	{
		for (int y = -1; y <= 1; ++y)
		{
			float pcfDepth = texture(u_ShadowMap, vec3(projCoords.xy + vec2(x, y) * texelSize, float(layer))).r;
			shadow += (projCoords.z - bias) > pcfDepth ? 1.0 : 0.0;
		}
	}
	return shadow / 9.0;
}

float CalculateShadow(vec3 worldPos, float viewZ, vec3 N, vec3 L)
{
	if (u_ClusterGridInfo.w == 1)
	{
		int layer = -1;
		for (int i = 0; i < 4; ++i)
		{
			vec4 lp = u_LightSpaceMatrices[i] * vec4(worldPos, 1.0);
			vec3 pc = (lp.xyz / lp.w) * 0.5 + 0.5;
			if (pc.x >= 0.02 && pc.x <= 0.98 && pc.y >= 0.02 && pc.y <= 0.98 && pc.z <= 1.0)
			{
				layer = i;
				break;
			}
		}
		if (layer == -1)
			return 0.0;
		return SampleShadowCascade(layer, worldPos, N, L);
	}

	float depthValue = abs(viewZ);
	int layer = 3;
	if (depthValue < u_CascadePlaneDistances.x)
		layer = 0;
	else if (depthValue < u_CascadePlaneDistances.y)
		layer = 1;
	else if (depthValue < u_CascadePlaneDistances.z)
		layer = 2;
	else if (depthValue < u_CascadePlaneDistances.w)
		layer = 3;
	else
		return 0.0;

	float shadow = SampleShadowCascade(layer, worldPos, N, L);

	float splitEnd = u_CascadePlaneDistances[layer];
	float prevSplit = (layer == 0) ? 0.0 : u_CascadePlaneDistances[layer - 1];
	float range = max(splitEnd - prevSplit, 0.001);
	float blendStart = splitEnd - range * 0.12;

	if (depthValue > blendStart)
	{
		float t = clamp((depthValue - blendStart) / (splitEnd - blendStart), 0.0, 1.0);
		if (layer < 3)
		{
			float nextShadow = SampleShadowCascade(layer + 1, worldPos, N, L);
			shadow = mix(shadow, nextShadow, t);
		}
		else
		{
			shadow = mix(shadow, 0.0, t);
		}
	}

	return shadow;
}

float CalculateSpotShadow(int slot, vec3 worldPos, vec3 N, vec3 L)
{
	if (slot < 0 || slot >= 4 || u_SpotShadowParams[slot].x < 0.5)
		return 0.0;

	vec4 lightSpacePos = u_SpotLightSpaceMatrices[slot] * vec4(worldPos, 1.0);
	if (lightSpacePos.w <= 0.0001)
		return 0.0;

	vec3 projCoords = (lightSpacePos.xyz / lightSpacePos.w) * 0.5 + 0.5;
	if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
		return 0.0;

	float bias = max(u_SpotShadowParams[slot].y * (1.0 - dot(N, L)), 0.00015);
	float shadow = 0.0;
	vec2 texelSize = 1.0 / vec2(textureSize(u_SpotShadowMap, 0).xy);
	for (int x = -1; x <= 1; ++x)
	{
		for (int y = -1; y <= 1; ++y)
		{
			float pcfDepth = texture(u_SpotShadowMap, vec3(projCoords.xy + vec2(x, y) * texelSize, float(slot))).r;
			shadow += (projCoords.z - bias) > pcfDepth ? 1.0 : 0.0;
		}
	}
	return (shadow / 9.0) * u_SpotShadowParams[slot].w;
}

const vec3 g_PointShadowOffsets[8] = vec3[](
	vec3( 1.0,  1.0,  1.0), vec3( 1.0, -1.0,  1.0), vec3(-1.0, -1.0,  1.0), vec3(-1.0,  1.0,  1.0),
	vec3( 1.0,  1.0, -1.0), vec3( 1.0, -1.0, -1.0), vec3(-1.0, -1.0, -1.0), vec3(-1.0,  1.0, -1.0)
);

float CalculatePointShadow(int slot, vec3 worldPos, vec3 lightPos, vec3 N, vec3 L)
{
	if (slot < 0 || slot >= 4 || u_PointShadowParams[slot].x < 0.5)
		return 0.0;

	vec3 fragToLight = worldPos - lightPos;
	float currentDepth = length(fragToLight);
	float farPlane = max(u_PointShadowParams[slot].z, 0.001);
	if (currentDepth >= farPlane)
		return 0.0;

	float bias = max(u_PointShadowParams[slot].y * (1.0 - max(dot(N, L), 0.0)), u_PointShadowParams[slot].y * 0.25);
	float viewDistance = length(u_CameraPosition.xyz - worldPos);
	float diskRadius = 0.01 + viewDistance * 0.0015;

	float shadow = 0.0;
	float closestCenter = texture(u_PointShadowMaps, vec4(fragToLight, float(slot))).r * farPlane;
	shadow += (currentDepth - bias > closestCenter) ? 1.0 : 0.0;

	for (int i = 0; i < 8; ++i)
	{
		vec3 sampleDir = fragToLight + g_PointShadowOffsets[i] * diskRadius;
		float closestDepth = texture(u_PointShadowMaps, vec4(sampleDir, float(slot))).r * farPlane;
		shadow += (currentDepth - bias > closestDepth) ? 1.0 : 0.0;
	}

	return (shadow / 9.0) * u_PointShadowParams[slot].w;
}

float CalculateContactShadow(vec3 worldPos, vec3 N, vec3 L)
{
	if (u_ContactShadowParams.x < 0.5)
		return 0.0;

	if (dot(N, L) <= 0.001)
		return 0.0;

	float camDist = -v_ViewZ;
	if (u_ClusterGridInfo.w == 0 && (camDist < 0.80 || camDist > 28.0))
		return 0.0;

	float nearFade = (u_ClusterGridInfo.w == 0) ? smoothstep(0.80, 1.40, camDist) : 1.0;
	float distFade = (u_ClusterGridInfo.w == 0) ? (1.0 - smoothstep(16.0, 28.0, camDist)) : 1.0;

	float rayLength = max(u_ContactShadowParams.y, 0.05);
	float thickness = max(u_ContactShadowParams.z, 0.01);
	float intensity = clamp(u_ContactShadowParams.w, 0.0, 1.0);
	int steps = clamp(u_ContactShadowSteps, 4, 24);

	ivec2 depthSize = textureSize(u_ContactDepthMap, 0);
	float stepSize = rayLength / float(steps);
	float normalBias = 0.012 + 0.0015 * max(camDist, 0.0);
	vec3 rayOrigin = worldPos + N * normalBias;

	float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));

	float shadow = 0.0;
	for (int i = 1; i <= steps; ++i)
	{
		float stepIndex = float(i) - 0.25 + (jitter - 0.5) * 0.5;
		float frac = clamp(stepIndex / float(steps), 0.0, 1.0);
		vec3 rayPos = rayOrigin + L * (stepSize * stepIndex);

		vec4 clipPos = u_ViewProjection * vec4(rayPos, 1.0);
		if (clipPos.w <= 0.0001)
			break;

		vec2 sampleUV = (clipPos.xy / clipPos.w) * 0.5 + 0.5;
		if (sampleUV.x < 0.0 || sampleUV.x > 1.0 || sampleUV.y < 0.0 || sampleUV.y > 1.0)
			break;

		ivec2 texCoord = clamp(ivec2(sampleUV * vec2(depthSize)), ivec2(0), depthSize - ivec2(1));
		float sceneDepth = texelFetch(u_ContactDepthMap, texCoord, 0).r;
		if (sceneDepth >= 0.99999)
			continue;

		vec4 vp = u_InvProj * vec4(sampleUV * 2.0 - 1.0, sceneDepth * 2.0 - 1.0, 1.0);
		float sceneViewZ = vp.z / (sign(vp.w) * max(abs(vp.w), 0.00001));
		if (u_ClusterGridInfo.w == 0 && -sceneViewZ < 0.95)
			continue;

		float rayViewZ = (u_ViewMatrix * vec4(rayPos, 1.0)).z;

		float depthDiff = sceneViewZ - rayViewZ;
		float minBias = 0.004 + 0.001 * max(camDist, 0.0);
		if (depthDiff > minBias && depthDiff < thickness)
		{
			shadow = 1.0 - frac * 0.35;
			break;
		}
	}

		return shadow * intensity * nearFade * distFade;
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
		float shadow = (u_ShadowParams.x > 0.5) ? CalculateShadow(v_WorldPos, v_ViewZ, N, L) : 0.0;
		if (u_ContactShadowParams.x > 0.5 && shadow < 0.99)
			shadow = max(shadow, CalculateContactShadow(v_WorldPos, N, L));
		Lo += (1.0 - shadow) * CalculatePBR(L, radiance, N, V, albedo, metallic, roughness, F0);
	}

	// 2. Point Lights 3D (Clustered Forward+)
	if (u_LightCounts.y == 1)
	{
		uint tileX = clamp(uint((gl_FragCoord.x / max(u_ClusterParams.z, 1.0)) * float(u_ClusterGridInfo.x)), 0u, uint(u_ClusterGridInfo.x - 1));
		uint tileY = clamp(uint((gl_FragCoord.y / max(u_ClusterParams.w, 1.0)) * float(u_ClusterGridInfo.y)), 0u, uint(u_ClusterGridInfo.y - 1));

		uint tileZ = 0u;
		if (u_ClusterGridInfo.w == 1)
		{
			float viewNearZ = u_ClusterParams.x;
			float viewFarZ = u_ClusterParams.y;
			float denom = (viewFarZ - viewNearZ);
			float t = (abs(denom) > 0.0001) ? clamp((v_ViewZ - viewNearZ) / denom, 0.0, 0.99999) : 0.0;
			tileZ = uint(t * float(u_ClusterGridInfo.z));
		}
		else
		{
			float zNear = max(0.001, -u_ClusterParams.x);
			float zFar = max(zNear + 0.01, -u_ClusterParams.y);
			float depth = clamp(-v_ViewZ, zNear, zFar * 0.99999);
			float slice = log(depth / zNear) / log(zFar / zNear);
			tileZ = clamp(uint(slice * float(u_ClusterGridInfo.z)), 0u, uint(u_ClusterGridInfo.z - 1));
		}

		uint clusterIndex = tileX
			+ tileY * uint(u_ClusterGridInfo.x)
			+ tileZ * uint(u_ClusterGridInfo.x) * uint(u_ClusterGridInfo.y);

		uvec2 grid = u_LightGrid[clusterIndex];
		uint offset = grid.x;
		uint lightCount = grid.y;

		for (uint i = 0u; i < lightCount; ++i)
		{
			uint lightIdx = u_LightIndices[offset + i];
			PointLightData light = u_ClusterPointLights[lightIdx];

			vec3 lightVec = light.PositionRadius.xyz - v_WorldPos;
			float distance = length(lightVec);
			float radius = max(light.PositionRadius.w, 0.001);

			if (distance < radius)
			{
				vec3 L = lightVec / max(distance, 0.0001);

				float spotFactor = 1.0;
								if (light.Params.y > 0.5)
				{
					vec3 spotDir = normalize(light.DirectionInner.xyz);
					float theta = dot(L, -spotDir);
					float innerCos = light.DirectionInner.w;
					float outerCos = light.Params.z;
					float cone = clamp((theta - outerCos) / max(innerCos - outerCos, 0.0001), 0.0, 1.0);
					spotFactor = cone * cone * (3.0 - 2.0 * cone);
					if (spotFactor <= 0.0001)
						continue;

					int spotShadowSlot = int(floor(light.Params.w + 0.5));
					if (spotShadowSlot >= 0 && spotShadowSlot < 4)
					{
						float spotShadow = CalculateSpotShadow(spotShadowSlot, v_WorldPos, N, L);
						if (u_ContactShadowParams.x > 0.5 && spotShadow < 0.99)
							spotShadow = max(spotShadow, CalculateContactShadow(v_WorldPos, N, L));
						spotFactor *= (1.0 - spotShadow);
					}
				}
				else
				{
					int pointShadowSlot = int(floor(light.Params.w + 0.5));
					if (pointShadowSlot >= 0 && pointShadowSlot < 4)
					{
						float pointShadow = CalculatePointShadow(pointShadowSlot, v_WorldPos, light.PositionRadius.xyz, N, L);
						if (u_ContactShadowParams.x > 0.5 && pointShadow < 0.99)
							pointShadow = max(pointShadow, CalculateContactShadow(v_WorldPos, N, L));
						spotFactor *= (1.0 - pointShadow);
					}
				}
				float falloff = max(light.Params.x, 0.01);
				float window = clamp(1.0 - pow(distance / radius, 4.0), 0.0, 1.0);
				float attenuation = (window * window) / (1.0 + falloff * distance * distance);

				vec3 radiance = light.ColorIntensity.rgb * light.ColorIntensity.w * attenuation * spotFactor;
				Lo += CalculatePBR(L, radiance, N, V, albedo, metallic, roughness, F0);
			}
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
	
	float ssao = 1.0;
	if (u_SSAOParams.x > 0.5)
	{
		vec2 ssaoUV = gl_FragCoord.xy / max(u_ClusterParams.zw, vec2(1.0));
		ssao = texture(u_SSAOMap, ssaoUV).r;
	}
	ambient *= ssao;
	Lo *= mix(1.0, ssao, clamp(u_SSAOParams.y, 0.0, 1.0));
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