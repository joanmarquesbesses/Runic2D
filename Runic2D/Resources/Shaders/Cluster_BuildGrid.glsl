#type compute
#version 450 core

layout(local_size_x = 1, local_size_y = 1, local_size_z = 1) in;

struct ClusterAABB
{
	vec4 MinPoint;
	vec4 MaxPoint;
};

layout(std430, binding = 3) writeonly buffer ClusterAABBs
{
	ClusterAABB u_Clusters[];
};

uniform mat4 u_InverseProjection;
uniform float u_ViewNearZ;
uniform float u_ViewFarZ;
uniform int u_IsOrtho;
uniform int u_GridSizeX;
uniform int u_GridSizeY;
uniform int u_GridSizeZ;

vec3 ScreenToView(vec4 clip)
{
	vec4 view = u_InverseProjection * clip;
	return view.xyz / view.w;
}

vec3 LineIntersectionToZPlane(vec3 pointOnRay, float zDistance)
{
	float t = zDistance / pointOnRay.z;
	return pointOnRay * t;
}

void main()
{
	uint tileIndex = gl_WorkGroupID.x
		+ gl_WorkGroupID.y * uint(u_GridSizeX)
		+ gl_WorkGroupID.z * uint(u_GridSizeX) * uint(u_GridSizeY);

	vec2 minTile = vec2(gl_WorkGroupID.xy) / vec2(float(u_GridSizeX), float(u_GridSizeY));
	vec2 maxTile = vec2(gl_WorkGroupID.xy + 1u) / vec2(float(u_GridSizeX), float(u_GridSizeY));

	vec2 ndcMin = minTile * 2.0 - 1.0;
	vec2 ndcMax = maxTile * 2.0 - 1.0;

	vec3 minAABB;
	vec3 maxAABB;

	if (u_IsOrtho == 1)
	{
		vec2 viewMinXY = ScreenToView(vec4(ndcMin, -1.0, 1.0)).xy;
		vec2 viewMaxXY = ScreenToView(vec4(ndcMax, -1.0, 1.0)).xy;

		float t0 = float(gl_WorkGroupID.z) / float(u_GridSizeZ);
		float t1 = float(gl_WorkGroupID.z + 1u) / float(u_GridSizeZ);
		float z0 = mix(u_ViewNearZ, u_ViewFarZ, t0);
		float z1 = mix(u_ViewNearZ, u_ViewFarZ, t1);

		minAABB = vec3(min(viewMinXY, viewMaxXY), min(z0, z1));
		maxAABB = vec3(max(viewMinXY, viewMaxXY), max(z0, z1));
	}
	else
	{
		float zNear = max(0.001, -u_ViewNearZ);
		float zFar = max(zNear + 0.01, -u_ViewFarZ);

		float tileNearZ = -zNear * pow(zFar / zNear, float(gl_WorkGroupID.z) / float(u_GridSizeZ));
		float tileFarZ  = -zNear * pow(zFar / zNear, float(gl_WorkGroupID.z + 1u) / float(u_GridSizeZ));

		vec3 minPointNearPlane = ScreenToView(vec4(ndcMin, -1.0, 1.0));
		vec3 maxPointNearPlane = ScreenToView(vec4(ndcMax, -1.0, 1.0));

		vec3 minPointNear = LineIntersectionToZPlane(minPointNearPlane, tileNearZ);
		vec3 minPointFar  = LineIntersectionToZPlane(minPointNearPlane, tileFarZ);
		vec3 maxPointNear = LineIntersectionToZPlane(maxPointNearPlane, tileNearZ);
		vec3 maxPointFar  = LineIntersectionToZPlane(maxPointNearPlane, tileFarZ);

		minAABB = min(min(minPointNear, minPointFar), min(maxPointNear, maxPointFar));
		maxAABB = max(max(minPointNear, minPointFar), max(maxPointNear, maxPointFar));
	}

	u_Clusters[tileIndex].MinPoint = vec4(minAABB, 0.0);
	u_Clusters[tileIndex].MaxPoint = vec4(maxAABB, 0.0);
}