#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 4) in vec4 a_InstanceCol0;
layout(location = 5) in vec4 a_InstanceCol1;
layout(location = 6) in vec4 a_InstanceCol2;
layout(location = 7) in vec4 a_InstanceCol3;

layout(std140, binding = 1) uniform Camera3D
{
	mat4 u_ViewProjection;
	mat4 u_ViewMatrix;
	vec4 u_CameraPosition;
	vec4 u_ClusterParams;
	ivec4 u_ClusterGridInfo;
};

uniform mat4 u_Transform;
uniform int u_UseInstancing;

invariant gl_Position;

void main()
{
	mat4 model = (u_UseInstancing == 1)
		? mat4(a_InstanceCol0, a_InstanceCol1, a_InstanceCol2, a_InstanceCol3)
		: u_Transform;

	vec4 worldPos = model * vec4(a_Position, 1.0);
	gl_Position = u_ViewProjection * worldPos;
}

#type fragment
#version 450 core

void main()
{
}