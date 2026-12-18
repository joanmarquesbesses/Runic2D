#type vertex
#version 450 core

layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec2 a_TexCoord;

out vec2 v_TexCoord;

void main()
{
	v_TexCoord = a_TexCoord;
	gl_Position = vec4(a_Position, 0.0, 1.0);
}

#type fragment
#version 450 core

layout(location = 0) out vec4 o_Color;

in vec2 v_TexCoord;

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

uniform sampler2D u_DepthMap;
uniform sampler2DArray u_ShadowMap;
uniform sampler2DArray u_SpotShadowMap;

uniform mat4 u_InvViewProj;
uniform float u_VolumetricIntensity;
uniform float u_VolumetricScattering;
uniform float u_VolumetricMaxDistance;
uniform int u_VolumetricSteps;

const float PI = 3.14159265359;

const float g_Bayer4x4[16] = float[](
	 0.0 / 16.0,  8.0 / 16.0,  2.0 / 16.0, 10.0 / 16.0,
	12.0 / 16.0,  4.0 / 16.0, 14.0 / 16.0,  6.0 / 16.0,
	 3.0 / 16.0, 11.0 / 16.0,  1.0 / 16.0,  9.0 / 16.0,
	15.0 / 16.0,  7.0 / 16.0, 13.0 / 16.0,  5.0 / 16.0
);

float HenyeyGreenstein(float cosTheta, float g)
{
	float g2 = g * g;
	float denom = max(1.0 + g2 - 2.0 * g * cosTheta, 0.001);
	return (1.0 - g2) / (4.0 * PI * pow(denom, 1.5));
}

float SampleDirShadowFast(vec3 worldPos)
{
	if (u_ShadowParams.x < 0.5)
		return 1.0;

	float viewZ = (u_ViewMatrix * vec4(worldPos, 1.0)).z;
	float depthValue = -viewZ;
	int layer = 3;
	for (int i = 0; i < 4; ++i)
	{
		if (depthValue < u_CascadePlaneDistances[i])
		{
			layer = i;
			break;
		}
	}

	vec4 lightSpacePos = u_LightSpaceMatrices[layer] * vec4(worldPos, 1.0);
	vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
	projCoords = projCoords * 0.5 + 0.5;
	if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
		return 1.0;

	float pcfDepth = texture(u_ShadowMap, vec3(projCoords.xy, float(layer))).r;
	float bias = u_ShadowParams.y * u_CascadeBiasScales[layer] * 0.5;
	return (projCoords.z - bias) <= pcfDepth ? 1.0 : 0.0;
}

float SampleSpotShadowFast(int slot, vec3 worldPos)
{
	if (slot < 0 || slot >= 4 || u_SpotShadowParams[slot].x < 0.5)
		return 1.0;

	vec4 lightSpacePos = u_SpotLightSpaceMatrices[slot] * vec4(worldPos, 1.0);
	if (lightSpacePos.w <= 0.0001)
		return 0.0;

	vec3 projCoords = (lightSpacePos.xyz / lightSpacePos.w) * 0.5 + 0.5;
	if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
		return 0.0;

	float pcfDepth = texture(u_SpotShadowMap, vec3(projCoords.xy, float(slot))).r;
	float vis = (projCoords.z - max(u_SpotShadowParams[slot].y, 0.001)) <= pcfDepth ? 1.0 : 0.0;
	return mix(1.0, vis, u_SpotShadowParams[slot].w);
}

