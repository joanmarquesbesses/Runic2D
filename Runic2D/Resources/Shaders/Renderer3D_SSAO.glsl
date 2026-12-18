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

uniform sampler2D u_DepthMap;
uniform mat4 u_InvProj;
uniform mat4 u_Proj;
uniform vec2 u_TexelSize;

uniform float u_SSAORadius;
uniform float u_SSAOBias;
uniform float u_SSAOStrength;
uniform int u_SSAOSamples;

vec3 GetViewPos(vec2 uv)
{
	float d = texture(u_DepthMap, uv).r;
	vec4 vp = u_InvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
	return vp.xyz / (sign(vp.w) * max(abs(vp.w), 0.00001));
}

float Hash12(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

void main()
{
	float centerDepth = texture(u_DepthMap, v_TexCoord).r;
	if (centerDepth >= 0.99999)
	{
		o_Color = vec4(1.0);
		return;
	}

	vec3 P = GetViewPos(v_TexCoord);

	// Reconstrucció de normal en view-space triant les vores amb menys salt de profunditat
	vec3 Pr = GetViewPos(clamp(v_TexCoord + vec2(u_TexelSize.x, 0.0), vec2(0.0), vec2(1.0)));
	vec3 Pl = GetViewPos(clamp(v_TexCoord - vec2(u_TexelSize.x, 0.0), vec2(0.0), vec2(1.0)));
	vec3 Pu = GetViewPos(clamp(v_TexCoord + vec2(0.0, u_TexelSize.y), vec2(0.0), vec2(1.0)));
	vec3 Pd = GetViewPos(clamp(v_TexCoord - vec2(0.0, u_TexelSize.y), vec2(0.0), vec2(1.0)));

	vec3 dX = (abs(Pr.z - P.z) < abs(P.z - Pl.z)) ? (Pr - P) : (P - Pl);
	vec3 dY = (abs(Pu.z - P.z) < abs(P.z - Pd.z)) ? (Pu - P) : (P - Pd);
	vec3 crossN = cross(dX, dY);
	if (dot(crossN, crossN) < 1e-10)
	{
		o_Color = vec4(1.0);
		return;
	}
	vec3 N = normalize(crossN);

	float randAngle = Hash12(gl_FragCoord.xy) * 6.2831853;
	vec3 randVec = vec3(cos(randAngle), sin(randAngle), 0.0);
	vec3 tangent = randVec - N * dot(randVec, N);
	if (dot(tangent, tangent) < 1e-6)
		tangent = abs(N.z) < 0.99 ? normalize(cross(N, vec3(0.0, 0.0, 1.0))) : vec3(1.0, 0.0, 0.0);
	else
		tangent = normalize(tangent);
	vec3 bitangent = cross(N, tangent);
	mat3 TBN = mat3(tangent, bitangent, N);

	int samples = clamp(u_SSAOSamples, 4, 32);
	float radius = max(u_SSAORadius, 0.05);
	float occlusion = 0.0;

	for (int i = 0; i < samples; ++i)
	{
		float frac = (float(i) + 0.5) / float(samples);
		float scale = mix(0.1, 1.0, frac * frac);
		float angle = float(i) * 2.39996323 + randAngle;

		float cosT = sqrt(1.0 - frac * 0.85);
		float sinT = sqrt(max(0.0, 1.0 - cosT * cosT));
		vec3 sampleDir = vec3(cos(angle) * sinT, sin(angle) * sinT, cosT);

		vec3 samplePos = P + (TBN * sampleDir) * (radius * scale);

		vec4 offset = u_Proj * vec4(samplePos, 1.0);
		if (abs(offset.w) < 0.00001)
			continue;
		vec2 sampleUV = (offset.xy / offset.w) * 0.5 + 0.5;
		if (sampleUV.x < 0.0 || sampleUV.x > 1.0 || sampleUV.y < 0.0 || sampleUV.y > 1.0)
			continue;

		float sampleDepthZ = GetViewPos(sampleUV).z;
		float rangeCheck = smoothstep(0.0, 1.0, radius / max(abs(P.z - sampleDepthZ), 0.0001));
		occlusion += ((sampleDepthZ >= samplePos.z + u_SSAOBias) ? 1.0 : 0.0) * rangeCheck;
	}

	float ao = 1.0 - (occlusion / float(samples));
	ao = pow(clamp(ao, 0.0, 1.0), max(u_SSAOStrength, 0.0));
	o_Color = vec4(ao, ao, ao, 1.0);
}