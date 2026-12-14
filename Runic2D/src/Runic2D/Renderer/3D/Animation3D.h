#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cfloat>
#include <string>
#include <vector>

namespace Runic2D {

	static constexpr uint32_t MAX_BONES_3D = 128;

	struct AABB
	{
		glm::vec3 Min{ FLT_MAX };
		glm::vec3 Max{ -FLT_MAX };

		void Expand(const glm::vec3& p)
		{
			Min = glm::min(Min, p);
			Max = glm::max(Max, p);
		}

		void Expand(const AABB& other)
		{
			if (!other.IsValid())
				return;
			Min = glm::min(Min, other.Min);
			Max = glm::max(Max, other.Max);
		}

		bool IsValid() const
		{
			return Min.x <= Max.x && Min.y <= Max.y && Min.z <= Max.z;
		}
	};

	inline AABB TransformAABB(const glm::mat4& transform, const AABB& localBounds)
	{
		if (!localBounds.IsValid())
			return {};

		glm::vec3 localCenter = (localBounds.Min + localBounds.Max) * 0.5f;
		glm::vec3 localExtents = (localBounds.Max - localBounds.Min) * 0.5f;
		glm::vec3 worldCenter = glm::vec3(transform * glm::vec4(localCenter, 1.0f));

		glm::vec3 right = glm::abs(glm::vec3(transform[0])) * localExtents.x;
		glm::vec3 up = glm::abs(glm::vec3(transform[1])) * localExtents.y;
		glm::vec3 forward = glm::abs(glm::vec3(transform[2])) * localExtents.z;
		glm::vec3 worldExtents = right + up + forward;

		return { worldCenter - worldExtents, worldCenter + worldExtents };
	}

	struct SkeletonNode
	{
		std::string Name;
		int ParentIndex = -1;
		glm::vec3 DefaultTranslation{ 0.0f };
		glm::quat DefaultRotation{ 1.0f, 0.0f, 0.0f, 0.0f };
		glm::vec3 DefaultScale{ 1.0f };
		glm::mat4 DefaultLocalMatrix{ 1.0f };
		bool HasMatrix = false;
	};

	struct SkeletonBone
	{
		int NodeIndex = -1;
		glm::mat4 InverseBindMatrix{ 1.0f };
		AABB LocalBounds;
	};

	struct AnimationKeyframeVec3
	{
		float Time = 0.0f;
		glm::vec3 Value{ 0.0f };
	};

	struct AnimationKeyframeQuat
	{
		float Time = 0.0f;
		glm::quat Value{ 1.0f, 0.0f, 0.0f, 0.0f };
	};

	struct AnimationChannel
	{
		int TargetNodeIndex = -1;
		std::vector<AnimationKeyframeVec3> Translations;
		std::vector<AnimationKeyframeQuat> Rotations;
		std::vector<AnimationKeyframeVec3> Scales;
	};

	struct AnimationClip
	{
		std::string Name;
		float Duration = 0.0f;
		std::vector<AnimationChannel> Channels;
	};

	struct SkeletonData
	{
		std::vector<SkeletonNode> Nodes;
		std::vector<int> TopologicalOrder; // Pare sempre abans que fill
		std::vector<SkeletonBone> Bones;
		std::vector<glm::mat4> BindPoseMatrices;
		std::vector<AnimationClip> Clips;
		AABB BindPoseBounds;
		AABB UnweightedSkinnedBounds;

		bool IsValid() const { return !Nodes.empty() && (!Bones.empty() || !Clips.empty()); }
		bool HasClips() const { return !Clips.empty(); }
	};

	inline AABB ComputeSkinnedBounds(const SkeletonData& skeleton, const std::vector<glm::mat4>& globalTransforms)
	{
		AABB bounds = skeleton.UnweightedSkinnedBounds;
		const size_t nodeCount = globalTransforms.size();
		for (const SkeletonBone& bone : skeleton.Bones)
		{
			if (!bone.LocalBounds.IsValid())
				continue;

			if (bone.NodeIndex >= 0 && bone.NodeIndex < (int)nodeCount)
				bounds.Expand(TransformAABB(globalTransforms[bone.NodeIndex], bone.LocalBounds));
			else
				bounds.Expand(bone.LocalBounds);
		}
		return bounds;
	}

}