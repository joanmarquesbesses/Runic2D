#include "R2Dpch.h"
#include "Animation3DSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Core/Threading/JobSystem.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Math/Frustum.h"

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

	static int ResolveClipIndex(const SkeletonData& skeleton, int clipIndex, const std::string& clipName)
	{
		if (skeleton.Clips.empty())
			return -1;

		if (!clipName.empty())
		{
			for (size_t i = 0; i < skeleton.Clips.size(); ++i)
			{
				if (skeleton.Clips[i].Name == clipName)
					return (int)i;
			}
		}

		return std::clamp(clipIndex, 0, (int)skeleton.Clips.size() - 1);
	}

	static void AdvanceClipTime(const AnimationClip& clip, float dt, float speed, bool loop, float& inOutTime, bool& inOutPlaying)
	{
		if (!inOutPlaying || clip.Duration <= 0.0001f)
			return;

		inOutTime += dt * speed;
		if (loop)
		{
			inOutTime = std::fmod(inOutTime, clip.Duration);
			if (inOutTime < 0.0f)
				inOutTime += clip.Duration;
		}
		else
		{
			if (speed >= 0.0f && inOutTime >= clip.Duration)
			{
				inOutTime = clip.Duration;
				inOutPlaying = false;
			}
			else if (speed < 0.0f && inOutTime <= 0.0f)
			{
				inOutTime = 0.0f;
				inOutPlaying = false;
			}
		}
	}

	static void AdvanceAnimatorState(
		Animator3DComponent& anim,
		const SkeletonData& skeleton,
		float dt,
		bool paused,
		const AnimationClip*& outActiveClip,
		const AnimationClip*& outPrevClip,
		bool& outIsBlending)
	{
		outActiveClip = nullptr;
		outPrevClip = nullptr;
		outIsBlending = false;

		if (!skeleton.IsValid())
			return;

		if (!skeleton.Clips.empty())
		{
			anim.ClipIndex = ResolveClipIndex(skeleton, anim.ClipIndex, anim.ClipName);
			outActiveClip = &skeleton.Clips[anim.ClipIndex];

			if (!paused)
				AdvanceClipTime(*outActiveClip, dt, anim.Speed, anim.Loop, anim.CurrentTime, anim.Playing);
		}

		outIsBlending = anim.IsBlending() && !skeleton.Clips.empty();
		if (outIsBlending)
		{
			if (!paused)
				anim.BlendElapsed += dt;

			if (anim.BlendElapsed >= anim.BlendDuration)
			{
				anim.ClearBlend();
				outIsBlending = false;
			}
			else
			{
				int prevIdx = ResolveClipIndex(skeleton, anim.PrevClipIndex, anim.PrevClipName);
				if (prevIdx >= 0 && prevIdx < (int)skeleton.Clips.size())
				{
					anim.PrevClipIndex = prevIdx;
					outPrevClip = &skeleton.Clips[prevIdx];
					if (!paused)
						AdvanceClipTime(*outPrevClip, dt, anim.PrevSpeed, anim.PrevLoop, anim.PrevTime, anim.PrevPlaying);
				}
				else
				{
					anim.ClearBlend();
					outIsBlending = false;
				}
			}
		}
	}

	static void EvaluateAnimator(Animator3DComponent& anim, const SkeletonData& skeleton, float dt, bool paused)
	{
		if (!skeleton.IsValid())
			return;

		const AnimationClip* activeClip = nullptr;
		const AnimationClip* prevClip = nullptr;
		bool isBlending = false;
		AdvanceAnimatorState(anim, skeleton, dt, paused, activeClip, prevClip, isBlending);

		struct NodeTRS
		{
			glm::vec3 Translation{ 0.0f };
			glm::quat Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
			glm::vec3 Scale{ 1.0f };
			uint8_t Touched = 0;
		};

		// Buffers scratch per fil del JobSystem (zero allocs en estat estacionari)
		thread_local std::vector<glm::mat4> t_LocalTransforms;
		thread_local std::vector<glm::mat4> t_GlobalTransforms;
		thread_local std::vector<NodeTRS> t_CurrPose;
		thread_local std::vector<NodeTRS> t_PrevPose;

		size_t nodeCount = skeleton.Nodes.size();
		t_LocalTransforms.resize(nodeCount);
		t_GlobalTransforms.resize(nodeCount);
		std::fill_n(t_GlobalTransforms.begin(), nodeCount, glm::mat4(1.0f));

		for (size_t i = 0; i < nodeCount; ++i)
			t_LocalTransforms[i] = skeleton.Nodes[i].DefaultLocalMatrix;

		if (isBlending && activeClip && prevClip)
		{
			t_CurrPose.resize(nodeCount);
			t_PrevPose.resize(nodeCount);
			for (size_t i = 0; i < nodeCount; ++i)
			{
				const SkeletonNode& node = skeleton.Nodes[i];
				t_CurrPose[i] = { node.DefaultTranslation, node.DefaultRotation, node.DefaultScale, 0 };
				t_PrevPose[i] = { node.DefaultTranslation, node.DefaultRotation, node.DefaultScale, 0 };
			}

			for (const auto& ch : prevClip->Channels)
			{
				if (ch.TargetNodeIndex < 0 || ch.TargetNodeIndex >= (int)nodeCount)
					continue;

				const SkeletonNode& node = skeleton.Nodes[ch.TargetNodeIndex];
				auto& dst = t_PrevPose[ch.TargetNodeIndex];
				dst.Translation = SampleVec3Channel(ch.Translations, anim.PrevTime, node.DefaultTranslation);
				dst.Rotation = SampleQuatChannel(ch.Rotations, anim.PrevTime, node.DefaultRotation);
				dst.Scale = SampleVec3Channel(ch.Scales, anim.PrevTime, node.DefaultScale);
				dst.Touched = 1;
			}

			for (const auto& ch : activeClip->Channels)
			{
				if (ch.TargetNodeIndex < 0 || ch.TargetNodeIndex >= (int)nodeCount)
					continue;

				const SkeletonNode& node = skeleton.Nodes[ch.TargetNodeIndex];
				auto& dst = t_CurrPose[ch.TargetNodeIndex];
				dst.Translation = SampleVec3Channel(ch.Translations, anim.CurrentTime, node.DefaultTranslation);
				dst.Rotation = SampleQuatChannel(ch.Rotations, anim.CurrentTime, node.DefaultRotation);
				dst.Scale = SampleVec3Channel(ch.Scales, anim.CurrentTime, node.DefaultScale);
				dst.Touched = 1;
			}

			float w = std::clamp(anim.BlendElapsed / anim.BlendDuration, 0.0f, 1.0f);
			w = w * w * (3.0f - 2.0f * w); // Smoothstep

			for (size_t i = 0; i < nodeCount; ++i)
			{
				if (!t_PrevPose[i].Touched && !t_CurrPose[i].Touched)
					continue;

				glm::vec3 t = glm::mix(t_PrevPose[i].Translation, t_CurrPose[i].Translation, w);
				glm::quat rPrev = t_PrevPose[i].Rotation;
				glm::quat rCurr = t_CurrPose[i].Rotation;
				if (glm::dot(rPrev, rCurr) < 0.0f)
					rCurr = -rCurr;
				glm::quat r = glm::normalize(glm::slerp(rPrev, rCurr, w));
				glm::vec3 s = glm::mix(t_PrevPose[i].Scale, t_CurrPose[i].Scale, w);

				t_LocalTransforms[i] =
					glm::translate(glm::mat4(1.0f), t)
					* glm::mat4_cast(r)
					* glm::scale(glm::mat4(1.0f), s);
			}
		}
		else if (activeClip)
		{
			for (const auto& ch : activeClip->Channels)
			{
				if (ch.TargetNodeIndex < 0 || ch.TargetNodeIndex >= (int)nodeCount)
					continue;

				const SkeletonNode& node = skeleton.Nodes[ch.TargetNodeIndex];
				glm::vec3 t = SampleVec3Channel(ch.Translations, anim.CurrentTime, node.DefaultTranslation);
				glm::quat r = SampleQuatChannel(ch.Rotations, anim.CurrentTime, node.DefaultRotation);
				glm::vec3 s = SampleVec3Channel(ch.Scales, anim.CurrentTime, node.DefaultScale);

				t_LocalTransforms[ch.TargetNodeIndex] =
					glm::translate(glm::mat4(1.0f), t)
					* glm::mat4_cast(r)
					* glm::scale(glm::mat4(1.0f), s);
			}
		}

		for (int nodeIdx : skeleton.TopologicalOrder)
		{
			int parentIdx = skeleton.Nodes[nodeIdx].ParentIndex;
			if (parentIdx >= 0 && parentIdx < (int)nodeCount)
				t_GlobalTransforms[nodeIdx] = t_GlobalTransforms[parentIdx] * t_LocalTransforms[nodeIdx];
			else
				t_GlobalTransforms[nodeIdx] = t_LocalTransforms[nodeIdx];
		}

		size_t boneCount = skeleton.Bones.size();
		anim.BoneMatrices.resize(boneCount);
		for (size_t b = 0; b < boneCount; ++b)
		{
			int nodeIdx = skeleton.Bones[b].NodeIndex;
			if (nodeIdx >= 0 && nodeIdx < (int)nodeCount)
				anim.BoneMatrices[b] = t_GlobalTransforms[nodeIdx] * skeleton.Bones[b].InverseBindMatrix;
			else
				anim.BoneMatrices[b] = glm::mat4(1.0f);
		}

		// Còpia preservant capacitat (evitem std::move perquè no destrueixi el buffer thread_local)
		anim.NodeGlobalTransforms.resize(nodeCount);
		if (nodeCount > 0)
			std::copy_n(t_GlobalTransforms.data(), nodeCount, anim.NodeGlobalTransforms.data());
		anim.DynamicBounds = ComputeSkinnedBounds(skeleton, t_GlobalTransforms);
	}

	void Animation3DSystem::OnUpdate(Timestep ts, Scene* scene)
	{
		if (!scene)
			return;

		R2D_PROFILE_SCOPE("Animation3D System: OnUpdate");

		float dt = std::min((float)ts, 0.1f);
		bool paused = scene->IsPaused();

		bool hasCamera = false;
		glm::vec3 cameraPos(0.0f);
		Frustum frustum{};

		if (m_UseCustomCamera)
		{
			hasCamera = true;
			cameraPos = m_CustomCameraPos;
			frustum = Frustum::FromViewProjection(m_CustomViewProj);
		}
		else if (Entity cameraEntity = scene->GetPrimaryCameraEntity())
		{
			hasCamera = true;
			const auto& cam = cameraEntity.GetComponent<CameraComponent>().Camera;
			glm::mat4 camTransform = cameraEntity.GetWorldTransform();
			cameraPos = glm::vec3(camTransform[3]);
			glm::mat4 viewProj = cam.GetProjection() * glm::inverse(camTransform);
			frustum = Frustum::FromViewProjection(viewProj);
		}

		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<MeshComponent, Animator3DComponent>();

		m_AnimatedEntities.clear();
		m_LastEvaluatedCount = 0;
		m_LastSkippedCount = 0;

		view.each([&](auto entityID, auto& mesh, auto& anim)
			{
				if (!mesh.MeshAsset && mesh.MeshHandle != 0)
					mesh.MeshAsset = ResourceManager::Get<Mesh>(mesh.MeshHandle);

				if (!mesh.MeshAsset || !mesh.MeshAsset->IsLoaded() || !mesh.MeshAsset->HasSkeleton())
					return;

				bool shouldEvaluate = !m_LODEnabled || !hasCamera || anim.BoneMatrices.empty() || paused;
				if (!shouldEvaluate)
				{
					const auto& skeleton = mesh.MeshAsset->GetSkeleton();
					glm::mat4 worldTx = Entity{ entityID, scene }.GetWorldTransform();
					glm::vec3 worldPos = glm::vec3(worldTx[3]);
					float dist = glm::length(worldPos - cameraPos);

					const AABB& bounds = anim.DynamicBounds.IsValid() ? anim.DynamicBounds : skeleton.BindPoseBounds;
					bool visible = frustum.IsBoxVisible(worldTx, bounds);

					if (!visible && dist > m_OffscreenCullDistance)
					{
						const AnimationClip* activeClip = nullptr;
						const AnimationClip* prevClip = nullptr;
						bool isBlending = false;
						AdvanceAnimatorState(anim, skeleton, dt, paused, activeClip, prevClip, isBlending);
						anim.WasCulled = true;
						anim.LODAccumulator = 0.0f;
						m_LastSkippedCount++;
						return;
					}

					float targetInterval = 0.0f;
					if (visible)
					{
						if (dist > m_LODFarDistance)
							targetInterval = 1.0f / 15.0f;
						else if (dist > m_LODStartDistance)
							targetInterval = 1.0f / 30.0f;
					}
					else
					{
						targetInterval = 1.0f / 10.0f;
					}

					if (anim.WasCulled || targetInterval <= 0.0f || (anim.LODAccumulator + dt) >= targetInterval)
					{
						anim.LODAccumulator = 0.0f;
						anim.WasCulled = false;
						shouldEvaluate = true;
					}
					else
					{
						anim.LODAccumulator += dt;
						const AnimationClip* activeClip = nullptr;
						const AnimationClip* prevClip = nullptr;
						bool isBlending = false;
						AdvanceAnimatorState(anim, skeleton, dt, paused, activeClip, prevClip, isBlending);
						m_LastSkippedCount++;
						return;
					}
				}
				else
				{
					anim.LODAccumulator = 0.0f;
					anim.WasCulled = false;
				}

				m_AnimatedEntities.push_back(entityID);
			});

		m_LastEvaluatedCount = (uint32_t)m_AnimatedEntities.size();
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