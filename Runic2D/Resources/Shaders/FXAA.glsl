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

uniform sampler2D u_Texture;
uniform float u_EdgeThreshold;
uniform float u_SubpixelBlend;

float Luma(vec3 rgb)
{
	return dot(clamp(rgb, 0.0, 1.0), vec3(0.299, 0.587, 0.114));
}

void main()
{
	vec2 texelSize = 1.0 / vec2(textureSize(u_Texture, 0));

	vec3 rgbM  = texture(u_Texture, v_TexCoord).rgb;
	vec3 rgbN  = texture(u_Texture, v_TexCoord + vec2( 0.0,  1.0) * texelSize).rgb;
	vec3 rgbS  = texture(u_Texture, v_TexCoord + vec2( 0.0, -1.0) * texelSize).rgb;
	vec3 rgbE  = texture(u_Texture, v_TexCoord + vec2( 1.0,  0.0) * texelSize).rgb;
	vec3 rgbW  = texture(u_Texture, v_TexCoord + vec2(-1.0,  0.0) * texelSize).rgb;

	float lumaM = Luma(rgbM);
	float lumaN = Luma(rgbN);
	float lumaS = Luma(rgbS);
	float lumaE = Luma(rgbE);
	float lumaW = Luma(rgbW);

	float lumaMin = min(lumaM, min(min(lumaN, lumaS), min(lumaE, lumaW)));
	float lumaMax = max(lumaM, max(max(lumaN, lumaS), max(lumaE, lumaW)));
	float lumaRange = lumaMax - lumaMin;

	if (lumaRange < max(0.0312, lumaMax * u_EdgeThreshold))
	{
		color = vec4(rgbM, 1.0);
		return;
	}

	float lumaNW = Luma(texture(u_Texture, v_TexCoord + vec2(-1.0,  1.0) * texelSize).rgb);
	float lumaNE = Luma(texture(u_Texture, v_TexCoord + vec2( 1.0,  1.0) * texelSize).rgb);
	float lumaSW = Luma(texture(u_Texture, v_TexCoord + vec2(-1.0, -1.0) * texelSize).rgb);
	float lumaSE = Luma(texture(u_Texture, v_TexCoord + vec2( 1.0, -1.0) * texelSize).rgb);

	float lumaNS = lumaN + lumaS;
	float lumaWE = lumaW + lumaE;

	float subpixRcpRange = 1.0 / lumaRange;
	float subpixNSWE = lumaNS + lumaWE;
	float edgeHorz1 = (-2.0 * lumaM) + lumaNS;
	float edgeVert1 = (-2.0 * lumaM) + lumaWE;

	float lumaNESE = lumaNE + lumaSE;
	float lumaNWNE = lumaNW + lumaNE;
	float edgeHorz2 = (-2.0 * lumaE) + lumaNESE;
	float edgeVert2 = (-2.0 * lumaN) + lumaNWNE;

	float lumaNWSW = lumaNW + lumaSW;
	float lumaSWSE = lumaSW + lumaSE;
	float edgeHorz4 = (abs(edgeHorz1) * 2.0) + abs(edgeHorz2);
	float edgeVert4 = (abs(edgeVert1) * 2.0) + abs(edgeVert2);
	float edgeHorz3 = (-2.0 * lumaW) + lumaNWSW;
	float edgeVert3 = (-2.0 * lumaS) + lumaSWSE;
	float edgeHorz = abs(edgeHorz3) + edgeHorz4;
	float edgeVert = abs(edgeVert3) + edgeVert4;

	bool horzSpan = edgeHorz >= edgeVert;
	float lengthSign = horzSpan ? texelSize.y : texelSize.x;

	float luma1 = horzSpan ? lumaS : lumaW;
	float luma2 = horzSpan ? lumaN : lumaE;
	float gradient1 = luma1 - lumaM;
	float gradient2 = luma2 - lumaM;

	bool pair1 = abs(gradient1) >= abs(gradient2);
	float gradient = max(abs(gradient1), abs(gradient2));
	if (pair1)
		lengthSign = -lengthSign;

	float lumaLocalAvg = 0.5 * ((pair1 ? luma1 : luma2) + lumaM);
	float gradientScaled = gradient * 0.25;

	vec2 posB = v_TexCoord;
	if (!horzSpan) posB.x += lengthSign * 0.5;
	if (horzSpan)  posB.y += lengthSign * 0.5;

	vec2 offNP = horzSpan ? vec2(texelSize.x, 0.0) : vec2(0.0, texelSize.y);

	vec2 posN = posB - offNP;
	vec2 posP = posB + offNP;
	float lumaEndN = Luma(texture(u_Texture, posN).rgb) - lumaLocalAvg;
	float lumaEndP = Luma(texture(u_Texture, posP).rgb) - lumaLocalAvg;

	bool doneN = abs(lumaEndN) >= gradientScaled;
	bool doneP = abs(lumaEndP) >= gradientScaled;

	const float stepScales[7] = float[](1.5, 2.0, 2.0, 2.0, 4.0, 8.0, 8.0);
	for (int i = 0; i < 7; ++i)
	{
		if (doneN && doneP)
			break;
		if (!doneN)
		{
			posN -= offNP * stepScales[i];
			lumaEndN = Luma(texture(u_Texture, posN).rgb) - lumaLocalAvg;
			doneN = abs(lumaEndN) >= gradientScaled;
		}
		if (!doneP)
		{
			posP += offNP * stepScales[i];
			lumaEndP = Luma(texture(u_Texture, posP).rgb) - lumaLocalAvg;
			doneP = abs(lumaEndP) >= gradientScaled;
		}
	}

	float dstN = horzSpan ? (v_TexCoord.x - posN.x) : (v_TexCoord.y - posN.y);
	float dstP = horzSpan ? (posP.x - v_TexCoord.x) : (posP.y - v_TexCoord.y);
	bool goodSpanN = (lumaEndN < 0.0) != ((lumaM - lumaLocalAvg) < 0.0);
	bool goodSpanP = (lumaEndP < 0.0) != ((lumaM - lumaLocalAvg) < 0.0);

	float spanLength = dstN + dstP;
	float dst = min(dstN, dstP);
	bool goodSpan = (dstN < dstP) ? goodSpanN : goodSpanP;
	float pixelOffset = goodSpan ? (0.5 - dst / max(spanLength, 1e-5)) : 0.0;

	float subpixL = (subpixNSWE * 2.0 + lumaNWNE + lumaSWSE) * (1.0 / 12.0);
	float subpixOffset = clamp(abs(subpixL - lumaM) * subpixRcpRange, 0.0, 1.0);
	float subpixFactor = smoothstep(0.0, 1.0, subpixOffset);
	subpixFactor = subpixFactor * subpixFactor * u_SubpixelBlend;

	float finalOffset = max(pixelOffset, subpixFactor);

	vec2 finalUV = v_TexCoord;
	if (!horzSpan) finalUV.x += finalOffset * lengthSign;
	if (horzSpan)  finalUV.y += finalOffset * lengthSign;

	color = vec4(texture(u_Texture, finalUV).rgb, 1.0);
}