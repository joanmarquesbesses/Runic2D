#include "Test3DPCH.h"
#include "ScriptRegistry.h"
#include "Core/GameComponents.h"

#include "Runic2D/Scripting/ScriptEngine.h"
#include "Runic2D/Core/Base/Core.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Core/Input/InputManager.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"

#include <cstring>

#include <yaml-cpp/yaml.h>

#ifndef R2D_DIST
#include <imgui/imgui.h>
#endif

#ifndef R2D_DIST
namespace
{
	void DrawAudioClipSlot(const char* label, Runic2D::UUID& clipUUID, Runic2D::Ref<Runic2D::AudioClip>& clipRef)
	{
		ImGui::PushID(label);
		ImGui::Text("%s: %llu", label, (uint64_t)clipUUID);
		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
			{
				const char* path = (const char*)payload->Data;
				std::filesystem::path filepath = path;
				std::string ext = filepath.extension().string();
				std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
				if (ext == ".wav" || ext == ".mp3" || ext == ".ogg" || ext == ".flac")
				{
					auto clip = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(filepath);
					if (clip)
					{
						clipUUID = clip->Handle;
						clipRef = clip;
					}
				}
			}
			ImGui::EndDragDropTarget();
		}
		if (clipUUID != 0)
		{
			ImGui::SameLine();
			if (ImGui::SmallButton("Clear"))
			{
				clipUUID = 0;
				clipRef = nullptr;
			}
		}
		ImGui::PopID();
	}
}
#endif

