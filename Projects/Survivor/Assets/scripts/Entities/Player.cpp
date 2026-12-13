#include "SurvivorPCH.h"
#include "Player.h"

#include "Core/GameComponents.h"
#include "EntityFactory.h"
#include "Systems/OrbitalManager.h"

using namespace Runic2D;

namespace Survivor {

    void Player::OnCreate()
    {
        if (HasComponent<Animation2DComponent>()) {
            GetEntity().GetComponent<Animation2DComponent>().CurrentStateName = "";
        }

        m_PhysicsSystem = GetScene()->GetSystem<Physics2DSystem>().get();

        if (HasComponent<BoxCollider2DComponent>())
        {
            auto& bc = GetComponent<BoxCollider2DComponent>();
            bc.Offset = { -0.150f, -0.150f };
            bc.CategoryBits = PhysicsLayers::Player;
            bc.MaskBits = PhysicsLayers::Default | PhysicsLayers::Enemy | PhysicsLayers::Projectile;
        }

        if (HasComponent<CircleCollider2DComponent>())
        {
            auto& cc = GetComponent<CircleCollider2DComponent>();
            cc.Offset = { -0.200f, -0.1f };
            cc.CategoryBits = PhysicsLayers::Player;
            cc.MaskBits = PhysicsLayers::Item;
            cc.IsSensor = true;
            cc.EnableSensorEvents = true;
            cc.EnableContactEvents = false;
            cc.Radius = cc.Radius * 2;
        }

        if (!HasComponent<PlayerUpgradesComponent>()) {
            GetEntity().AddComponent<PlayerUpgradesComponent>();
        }

        m_OrbitalManager = GetScene()->CreateEntity("OrbitalManager");
        m_OrbitalManager.AddComponent<NativeScriptComponent>().Bind<OrbitalManager>();
    }

    void Player::OnDestroy()
    {
        if (m_OrbitalManager) {
            GetScene()->SubmitForDestruction(m_OrbitalManager);
        }
    }

    void Player::OnUpdate(Timestep ts)
    {
        HandleMovement(ts);
        HandleAnimation();
    }

    void Player::HandleMovement(Timestep ts)
    {
        if (m_State == State::Attack || m_State == State::Death)
        {
            m_InputVelocity = { 0.0f, 0.0f };
            return;
        }

        glm::vec2 velocity = { 0.0f, 0.0f };
        if (InputManager::IsActionPressed("MoveUp", 0)) velocity.y += 1.0f;
        if (InputManager::IsActionPressed("MoveDown", 0)) velocity.y -= 1.0f;
        if (InputManager::IsActionPressed("MoveLeft", 0)) velocity.x -= 1.0f;
        if (InputManager::IsActionPressed("MoveRight", 0)) velocity.x += 1.0f;

        if(HasComponent<PlayerStatsComponent>())
        {
			m_MoveSpeed = GetComponent<PlayerStatsComponent>().Speed;
		}

        if (glm::length(velocity) > 0.0f)
            velocity = glm::normalize(velocity) * m_MoveSpeed;

        m_InputVelocity = velocity;
    }

    void Player::OnFixedUpdate(Runic2D::Timestep ts)
    {
        if (!HasComponent<Rigidbody2DComponent>() || !m_PhysicsSystem) return;
        m_PhysicsSystem->SetLinearVelocity(GetEntity(), m_InputVelocity, true);
    }

