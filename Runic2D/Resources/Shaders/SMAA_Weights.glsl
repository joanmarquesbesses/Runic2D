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

uniform sampler2D u_EdgesTexture;
uniform float u_SubpixelBlend;

const int MAX_SEARCH_STEPS = 16;

// Calcula pesos analítics d'àrea (costat A, costat B) segons distàncies i encreuaments als extrems
vec2 ComputeArea(float d1, float d2, int e1, int e2)
{
	float len = d1 + d2 + 1.0;
	if (len <= 0.0 || (e1 == 0 && e2 == 0))
		return vec2(0.0);

	// Cas diagonal a 45 graus (esglaons d'1 píxel)
	if (len < 1.5)
	{
		if (e1 == -e2)
			return (e1 < 0) ? vec2(0.22, 0.06) : vec2(0.06, 0.22);
		return vec2(0.12, 0.12);
	}

	// Sub-posició dins el segment [0..len]
	float pos = d1 + 0.5;
	float t = pos / len;

	// E1 / E2 codifiquen: 0 = sense gir, 1 = gir cap al costat A (+), -1 = gir cap al costat B (-)
	if (e1 != 0 && e2 != 0)
	{
		if (e1 == -e2)
		{
			// Forma en Z (escala diagonal real)
			if (e1 < 0)
				return (t < 0.5) ? vec2(0.5 - t, 0.0) : vec2(0.0, t - 0.5);
			else
				return (t < 0.5) ? vec2(0.0, 0.5 - t) : vec2(t - 0.5, 0.0);
		}
		else
		{
			// Forma en U (petit sortint/dent d'1 píxel)
			float arch = 0.5 * (1.0 - abs(2.0 * t - 1.0)) * 0.5;
			return (e1 < 0) ? vec2(arch, 0.0) : vec2(0.0, arch);
		}
	}
	else if (e1 != 0)
	{
		float w = max(0.0, 0.5 * (1.0 - t));
		return (e1 < 0) ? vec2(w, 0.0) : vec2(0.0, w);
	}
	else
	{
		float w = max(0.0, 0.5 * t);
		return (e2 > 0) ? vec2(w, 0.0) : vec2(0.0, w);
	}
}

void main()
{
	vec2 texelSize = 1.0 / vec2(textureSize(u_EdgesTexture, 0));
	vec2 edges = texture(u_EdgesTexture, v_TexCoord).rg;

	vec4 weights = vec4(0.0);

	// 1. Vora horitzontal superior (edges.g): combina (x,y) <-> (x,y+1)
	if (edges.g > 0.5)
	{
		float dLeft = 0.0;
		for (int i = 1; i <= MAX_SEARCH_STEPS; ++i)
		{
			float e = texture(u_EdgesTexture, v_TexCoord + vec2(-float(i), 0.0) * texelSize).g;
			if (e < 0.5)
				break;
			dLeft += 1.0;
		}

		float dRight = 0.0;
		for (int i = 1; i <= MAX_SEARCH_STEPS; ++i)
		{
			float e = texture(u_EdgesTexture, v_TexCoord + vec2(float(i), 0.0) * texelSize).g;
			if (e < 0.5)
				break;
			dRight += 1.0;
		}

		vec2 leftCross0 = texture(u_EdgesTexture, v_TexCoord + vec2(-dLeft, 0.0) * texelSize).rg;
		vec2 leftCross1 = texture(u_EdgesTexture, v_TexCoord + vec2(-dLeft, 1.0) * texelSize).rg;
		int e1 = (leftCross0.r > 0.5) ? -1 : ((leftCross1.r > 0.5) ? 1 : 0);

		vec2 rightCross0 = texture(u_EdgesTexture, v_TexCoord + vec2(dRight + 1.0, 0.0) * texelSize).rg;
		vec2 rightCross1 = texture(u_EdgesTexture, v_TexCoord + vec2(dRight + 1.0, 1.0) * texelSize).rg;
		int e2 = (rightCross0.r > 0.5) ? -1 : ((rightCross1.r > 0.5) ? 1 : 0);

		weights.rg = ComputeArea(dLeft, dRight, e1, e2) * u_SubpixelBlend;
	}

	// 2. Vora vertical esquerra (edges.r): combina (x,y) <-> (x-1,y)
	if (edges.r > 0.5)
	{
		float dDown = 0.0;
		for (int i = 1; i <= MAX_SEARCH_STEPS; ++i)
		{
			float e = texture(u_EdgesTexture, v_TexCoord + vec2(0.0, -float(i)) * texelSize).r;
			if (e < 0.5)
				break;
			dDown += 1.0;
		}

		float dUp = 0.0;
		for (int i = 1; i <= MAX_SEARCH_STEPS; ++i)
		{
			float e = texture(u_EdgesTexture, v_TexCoord + vec2(0.0, float(i)) * texelSize).r;
			if (e < 0.5)
				break;
			dUp += 1.0;
		}

		vec2 downCross0 = texture(u_EdgesTexture, v_TexCoord + vec2(0.0, -dDown - 1.0) * texelSize).rg;
		vec2 downCross1 = texture(u_EdgesTexture, v_TexCoord + vec2(-1.0, -dDown - 1.0) * texelSize).rg;
		int e1 = (downCross0.g > 0.5) ? -1 : ((downCross1.g > 0.5) ? 1 : 0);

		vec2 upCross0 = texture(u_EdgesTexture, v_TexCoord + vec2(0.0, dUp) * texelSize).rg;
		vec2 upCross1 = texture(u_EdgesTexture, v_TexCoord + vec2(-1.0, dUp) * texelSize).rg;
		int e2 = (upCross0.g > 0.5) ? -1 : ((upCross1.g > 0.5) ? 1 : 0);

		weights.ba = ComputeArea(dDown, dUp, e1, e2) * u_SubpixelBlend;
	}

	color = weights;
}