namespace Test3D
{
	extern "C" {
		__declspec(dllexport) void InitRuntimeModule() {
			Runic2D::ScriptEngine::SetScriptBinder(ScriptRegistry::BindScript);

			// Game Actions
			Runic2D::InputManager::BindAction("MoveForward", Runic2D::KeyCode::W, 0);
			Runic2D::InputManager::BindAction("MoveBackward", Runic2D::KeyCode::S, 0);
			Runic2D::InputManager::BindAction("MoveLeft", Runic2D::KeyCode::A, 0);
			Runic2D::InputManager::BindAction("MoveRight", Runic2D::KeyCode::D, 0);
			Runic2D::InputManager::BindAction("Jump", Runic2D::KeyCode::Space, 0);
			Runic2D::InputManager::BindAction("Sprint", Runic2D::KeyCode::LeftShift, 0);
			Runic2D::InputManager::BindAction("Fire", Runic2D::MouseButton::Left, 0);
			Runic2D::InputManager::BindAction("Reload", Runic2D::KeyCode::R, 0);
			Runic2D::InputManager::BindAction("Interact", Runic2D::KeyCode::E, 0);

			// Game Physics Layers
			Runic2D::Physics3DSystem::SetLayerName(8, "HitboxHead");
			Runic2D::Physics3DSystem::SetLayerName(9, "HitboxBody");

#ifndef R2D_DIST
			Runic2D::ScriptEngine::SetScriptNamesGetter(ScriptRegistry::GetScriptNames);
#endif

			Runic2D::ComponentRegistry::Register({
				"Player Movement", "Player",
				[](Runic2D::Entity e) { if (!e.HasComponent<PlayerMovementComponent>()) e.AddComponent<PlayerMovementComponent>(); },
				[](Runic2D::Entity e) { return e.HasComponent<PlayerMovementComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<PlayerMovementComponent>();
					ImGui::DragFloat("Walk Speed", &c.WalkSpeed, 0.1f, 0.1f, 50.0f);
					ImGui::DragFloat("Sprint Speed", &c.SprintSpeed, 0.1f, 0.1f, 50.0f);
					ImGui::DragFloat("Jump Speed", &c.JumpSpeed, 0.1f, 0.1f, 30.0f);
					ImGui::DragFloat("Ground Accel", &c.GroundAcceleration, 0.5f, 1.0f, 200.0f);
					ImGui::DragFloat("Ground Decel", &c.GroundDeceleration, 0.5f, 1.0f, 200.0f);
					ImGui::DragFloat("Air Control", &c.AirControl, 0.02f, 0.0f, 1.0f);
					ImGui::DragFloat("Max Pitch Deg", &c.MaxPitchDeg, 0.5f, 10.0f, 89.5f);
					ImGui::DragFloat("Ground Check Margin", &c.GroundCheckMargin, 0.01f, 0.02f, 1.0f);
					ImGui::Text("Is Grounded: %s", c.IsGrounded ? "Yes" : "No");
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<PlayerMovementComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					auto c = src.GetComponent<PlayerMovementComponent>();
					c.IsGrounded = false;
					c.CameraEntityHandle = entt::null;
					dst.AddOrReplaceComponent<PlayerMovementComponent>(c);
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<PlayerMovementComponent>();
					out << YAML::Key << "WalkSpeed" << YAML::Value << c.WalkSpeed;
					out << YAML::Key << "SprintSpeed" << YAML::Value << c.SprintSpeed;
					out << YAML::Key << "JumpSpeed" << YAML::Value << c.JumpSpeed;
					out << YAML::Key << "GroundAcceleration" << YAML::Value << c.GroundAcceleration;
					out << YAML::Key << "GroundDeceleration" << YAML::Value << c.GroundDeceleration;
					out << YAML::Key << "AirControl" << YAML::Value << c.AirControl;
					out << YAML::Key << "MaxPitchDeg" << YAML::Value << c.MaxPitchDeg;
					out << YAML::Key << "GroundCheckMargin" << YAML::Value << c.GroundCheckMargin;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<PlayerMovementComponent>();
					if (node["WalkSpeed"]) c.WalkSpeed = node["WalkSpeed"].as<float>();
					if (node["SprintSpeed"]) c.SprintSpeed = node["SprintSpeed"].as<float>();
					if (node["JumpSpeed"]) c.JumpSpeed = node["JumpSpeed"].as<float>();
					if (node["GroundAcceleration"]) c.GroundAcceleration = node["GroundAcceleration"].as<float>();
					if (node["GroundDeceleration"]) c.GroundDeceleration = node["GroundDeceleration"].as<float>();
					if (node["AirControl"]) c.AirControl = node["AirControl"].as<float>();
					if (node["MaxPitchDeg"]) c.MaxPitchDeg = node["MaxPitchDeg"].as<float>();
					if (node["GroundCheckMargin"]) c.GroundCheckMargin = node["GroundCheckMargin"].as<float>();
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					out.WriteRaw(e.GetComponent<PlayerMovementComponent>());
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					PlayerMovementComponent c;
					in.ReadRaw(c);
					c.IsGrounded = false;
					c.CameraEntityHandle = entt::null;
					e.AddOrReplaceComponent<PlayerMovementComponent>(c);
				},
				false
				});

			Runic2D::ComponentRegistry::Register({
				"Player Stats", "Player",
				[](Runic2D::Entity e) { if (!e.HasComponent<PlayerStatsComponent>()) e.AddComponent<PlayerStatsComponent>(); },
				[](Runic2D::Entity e) { return e.HasComponent<PlayerStatsComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<PlayerStatsComponent>();
					ImGui::DragInt("Points", &c.Points, 10, 0, 999999);
					ImGui::DragInt("Kills", &c.Kills, 1, 0, 999999);
					ImGui::DragFloat("Health Regen Delay", &c.HealthRegenDelay, 0.1f, 0.5f, 20.0f);
					ImGui::DragFloat("Health Regen Rate", &c.HealthRegenRate, 1.0f, 1.0f, 200.0f);
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<PlayerStatsComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					auto c = src.GetComponent<PlayerStatsComponent>();
					c.TimeSinceLastHit = 0.0f;
					c.LastObservedHealth = -1.0f;
					c.HitmarkerTimer = 0.0f;
					c.IsGameOver = false;
					c.ActiveInteractPrompt.clear();
					c.CanAffordInteract = true;
					dst.AddOrReplaceComponent<PlayerStatsComponent>(c);
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<PlayerStatsComponent>();
					out << YAML::Key << "Points" << YAML::Value << c.Points;
					out << YAML::Key << "Kills" << YAML::Value << c.Kills;
					out << YAML::Key << "HealthRegenDelay" << YAML::Value << c.HealthRegenDelay;
					out << YAML::Key << "HealthRegenRate" << YAML::Value << c.HealthRegenRate;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<PlayerStatsComponent>();
					if (node["Points"]) c.Points = node["Points"].as<int>();
					if (node["Kills"]) c.Kills = node["Kills"].as<int>();
					if (node["HealthRegenDelay"]) c.HealthRegenDelay = node["HealthRegenDelay"].as<float>();
					if (node["HealthRegenRate"]) c.HealthRegenRate = node["HealthRegenRate"].as<float>();
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<PlayerStatsComponent>();
					out.WriteRaw(c.Points);
					out.WriteRaw(c.Kills);
					out.WriteRaw(c.HealthRegenDelay);
					out.WriteRaw(c.HealthRegenRate);
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					PlayerStatsComponent c;
					in.ReadRaw(c.Points);
					in.ReadRaw(c.Kills);
					in.ReadRaw(c.HealthRegenDelay);
					in.ReadRaw(c.HealthRegenRate);
					e.AddOrReplaceComponent<PlayerStatsComponent>(c);
				},
				false
				});

			Runic2D::ComponentRegistry::Register({
				"Weapon", "Combat",
				[](Runic2D::Entity e) { if (!e.HasComponent<WeaponComponent>()) e.AddComponent<WeaponComponent>(); },
				[](Runic2D::Entity e) { return e.HasComponent<WeaponComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<WeaponComponent>();
					ImGui::DragFloat("Damage", &c.Damage, 0.5f, 0.0f, 500.0f);
					ImGui::DragFloat("Range", &c.Range, 1.0f, 1.0f, 1000.0f);
					ImGui::DragFloat("Fire Rate", &c.FireRate, 0.1f, 0.1f, 30.0f);
					ImGui::Checkbox("Automatic", &c.Automatic);
					ImGui::DragInt("Clip Size", &c.ClipSize, 1, 1, 200);
					ImGui::DragInt("Current Ammo", &c.CurrentAmmo, 1, 0, c.ClipSize);
					ImGui::DragInt("Reserve Ammo", &c.ReserveAmmo, 1, 0, 999);
					ImGui::Checkbox("Use Procedural Anim", &c.UseProceduralAnim);
					if (c.UseProceduralAnim)
						ImGui::DragFloat("Recoil Kick", &c.RecoilKick, 0.005f, 0.0f, 0.5f);
					ImGui::Checkbox("Sync Reload To Clip", &c.SyncReloadToClip);
					if (!c.SyncReloadToClip)
						ImGui::DragFloat("Reload Time", &c.ReloadTime, 0.05f, 0.1f, 10.0f);
					ImGui::DragFloat("Spread Deg", &c.SpreadDeg, 0.05f, 0.0f, 15.0f);

					ImGui::Separator();
					ImGui::DragInt("Idle Clip Index", &c.IdleClipIndex, 1, -1, 64);
					ImGui::DragInt("Walk Clip Index", &c.WalkClipIndex, 1, -1, 64);
					ImGui::DragInt("Run Clip Index", &c.RunClipIndex, 1, -1, 64);
					ImGui::DragInt("Draw Clip Index", &c.DrawClipIndex, 1, -1, 64);
					ImGui::DragInt("Fire Clip Index", &c.FireClipIndex, 1, -1, 64);
					ImGui::DragInt("Reload Clip Index", &c.ReloadClipIndex, 1, -1, 64);
					ImGui::DragInt("Reload Empty Clip Index", &c.ReloadEmptyClipIndex, 1, -1, 64);
					ImGui::DragFloat("Idle Anim Speed", &c.IdleAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragFloat("Walk Anim Speed", &c.WalkAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragFloat("Run Anim Speed", &c.RunAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragFloat("Draw Anim Speed", &c.DrawAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragFloat("Fire Anim Speed", &c.FireAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragFloat("Reload Anim Speed", &c.ReloadAnimSpeed, 0.05f, 0.1f, 5.0f);

					ImGui::Separator();
					ImGui::DragFloat("Sound Volume", &c.SoundVolume, 0.05f, 0.0f, 2.0f);
					DrawAudioClipSlot("Fire Sound", c.FireSoundUUID, c.FireClip);
					DrawAudioClipSlot("Reload Sound", c.ReloadSoundUUID, c.ReloadClip);
					DrawAudioClipSlot("Empty Sound", c.EmptySoundUUID, c.EmptyClip);
					ImGui::Text("Reloading: %s", c.IsReloading ? "Yes" : "No");
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<WeaponComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					auto c = src.GetComponent<WeaponComponent>();
					c.FireCooldown = 0.0f;
					c.IsReloading = false;
					c.PendingAutoReload = false;
					c.ReloadTimer = 0.0f;
					c.CurrentRecoil = 0.0f;
					c.ReloadVisualBlend = 0.0f;
					c.BaseTransformCaptured = false;
					c.AnimState = WeaponAnimState::Idle;
					c.AnimatorEntityHandle = entt::null;
					dst.AddOrReplaceComponent<WeaponComponent>(c);
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<WeaponComponent>();
					out << YAML::Key << "Damage" << YAML::Value << c.Damage;
					out << YAML::Key << "Range" << YAML::Value << c.Range;
					out << YAML::Key << "FireRate" << YAML::Value << c.FireRate;
					out << YAML::Key << "Automatic" << YAML::Value << c.Automatic;
					out << YAML::Key << "ClipSize" << YAML::Value << c.ClipSize;
					out << YAML::Key << "CurrentAmmo" << YAML::Value << c.CurrentAmmo;
					out << YAML::Key << "ReserveAmmo" << YAML::Value << c.ReserveAmmo;
					out << YAML::Key << "ReloadTime" << YAML::Value << c.ReloadTime;
					out << YAML::Key << "UseProceduralAnim" << YAML::Value << c.UseProceduralAnim;
					out << YAML::Key << "RecoilKick" << YAML::Value << c.RecoilKick;
					out << YAML::Key << "SpreadDeg" << YAML::Value << c.SpreadDeg;
					out << YAML::Key << "IdleClipIndex" << YAML::Value << c.IdleClipIndex;
					out << YAML::Key << "DrawClipIndex" << YAML::Value << c.DrawClipIndex;
					out << YAML::Key << "FireClipIndex" << YAML::Value << c.FireClipIndex;
					out << YAML::Key << "ReloadClipIndex" << YAML::Value << c.ReloadClipIndex;
					out << YAML::Key << "ReloadEmptyClipIndex" << YAML::Value << c.ReloadEmptyClipIndex;
					out << YAML::Key << "IdleAnimSpeed" << YAML::Value << c.IdleAnimSpeed;
					out << YAML::Key << "DrawAnimSpeed" << YAML::Value << c.DrawAnimSpeed;
					out << YAML::Key << "FireAnimSpeed" << YAML::Value << c.FireAnimSpeed;
					out << YAML::Key << "ReloadAnimSpeed" << YAML::Value << c.ReloadAnimSpeed;
					out << YAML::Key << "SyncReloadToClip" << YAML::Value << c.SyncReloadToClip;
					out << YAML::Key << "WalkClipIndex" << YAML::Value << c.WalkClipIndex;
					out << YAML::Key << "RunClipIndex" << YAML::Value << c.RunClipIndex;
					out << YAML::Key << "WalkAnimSpeed" << YAML::Value << c.WalkAnimSpeed;
					out << YAML::Key << "RunAnimSpeed" << YAML::Value << c.RunAnimSpeed;
					out << YAML::Key << "FireSoundUUID" << YAML::Value << (uint64_t)c.FireSoundUUID;
					out << YAML::Key << "ReloadSoundUUID" << YAML::Value << (uint64_t)c.ReloadSoundUUID;
					out << YAML::Key << "EmptySoundUUID" << YAML::Value << (uint64_t)c.EmptySoundUUID;
					out << YAML::Key << "SoundVolume" << YAML::Value << c.SoundVolume;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<WeaponComponent>();
					if (node["Damage"]) c.Damage = node["Damage"].as<float>();
					if (node["Range"]) c.Range = node["Range"].as<float>();
					if (node["FireRate"]) c.FireRate = node["FireRate"].as<float>();
					if (node["Automatic"]) c.Automatic = node["Automatic"].as<bool>();
					if (node["ClipSize"]) c.ClipSize = node["ClipSize"].as<int>();
					if (node["CurrentAmmo"]) c.CurrentAmmo = node["CurrentAmmo"].as<int>();
					if (node["ReserveAmmo"]) c.ReserveAmmo = node["ReserveAmmo"].as<int>();
					if (node["ReloadTime"]) c.ReloadTime = node["ReloadTime"].as<float>();
					if (node["UseProceduralAnim"]) c.UseProceduralAnim = node["UseProceduralAnim"].as<bool>();
					if (node["RecoilKick"]) c.RecoilKick = node["RecoilKick"].as<float>();
					if (node["SpreadDeg"]) c.SpreadDeg = node["SpreadDeg"].as<float>();
					if (node["IdleClipIndex"]) c.IdleClipIndex = node["IdleClipIndex"].as<int>();
					if (node["DrawClipIndex"]) c.DrawClipIndex = node["DrawClipIndex"].as<int>();
					if (node["FireClipIndex"]) c.FireClipIndex = node["FireClipIndex"].as<int>();
					if (node["ReloadClipIndex"]) c.ReloadClipIndex = node["ReloadClipIndex"].as<int>();
					if (node["ReloadEmptyClipIndex"]) c.ReloadEmptyClipIndex = node["ReloadEmptyClipIndex"].as<int>();
					if (node["IdleAnimSpeed"]) c.IdleAnimSpeed = node["IdleAnimSpeed"].as<float>();
					if (node["DrawAnimSpeed"]) c.DrawAnimSpeed = node["DrawAnimSpeed"].as<float>();
					if (node["FireAnimSpeed"]) c.FireAnimSpeed = node["FireAnimSpeed"].as<float>();
					if (node["ReloadAnimSpeed"]) c.ReloadAnimSpeed = node["ReloadAnimSpeed"].as<float>();
					if (node["SyncReloadToClip"]) c.SyncReloadToClip = node["SyncReloadToClip"].as<bool>();
					if (node["WalkClipIndex"]) c.WalkClipIndex = node["WalkClipIndex"].as<int>();
					if (node["RunClipIndex"]) c.RunClipIndex = node["RunClipIndex"].as<int>();
					if (node["WalkAnimSpeed"]) c.WalkAnimSpeed = node["WalkAnimSpeed"].as<float>();
					if (node["RunAnimSpeed"]) c.RunAnimSpeed = node["RunAnimSpeed"].as<float>();
					if (node["FireSoundUUID"]) c.FireSoundUUID = node["FireSoundUUID"].as<uint64_t>();
					if (node["ReloadSoundUUID"]) c.ReloadSoundUUID = node["ReloadSoundUUID"].as<uint64_t>();
					if (node["EmptySoundUUID"]) c.EmptySoundUUID = node["EmptySoundUUID"].as<uint64_t>();
					if (node["SoundVolume"]) c.SoundVolume = node["SoundVolume"].as<float>();
					if (c.FireSoundUUID != 0) c.FireClip = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(c.FireSoundUUID);
					if (c.ReloadSoundUUID != 0) c.ReloadClip = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(c.ReloadSoundUUID);
					if (c.EmptySoundUUID != 0) c.EmptyClip = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(c.EmptySoundUUID);
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<WeaponComponent>();
					out.WriteRaw(c.Damage);
					out.WriteRaw(c.Range);
					out.WriteRaw(c.FireRate);
					out.WriteRaw(c.Automatic);
					out.WriteRaw(c.ClipSize);
					out.WriteRaw(c.CurrentAmmo);
					out.WriteRaw(c.ReserveAmmo);
					out.WriteRaw(c.ReloadTime);
					out.WriteRaw(c.UseProceduralAnim);
					out.WriteRaw(c.RecoilKick);
					out.WriteRaw(c.SpreadDeg);
					out.WriteRaw(c.IdleClipIndex);
					out.WriteRaw(c.DrawClipIndex);
					out.WriteRaw(c.FireClipIndex);
					out.WriteRaw(c.ReloadClipIndex);
					out.WriteRaw(c.ReloadEmptyClipIndex);
					out.WriteRaw(c.IdleAnimSpeed);
					out.WriteRaw(c.DrawAnimSpeed);
					out.WriteRaw(c.FireAnimSpeed);
					out.WriteRaw(c.ReloadAnimSpeed);
					out.WriteRaw(c.SyncReloadToClip);
					out.WriteRaw(c.WalkClipIndex);
					out.WriteRaw(c.RunClipIndex);
					out.WriteRaw(c.WalkAnimSpeed);
					out.WriteRaw(c.RunAnimSpeed);
					out.WriteRaw(c.FireSoundUUID);
					out.WriteRaw(c.ReloadSoundUUID);
					out.WriteRaw(c.EmptySoundUUID);
					out.WriteRaw(c.SoundVolume);
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					WeaponComponent c;
					in.ReadRaw(c.Damage);
					in.ReadRaw(c.Range);
					in.ReadRaw(c.FireRate);
					in.ReadRaw(c.Automatic);
					in.ReadRaw(c.ClipSize);
					in.ReadRaw(c.CurrentAmmo);
					in.ReadRaw(c.ReserveAmmo);
					in.ReadRaw(c.ReloadTime);
					in.ReadRaw(c.UseProceduralAnim);
					in.ReadRaw(c.RecoilKick);
					in.ReadRaw(c.SpreadDeg);
					in.ReadRaw(c.IdleClipIndex);
					in.ReadRaw(c.DrawClipIndex);
					in.ReadRaw(c.FireClipIndex);
					in.ReadRaw(c.ReloadClipIndex);
					in.ReadRaw(c.ReloadEmptyClipIndex);
					in.ReadRaw(c.IdleAnimSpeed);
					in.ReadRaw(c.DrawAnimSpeed);
					in.ReadRaw(c.FireAnimSpeed);
					in.ReadRaw(c.ReloadAnimSpeed);
					in.ReadRaw(c.SyncReloadToClip);
					in.ReadRaw(c.WalkClipIndex);
					in.ReadRaw(c.RunClipIndex);
					in.ReadRaw(c.WalkAnimSpeed);
					in.ReadRaw(c.RunAnimSpeed);
					in.ReadRaw(c.FireSoundUUID);
					in.ReadRaw(c.ReloadSoundUUID);
					in.ReadRaw(c.EmptySoundUUID);
					in.ReadRaw(c.SoundVolume);
					if (c.FireSoundUUID != 0) c.FireClip = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(c.FireSoundUUID);
					if (c.ReloadSoundUUID != 0) c.ReloadClip = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(c.ReloadSoundUUID);
					if (c.EmptySoundUUID != 0) c.EmptyClip = Runic2D::ResourceManager::Get<Runic2D::AudioClip>(c.EmptySoundUUID);
					e.AddOrReplaceComponent<WeaponComponent>(c);
				},
				false
				});

			Runic2D::ComponentRegistry::Register({
				"Health", "Combat",
				[](Runic2D::Entity e) { if (!e.HasComponent<HealthComponent>()) e.AddComponent<HealthComponent>(); },
				[](Runic2D::Entity e) { return e.HasComponent<HealthComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<HealthComponent>();
					ImGui::DragFloat("Max Health", &c.MaxHealth, 1.0f, 1.0f, 10000.0f);
					ImGui::DragFloat("Current Health", &c.CurrentHealth, 1.0f, 0.0f, c.MaxHealth);
					ImGui::Checkbox("Destroy On Death", &c.DestroyOnDeath);
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<HealthComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					dst.AddOrReplaceComponent<HealthComponent>(src.GetComponent<HealthComponent>());
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<HealthComponent>();
					out << YAML::Key << "MaxHealth" << YAML::Value << c.MaxHealth;
					out << YAML::Key << "CurrentHealth" << YAML::Value << c.CurrentHealth;
					out << YAML::Key << "DestroyOnDeath" << YAML::Value << c.DestroyOnDeath;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<HealthComponent>();
					if (node["MaxHealth"]) c.MaxHealth = node["MaxHealth"].as<float>();
					if (node["CurrentHealth"]) c.CurrentHealth = node["CurrentHealth"].as<float>();
					if (node["DestroyOnDeath"]) c.DestroyOnDeath = node["DestroyOnDeath"].as<bool>();
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					out.WriteRaw(e.GetComponent<HealthComponent>());
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					HealthComponent c;
					in.ReadRaw(c);
					e.AddOrReplaceComponent<HealthComponent>(c);
				},
				false
				});

			Runic2D::ComponentRegistry::Register({
				"Zombie", "AI",
				[](Runic2D::Entity e) { if (!e.HasComponent<ZombieComponent>()) e.AddComponent<ZombieComponent>(); },
				[](Runic2D::Entity e) { return e.HasComponent<ZombieComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<ZombieComponent>();
					ImGui::DragFloat("Move Speed", &c.MoveSpeed, 0.1f, 0.0f, 30.0f);
					ImGui::DragFloat("Rotation Speed", &c.RotationSpeed, 0.2f, 0.1f, 30.0f);
					ImGui::DragFloat("Attack Range", &c.AttackRange, 0.05f, 0.3f, 10.0f);
					ImGui::DragFloat("Attack Damage", &c.AttackDamage, 1.0f, 0.0f, 200.0f);
					ImGui::DragFloat("Attack Cooldown", &c.AttackCooldown, 0.05f, 0.1f, 10.0f);
					ImGui::DragFloat("Attack Hit Delay", &c.AttackHitDelay, 0.05f, 0.0f, c.AttackCooldown);
					ImGui::DragFloat("Death Despawn Time", &c.DeathDespawnTime, 0.1f, 0.1f, 15.0f);
					ImGui::DragFloat("Model Yaw Offset (Deg)", &c.ModelYawOffsetDeg, 1.0f, -180.0f, 180.0f);
					ImGui::DragInt("Walk Clip Index", &c.WalkClipIndex, 1, -1, 64);
					ImGui::DragInt("Attack Clip Index", &c.AttackClipIndex, 1, -1, 64);
					ImGui::DragInt("Death Clip Index", &c.DeathClipIndex, 1, -1, 64);
					ImGui::DragFloat("Walk Anim Speed", &c.WalkAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragFloat("Attack Anim Speed", &c.AttackAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragFloat("Death Anim Speed", &c.DeathAnimSpeed, 0.05f, 0.1f, 5.0f);
					ImGui::DragInt("PointsOnHit", &c.PointsOnHit, 1, 0, 50);
					ImGui::DragInt("PointsOnKill", &c.PointsOnKill, 1, 0, 50);
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<ZombieComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					auto c = src.GetComponent<ZombieComponent>();
					c.State = ZombieState::Chasing;
					c.AttackTimer = 0.0f;
					c.HitAppliedThisAttack = false;
					c.DeadTimer = 0.0f;
					c.CurrentYaw = 0.0f;
					c.YawInitialized = false;
					c.BaseVisualRot = { 0.0f, 0.0f, 0.0f };
					c.VisualEntityHandle = entt::null;
					c.PathWaypoints.clear();
					c.CurrentWaypointIndex = 0;
					c.RepathTimer = 0.0f;
					c.MoveDirection = { 0.0f, 0.0f, 0.0f };
					dst.AddOrReplaceComponent<ZombieComponent>(c);
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<ZombieComponent>();
					out << YAML::Key << "MoveSpeed" << YAML::Value << c.MoveSpeed;
					out << YAML::Key << "RotationSpeed" << YAML::Value << c.RotationSpeed;
					out << YAML::Key << "AttackRange" << YAML::Value << c.AttackRange;
					out << YAML::Key << "AttackDamage" << YAML::Value << c.AttackDamage;
					out << YAML::Key << "AttackCooldown" << YAML::Value << c.AttackCooldown;
					out << YAML::Key << "AttackHitDelay" << YAML::Value << c.AttackHitDelay;
					out << YAML::Key << "DeathDespawnTime" << YAML::Value << c.DeathDespawnTime;
					out << YAML::Key << "ModelYawOffsetDeg" << YAML::Value << c.ModelYawOffsetDeg;
					out << YAML::Key << "WalkClipIndex" << YAML::Value << c.WalkClipIndex;
					out << YAML::Key << "AttackClipIndex" << YAML::Value << c.AttackClipIndex;
					out << YAML::Key << "DeathClipIndex" << YAML::Value << c.DeathClipIndex;
					out << YAML::Key << "WalkAnimSpeed" << YAML::Value << c.WalkAnimSpeed;
					out << YAML::Key << "AttackAnimSpeed" << YAML::Value << c.AttackAnimSpeed;
					out << YAML::Key << "DeathAnimSpeed" << YAML::Value << c.DeathAnimSpeed;
					out << YAML::Key << "PointsOnHit" << YAML::Value << c.PointsOnHit;
					out << YAML::Key << "PointsOnKill" << YAML::Value << c.PointsOnKill;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<ZombieComponent>();
					if (node["MoveSpeed"]) c.MoveSpeed = node["MoveSpeed"].as<float>();
					if (node["RotationSpeed"]) c.RotationSpeed = node["RotationSpeed"].as<float>();
					if (node["AttackRange"]) c.AttackRange = node["AttackRange"].as<float>();
					if (node["AttackDamage"]) c.AttackDamage = node["AttackDamage"].as<float>();
					if (node["AttackCooldown"]) c.AttackCooldown = node["AttackCooldown"].as<float>();
					if (node["AttackHitDelay"]) c.AttackHitDelay = node["AttackHitDelay"].as<float>();
					if (node["DeathDespawnTime"]) c.DeathDespawnTime = node["DeathDespawnTime"].as<float>();
					if (node["ModelYawOffsetDeg"]) c.ModelYawOffsetDeg = node["ModelYawOffsetDeg"].as<float>();
					if (node["WalkClipIndex"]) c.WalkClipIndex = node["WalkClipIndex"].as<int>();
					if (node["AttackClipIndex"]) c.AttackClipIndex = node["AttackClipIndex"].as<int>();
					if (node["DeathClipIndex"]) c.DeathClipIndex = node["DeathClipIndex"].as<int>();
					if (node["WalkAnimSpeed"]) c.WalkAnimSpeed = node["WalkAnimSpeed"].as<float>();
					if (node["AttackAnimSpeed"]) c.AttackAnimSpeed = node["AttackAnimSpeed"].as<float>();
					if (node["DeathAnimSpeed"]) c.DeathAnimSpeed = node["DeathAnimSpeed"].as<float>();
					if (node["PointsOnHit"]) c.PointsOnHit = node["PointsOnHit"].as<int>();
					if (node["PointsOnKill"]) c.PointsOnKill = node["PointsOnKill"].as<int>();
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<ZombieComponent>();
					out.WriteRaw(c.MoveSpeed);
					out.WriteRaw(c.RotationSpeed);
					out.WriteRaw(c.AttackRange);
					out.WriteRaw(c.AttackDamage);
					out.WriteRaw(c.AttackCooldown);
					out.WriteRaw(c.AttackHitDelay);
					out.WriteRaw(c.DeathDespawnTime);
					out.WriteRaw(c.ModelYawOffsetDeg);
					out.WriteRaw(c.WalkClipIndex);
					out.WriteRaw(c.AttackClipIndex);
					out.WriteRaw(c.DeathClipIndex);
					out.WriteRaw(c.WalkAnimSpeed);
					out.WriteRaw(c.AttackAnimSpeed);
					out.WriteRaw(c.DeathAnimSpeed);
					out.WriteRaw(c.PointsOnHit);
					out.WriteRaw(c.PointsOnKill);
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					ZombieComponent c;
					in.ReadRaw(c.MoveSpeed);
					in.ReadRaw(c.RotationSpeed);
					in.ReadRaw(c.AttackRange);
					in.ReadRaw(c.AttackDamage);
					in.ReadRaw(c.AttackCooldown);
					in.ReadRaw(c.AttackHitDelay);
					in.ReadRaw(c.DeathDespawnTime);
					in.ReadRaw(c.ModelYawOffsetDeg);
					in.ReadRaw(c.WalkClipIndex);
					in.ReadRaw(c.AttackClipIndex);
					in.ReadRaw(c.DeathClipIndex);
					in.ReadRaw(c.WalkAnimSpeed);
					in.ReadRaw(c.AttackAnimSpeed);
					in.ReadRaw(c.DeathAnimSpeed);
					in.ReadRaw(c.PointsOnHit);
					in.ReadRaw(c.PointsOnKill);
					e.AddOrReplaceComponent<ZombieComponent>(c);
				},
				false
				});

				Runic2D::ComponentRegistry::Register({
	"Zombie Spawner", "AI",
	[](Runic2D::Entity e) { if (!e.HasComponent<ZombieSpawnerComponent>()) e.AddComponent<ZombieSpawnerComponent>(); },
	[](Runic2D::Entity e) { return e.HasComponent<ZombieSpawnerComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<ZombieSpawnerComponent>();
					ImGui::Checkbox("Active", &c.Active);
					ImGui::DragInt("Zone ID", &c.ZoneID, 1, 0, 32);
					ImGui::DragFloat("Spawn Radius", &c.SpawnRadius, 0.1f, 0.0f, 10.0f);
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<ZombieSpawnerComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					dst.AddOrReplaceComponent<ZombieSpawnerComponent>(src.GetComponent<ZombieSpawnerComponent>());
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<ZombieSpawnerComponent>();
					out << YAML::Key << "ZoneID" << YAML::Value << c.ZoneID;
					out << YAML::Key << "SpawnRadius" << YAML::Value << c.SpawnRadius;
					out << YAML::Key << "Active" << YAML::Value << c.Active;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<ZombieSpawnerComponent>();
					if (node["ZoneID"]) c.ZoneID = node["ZoneID"].as<int>();
					if (node["SpawnRadius"]) c.SpawnRadius = node["SpawnRadius"].as<float>();
					if (node["Active"]) c.Active = node["Active"].as<bool>();
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					out.WriteRaw(e.GetComponent<ZombieSpawnerComponent>());
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					ZombieSpawnerComponent c;
					in.ReadRaw(c);
					e.AddOrReplaceComponent<ZombieSpawnerComponent>(c);
				},
				false
					});

				Runic2D::ComponentRegistry::Register({
					"Round Manager", "Game",
					[](Runic2D::Entity e) { if (!e.HasComponent<RoundManagerComponent>()) e.AddComponent<RoundManagerComponent>(); },
					[](Runic2D::Entity e) { return e.HasComponent<RoundManagerComponent>(); },
	#ifndef R2D_DIST
					[](Runic2D::Entity e) {
						auto& c = e.GetComponent<RoundManagerComponent>();
						ImGui::Text("Zombie Prefab: %s", c.ZombiePrefabPath.c_str());
						if (ImGui::BeginDragDropTarget())
						{
							if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
							{
								const char* path = (const char*)payload->Data;
								std::filesystem::path filepath = path;
								if (filepath.extension() == ".r2dprefab")
									c.ZombiePrefabPath = filepath.generic_string();
							}
							ImGui::EndDragDropTarget();
						}
						ImGui::DragInt("Starting Zombies", &c.StartingZombies, 1, 1, 100);
						ImGui::DragInt("Zombies / Round +", &c.ZombiesPerRoundIncrement, 1, 0, 50);
						ImGui::DragInt("Max Alive Zombies", &c.MaxAliveZombies, 1, 1, 64);
						ImGui::DragFloat("Spawn Interval", &c.SpawnInterval, 0.1f, 0.1f, 10.0f);
						ImGui::DragFloat("Round Break Time", &c.RoundBreakTime, 0.2f, 0.5f, 30.0f);
						ImGui::Separator();
						ImGui::DragFloat("Zombie Base HP", &c.ZombieBaseHealth, 5.0f, 10.0f, 1000.0f);
						ImGui::DragFloat("Zombie HP / Round +", &c.ZombieHealthPerRound, 5.0f, 0.0f, 500.0f);
						ImGui::DragFloat("Zombie Base Speed", &c.ZombieBaseSpeed, 0.1f, 0.5f, 15.0f);
						ImGui::DragFloat("Zombie Speed / Round +", &c.ZombieSpeedPerRound, 0.05f, 0.0f, 3.0f);
						ImGui::DragFloat("Max Zombie Speed", &c.MaxZombieSpeed, 0.1f, 1.0f, 20.0f);
						ImGui::Separator();
						ImGui::Text("Round: %d | Remaining: %d", c.CurrentRound, c.ZombiesRemainingToSpawn);
					},
	#else
					nullptr,
	#endif
					[](Runic2D::Entity e) { e.RemoveComponent<RoundManagerComponent>(); },
					[](Runic2D::Entity src, Runic2D::Entity dst) {
						auto c = src.GetComponent<RoundManagerComponent>();
						c.CurrentRound = 1;
						c.ZombiesRemainingToSpawn = 0;
						c.SpawnTimer = 0.0f;
						c.BreakTimer = 0.0f;
						c.IsBetweenRounds = false;
						c.MissingPrefabWarned = false;
						c.UnlockedZones.clear();
						dst.AddOrReplaceComponent<RoundManagerComponent>(c);
					},
					[](YAML::Emitter& out, Runic2D::Entity e) {
						const auto& c = e.GetComponent<RoundManagerComponent>();
						out << YAML::Key << "ZombiePrefabPath" << YAML::Value << c.ZombiePrefabPath;
						out << YAML::Key << "StartingZombies" << YAML::Value << c.StartingZombies;
						out << YAML::Key << "ZombiesPerRoundIncrement" << YAML::Value << c.ZombiesPerRoundIncrement;
						out << YAML::Key << "MaxAliveZombies" << YAML::Value << c.MaxAliveZombies;
						out << YAML::Key << "SpawnInterval" << YAML::Value << c.SpawnInterval;
						out << YAML::Key << "RoundBreakTime" << YAML::Value << c.RoundBreakTime;
						out << YAML::Key << "ZombieBaseHealth" << YAML::Value << c.ZombieBaseHealth;
						out << YAML::Key << "ZombieHealthPerRound" << YAML::Value << c.ZombieHealthPerRound;
						out << YAML::Key << "ZombieBaseSpeed" << YAML::Value << c.ZombieBaseSpeed;
						out << YAML::Key << "ZombieSpeedPerRound" << YAML::Value << c.ZombieSpeedPerRound;
						out << YAML::Key << "MaxZombieSpeed" << YAML::Value << c.MaxZombieSpeed;
					},
					[](YAML::Node& node, Runic2D::Entity e) {
						auto& c = e.AddComponent<RoundManagerComponent>();
						if (node["ZombiePrefabPath"]) c.ZombiePrefabPath = node["ZombiePrefabPath"].as<std::string>();
						if (node["StartingZombies"]) c.StartingZombies = node["StartingZombies"].as<int>();
						if (node["ZombiesPerRoundIncrement"]) c.ZombiesPerRoundIncrement = node["ZombiesPerRoundIncrement"].as<int>();
						if (node["MaxAliveZombies"]) c.MaxAliveZombies = node["MaxAliveZombies"].as<int>();
						if (node["SpawnInterval"]) c.SpawnInterval = node["SpawnInterval"].as<float>();
						if (node["RoundBreakTime"]) c.RoundBreakTime = node["RoundBreakTime"].as<float>();
						if (node["ZombieBaseHealth"]) c.ZombieBaseHealth = node["ZombieBaseHealth"].as<float>();
						if (node["ZombieHealthPerRound"]) c.ZombieHealthPerRound = node["ZombieHealthPerRound"].as<float>();
						if (node["ZombieBaseSpeed"]) c.ZombieBaseSpeed = node["ZombieBaseSpeed"].as<float>();
						if (node["ZombieSpeedPerRound"]) c.ZombieSpeedPerRound = node["ZombieSpeedPerRound"].as<float>();
						if (node["MaxZombieSpeed"]) c.MaxZombieSpeed = node["MaxZombieSpeed"].as<float>();
					},
					[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
						const auto& c = e.GetComponent<RoundManagerComponent>();
						out.WriteString(c.ZombiePrefabPath);
						out.WriteRaw(c.StartingZombies);
						out.WriteRaw(c.ZombiesPerRoundIncrement);
						out.WriteRaw(c.MaxAliveZombies);
						out.WriteRaw(c.SpawnInterval);
						out.WriteRaw(c.RoundBreakTime);
						out.WriteRaw(c.ZombieBaseHealth);
						out.WriteRaw(c.ZombieHealthPerRound);
						out.WriteRaw(c.ZombieBaseSpeed);
						out.WriteRaw(c.ZombieSpeedPerRound);
						out.WriteRaw(c.MaxZombieSpeed);
					},
					[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
						RoundManagerComponent c;
						in.ReadString(c.ZombiePrefabPath);
						in.ReadRaw(c.StartingZombies);
						in.ReadRaw(c.ZombiesPerRoundIncrement);
						in.ReadRaw(c.MaxAliveZombies);
						in.ReadRaw(c.SpawnInterval);
						in.ReadRaw(c.RoundBreakTime);
						in.ReadRaw(c.ZombieBaseHealth);
						in.ReadRaw(c.ZombieHealthPerRound);
						in.ReadRaw(c.ZombieBaseSpeed);
						in.ReadRaw(c.ZombieSpeedPerRound);
						in.ReadRaw(c.MaxZombieSpeed);
						e.AddOrReplaceComponent<RoundManagerComponent>(c);
					},
					false
					});

					Runic2D::ComponentRegistry::Register({
	"Interactable", "Game",
	[](Runic2D::Entity e) { if (!e.HasComponent<InteractableComponent>()) e.AddComponent<InteractableComponent>(); },
	[](Runic2D::Entity e) { return e.HasComponent<InteractableComponent>(); },
#ifndef R2D_DIST
				[](Runic2D::Entity e) {
					auto& c = e.GetComponent<InteractableComponent>();
					const char* typeNames[] = { "Door", "Ammo Wall Buy" };
					int typeIdx = (int)c.Type;
					if (ImGui::Combo("Type", &typeIdx, typeNames, 2))
						c.Type = (InteractableType)typeIdx;

					ImGui::DragInt("Cost", &c.Cost, 25, 0, 50000);
					ImGui::DragFloat("Interact Range", &c.InteractRange, 0.1f, 0.5f, 10.0f);

					if (c.Type == InteractableType::Door)
					{
						ImGui::DragInt("Unlock Zone ID", &c.UnlockZoneID, 1, 0, 32);
						ImGui::Checkbox("Destroy On Use", &c.DestroyOnUse);
					}
					else if (c.Type == InteractableType::AmmoWallBuy)
					{
						ImGui::DragInt("Ammo Amount", &c.AmmoAmount, 5, 1, 999);
					}

					char buf[128] = {};
					size_t copyLen = std::min(c.PromptLabel.size(), sizeof(buf) - 1);
					std::memcpy(buf, c.PromptLabel.data(), copyLen);
					if (ImGui::InputText("Prompt Label", buf, sizeof(buf)))
						c.PromptLabel = buf;
				},
#else
				nullptr,
#endif
				[](Runic2D::Entity e) { e.RemoveComponent<InteractableComponent>(); },
				[](Runic2D::Entity src, Runic2D::Entity dst) {
					auto c = src.GetComponent<InteractableComponent>();
					c.Used = false;
					dst.AddOrReplaceComponent<InteractableComponent>(c);
				},
				[](YAML::Emitter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<InteractableComponent>();
					out << YAML::Key << "Type" << YAML::Value << (int)c.Type;
					out << YAML::Key << "Cost" << YAML::Value << c.Cost;
					out << YAML::Key << "InteractRange" << YAML::Value << c.InteractRange;
					out << YAML::Key << "UnlockZoneID" << YAML::Value << c.UnlockZoneID;
					out << YAML::Key << "AmmoAmount" << YAML::Value << c.AmmoAmount;
					out << YAML::Key << "PromptLabel" << YAML::Value << c.PromptLabel;
					out << YAML::Key << "DestroyOnUse" << YAML::Value << c.DestroyOnUse;
				},
				[](YAML::Node& node, Runic2D::Entity e) {
					auto& c = e.AddComponent<InteractableComponent>();
					if (node["Type"]) c.Type = (InteractableType)node["Type"].as<int>();
					if (node["Cost"]) c.Cost = node["Cost"].as<int>();
					if (node["InteractRange"]) c.InteractRange = node["InteractRange"].as<float>();
					if (node["UnlockZoneID"]) c.UnlockZoneID = node["UnlockZoneID"].as<int>();
					if (node["AmmoAmount"]) c.AmmoAmount = node["AmmoAmount"].as<int>();
					if (node["PromptLabel"]) c.PromptLabel = node["PromptLabel"].as<std::string>();
					if (node["DestroyOnUse"]) c.DestroyOnUse = node["DestroyOnUse"].as<bool>();
				},
				[](Runic2D::BufferStreamWriter& out, Runic2D::Entity e) {
					const auto& c = e.GetComponent<InteractableComponent>();
					out.WriteRaw(c.Type);
					out.WriteRaw(c.Cost);
					out.WriteRaw(c.InteractRange);
					out.WriteRaw(c.UnlockZoneID);
					out.WriteRaw(c.AmmoAmount);
					out.WriteString(c.PromptLabel);
					out.WriteRaw(c.DestroyOnUse);
				},
				[](Runic2D::BufferStreamReader& in, Runic2D::Entity e) {
					InteractableComponent c;
					in.ReadRaw(c.Type);
					in.ReadRaw(c.Cost);
					in.ReadRaw(c.InteractRange);
					in.ReadRaw(c.UnlockZoneID);
					in.ReadRaw(c.AmmoAmount);
					in.ReadString(c.PromptLabel);
					in.ReadRaw(c.DestroyOnUse);
					e.AddOrReplaceComponent<InteractableComponent>(c);
				},
				false
						});

			R2D_CORE_INFO("Test3D DLL: Inicialitzada.");
		}
	}

	extern "C" {
		__declspec(dllexport) void ShutdownRuntimeModule() {
#ifndef R2D_DIST
			Runic2D::ComponentRegistry::Clear();
#endif
			R2D_CORE_INFO("Test3D DLL: Shutdown correcte!");
		}
	}
}