    void Player::HandleAnimation()
    {
        auto tranform = &GetComponent<TransformComponent>();
        if (tranform && CanChangeDirection())
        {
            auto& bc = GetComponent<BoxCollider2DComponent>();
            auto& cc = GetComponent<CircleCollider2DComponent>();

            bool changed = false;

            if (InputManager::IsActionPressed("MoveLeft", 0))
            {
                if (tranform->GetScale().x > 0)
                {
                    tranform->SetScale({ -fabs(tranform->GetScale().x), tranform->GetScale().y, tranform->GetScale().z });
                    bc.Offset.x = fabs(bc.Offset.x);
                    cc.Offset.x = fabs(cc.Offset.x);
                    changed = true;
                }
            }
            else if (InputManager::IsActionPressed("MoveRight", 0))
            {
                if (tranform->GetScale().x < 0)
                {
                    tranform->SetScale({ fabs(tranform->GetScale().x), tranform->GetScale().y, tranform->GetScale().z });
                    bc.Offset.x = -fabs(bc.Offset.x);
                    cc.Offset.x = -fabs(cc.Offset.x);
                    changed = true;
                }
            }

            if (changed)
            {
                m_PhysicsSystem->UpdateEntityColliders(GetEntity());
            }
        }

        auto anim = &GetComponent<Animation2DComponent>();

        switch (m_State)
        {
        case State::Idle:
        {
            anim->Play("Idle");

            if (Runic2D::InputManager::IsActionPressed("Shoot", 0))
            {
                TryAttack();
            }
            else if (Runic2D::InputManager::IsActionPressed("Death", 0)) {
                m_State = State::Death;
                anim->Play("Death");
            }
            else if (IsMoving())
            {
                m_State = State::Run;
                anim->Play("Run");
            }
            break;
        }
        case State::Run:
        {
            anim->Play("Run");

            if (Input::IsMouseButtonPressed(MouseButton::Left))
            {
                TryAttack();
            }
            else if (!IsMoving())
            {
                m_State = State::Idle;
                anim->Play("Idle");
            }
            break;
        }
        case State::Attack:
        {
            glm::vec2 mousePos = Runic2D::Utils::SceneUtils::GetMouseWorldPosition(GetScene());
            glm::vec2 playerPos = { tranform->GetTranslation().x, tranform->GetTranslation().y };

            if (mousePos.x < playerPos.x) {
                if (tranform->GetScale().x > 0) tranform->SetScale({ -fabs(tranform->GetScale().x), tranform->GetScale().y, tranform->GetScale().z });
            }
            else {
                if (tranform->GetScale().x < 0) tranform->SetScale({ fabs(tranform->GetScale().x), tranform->GetScale().y, tranform->GetScale().z });
            }

            if (anim->CurrentFrameIndex >= 5 && !m_HasFired)
            {
                float facingDirection = (tranform->GetScale().x > 0.0f) ? 1.0f : -1.0f;
                float handOffsetX = 1.3f;
                float handOffsetY = 0.5f;

                glm::vec2 spawnPos = playerPos;
                spawnPos.x += handOffsetX * facingDirection;
                spawnPos.y += handOffsetY;

                glm::vec2 direction = mousePos - spawnPos;
                if (glm::length(direction) > 0.0f)
                    direction = glm::normalize(direction);
                else
                    direction = { facingDirection, 0.0f };

                Shoot(mousePos, spawnPos, direction);

                m_HasFired = true;
            }

            if (anim->IsFinished())
            {
                if (IsMoving()) {
                    m_State = State::Run;
                    anim->Play("Run");
                }
                else {
                    m_State = State::Idle;
                    anim->Play("Idle");
                }
            }
            break;
        }
        case State::Death:
        {
            if (!anim->IsFinished())
            {
                // Encara s'està morint... esperem.
            }
            else
            {
                if (IsMoving())
                {
                    m_State = State::Run;
                    anim->Play("Run");
                }
            }
            break;
        }
        }
    }

    void Player::OnCollision(Entity other)
    {

    }

    bool Player::IsMoving()
    {
        auto anim = &GetComponent<Animation2DComponent>();
        if (!anim || !HasComponent<Rigidbody2DComponent>()) return false;

        glm::vec2 velocity = m_PhysicsSystem ? m_PhysicsSystem->GetLinearVelocity(GetEntity()) : glm::vec2(0.0f);
        float speed = glm::length(velocity);

        bool hasInput = InputManager::IsActionPressed("MoveUp", 0) || InputManager::IsActionPressed("MoveDown", 0) ||
            InputManager::IsActionPressed("MoveLeft", 0) || InputManager::IsActionPressed("MoveRight", 0);

        return speed > 0.1f || hasInput;
    }

