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
uniform sampler2D u_BlendTexture;

void main()
{
	vec2 texelSize = 1.0 / vec2(textureSize(u_ColorTexture, 0));

	vec4 wCenter = texture(u_BlendTexture, v_TexCoord);
	float wTop    = wCenter.r;
	float wBottom = texture(u_BlendTexture, v_TexCoord + vec2(0.0, -1.0) * texelSize).g;
	float wLeft   = wCenter.b;
	float wRight  = texture(u_BlendTexture, v_TexCoord + vec2(1.0,  0.0) * texelSize).a;

	vec4 a = vec4(wRight, wTop, wLeft, wBottom);
	if (dot(a, vec4(1.0)) < 1e-4)
	{
		color = vec4(texture(u_ColorTexture, v_TexCoord).rgb, 1.0);
		return;
	}

	bool horiz = max(a.x, a.z) > max(a.y, a.w);
	vec2 blendingOffset = vec2(0.0);
	vec2 blendingWeight = vec2(0.0);

	if (horiz)
	{
		blendingOffset = vec2(a.x, -a.z);
		blendingWeight = vec2(a.x, a.z);
	}
	else
	{
		blendingOffset = vec2(a.y, -a.w);
		blendingWeight = vec2(a.y, a.w);
	}

	blendingWeight /= dot(blendingWeight, vec2(1.0));

	vec2 uv1 = v_TexCoord + (horiz ? vec2(blendingOffset.x, 0.0) : vec2(0.0, blendingOffset.x)) * texelSize;
	vec2 uv2 = v_TexCoord + (horiz ? vec2(blendingOffset.y, 0.0) : vec2(0.0, blendingOffset.y)) * texelSize;

	vec3 res = blendingWeight.x * texture(u_ColorTexture, uv1).rgb
	         + blendingWeight.y * texture(u_ColorTexture, uv2).rgb;

	color = vec4(res, 1.0);
}