void main()
{
	float depth = texture(u_DepthMap, v_TexCoord).r;

	vec4 nearH = u_InvViewProj * vec4(v_TexCoord * 2.0 - 1.0, -1.0, 1.0);
	vec3 rayStart = nearH.xyz / max(abs(nearH.w), 0.00001);

	vec4 farH = u_InvViewProj * vec4(v_TexCoord * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	vec3 worldPos = farH.xyz / max(abs(farH.w), 0.00001);

	vec3 rayVec = worldPos - rayStart;
	float geomDist = length(rayVec);
	if (geomDist < 0.001)
	{
		o_Color = vec4(0.0, 0.0, 0.0, 1.0);
		return;
	}

	vec3 rayDir = rayVec / geomDist;
	float marchDist = min(geomDist, max(u_VolumetricMaxDistance, 1.0));

	ivec2 pix = ivec2(gl_FragCoord.xy) & 3;
	float dither = g_Bayer4x4[pix.y * 4 + pix.x];
	int steps = clamp(u_VolumetricSteps, 4, 48);
	float g = clamp(u_VolumetricScattering, -0.9, 0.9);

	vec3 accum = vec3(0.0);

	// 1. Directional Light volumetric (si n'hi ha)
	if (u_DirLightDirection.w > 0.5 && u_DirLightColorIntensity.w > 0.001)
	{
		vec3 sunDir = normalize(-u_DirLightDirection.xyz);
		float phase = HenyeyGreenstein(dot(rayDir, sunDir), g) * (4.0 * PI);
		float stepLen = marchDist / float(steps);
		vec3 dirAccum = vec3(0.0);

		for (int s = 0; s < steps; ++s)
		{
			float t = (float(s) + dither) * stepLen;
			vec3 p = rayStart + rayDir * t;
			dirAccum += vec3(SampleDirShadowFast(p));
		}

		accum += dirAccum * (stepLen / max(u_VolumetricMaxDistance, 1.0))
			* u_DirLightColorIntensity.rgb * u_DirLightColorIntensity.w * phase * 0.25;
	}

	// 2. SpotLights volumetric amb intersecció ray-esfera analítica
	int lightCount = max(u_LightCounts.x, 0);
	for (int i = 0; i < lightCount; ++i)
	{
		PointLightData light = u_ClusterPointLights[i];
		if (light.Params.y < 0.5 || light.VolumetricParams.x <= 0.001)
			continue;

		vec3 spotPos = light.PositionRadius.xyz;
		float radius = max(light.PositionRadius.w, 0.5);

		vec3 oc = rayStart - spotPos;
		float b = dot(oc, rayDir);
		float c = dot(oc, oc) - radius * radius;
		float h = b * b - c;
		if (h < 0.0)
			continue;

		float sqrtH = sqrt(h);
		float t0 = max(0.0, -b - sqrtH);
		float t1 = min(marchDist, -b + sqrtH);
		if (t1 <= t0)
			continue;

		vec3 spotDir = normalize(light.DirectionInner.xyz);
		float innerCos = light.DirectionInner.w;
		float outerCos = light.Params.z;
		float falloff = max(light.Params.x, 0.01);
		int spotShadowSlot = int(floor(light.Params.w + 0.5));

		float segLen = t1 - t0;
		float stepLen = segLen / float(steps);
		vec3 spotAccum = vec3(0.0);

		for (int s = 0; s < steps; ++s)
		{
			float t = t0 + (float(s) + dither) * stepLen;
			vec3 p = rayStart + rayDir * t;

			vec3 lightVec = spotPos - p;
			float dist = length(lightVec);
			if (dist >= radius || dist < 0.001)
				continue;

			vec3 L = lightVec / dist;
			float theta = dot(L, -spotDir);
			float cone = clamp((theta - outerCos) / max(innerCos - outerCos, 0.0001), 0.0, 1.0);
			float spotFactor = cone * cone * (3.0 - 2.0 * cone);
			if (spotFactor <= 0.0001)
				continue;

			if (spotShadowSlot >= 0 && spotShadowSlot < 4)
				spotFactor *= SampleSpotShadowFast(spotShadowSlot, p);
			if (spotFactor <= 0.0001)
				continue;

			float window = clamp(1.0 - pow(dist / radius, 4.0), 0.0, 1.0);
			float attenuation = (window * window) / (1.0 + falloff * dist * dist);
			float phase = HenyeyGreenstein(dot(rayDir, L), g) * (4.0 * PI);

			spotAccum += vec3(attenuation * spotFactor * phase);
		}

		accum += spotAccum * (stepLen / max(radius, 1.0))
			* light.ColorIntensity.rgb * light.ColorIntensity.w * light.VolumetricParams.x;
	}

	o_Color = vec4(accum * u_VolumetricIntensity, 1.0);
}