#include "SurvivorPCH.h"
#include "KnockbackSystem.h"

#include "Core/GameComponents.h"

using namespace Runic2D;

namespace Survivor {
	void Survivor::KnockbackSystem::OnFixedUpdate(Runic2D::Timestep ts, Runic2D::Scene* scene)
	{
		auto phys2D = scene->GetSystem<Runic2D::Physics2DSystem>();
		auto& registry = scene->GetEntityRegistry();
		auto view = registry.view<KnockbackComponent, Runic2D::Rigidbody2DComponent>();
		std::vector<entt::entity> entitiesToRemove;
		view.each([&](auto entity, auto& knockback, auto& rb)
			{
				knockback.TimeRemaining -= ts;
				if (knockback.TimeRemaining <= 0.0f)
				{
					if (phys2D)
					{
						Entity e{ entity, scene };
						phys2D->SetLinearVelocity(e, { 0.0f, 0.0f }, false);
						phys2D->AddFilterMaskBits(e, PhysicsLayers::Enemy);
					}
					entitiesToRemove.push_back(entity);
				}
			});

		for (auto e : entitiesToRemove) {
			registry.remove<KnockbackComponent>(e);
		}
	}
}

