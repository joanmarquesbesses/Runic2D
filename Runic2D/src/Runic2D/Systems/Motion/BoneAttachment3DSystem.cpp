#include "R2Dpch.h"
#include "BoneAttachment3DSystem.h"

#include "Runic2D/Scene/Scene.h"
#include "Runic2D/Scene/Entity.h"
#include "Runic2D/Scene/Components/CoreComponents.h"
#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Math/Math.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include <cmath>

namespace Runic2D {

	static Entity FindAncestorSkeletonEntity(Entity entity, Scene* scene)
	{
		if (!entity || !scene)
			return {};

		auto& registry = scene->GetEntityRegistry();
		entt::entity current = entity.HasComponent<RelationshipComponent>()
			? entity.GetComponent<RelationshipComponent>().Parent
			: entt::null;

		while (current != entt::null && registry.valid(current))
		{
			Entity candidate{ current, scene };
			if (candidate.HasComponent<MeshComponent>() && candidate.HasComponent<Animator3DComponent>())
				return candidate;

			if (candidate.HasComponent<RelationshipComponent>())
			{
				entt::entity child = candidate.GetComponent<RelationshipComponent>().FirstChild;
				while (child != entt::null && registry.valid(child))
				{
					if (child != (entt::entity)entity)
					{
						Entity childEntity{ child, scene };
						if (childEntity.HasComponent<MeshComponent>() && childEntity.HasComponent<Animator3DComponent>())
							return childEntity;
					}
					child = registry.get<RelationshipComponent>(child).NextSibling;
				}
				current = candidate.GetComponent<RelationshipComponent>().Parent;
			}
			else
			{
				current = entt::null;
			}
		}
		return {};
	}

	static glm::quat ExtractNormalizedRotation(const glm::mat4& m)
	{
		glm::vec3 c0(m[0]);
		glm::vec3 c1(m[1]);
		glm::vec3 c2(m[2]);

		float l0 = glm::length(c0);
		float l1 = glm::length(c1);
		float l2 = glm::length(c2);

		glm::mat3 rotMat(
			l0 > 1e-5f ? (c0 / l0) : glm::vec3(1.0f, 0.0f, 0.0f),
			l1 > 1e-5f ? (c1 / l1) : glm::vec3(0.0f, 1.0f, 0.0f),
			l2 > 1e-5f ? (c2 / l2) : glm::vec3(0.0f, 0.0f, 1.0f)
		);
		return glm::normalize(glm::quat_cast(rotMat));
	}

	void BoneAttachment3DSystem::OnUpdate(Timestep ts, Scene* scene)
	{
		if (!scene)
			return;

		R2D_PROFILE_SCOPE("BoneAttachment3D System: OnUpdate");

		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<TransformComponent, BoneAttachment3DComponent>();
		auto physics3D = scene->GetSystem<Physics3DSystem>();

		view.each([&](auto entityID, auto& tc, auto& ba)
			{
				if (ba.BoneName.empty())
					return;

				Entity entity{ entityID, scene };
				Entity skeletonEntity = FindAncestorSkeletonEntity(entity, scene);
				if (!skeletonEntity)
					return;

				auto& mc = skeletonEntity.GetComponent<MeshComponent>();
				if (!mc.MeshAsset && mc.MeshHandle != 0)
					mc.MeshAsset = ResourceManager::Get<Mesh>(mc.MeshHandle);

				if (!mc.MeshAsset || !mc.MeshAsset->IsLoaded() || !mc.MeshAsset->HasSkeleton())
					return;

				const auto& skeleton = mc.MeshAsset->GetSkeleton();
				const auto& anim = skeletonEntity.GetComponent<Animator3DComponent>();

				if (ba.CachedSkeleton != &skeleton || ba.CachedBoneName != ba.BoneName)
				{
					ba.CachedSkeleton = &skeleton;
					ba.CachedBoneName = ba.BoneName;
					ba.CachedNodeIndex = -1;
					for (int i = 0; i < (int)skeleton.Nodes.size(); ++i)
					{
						if (skeleton.Nodes[i].Name == ba.BoneName)
						{
							ba.CachedNodeIndex = i;
							break;
						}
					}
				}

				if (ba.CachedNodeIndex < 0 || ba.CachedNodeIndex >= (int)anim.NodeGlobalTransforms.size())
					return;

				glm::mat4 skeletonWorld = skeletonEntity.GetWorldTransform();
				glm::mat4 boneWorld = skeletonWorld * anim.NodeGlobalTransforms[ba.CachedNodeIndex];

				glm::vec3 boneWorldPos = glm::vec3(boneWorld[3]);
				glm::quat boneWorldRot = ExtractNormalizedRotation(boneWorld);
				glm::quat rotOffsetQuat = glm::quat(glm::radians(ba.RotationOffset));

				glm::vec3 targetWorldPos;
				glm::quat targetWorldRot;
				if (ba.FollowRotation)
				{
					targetWorldRot = glm::normalize(boneWorldRot * rotOffsetQuat);
					targetWorldPos = boneWorldPos + boneWorldRot * ba.PositionOffset;
				}
				else
				{
					glm::quat skelWorldRot = ExtractNormalizedRotation(skeletonWorld);
					targetWorldRot = glm::normalize(skelWorldRot * rotOffsetQuat);
					targetWorldPos = boneWorldPos + skelWorldRot * ba.PositionOffset;
				}

				glm::mat4 parentWorld(1.0f);
				if (entity.HasComponent<RelationshipComponent>())
				{
					entt::entity parentID = entity.GetComponent<RelationshipComponent>().Parent;
					if (parentID != entt::null && registry.valid(parentID))
						parentWorld = Entity{ parentID, scene }.GetWorldTransform();
				}

				glm::mat4 targetWorldNoScale = glm::translate(glm::mat4(1.0f), targetWorldPos) * glm::toMat4(targetWorldRot);
				glm::mat4 localMatrix = glm::inverse(parentWorld) * targetWorldNoScale;

				glm::vec3 localPos, localRotEuler, localScale;
				if (Math::DecomposeTransform(localMatrix, localPos, localRotEuler, localScale))
				{
					tc.SetTranslation(localPos);
					tc.SetRotation(localRotEuler);
					tc.SetWorldTransform(parentWorld * tc.GetTransform());
					tc.ClearDirty();
				}

				if (physics3D && entity.HasComponent<Rigidbody3DComponent>())
					physics3D->SetPositionAndRotation(entity, targetWorldPos, targetWorldRot);
			});
	}

}