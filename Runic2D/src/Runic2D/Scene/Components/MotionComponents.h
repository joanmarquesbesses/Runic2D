#pragma once

#include "Runic2D/Math/Easing.h"
#include "Runic2D/Renderer/2D/Animation2D.h"
#include "Runic2D/Renderer/3D/Animation3D.h"

namespace Runic2D {

	struct RUNIC_API AnimationProfile
	{
		std::string Name = "New Anim";

		UUID AtlasTextureUUID = 0;
		Ref<Texture2D> AtlasTexture = nullptr;
		std::string TexturePath = "";

		UUID EmissiveTextureUUID = 0;
		Ref<Texture2D> EmissiveTexture;
		std::string EmissiveTexturePath = "";

		glm::vec2 TileSize = { 32.0f, 32.0f };

		int StartFrame = 0; 
		int FrameCount = 1; 
		int FramesPerRow = 0;
		float FrameTime = 0.1f; 

		bool Loop = true;
	};

	struct RUNIC_API Animation2DComponent
	{
		std::vector<AnimationProfile> Profiles;

		std::map<std::string, Ref<Animation2D>> Animations;
		Ref<Animation2D> CurrentAnimation = nullptr;
		std::string CurrentStateName = "";

		float TimeAccumulator = 0.0f; 
		uint32_t CurrentFrameIndex = 0;
		bool Loop = true; 
		bool Playing = true;

		Animation2DComponent() = default;
		Animation2DComponent(const Animation2DComponent&) = default;

		bool IsFinished() const
		{
			if (!CurrentAnimation) return true;

			if (Loop) return false;

			return CurrentFrameIndex >= (CurrentAnimation->GetFrameCount() - 1);
		}

		void Play(const std::string& name)
		{
			if (CurrentStateName == name) return;
			auto it = Animations.find(name);
			if (it != Animations.end())
			{
				CurrentAnimation = it->second;
				CurrentStateName = name;
				CurrentFrameIndex = 0;
				TimeAccumulator = 0.0f;
				Playing = true;
				for (auto& profile : Profiles)
				{
					if (profile.Name == name)
					{
						Loop = profile.Loop;
						break;
					}
				}
			}
		}
	};

	enum class TweenTarget { Position, Scale, Rotation, Color };

	struct TweenData {
		TweenTarget Target;
		EaseType Easing;
		glm::vec4 StartValue;
		glm::vec4 EndValue;
		float Duration = 1.0f;
		float TimeElapsed = 0.0f;
		bool PingPong = false;
		bool Reverse = false;
		bool Finished = false;
	};

	struct RUNIC_API TweenComponent {
		std::vector<TweenData> Tweens;
		bool IsPlaying = true;
		bool DestroyOnComplete = false;
		std::function<void(Entity)> OnComplete = nullptr;

		TweenComponent() = default;
		TweenComponent(const TweenComponent&) = default;
	};

	struct RUNIC_API MovementComponent {
		float speed = 0.0f;
		glm::vec2 direction{ 0.0f };
		bool AutoFlipVisuals = true;
	};

	struct RUNIC_API Animator3DComponent
	{
		int ClipIndex = 0;
		std::string ClipName = "";
		float CurrentTime = 0.0f;
		float Speed = 1.0f;
		bool Playing = true;
		bool Loop = true;

		// Estat de crossfade en runtime (no es serialitza)
		int PrevClipIndex = -1;
		std::string PrevClipName = "";
		float PrevTime = 0.0f;
		float PrevSpeed = 1.0f;
		bool PrevLoop = true;
		bool PrevPlaying = false;
		float BlendElapsed = 0.0f;
		float BlendDuration = 0.0f;

		// Matrius finals d'ossos i transformacions globals de nodes calculades cada frame per Animation3DSystem
		std::vector<glm::mat4> BoneMatrices;
		std::vector<glm::mat4> NodeGlobalTransforms;
		AABB DynamicBounds;
		// Estat intern de LOD / Culling en runtime (no es serialitza)
		float LODAccumulator = 0.0f;
		bool WasCulled = true;

