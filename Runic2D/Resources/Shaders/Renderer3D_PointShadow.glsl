#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 4) in ivec4 a_BoneIDs;
layout(location = 5) in vec4 a_BoneWeights;
layout(location = 6) in vec4 a_InstanceCol0;
layout(location = 7) in vec4 a_InstanceCol1;
layout(location = 8) in vec4 a_InstanceCol2;
layout(location = 9) in vec4 a_InstanceCol3;
layout(location = 12) in int a_InstanceBoneOffset;

layout(std430, binding = 9) readonly buffer BoneMatricesSSBO
{
	mat4 u_BoneMatrices[];
};

uniform mat4 u_LightSpaceMatrix;
uniform mat4 u_Transform;
uniform int u_UseInstancing;
uniform int u_IsSkinned;
uniform int u_BoneOffset;

out vec2 v_TexCoord;
out vec3 v_WorldPos;

void main()
{
	vec4 localPos = vec4(a_Position, 1.0);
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
			localPos = skinMatrix * localPos;
	}

	mat4 model = (u_UseInstancing == 1)
		? mat4(a_InstanceCol0, a_InstanceCol1, a_InstanceCol2, a_InstanceCol3)
		: u_Transform;

	vec4 worldPos = model * localPos;
	v_WorldPos = worldPos.xyz;
	v_TexCoord = a_TexCoord;
	gl_Position = u_LightSpaceMatrix * worldPos;
}

#type fragment
#version 450 core

in vec2 v_TexCoord;
in vec3 v_WorldPos;

uniform sampler2D u_AlbedoMap;
uniform float u_AlphaCutoff;
uniform float u_AlbedoAlpha;
uniform vec3 u_LightPos;
uniform float u_FarPlane;

void main()
{
	if (u_AlphaCutoff > 0.0)
	{
		float alpha = texture(u_AlbedoMap, v_TexCoord).a * u_AlbedoAlpha;
		if (alpha < u_AlphaCutoff)
			discard;
	}

	float lightDistance = length(v_WorldPos - u_LightPos);
	gl_FragDepth = clamp(lightDistance / max(u_FarPlane, 0.001), 0.0, 1.0);
}