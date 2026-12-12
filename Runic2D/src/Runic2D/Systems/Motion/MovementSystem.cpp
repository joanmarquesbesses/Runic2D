#include "R2Dpch.h"
#include "MovementSystem.h"

#include "Runic2D/Scene/Scene.h"

#include "Runic2D/Scene/Components/MotionComponents.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Scene/Components/RenderComponents.h"

#include "Runic2D/Systems/Physics/Physics2DSystem.h"

namespace Runic2D {
    void MovementSystem::OnFixedUpdate(Timestep ts, Scene* scene)
    {
        auto phys2D = scene->GetSystem<Physics2DSystem>();
        if (!phys2D) return;

        auto& registry = scene->GetEntityRegistry();
        auto view = registry.view<MovementComponent, Rigidbody2DComponent>();
        view.each(
            [&](auto entityID, auto& mv, auto& rb)
            {
                Entity entity{ entityID, scene };
                phys2D->SetLinearVelocity(entity, mv.direction * mv.speed, false);

                if (auto* sprite = registry.try_get<SpriteRendererComponent>(entityID))
                {
                    if (mv.AutoFlipVisuals) {
                        if (mv.direction.x > 0.01f)
                            sprite->FlipX = true;
                        else if (mv.direction.x < -0.01f)
                            sprite->FlipX = false;
                    }
                }
            }
        );
    }
}

