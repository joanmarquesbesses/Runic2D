#type compute
#version 450 core

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

struct ClusterAABB
{
	vec4 MinPoint;
	vec4 MaxPoint;
};

struct PointLightData
{
	vec4 PositionRadius;
	vec4 ColorIntensity;
	vec4 Params;
	vec4 DirectionInner;
	vec4 VolumetricParams;
};

layout(std430, binding = 3) readonly buffer ClusterAABBs
{
	ClusterAABB u_Clusters[];
};

layout(std430, binding = 4) readonly buffer PointLightsSSBO
{
	PointLightData u_ClusterPointLights[];
};

layout(std430, binding = 5) writeonly buffer ClusterLightGridSSBO
{
	uvec2 u_LightGrid[];
};

layout(std430, binding = 6) buffer ClusterLightIndicesSSBO
{
	uint u_GlobalIndexCount;
	uint u_LightIndices[];
};

uniform mat4 u_ViewMatrix;
uniform int u_PointLightCount;
uniform int u_ClusterCount;
uniform int u_MaxTotalIndices;

const uint MAX_LIGHTS_PER_CLUSTER = 128u;

bool TestSphereAABB(vec3 centerView, float radius, ClusterAABB aabb)
{
	vec3 closest = clamp(centerView, aabb.MinPoint.xyz, aabb.MaxPoint.xyz);
	vec3 diff = centerView - closest;
	return dot(diff, diff) <= (radius * radius);
}

void main()
{
	uint clusterIndex = gl_GlobalInvocationID.x;
	if (clusterIndex >= uint(u_ClusterCount))
		return;

	ClusterAABB aabb = u_Clusters[clusterIndex];
	uint visibleIndices[MAX_LIGHTS_PER_CLUSTER];
	uint visibleCount = 0u;

	uint totalLights = uint(max(u_PointLightCount, 0));
	for (uint i = 0u; i < totalLights; ++i)
	{
		vec3 worldPos = u_ClusterPointLights[i].PositionRadius.xyz;
		float radius = max(u_ClusterPointLights[i].PositionRadius.w, 0.001);
		vec3 viewPos = (u_ViewMatrix * vec4(worldPos, 1.0)).xyz;

		if (TestSphereAABB(viewPos, radius, aabb))
		{
			if (visibleCount < MAX_LIGHTS_PER_CLUSTER)
			{
				visibleIndices[visibleCount] = i;
				visibleCount++;
			}
		}
	}

	uint offset = 0u;
	if (visibleCount > 0u)
	{
		offset = atomicAdd(u_GlobalIndexCount, visibleCount);
		uint maxTotal = uint(u_MaxTotalIndices);
		uint writeCount = (offset < maxTotal) ? min(visibleCount, maxTotal - offset) : 0u;
		for (uint i = 0u; i < writeCount; ++i)
			u_LightIndices[offset + i] = visibleIndices[i];
		visibleCount = writeCount;
	}

	u_LightGrid[clusterIndex] = uvec2(offset, visibleCount);
}