#pragma once

#include "Runic2D/Renderer/3D/Mesh.h"
#include <glm/glm.hpp>
#include <array>
#include <cmath>

namespace Runic2D {

	struct Frustum
	{
		// Left, Right, Bottom, Top, Near, Far (xyz = normal, w = distance)
		std::array<glm::vec4, 6> Planes{};

		static Frustum FromViewProjection(const glm::mat4& vp)
		{
			Frustum frustum;
			const glm::vec4 row0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
			const glm::vec4 row1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
			const glm::vec4 row2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
			const glm::vec4 row3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);

			frustum.Planes[0] = row3 + row0; // Left
			frustum.Planes[1] = row3 - row0; // Right
			frustum.Planes[2] = row3 + row1; // Bottom
			frustum.Planes[3] = row3 - row1; // Top
			frustum.Planes[4] = row3 + row2; // Near
			frustum.Planes[5] = row3 - row2; // Far

			for (auto& plane : frustum.Planes)
			{
				float len = glm::length(glm::vec3(plane));
				if (len > 0.00001f)
					plane /= len;
			}

			return frustum;
		}

		bool IsBoxVisible(const glm::mat4& modelMatrix, const AABB& localBounds) const
		{
			if (!localBounds.IsValid())
				return true;

			glm::vec3 localCenter = (localBounds.Min + localBounds.Max) * 0.5f;
			glm::vec3 localExtents = (localBounds.Max - localBounds.Min) * 0.5f;

			glm::vec3 worldCenter = glm::vec3(modelMatrix * glm::vec4(localCenter, 1.0f));

			glm::vec3 right = glm::abs(glm::vec3(modelMatrix[0])) * localExtents.x;
			glm::vec3 up = glm::abs(glm::vec3(modelMatrix[1])) * localExtents.y;
			glm::vec3 forward = glm::abs(glm::vec3(modelMatrix[2])) * localExtents.z;
			glm::vec3 worldExtents = right + up + forward;

			for (const auto& plane : Planes)
			{
				glm::vec3 n(plane);
				float d = plane.w;
				float dist = glm::dot(n, worldCenter) + d;
				float radius = glm::dot(glm::abs(n), worldExtents);
				if (dist + radius < 0.0f)
					return false;
			}

			return true;
		}

		bool IsSphereVisible(const glm::vec3& center, float radius) const
		{
			for (const auto& plane : Planes)
			{
				if (glm::dot(glm::vec3(plane), center) + plane.w + radius < 0.0f)
					return false;
			}
			return true;
		}
	};
}