#type vertex
#version 450 core

layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec2 a_TexCoord;

struct GPUParticle
{
	vec4 PositionLife;
	vec4 VelocityMaxLife;
	vec4 ColorBegin;
	vec4 ColorEnd;
	vec4 SizeRot;
};

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
	mat4 u_ViewMatrix;
	vec4 u_CameraPosition;
	vec4 u_ClusterParams;
	ivec4 u_ClusterGridInfo;
};

layout(std430, binding = 7) readonly buffer ParticlePoolSSBO
{
	GPUParticle u_Particles[];
};

out vec2 v_TexCoord;
out vec4 v_Color;

void main()
{
	GPUParticle p = u_Particles[gl_InstanceID];
	if (p.PositionLife.w <= 0.0)
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		v_TexCoord = vec2(0.0);
		v_Color = vec4(0.0);
		return;
	}

	float t = clamp(1.0 - (p.PositionLife.w / max(p.VelocityMaxLife.w, 0.0001)), 0.0, 1.0);
	float size = max(mix(p.SizeRot.x, p.SizeRot.y, t), 0.0);
	v_Color = mix(p.ColorBegin, p.ColorEnd, t);
	v_TexCoord = a_TexCoord;

	vec3 camRight = vec3(u_ViewMatrix[0][0], u_ViewMatrix[1][0], u_ViewMatrix[2][0]);
	vec3 camUp    = vec3(u_ViewMatrix[0][1], u_ViewMatrix[1][1], u_ViewMatrix[2][1]);

	float rot = p.SizeRot.z;
	float c = cos(rot);
	float s = sin(rot);
	vec2 rotatedPos = vec2(
		a_Position.x * c - a_Position.y * s,
		a_Position.x * s + a_Position.y * c
	) * size;

	vec3 worldPos = p.PositionLife.xyz + camRight * rotatedPos.x + camUp * rotatedPos.y;
	gl_Position = u_ViewProjection * vec4(worldPos, 1.0);
}

#type fragment
#version 450 core

layout(location = 0) out vec4 o_Color;
layout(location = 1) out int o_EntityID;

in vec2 v_TexCoord;
in vec4 v_Color;

uniform sampler2D u_Texture;
uniform float u_EmissiveIntensity;
uniform int u_SoftCircle;
uniform int u_EntityID;

void main()
{
	vec4 texColor = texture(u_Texture, v_TexCoord);
	if (u_SoftCircle == 1)
	{
		float dist = length(v_TexCoord - vec2(0.5)) * 2.0;
		float alpha = smoothstep(1.0, 0.15, dist);
		texColor.a *= alpha * alpha;
	}

	float finalAlpha = v_Color.a * texColor.a;
	if (finalAlpha < 0.005)
		discard;

	o_Color = vec4(v_Color.rgb * texColor.rgb * u_EmissiveIntensity, finalAlpha);
	o_EntityID = u_EntityID;
}