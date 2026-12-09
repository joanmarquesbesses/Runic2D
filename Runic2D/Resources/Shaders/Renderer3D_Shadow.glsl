#type vertex
#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 4) in vec4 a_InstanceCol0;
layout(location = 5) in vec4 a_InstanceCol1;
layout(location = 6) in vec4 a_InstanceCol2;
layout(location = 7) in vec4 a_InstanceCol3;

uniform mat4 u_LightSpaceMatrix;
uniform mat4 u_Transform;
uniform int u_UseInstancing;

void main()
{
	mat4 model = (u_UseInstancing == 1)
		? mat4(a_InstanceCol0, a_InstanceCol1, a_InstanceCol2, a_InstanceCol3)
		: u_Transform;

	gl_Position = u_LightSpaceMatrix * model * vec4(a_Position, 1.0);
}

#type fragment
#version 450 core

void main()
{
}