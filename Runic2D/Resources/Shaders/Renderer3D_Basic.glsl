#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in vec3 a_Tangent;

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
};

uniform mat4 u_Transform;

out vec3 v_Normal;
out vec3 v_Tangent;
out vec2 v_TexCoord;

void main()
{
	mat3 normalMatrix = transpose(inverse(mat3(u_Transform)));
	v_Normal = normalize(normalMatrix * a_Normal);
	v_Tangent = length(a_Tangent) > 0.001 ? normalize(normalMatrix * a_Tangent) : vec3(0.0);
	v_TexCoord = a_TexCoord;

	gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
}

#type fragment
#version 450 core

layout(location = 0) out vec4 o_Color;
layout(location = 1) out int o_EntityID;

in vec3 v_Normal;
in vec3 v_Tangent;
in vec2 v_TexCoord;

uniform sampler2D u_AlbedoMap;
uniform sampler2D u_NormalMap;
uniform sampler2D u_EmissiveMap;

uniform vec4 u_AlbedoColor;
uniform vec3 u_EmissiveColor;
uniform float u_EmissiveIntensity;
uniform float u_AlphaCutoff;
uniform int u_HasNormalMap;
uniform int u_HasEmissiveMap;
uniform int u_EntityID;

void main()
{
	vec4 albedo = texture(u_AlbedoMap, v_TexCoord) * u_AlbedoColor;
	if (u_AlphaCutoff > 0.0 && albedo.a < u_AlphaCutoff)
		discard;

	vec3 N = normalize(v_Normal);
	if (u_HasNormalMap == 1 && length(v_Tangent) > 0.001)
	{
		vec3 T = normalize(v_Tangent);
		T = normalize(T - dot(T, N) * N);
		vec3 B = cross(N, T);
		mat3 TBN = mat3(T, B, N);
		vec3 tangentNormal = texture(u_NormalMap, v_TexCoord).xyz * 2.0 - 1.0;
		N = normalize(TBN * tangentNormal);
	}

	vec3 lightDir = normalize(vec3(0.4, 0.8, 0.6));
	float diff = max(dot(N, lightDir), 0.0);
	vec3 litColor = albedo.rgb * (0.35 + 0.65 * diff);

	vec3 emissive = u_EmissiveColor * u_EmissiveIntensity;
	if (u_HasEmissiveMap == 1)
		emissive *= texture(u_EmissiveMap, v_TexCoord).rgb;

	o_Color = vec4(litColor + emissive, albedo.a);
	o_EntityID = u_EntityID;
}