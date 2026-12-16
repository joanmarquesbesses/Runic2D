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

layout(location = 0) out vec4 color;

in vec2 v_TexCoord;

uniform sampler2D u_ColorTexture;
uniform float u_EdgeThreshold;

float Luma(vec3 c)
{
	return dot(clamp(c, 0.0, 1.0), vec3(0.299, 0.587, 0.114));
}

void main()
{
	vec2 texelSize = 1.0 / vec2(textureSize(u_ColorTexture, 0));

	vec3 cC = texture(u_ColorTexture, v_TexCoord).rgb;
	vec3 cL = texture(u_ColorTexture, v_TexCoord + vec2(-1.0,  0.0) * texelSize).rgb;
	vec3 cT = texture(u_ColorTexture, v_TexCoord + vec2( 0.0,  1.0) * texelSize).rgb;
	vec3 cR = texture(u_ColorTexture, v_TexCoord + vec2( 1.0,  0.0) * texelSize).rgb;
	vec3 cB = texture(u_ColorTexture, v_TexCoord + vec2( 0.0, -1.0) * texelSize).rgb;
	vec3 cL2 = texture(u_ColorTexture, v_TexCoord + vec2(-2.0,  0.0) * texelSize).rgb;
	vec3 cT2 = texture(u_ColorTexture, v_TexCoord + vec2( 0.0,  2.0) * texelSize).rgb;

	float lC = Luma(cC);
	float lL = Luma(cL);
	float lT = Luma(cT);
	float lR = Luma(cR);
	float lB = Luma(cB);
	float lL2 = Luma(cL2);
	float lT2 = Luma(cT2);

	vec3 diffL = abs(cC - cL);
	vec3 diffT = abs(cC - cT);
	float dLeft = max(abs(lC - lL), max(diffL.r, max(diffL.g, diffL.b)) * 0.6);
	float dTop  = max(abs(lC - lT), max(diffT.r, max(diffT.g, diffT.b)) * 0.6);

	vec2 delta = vec2(dLeft, dTop);
	vec2 edges = step(vec2(u_EdgeThreshold), delta);

	if (dot(edges, vec2(1.0)) == 0.0)
	{
		color = vec4(0.0, 0.0, 0.0, 1.0);
		return;
	}

	float dRight = abs(lC - lR);
	float dBottom = abs(lC - lB);
	float dLeft2 = abs(lL - lL2);
	float dTop2 = abs(lT - lT2);

	float maxDelta = max(max(delta.x, delta.y), max(dRight, dBottom));
	maxDelta = max(maxDelta, max(dLeft2, dTop2));

	// Adaptació de contrast local típica de SMAA per no emborronar detalls fins
	edges *= step(0.5 * maxDelta, delta);

	color = vec4(edges, 0.0, 1.0);
}