#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;

uniform mat4 u_SkyboxViewProj;

out vec3 v_LocalPos;

void main()
{
	v_LocalPos = a_Position;
	vec4 pos = u_SkyboxViewProj * vec4(a_Position, 1.0);
	gl_Position = pos.xyww;
}

#type fragment
#version 450 core

layout(location = 0) out vec4 o_Color;
layout(location = 1) out int o_EntityID;

in vec3 v_LocalPos;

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

uniform int u_SkyboxMode; // 1 = Procedural, 2 = Equirectangular HDR
uniform vec3 u_ZenithColor;
uniform vec3 u_HorizonColor;
uniform vec3 u_GroundColor;
uniform float u_Exposure;
uniform sampler2D u_EquirectangularMap;

const vec2 invAtan = vec2(0.1591, 0.3183);

vec2 SampleSphericalMap(vec3 v)
{
	vec2 uv = vec2(atan(v.z, v.x), asin(clamp(v.y, -1.0, 1.0)));
	uv *= invAtan;
	uv += 0.5;
	return uv;
}

void main()
{
	vec3 dir = normalize(v_LocalPos);
	vec3 skyColor = vec3(0.0);

	if (u_SkyboxMode == 1)
	{
		float y = dir.y;
		if (y >= 0.0)
		{
			float t = pow(clamp(y, 0.0, 1.0), 0.55);
			skyColor = mix(u_HorizonColor, u_ZenithColor, t);
		}
		else
		{
			float t = pow(clamp(-y, 0.0, 1.0), 0.45);
			skyColor = mix(u_HorizonColor, u_GroundColor, t);
		}

		// Disc solar sincronitzat amb la DirectionalLight
		if (u_DirLightDirection.w > 0.5)
		{
			vec3 sunDir = normalize(-u_DirLightDirection.xyz);
			float sunDot = max(dot(dir, sunDir), 0.0);
			float sunHalo = pow(sunDot, 24.0) * 0.45;
			float sunDisc = smoothstep(0.9985, 0.9996, sunDot) * 4.0;
			skyColor += u_DirLightColorIntensity.rgb * (sunHalo + sunDisc);
		}

		skyColor *= u_Exposure;
	}
	else if (u_SkyboxMode == 2)
	{
		vec2 uv = SampleSphericalMap(dir);
		vec3 hdrColor = texture(u_EquirectangularMap, uv).rgb * u_Exposure;
		skyColor = hdrColor / (hdrColor + vec3(1.0));
		skyColor = pow(skyColor, vec3(1.0 / 2.2));
	}

	o_Color = vec4(skyColor, 1.0);
	o_EntityID = -1;
}