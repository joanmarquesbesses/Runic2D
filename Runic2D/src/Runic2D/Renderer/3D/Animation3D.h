#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

namespace Runic2D {

	static constexpr uint32_t MAX_BONES_3D = 128;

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

		bool IsValid() const { return !Nodes.empty() && (!Bones.empty() || !Clips.empty()); }
		bool HasClips() const { return !Clips.empty(); }
	};

}