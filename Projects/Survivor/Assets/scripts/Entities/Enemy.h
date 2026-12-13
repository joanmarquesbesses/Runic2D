#pragma once

#include "Runic2D.h"
#include "Core/GameComponents.h"
#include "EntityFactory.h"

using namespace Runic2D;

namespace Survivor {

    class Enemy : public ScriptableEntity {
    public:

        Entity m_Player;
        float m_TintTime = 0.0f;
        float m_KnockbackTime = 0.0f;
        Physics2DSystem* m_PhysicsSystem = nullptr;

        bool m_IsDead = false;

        virtual void OnCreate() override {
            m_Player = GetScene()->GetEntityWithComponent<PlayerStatsComponent>();
            m_PhysicsSystem = GetScene()->GetSystem<Physics2DSystem>().get();
        }

        virtual void OnUpdate(Timestep ts) override {

            if (m_IsDead) {
                auto& anim = GetComponent<Animation2DComponent>();
                if (anim.IsFinished()) {
                    Destroy();
                }
                return;
            }

            auto& stats = GetComponent<EnemyStatsComponent>();

            if (stats.Health <= 0) {
                Die();
                return;
            }

            if (m_TintTime > 0.0f)
            {
                m_TintTime -= ts;
                auto& sprite = GetComponent<SpriteRendererComponent>();
                sprite.Color = glm::vec4(1.0f, 0.35f, 0.35f, 1.0f);
                if (m_TintTime <= 0.0f)
                {
                    sprite.Color = glm::vec4(1.0f);
                    m_TintTime = 0.0f;
                }
            }

            if (m_KnockbackTime > 0.0f) {
                m_KnockbackTime -= ts;
                if (m_KnockbackTime <= 0.0f) {
                    if (m_PhysicsSystem) {
                        m_PhysicsSystem->SetLinearVelocity(GetEntity(), { 0.0f, 0.0f }, false);
                        m_PhysicsSystem->AddFilterMaskBits(GetEntity(), PhysicsLayers::Enemy);
                    }
                }
            }
            else {
                MoveTowardsPlayer(ts, stats);
            }
        }


        virtual void MoveTowardsPlayer(float ts, EnemyStatsComponent& stats) {

            if (!m_Player)
            {
                m_Player = GetScene()->GetEntityWithComponent<PlayerStatsComponent>();
                if (!m_Player) return;
            }

            auto& transform = GetComponent<TransformComponent>();

            glm::vec2 playerPos = m_Player.GetComponent<TransformComponent>().GetTranslation();
            glm::vec2 myPos = transform.GetTranslation();

            glm::vec2 difference = playerPos - myPos;
            float distance = glm::length(difference);

            if (distance < 0.1f) return;

            glm::vec2 direction = glm::normalize(difference);

            if (m_PhysicsSystem)
                m_PhysicsSystem->SetLinearVelocity(GetEntity(), { direction.x * stats.Speed, direction.y * stats.Speed }, false);

            if (direction.x < 0) transform.SetScale({ fabs(transform.GetScale().x), transform.GetScale().y, transform.GetScale().z });
            else transform.SetScale({ -fabs(transform.GetScale().x), transform.GetScale().y, transform.GetScale().z });
        }

        void TakeDamage(float amount, glm::vec2 sourcePos) {
            if (m_IsDead) return;

            if (HasComponent<EnemyStatsComponent>()) {
                auto& stats = GetComponent<EnemyStatsComponent>();
                stats.Health -= amount;
            }

            m_TintTime = 0.15f;
            m_KnockbackTime = 0.2f;

            glm::vec2 myPos = GetComponent<TransformComponent>().GetTranslation();
            glm::vec2 knockbackDir = glm::normalize(myPos - sourcePos);

            auto& rb = GetComponent<Rigidbody2DComponent>();
            if (m_PhysicsSystem) {
                float knockbackForce = 1.5f;
                m_PhysicsSystem->ApplyLinearImpulse(GetEntity(), { knockbackDir.x * knockbackForce, knockbackDir.y * knockbackForce });
                m_PhysicsSystem->RemoveFilterMaskBits(GetEntity(), PhysicsLayers::Enemy);
            }

            bool isCrit = false;
            EntityFactory::CreateDamageText(myPos, amount, isCrit);
        }

        void Die() {
            if (m_IsDead) return;
            m_IsDead = true;

            int xpToDrop = 10;
            if (HasComponent<EnemyStatsComponent>()) {
                xpToDrop = GetComponent<EnemyStatsComponent>().XPDrop;
            }
            auto& transform = GetComponent<TransformComponent>();
            EntityFactory::CreateExperienceGem(transform.GetTranslation(), xpToDrop);

            if (HasComponent<CircleCollider2DComponent>()) {
                auto& coll = GetComponent<CircleCollider2DComponent>();
                coll.CategoryBits = 0;
                coll.MaskBits = 0;
                m_PhysicsSystem->UpdateEntityColliders(GetEntity());
            }

            if (m_PhysicsSystem) {
                m_PhysicsSystem->SetLinearVelocity(GetEntity(), { 0.0f, 0.0f }, false);
            }

            if (HasComponent<Animation2DComponent>()) {
                auto& ac = GetComponent<Animation2DComponent>();
                ac.Play("Death");
            }
        }
    };

}
