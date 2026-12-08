#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_TexCoord;

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
};

uniform mat4 u_Transform;

out vec3 v_Normal;
out vec2 v_TexCoord;

void main()
{
	v_Normal = mat3(transpose(inverse(u_Transform))) * a_Normal;
	v_TexCoord = a_TexCoord;
	gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
}

#type fragment
#version 450 core

layout(location = 0) out vec4 o_Color;
layout(location = 1) out int o_EntityID;

in vec3 v_Normal;
in vec2 v_TexCoord;

uniform vec4 u_Color;
uniform int u_EntityID;

void main()
{
	vec3 normal = normalize(v_Normal);
	vec3 lightDir = normalize(vec3(0.4, 0.8, 0.6));
	float diff = max(dot(normal, lightDir), 0.0);

	vec3 finalRGB = u_Color.rgb * (0.35 + 0.65 * diff);
	o_Color = vec4(finalRGB, u_Color.a);
	o_EntityID = u_EntityID;
}