		Animator3DComponent() = default;
		Animator3DComponent(const Animator3DComponent&) = default;

		bool IsBlending() const
		{
			return (PrevClipIndex >= 0 || !PrevClipName.empty())
				&& BlendDuration > 0.0f
				&& BlendElapsed < BlendDuration;
		}

		void ClearBlend()
		{
			PrevClipIndex = -1;
			PrevClipName.clear();
			PrevTime = 0.0f;
			PrevSpeed = 1.0f;
			PrevLoop = true;
			PrevPlaying = false;
			BlendElapsed = 0.0f;
			BlendDuration = 0.0f;
		}

		void Play(int clipIdx, bool resetTime = true)
		{
			if (ClipIndex != clipIdx || resetTime)
				CurrentTime = 0.0f;
			ClipIndex = clipIdx;
			ClipName.clear();
			Playing = true;
			ClearBlend();
		}

		void Play(const std::string& clipName, bool resetTime = true)
		{
			if (ClipName != clipName || resetTime)
				CurrentTime = 0.0f;
			ClipName = clipName;
			Playing = true;
			ClearBlend();
		}

		void Crossfade(int clipIdx, float duration = 0.15f, bool loop = true, float speed = 1.0f, bool restartIfSame = false)
		{
			const bool sameClip = ClipName.empty() && (ClipIndex == clipIdx);
			if (sameClip && !restartIfSame)
			{
				Loop = loop;
				Speed = speed;
				Playing = true;
				return;
			}

			if (duration <= 0.0001f)
			{
				ClipIndex = clipIdx;
				ClipName.clear();
				CurrentTime = 0.0f;
				Loop = loop;
				Speed = speed;
				Playing = true;
				ClearBlend();
				return;
			}

			PrevClipIndex = ClipIndex;
			PrevClipName = ClipName;
			PrevTime = CurrentTime;
			PrevSpeed = Speed;
			PrevLoop = Loop;
			PrevPlaying = Playing;

			BlendElapsed = 0.0f;
			BlendDuration = duration;

			ClipIndex = clipIdx;
			ClipName.clear();
			CurrentTime = 0.0f;
			Loop = loop;
			Speed = speed;
			Playing = true;
		}

		void Crossfade(const std::string& clipName, float duration = 0.15f, bool loop = true, float speed = 1.0f, bool restartIfSame = false)
		{
			const bool sameClip = (ClipName == clipName);
			if (sameClip && !restartIfSame)
			{
				Loop = loop;
				Speed = speed;
				Playing = true;
				return;
			}

			if (duration <= 0.0001f)
			{
				ClipName = clipName;
				CurrentTime = 0.0f;
				Loop = loop;
				Speed = speed;
				Playing = true;
				ClearBlend();
				return;
			}

			PrevClipIndex = ClipIndex;
			PrevClipName = ClipName;
			PrevTime = CurrentTime;
			PrevSpeed = Speed;
			PrevLoop = Loop;
			PrevPlaying = Playing;

			BlendElapsed = 0.0f;
			BlendDuration = duration;

			ClipName = clipName;
			CurrentTime = 0.0f;
			Loop = loop;
			Speed = speed;
			Playing = true;
		}
	};

	struct RUNIC_API BoneAttachment3DComponent
	{
		std::string BoneName = "";
		glm::vec3 PositionOffset = { 0.0f, 0.0f, 0.0f };
		glm::vec3 RotationOffset = { 0.0f, 0.0f, 0.0f }; // Graus
		bool FollowRotation = true;

		// Caché interna en runtime (no es serialitza)
		int CachedNodeIndex = -1;
		const SkeletonData* CachedSkeleton = nullptr;
		std::string CachedBoneName = "";

		BoneAttachment3DComponent() = default;
		BoneAttachment3DComponent(const BoneAttachment3DComponent&) = default;
	};
}
