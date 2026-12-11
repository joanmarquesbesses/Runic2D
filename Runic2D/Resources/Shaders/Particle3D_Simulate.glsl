#type compute
#version 450 core

layout(local_size_x = 128, local_size_y = 1, local_size_z = 1) in;

struct GPUParticle
{
	vec4 PositionLife;    // xyz = world pos, w = lifeRemaining (<= 0 = morta)
	vec4 VelocityMaxLife; // xyz = velocity, w = totalLifeTime
	vec4 ColorBegin;
	vec4 ColorEnd;
	vec4 SizeRot;         // x = sizeBegin, y = sizeEnd, z = rotation, w = angularVelocity
};

layout(std430, binding = 7) buffer ParticlePoolSSBO
{
	GPUParticle u_Particles[];
};

layout(std430, binding = 8) buffer ParticleSpawnControlSSBO
{
	uint u_SpawnedThisFrame;
};

uniform int u_MaxParticles;
uniform int u_EmitCount;
uniform float u_DeltaTime;
uniform int u_RandomSeed;

uniform mat4 u_EmitterTransform;
uniform int u_Shape; // 0 = Point, 1 = Sphere, 2 = Box, 3 = Cone
uniform vec3 u_ShapeExtents;

uniform vec3 u_VelocityMin;
uniform vec3 u_VelocityMax;
uniform vec3 u_Gravity;

uniform float u_LifeMin;
uniform float u_LifeMax;
uniform float u_SizeBegin;
uniform float u_SizeEnd;
uniform float u_RotationSpeed;

uniform vec4 u_ColorBegin;
uniform vec4 u_ColorEnd;

uint PCGHash(uint inputVal)
{
	uint state = inputVal * 747796405u + 2891336453u;
	uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
	return (word >> 22u) ^ word;
}

float Rand01(inout uint state)
{
	state = PCGHash(state);
	return float(state) * 2.3283064365386963e-10;
}

float RandRange(inout uint state, float minVal, float maxVal)
{
	return mix(minVal, maxVal, Rand01(state));
}

void main()
{
	uint idx = gl_GlobalInvocationID.x;
	if (idx >= uint(u_MaxParticles))
		return;

	GPUParticle p = u_Particles[idx];

	if (p.PositionLife.w > 0.0)
	{
		p.PositionLife.w -= u_DeltaTime;
		if (p.PositionLife.w > 0.0)
		{
			p.VelocityMaxLife.xyz += u_Gravity * u_DeltaTime;
			p.PositionLife.xyz += p.VelocityMaxLife.xyz * u_DeltaTime;
			p.SizeRot.z += p.SizeRot.w * u_DeltaTime;
		}
	}

	if (p.PositionLife.w <= 0.0 && u_EmitCount > 0)
	{
		uint slot = atomicAdd(u_SpawnedThisFrame, 1u);
		if (slot < uint(u_EmitCount))
		{
			uint rng = PCGHash(idx ^ uint(u_RandomSeed));

			// Extraiem rotació pura de l'emissor (sense escala) perquè girar l'entitat orienti l'emissió
			vec3 axisX = normalize(vec3(u_EmitterTransform[0].xyz));
			vec3 axisY = normalize(vec3(u_EmitterTransform[1].xyz));
			vec3 axisZ = normalize(vec3(u_EmitterTransform[2].xyz));
			mat3 emitterRot = mat3(axisX, axisY, axisZ);
			vec3 emitterPos = u_EmitterTransform[3].xyz;

			vec3 localOffset = vec3(0.0);
			vec3 velDir = vec3(0.0, 1.0, 0.0);

			if (u_Shape == 1) // Sphere
			{
				float theta = RandRange(rng, 0.0, 6.2831853);
				float cosPhi = RandRange(rng, -1.0, 1.0);
				float sinPhi = sqrt(max(0.0, 1.0 - cosPhi * cosPhi));
				vec3 dir = vec3(sinPhi * cos(theta), cosPhi, sinPhi * sin(theta));
				float r = pow(Rand01(rng), 0.3333333) * max(u_ShapeExtents.x, 0.0);
				localOffset = dir * r;
			}
			else if (u_Shape == 2) // Box
			{
				localOffset = vec3(
					RandRange(rng, -0.5, 0.5),
					RandRange(rng, -0.5, 0.5),
					RandRange(rng, -0.5, 0.5)
				) * u_ShapeExtents;
			}
			else if (u_Shape == 3) // Cone (x = radi base, y = angle en graus)
			{
				float angleRad = radians(clamp(u_ShapeExtents.y * 45.0, 1.0, 89.0));
				float baseRadius = max(u_ShapeExtents.x, 0.0);
				float phi = RandRange(rng, 0.0, 6.2831853);
				float rad = sqrt(Rand01(rng)) * baseRadius;
				localOffset = vec3(cos(phi) * rad, 0.0, sin(phi) * rad);

				float cosTheta = mix(cos(angleRad), 1.0, Rand01(rng));
				float sinTheta = sqrt(max(0.0, 1.0 - cosTheta * cosTheta));
				velDir = vec3(sinTheta * cos(phi), cosTheta, sinTheta * sin(phi));
			}

			vec3 randomVel = vec3(
				RandRange(rng, u_VelocityMin.x, u_VelocityMax.x),
				RandRange(rng, u_VelocityMin.y, u_VelocityMax.y),
				RandRange(rng, u_VelocityMin.z, u_VelocityMax.z)
			);

			if (u_Shape == 3)
			{
				float speed = length(randomVel);
				randomVel = velDir * speed;
			}

			float life = max(RandRange(rng, u_LifeMin, u_LifeMax), 0.05);

			p.PositionLife = vec4(emitterPos + (u_EmitterTransform * vec4(localOffset, 0.0)).xyz, life);
			p.VelocityMaxLife = vec4(emitterRot * randomVel, life);
			p.ColorBegin = u_ColorBegin;
			p.ColorEnd = u_ColorEnd;
			p.SizeRot = vec4(
				u_SizeBegin,
				u_SizeEnd,
				RandRange(rng, 0.0, 6.2831853),
				RandRange(rng, -u_RotationSpeed, u_RotationSpeed)
			);
		}
	}

	u_Particles[idx] = p;
}