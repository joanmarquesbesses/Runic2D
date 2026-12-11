#include "R2Dpch.h"
#include "Animation3DSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Core/Threading/JobSystem.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Runic2D {

	static glm::vec3 SampleVec3Channel(const std::vector<AnimationKeyframeVec3>& keys, float time, const glm::vec3& defaultVal)
	{
		if (keys.empty()) return defaultVal;
		if (keys.size() == 1 || time <= keys.front().Time) return keys.front().Value;
		if (time >= keys.back().Time) return keys.back().Value;

		auto it = std::upper_bound(keys.begin(), keys.end(), time,
			[](float t, const AnimationKeyframeVec3& kf) { return t < kf.Time; });

		size_t k1 = (size_t)std::distance(keys.begin(), it);
		size_t k0 = (k1 > 0) ? (k1 - 1) : 0;

		float dt = keys[k1].Time - keys[k0].Time;
		float factor = (dt > 0.00001f) ? std::clamp((time - keys[k0].Time) / dt, 0.0f, 1.0f) : 0.0f;
		return glm::mix(keys[k0].Value, keys[k1].Value, factor);
	}

	static glm::quat SampleQuatChannel(const std::vector<AnimationKeyframeQuat>& keys, float time, const glm::quat& defaultVal)
	{
		if (keys.empty()) return defaultVal;
		if (keys.size() == 1 || time <= keys.front().Time) return keys.front().Value;
		if (time >= keys.back().Time) return keys.back().Value;

		auto it = std::upper_bound(keys.begin(), keys.end(), time,
			[](float t, const AnimationKeyframeQuat& kf) { return t < kf.Time; });

		size_t k1 = (size_t)std::distance(keys.begin(), it);
		size_t k0 = (k1 > 0) ? (k1 - 1) : 0;

		float dt = keys[k1].Time - keys[k0].Time;
		float factor = (dt > 0.00001f) ? std::clamp((time - keys[k0].Time) / dt, 0.0f, 1.0f) : 0.0f;
		return glm::normalize(glm::slerp(keys[k0].Value, keys[k1].Value, factor));
	}

	static void EvaluateAnimator(Animator3DComponent& anim, const SkeletonData& skeleton, float dt, bool paused)
	{
		if (!skeleton.IsValid())
			return;

		const AnimationClip* activeClip = nullptr;
		if (!skeleton.Clips.empty())
		{
			if (!anim.ClipName.empty())
			{
				for (size_t i = 0; i < skeleton.Clips.size(); ++i)
				{
					if (skeleton.Clips[i].Name == anim.ClipName)
					{
						anim.ClipIndex = (int)i;
						break;
					}
				}
			}

			anim.ClipIndex = std::clamp(anim.ClipIndex, 0, (int)skeleton.Clips.size() - 1);
			activeClip = &skeleton.Clips[anim.ClipIndex];

			if (anim.Playing && !paused && activeClip->Duration > 0.0001f)
			{
				anim.CurrentTime += dt * anim.Speed;
				if (anim.Loop)
				{
					anim.CurrentTime = std::fmod(anim.CurrentTime, activeClip->Duration);
					if (anim.CurrentTime < 0.0f)
						anim.CurrentTime += activeClip->Duration;
				}
				else
				{
					if (anim.Speed >= 0.0f && anim.CurrentTime >= activeClip->Duration)
					{
						anim.CurrentTime = activeClip->Duration;
						anim.Playing = false;
					}
					else if (anim.Speed < 0.0f && anim.CurrentTime <= 0.0f)
					{
						anim.CurrentTime = 0.0f;
						anim.Playing = false;
					}
				}
			}
		}

		size_t nodeCount = skeleton.Nodes.size();
		std::vector<glm::mat4> localTransforms(nodeCount);
		std::vector<glm::mat4> globalTransforms(nodeCount, glm::mat4(1.0f));

		for (size_t i = 0; i < nodeCount; ++i)
			localTransforms[i] = skeleton.Nodes[i].DefaultLocalMatrix;

		if (activeClip)
		{
			for (const auto& ch : activeClip->Channels)
			{
				if (ch.TargetNodeIndex < 0 || ch.TargetNodeIndex >= (int)nodeCount)
					continue;

				const SkeletonNode& node = skeleton.Nodes[ch.TargetNodeIndex];
				glm::vec3 t = SampleVec3Channel(ch.Translations, anim.CurrentTime, node.DefaultTranslation);
				glm::quat r = SampleQuatChannel(ch.Rotations, anim.CurrentTime, node.DefaultRotation);
				glm::vec3 s = SampleVec3Channel(ch.Scales, anim.CurrentTime, node.DefaultScale);

				localTransforms[ch.TargetNodeIndex] =
					glm::translate(glm::mat4(1.0f), t)
					* glm::mat4_cast(r)
					* glm::scale(glm::mat4(1.0f), s);
			}
		}

		for (int nodeIdx : skeleton.TopologicalOrder)
		{
			int parentIdx = skeleton.Nodes[nodeIdx].ParentIndex;
			if (parentIdx >= 0 && parentIdx < (int)nodeCount)
				globalTransforms[nodeIdx] = globalTransforms[parentIdx] * localTransforms[nodeIdx];
			else
				globalTransforms[nodeIdx] = localTransforms[nodeIdx];
		}

		size_t boneCount = skeleton.Bones.size();
		anim.BoneMatrices.resize(boneCount);
		for (size_t b = 0; b < boneCount; ++b)
		{
			int nodeIdx = skeleton.Bones[b].NodeIndex;
			if (nodeIdx >= 0 && nodeIdx < (int)nodeCount)
				anim.BoneMatrices[b] = globalTransforms[nodeIdx] * skeleton.Bones[b].InverseBindMatrix;
			else
				anim.BoneMatrices[b] = glm::mat4(1.0f);
		}
	}

	void Animation3DSystem::OnUpdate(Timestep ts, Scene* scene)
	{
		if (!scene)
			return;

		R2D_PROFILE_SCOPE("Animation3D System: OnUpdate");

		float dt = std::min((float)ts, 0.1f);
		bool paused = scene->IsPaused();

		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<MeshComponent, Animator3DComponent>();

		m_AnimatedEntities.clear();
		view.each([&](auto entityID, auto& mesh, auto& anim)
			{
				if (!mesh.MeshAsset && mesh.MeshHandle != 0)
					mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

				if (mesh.MeshAsset && mesh.MeshAsset->IsLoaded() && mesh.MeshAsset->HasSkeleton())
					m_AnimatedEntities.push_back(entityID);
			});

		if (m_AnimatedEntities.empty())
			return;

		auto stats = JobSystem::Dispatch((uint32_t)m_AnimatedEntities.size(), 4, [&](uint32_t start, uint32_t end)
			{
				for (uint32_t i = start; i < end; ++i)
				{
					entt::entity e = m_AnimatedEntities[i];
					auto& mesh = registry.get<MeshComponent>(e);
					auto& anim = registry.get<Animator3DComponent>(e);
					EvaluateAnimator(anim, mesh.MeshAsset->GetSkeleton(), dt, paused);
				}
			});

		if (stats.GroupsDispatched > 0)
			JobSystem::Wait();

		m_AnimatedEntities.clear();
	}

}