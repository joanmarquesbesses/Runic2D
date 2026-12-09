#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;

uniform mat4 u_ViewProj;

out vec3 v_WorldPos;

void main()
{
	v_WorldPos = a_Position;
	gl_Position = u_ViewProj * vec4(a_Position, 1.0);
}

#type fragment
#version 450 core

layout(location = 0) out vec4 o_Color;

in vec3 v_WorldPos;

uniform int u_SkyboxMode; // 1 = Procedural, 2 = Equirectangular HDR
uniform vec3 u_ZenithColor;
uniform vec3 u_HorizonColor;
uniform vec3 u_GroundColor;
uniform float u_Exposure;
uniform vec4 u_DirLightDirActive; // xyz = direcció, w = activa (1/0)
uniform vec4 u_DirLightColorIntensity; // rgb = color, w = intensitat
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
	vec3 dir = normalize(v_WorldPos);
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

		// Passem el cel procedural a espai lineal i escalem l'energia ambiental
		// perquè no competeixi ni esborri les ombres del sol directe
		skyColor = pow(max(skyColor, vec3(0.0)), vec3(2.2)) * 0.25;

		// El sol directe ja l'aporta la DirectionalLight amb ombres;
		// deixem només un halo subtil per als reflexos especulars cap al sol
		if (u_DirLightDirActive.w > 0.5)
		{
			vec3 sunDir = normalize(-u_DirLightDirActive.xyz);
			float sunDot = max(dot(dir, sunDir), 0.0);
			float sunHalo = pow(sunDot, 32.0) * 0.15;
			skyColor += pow(max(u_DirLightColorIntensity.rgb, vec3(0.0)), vec3(2.2)) * sunHalo;
		}

		skyColor *= u_Exposure;
	}
	else if (u_SkyboxMode == 2)
	{
		vec2 uv = SampleSphericalMap(dir);
		skyColor = texture(u_EquirectangularMap, uv).rgb * u_Exposure;
		skyColor = min(skyColor, vec3(50.0)); // Evita pics extrems (fireflies) en HDRs
	}

	o_Color = vec4(max(skyColor, vec3(0.0)), 1.0);
}