    bool Player::CanChangeDirection() const
    {
        if (m_State == State::Attack || m_State == State::Death)
            return false;
        else
            return true;
    }

    void Player::TryAttack()
    {
        m_State = State::Attack;
        auto anim = &GetComponent<Animation2DComponent>();
        anim->Play("Attack");
        m_HasFired = false;

        auto transform = &GetComponent<TransformComponent>();

        glm::vec2 mousePos = Runic2D::Utils::SceneUtils::GetMouseWorldPosition(GetScene());
        glm::vec2 playerPos = { transform->GetTranslation().x, transform->GetTranslation().y };

        auto& bc = GetComponent<BoxCollider2DComponent>();
        auto& cc = GetComponent<CircleCollider2DComponent>();

        bool changed = false;

        if (mousePos.x < playerPos.x)
        {
            if (transform->GetScale().x > 0)
            {
                transform->SetScale({ -fabs(transform->GetScale().x), transform->GetScale().y, transform->GetScale().z });
                bc.Offset.x = fabs(bc.Offset.x);
                cc.Offset.x = fabs(cc.Offset.x);
                changed = true;
            }
        }
        else
        {
            if (transform->GetScale().x < 0)
            {
                transform->SetScale({ fabs(transform->GetScale().x), transform->GetScale().y, transform->GetScale().z });
                bc.Offset.x = -fabs(bc.Offset.x);
                cc.Offset.x = -fabs(cc.Offset.x);
                changed = true;
            }
        }

        if (changed)
        {
            m_PhysicsSystem->UpdateEntityColliders(GetEntity());
        }
    }

    void Player::Shoot(glm::vec2 mousePos, glm::vec2 spawnPos, glm::vec2 direction)
    {
        int multiShotLevel = 0;
        int piercingLevel = 0;

        if (HasComponent<PlayerUpgradesComponent>()) {
            auto& upgrades = GetComponent<PlayerUpgradesComponent>();
            multiShotLevel = upgrades.GetLevel(UpgradeType::MultiShot);
            piercingLevel = upgrades.GetLevel(UpgradeType::Piercing);
        }

        int projectileCount = 1 + (multiShotLevel * 2);

        glm::vec2 perpDirection = { -direction.y, direction.x };
        float spacing = 0.6f;

        for (int i = 0; i < projectileCount; i++)
        {
            float offsetIndex = i - (projectileCount / 2);

            glm::vec2 finalSpawnPos = spawnPos + (perpDirection * (offsetIndex * spacing));

            Entity bullet = EntityFactory::CreatePlayerProjectile(finalSpawnPos, direction);

            if (bullet.HasComponent<ProjectileComponent>()) {
                auto& pc = bullet.GetComponent<ProjectileComponent>();
                pc.Penetration = piercingLevel;
            }
        }

        // So de dispar?
        // Audio::Play("Shoot");
    }

    void Player::ApplyUpgradeEffect(UpgradeType type, int newLevel) {

        if (type == UpgradeType::Orbitals) {
            if (m_OrbitalManager.HasComponent<NativeScriptComponent>()) {
                auto& nsc = m_OrbitalManager.GetComponent<NativeScriptComponent>();
                OrbitalManager* script = (OrbitalManager*)nsc.Instance;

                if (script) {
                    script->SetLevel(newLevel);
                }
            }
        }

        // Aquí pots posar els altres efectes (MultiShot, Speed, etc.)

        // (Opcional) Aquí podries fer spawn de partícules al voltant del player
        // o reproduir un so de "Power Up".
    }

}

