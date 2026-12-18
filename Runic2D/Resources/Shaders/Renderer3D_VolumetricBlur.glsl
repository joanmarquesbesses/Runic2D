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

layout(location = 0) out vec4 o_Color;

in vec2 v_TexCoord;

uniform sampler2D u_SourceTex;
uniform sampler2D u_DepthMap;
uniform mat4 u_InvProj;
uniform vec2 u_TexelSize;
uniform int u_Pass; // 0 = Blur Horitzontal, 1 = Blur Vertical, 2 = Composició additiva

float GetViewDepth(vec2 uv)
{
	float d = texture(u_DepthMap, uv).r;
	vec4 vp = u_InvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
	return abs(vp.z / max(abs(vp.w), 0.00001));
}

void main()
{
	if (u_Pass == 2)
	{
		vec3 vol = max(texture(u_SourceTex, v_TexCoord).rgb, vec3(0.0));
		vol = vol / (1.0 + vol * 0.25);
		o_Color = vec4(vol, 1.0);
		return;
	}

	float centerDepth = GetViewDepth(v_TexCoord);
	vec2 dir = (u_Pass == 0) ? vec2(u_TexelSize.x, 0.0) : vec2(0.0, u_TexelSize.y);

	const float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

	vec3 result = texture(u_SourceTex, v_TexCoord).rgb * weights[0];
	float weightSum = weights[0];

	for (int i = 1; i <= 4; ++i)
	{
		vec2 off = dir * float(i);

		vec2 uvPos = clamp(v_TexCoord + off, vec2(0.0), vec2(1.0));
		float dPos = GetViewDepth(uvPos);
		float wPos = weights[i] * exp(-abs(dPos - centerDepth) * 1.5);
		result += texture(u_SourceTex, uvPos).rgb * wPos;
		weightSum += wPos;

		vec2 uvNeg = clamp(v_TexCoord - off, vec2(0.0), vec2(1.0));
		float dNeg = GetViewDepth(uvNeg);
		float wNeg = weights[i] * exp(-abs(dNeg - centerDepth) * 1.5);
		result += texture(u_SourceTex, uvNeg).rgb * wNeg;
		weightSum += wNeg;
	}

	o_Color = vec4(result / max(weightSum, 0.0001), 1.0);
}