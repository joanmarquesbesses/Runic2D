#include "R2Dpch.h"
#include "ComponentRegistryInternal.h"
#include "Runic2D/Scene/Components/ComponentRegistry.h"
#include "Runic2D/Scene/Components/PhysicsComponents.h"
#include "Runic2D/Systems/Physics/Physics2DSystem.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"
#include "Runic2D/Project/Project.h"
#include "Runic2D/Assets/AssetRegistry.h"
#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Scene/Components/RenderComponents.h"

#include <filesystem>
#include <algorithm>
#include <cctype>

#include <yaml-cpp/yaml.h>
#include <glm/gtc/type_ptr.hpp>

#ifndef R2D_DIST
#include <imgui.h>
#endif

namespace Runic2D {

#ifndef R2D_DIST
	template<typename TComponent>
	static void DrawCollisionLayersUI(TComponent& component)
	{
		const auto& layerNames = Physics2DSystem::GetLayerNames();
		if (layerNames.empty()) return;

		int currentCategoryIdx = 0;
		for (int i = 0; i < (int)layerNames.size(); i++)
		{
			if (component.CategoryBits & (1 << i))
			{
				currentCategoryIdx = i;
				break;
			}
		}
		if (ImGui::BeginCombo("Layer", layerNames[currentCategoryIdx].c_str()))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isSelected = (currentCategoryIdx == i);
				if (ImGui::Selectable(layerNames[i].c_str(), isSelected))
					component.CategoryBits = (1 << i);
				if (isSelected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		if (ImGui::TreeNodeEx("Collision Mask", ImGuiTreeNodeFlags_Framed))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isChecked = (component.MaskBits & (1 << i)) != 0;
				if (ImGui::Checkbox(layerNames[i].c_str(), &isChecked))
				{
					if (isChecked) component.MaskBits |= (1 << i);
					else           component.MaskBits &= ~(1 << i);
				}
			}
			ImGui::TreePop();
		}
	}

	template<typename TComponent>
	static void DrawCollisionLayers3DUI(TComponent& component)
	{
		const auto& layerNames = Physics3DSystem::GetLayerNames();
		if (layerNames.empty()) return;

		int currentCategoryIdx = 0;
		for (int i = 0; i < (int)layerNames.size(); i++)
		{
			if (component.CategoryBits & (1u << i))
			{
				currentCategoryIdx = i;
				break;
			}
		}
		if (ImGui::BeginCombo("Layer", layerNames[currentCategoryIdx].c_str()))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isSelected = (currentCategoryIdx == i);
				if (ImGui::Selectable(layerNames[i].c_str(), isSelected))
					component.CategoryBits = (1u << i);
				if (isSelected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		if (ImGui::TreeNodeEx("Collision Mask", ImGuiTreeNodeFlags_Framed))
		{
			for (int i = 0; i < (int)layerNames.size(); i++)
			{
				bool isChecked = (component.MaskBits & (1u << i)) != 0;
				if (ImGui::Checkbox(layerNames[i].c_str(), &isChecked))
				{
					if (isChecked) component.MaskBits |= (1u << i);
					else           component.MaskBits &= ~(1u << i);
				}
			}
			ImGui::TreePop();
		}
	}
#endif

	void RegisterPhysicsComponents()
	{
		ComponentRegistry::Register({
			"Rigidbody2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<Rigidbody2DComponent>()) e.AddComponent<Rigidbody2DComponent>(); },
			[](Entity e) { return e.HasComponent<Rigidbody2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<Rigidbody2DComponent>();
				const char* bodyTypeStrings[] = { "Static", "Dynamic", "Kinematic" };
				const char* currentBodyTypeString = bodyTypeStrings[(int)component.Type];
				if (ImGui::BeginCombo("Body Type", currentBodyTypeString))
				{
					for (int i = 0; i < 3; i++)
					{
						bool isSelected = currentBodyTypeString == bodyTypeStrings[i];
						if (ImGui::Selectable(bodyTypeStrings[i], isSelected))
						{
							currentBodyTypeString = bodyTypeStrings[i];
							component.Type = (Rigidbody2DComponent::BodyType)i;
						}
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}
				ImGui::Checkbox("Fixed Rotation", &component.FixedRotation);
				ImGui::DragFloat("Gravity Scale", &component.GravityScale, 0.01f);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<Rigidbody2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<Rigidbody2DComponent>(src.GetComponent<Rigidbody2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& rb2dComponent = e.GetComponent<Rigidbody2DComponent>();
				auto typeToString = [](Rigidbody2DComponent::BodyType type) {
					switch (type) { case Rigidbody2DComponent::BodyType::Static: return "Static"; case Rigidbody2DComponent::BodyType::Dynamic: return "Dynamic"; case Rigidbody2DComponent::BodyType::Kinematic: return "Kinematic"; } return "Static";
				};
				out << YAML::Key << "BodyType" << YAML::Value << typeToString(rb2dComponent.Type);
				out << YAML::Key << "FixedRotation" << YAML::Value << rb2dComponent.FixedRotation;
				out << YAML::Key << "GravityScale" << YAML::Value << rb2dComponent.GravityScale;
			},
			[](YAML::Node& node, Entity e) {
				auto& rb2d = e.AddComponent<Rigidbody2DComponent>();
				auto stringToType = [](const std::string& type) {
					if (type == "Static") return Rigidbody2DComponent::BodyType::Static;
					if (type == "Dynamic") return Rigidbody2DComponent::BodyType::Dynamic;
					if (type == "Kinematic") return Rigidbody2DComponent::BodyType::Kinematic;
					return Rigidbody2DComponent::BodyType::Static;
				};
				if (node["BodyType"]) rb2d.Type = stringToType(node["BodyType"].as<std::string>());
				if (node["FixedRotation"]) rb2d.FixedRotation = node["FixedRotation"].as<bool>();
				if (node["GravityScale"]) rb2d.GravityScale = node["GravityScale"].as<float>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& rbc = e.GetComponent<Rigidbody2DComponent>();
				out.WriteRaw(rbc.Type);
				out.WriteRaw(rbc.FixedRotation);
				out.WriteRaw(rbc.GravityScale);
			},
			[](BufferStreamReader& in, Entity e) {
				Rigidbody2DComponent rbc;
				in.ReadRaw(rbc.Type);
				in.ReadRaw(rbc.FixedRotation);
				in.ReadRaw(rbc.GravityScale);
				e.AddOrReplaceComponent<Rigidbody2DComponent>(rbc);
			},
			true
			});

		ComponentRegistry::Register({
			"BoxCollider2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<BoxCollider2DComponent>()) e.AddComponent<BoxCollider2DComponent>(); },
			[](Entity e) { return e.HasComponent<BoxCollider2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<BoxCollider2DComponent>();
				ImGui::DragFloat2("Offset", glm::value_ptr(component.Offset), 0.05f);
				ImGui::DragFloat2("Size", glm::value_ptr(component.Size), 0.05f);
				ImGui::DragFloat("Density", &component.Density, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Friction", &component.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &component.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution Threshold", &component.RestitutionThreshold, 0.01f, 0.0f);
				ImGui::Checkbox("Is Sensor", &component.IsSensor);
				ImGui::Checkbox("Enable Contact Events", &component.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &component.EnableSensorEvents);
				DrawCollisionLayersUI(component);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<BoxCollider2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<BoxCollider2DComponent>(src.GetComponent<BoxCollider2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& bc2dComponent = e.GetComponent<BoxCollider2DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << bc2dComponent.Offset.x << bc2dComponent.Offset.y << YAML::EndSeq;
				out << YAML::Key << "Size" << YAML::Value << YAML::Flow << YAML::BeginSeq << bc2dComponent.Size.x << bc2dComponent.Size.y << YAML::EndSeq;
				out << YAML::Key << "Density" << YAML::Value << bc2dComponent.Density;
				out << YAML::Key << "Friction" << YAML::Value << bc2dComponent.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << bc2dComponent.Restitution;
				out << YAML::Key << "RestitutionThreshold" << YAML::Value << bc2dComponent.RestitutionThreshold;
				out << YAML::Key << "IsSensor" << YAML::Value << bc2dComponent.IsSensor;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << bc2dComponent.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << bc2dComponent.EnableSensorEvents;
				out << YAML::Key << "CategoryBits" << YAML::Value << bc2dComponent.CategoryBits;
				out << YAML::Key << "MaskBits" << YAML::Value << bc2dComponent.MaskBits;
			},
			[](YAML::Node& node, Entity e) {
				auto& bc2d = e.AddComponent<BoxCollider2DComponent>();
				if (node["Offset"]) { bc2d.Offset.x = node["Offset"][0].as<float>(); bc2d.Offset.y = node["Offset"][1].as<float>(); }
				if (node["Size"]) { bc2d.Size.x = node["Size"][0].as<float>(); bc2d.Size.y = node["Size"][1].as<float>(); }
				if (node["Density"]) bc2d.Density = node["Density"].as<float>();
				if (node["Friction"]) bc2d.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) bc2d.Restitution = node["Restitution"].as<float>();
				if (node["RestitutionThreshold"]) bc2d.RestitutionThreshold = node["RestitutionThreshold"].as<float>();
				if (node["IsSensor"]) bc2d.IsSensor = node["IsSensor"].as<bool>();
				if (node["EnableContactEvents"]) bc2d.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) bc2d.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
				if (node["CategoryBits"]) bc2d.CategoryBits = node["CategoryBits"].as<uint32_t>();
				if (node["MaskBits"]) bc2d.MaskBits = node["MaskBits"].as<uint32_t>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& bcc = e.GetComponent<BoxCollider2DComponent>();
				out.WriteRaw(bcc.Offset);
				out.WriteRaw(bcc.Size);
				out.WriteRaw(bcc.Density);
				out.WriteRaw(bcc.Friction);
				out.WriteRaw(bcc.Restitution);
				out.WriteRaw(bcc.RestitutionThreshold);
				out.WriteRaw(bcc.CategoryBits);
				out.WriteRaw(bcc.MaskBits);
				out.WriteRaw(bcc.GroupIndex);
				out.WriteRaw(bcc.IsSensor);
				out.WriteRaw(bcc.EnableContactEvents);
				out.WriteRaw(bcc.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				BoxCollider2DComponent bcc;
				in.ReadRaw(bcc.Offset);
				in.ReadRaw(bcc.Size);
				in.ReadRaw(bcc.Density);
				in.ReadRaw(bcc.Friction);
				in.ReadRaw(bcc.Restitution);
				in.ReadRaw(bcc.RestitutionThreshold);
				in.ReadRaw(bcc.CategoryBits);
				in.ReadRaw(bcc.MaskBits);
				in.ReadRaw(bcc.GroupIndex);
				in.ReadRaw(bcc.IsSensor);
				in.ReadRaw(bcc.EnableContactEvents);
				in.ReadRaw(bcc.EnableSensorEvents);
				e.AddOrReplaceComponent<BoxCollider2DComponent>(bcc);
			},
			true
			});

		ComponentRegistry::Register({
			"CircleCollider2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<CircleCollider2DComponent>()) e.AddComponent<CircleCollider2DComponent>(); },
			[](Entity e) { return e.HasComponent<CircleCollider2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<CircleCollider2DComponent>();
				ImGui::DragFloat2("Offset", glm::value_ptr(component.Offset));
				ImGui::DragFloat("Radius", &component.Radius);
				ImGui::DragFloat("Density", &component.Density, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Friction", &component.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &component.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution Threshold", &component.RestitutionThreshold, 0.01f, 0.0f);
				ImGui::Checkbox("Is Sensor", &component.IsSensor);
				ImGui::Checkbox("Enable Contact Events", &component.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &component.EnableSensorEvents);
				DrawCollisionLayersUI(component);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<CircleCollider2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<CircleCollider2DComponent>(src.GetComponent<CircleCollider2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& cc2dComponent = e.GetComponent<CircleCollider2DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << cc2dComponent.Offset.x << cc2dComponent.Offset.y << YAML::EndSeq;
				out << YAML::Key << "Radius" << YAML::Value << cc2dComponent.Radius;
				out << YAML::Key << "Density" << YAML::Value << cc2dComponent.Density;
				out << YAML::Key << "Friction" << YAML::Value << cc2dComponent.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << cc2dComponent.Restitution;
				out << YAML::Key << "RestitutionThreshold" << YAML::Value << cc2dComponent.RestitutionThreshold;
				out << YAML::Key << "IsSensor" << YAML::Value << cc2dComponent.IsSensor;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << cc2dComponent.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << cc2dComponent.EnableSensorEvents;
				out << YAML::Key << "CategoryBits" << YAML::Value << cc2dComponent.CategoryBits;
				out << YAML::Key << "MaskBits" << YAML::Value << cc2dComponent.MaskBits;
			},
			[](YAML::Node& node, Entity e) {
				auto& cc2d = e.AddComponent<CircleCollider2DComponent>();
				if (node["Offset"]) { cc2d.Offset.x = node["Offset"][0].as<float>(); cc2d.Offset.y = node["Offset"][1].as<float>(); }
				if (node["Radius"]) cc2d.Radius = node["Radius"].as<float>();
				if (node["Density"]) cc2d.Density = node["Density"].as<float>();
				if (node["Friction"]) cc2d.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) cc2d.Restitution = node["Restitution"].as<float>();
				if (node["RestitutionThreshold"]) cc2d.RestitutionThreshold = node["RestitutionThreshold"].as<float>();
				if (node["IsSensor"]) cc2d.IsSensor = node["IsSensor"].as<bool>();
				if (node["EnableContactEvents"]) cc2d.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) cc2d.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
				if (node["CategoryBits"]) cc2d.CategoryBits = node["CategoryBits"].as<uint32_t>();
				if (node["MaskBits"]) cc2d.MaskBits = node["MaskBits"].as<uint32_t>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& ccc = e.GetComponent<CircleCollider2DComponent>();
				out.WriteRaw(ccc.Offset);
				out.WriteRaw(ccc.Radius);
				out.WriteRaw(ccc.Density);
				out.WriteRaw(ccc.Friction);
				out.WriteRaw(ccc.Restitution);
				out.WriteRaw(ccc.RestitutionThreshold);
				out.WriteRaw(ccc.CategoryBits);
				out.WriteRaw(ccc.MaskBits);
				out.WriteRaw(ccc.GroupIndex);
				out.WriteRaw(ccc.IsSensor);
				out.WriteRaw(ccc.EnableContactEvents);
				out.WriteRaw(ccc.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				CircleCollider2DComponent ccc;
				in.ReadRaw(ccc.Offset);
				in.ReadRaw(ccc.Radius);
				in.ReadRaw(ccc.Density);
				in.ReadRaw(ccc.Friction);
				in.ReadRaw(ccc.Restitution);
				in.ReadRaw(ccc.RestitutionThreshold);
				in.ReadRaw(ccc.CategoryBits);
				in.ReadRaw(ccc.MaskBits);
				in.ReadRaw(ccc.GroupIndex);
				in.ReadRaw(ccc.IsSensor);
				in.ReadRaw(ccc.EnableContactEvents);
				in.ReadRaw(ccc.EnableSensorEvents);
				e.AddOrReplaceComponent<CircleCollider2DComponent>(ccc);
			},
			true
			});

		ComponentRegistry::Register({
			"PolygonCollider2DComponent", "Physics",
			[](Entity e) { if (!e.HasComponent<PolygonCollider2DComponent>()) e.AddComponent<PolygonCollider2DComponent>(); },
			[](Entity e) { return e.HasComponent<PolygonCollider2DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& component = e.GetComponent<PolygonCollider2DComponent>();
				if (ImGui::TreeNode("Polygon Vertices"))
				{
					if (ImGui::Button("Add Vertex"))
						component.Vertices.push_back({ 0.0f, 0.0f });
					for (size_t i = 0; i < component.Vertices.size(); i++)
					{
						ImGui::PushID((int)i);
						ImGui::DragFloat2("##vertex", glm::value_ptr(component.Vertices[i]), 0.05f);
						ImGui::SameLine();
						if (ImGui::Button("-"))
						{
							component.Vertices.erase(component.Vertices.begin() + i);
							i--;
						}
						ImGui::PopID();
					}
					ImGui::TreePop();
				}
				ImGui::DragFloat2("Offset", glm::value_ptr(component.Offset));
				ImGui::DragFloat("Density", &component.Density, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Friction", &component.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &component.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution Threshold", &component.RestitutionThreshold, 0.01f, 0.0f);
				ImGui::Checkbox("Is Sensor", &component.IsSensor);
				ImGui::Checkbox("Enable Contact Events", &component.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &component.EnableSensorEvents);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<PolygonCollider2DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<PolygonCollider2DComponent>(src.GetComponent<PolygonCollider2DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& component = e.GetComponent<PolygonCollider2DComponent>();
				out << YAML::Key << "Vertices" << YAML::Value << YAML::BeginSeq;
				for (const auto& pt : component.Vertices)
					out << YAML::Flow << YAML::BeginSeq << pt.x << pt.y << YAML::EndSeq;
				out << YAML::EndSeq;
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << component.Offset.x << component.Offset.y << YAML::EndSeq;
				out << YAML::Key << "Density" << YAML::Value << component.Density;
				out << YAML::Key << "Friction" << YAML::Value << component.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << component.Restitution;
				out << YAML::Key << "RestitutionThreshold" << YAML::Value << component.RestitutionThreshold;
				out << YAML::Key << "IsSensor" << YAML::Value << component.IsSensor;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << component.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << component.EnableSensorEvents;
			},
			[](YAML::Node& node, Entity e) {
				auto& component = e.AddComponent<PolygonCollider2DComponent>();
				if (node["Vertices"] && node["Vertices"].IsSequence()) {
					for (auto ptNode : node["Vertices"]) {
						if (ptNode.IsSequence() && ptNode.size() >= 2)
							component.Vertices.push_back({ ptNode[0].as<float>(), ptNode[1].as<float>() });
					}
				}
				if (node["Offset"]) { component.Offset.x = node["Offset"][0].as<float>(); component.Offset.y = node["Offset"][1].as<float>(); }
				if (node["Density"]) component.Density = node["Density"].as<float>();
				if (node["Friction"]) component.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) component.Restitution = node["Restitution"].as<float>();
				if (node["RestitutionThreshold"]) component.RestitutionThreshold = node["RestitutionThreshold"].as<float>();
				if (node["IsSensor"]) component.IsSensor = node["IsSensor"].as<bool>();
				if (node["EnableContactEvents"]) component.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) component.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& component = e.GetComponent<PolygonCollider2DComponent>();
				uint32_t vertSize = (uint32_t)component.Vertices.size();
				out.WriteRaw<uint32_t>(vertSize);
				for (const auto& pt : component.Vertices)
					out.WriteRaw<glm::vec2>(pt);
				out.WriteRaw(component.Offset);
				out.WriteRaw(component.Density);
				out.WriteRaw(component.Friction);
				out.WriteRaw(component.Restitution);
				out.WriteRaw(component.RestitutionThreshold);
				out.WriteRaw(component.CategoryBits);
				out.WriteRaw(component.MaskBits);
				out.WriteRaw(component.GroupIndex);
				out.WriteRaw(component.IsSensor);
				out.WriteRaw(component.EnableContactEvents);
				out.WriteRaw(component.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				PolygonCollider2DComponent component;
				uint32_t vertSize;
				in.ReadRaw<uint32_t>(vertSize);
				component.Vertices.resize(vertSize);
				for (uint32_t i = 0; i < vertSize; i++)
					in.ReadRaw<glm::vec2>(component.Vertices[i]);
				in.ReadRaw(component.Offset);
				in.ReadRaw(component.Density);
				in.ReadRaw(component.Friction);
				in.ReadRaw(component.Restitution);
				in.ReadRaw(component.RestitutionThreshold);
				in.ReadRaw(component.CategoryBits);
				in.ReadRaw(component.MaskBits);
				in.ReadRaw(component.GroupIndex);
				in.ReadRaw(component.IsSensor);
				in.ReadRaw(component.EnableContactEvents);
				in.ReadRaw(component.EnableSensorEvents);
				e.AddOrReplaceComponent<PolygonCollider2DComponent>(component);
			},
			true
			});

		ComponentRegistry::Register({
			"Rigidbody3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<Rigidbody3DComponent>()) e.AddComponent<Rigidbody3DComponent>(); },
			[](Entity e) { return e.HasComponent<Rigidbody3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				auto& c = e.GetComponent<Rigidbody3DComponent>();
				const char* bodyTypeStrings[] = { "Static", "Dynamic", "Kinematic" };
				const char* currentBodyTypeString = bodyTypeStrings[(int)c.Type];
				if (ImGui::BeginCombo("Body Type", currentBodyTypeString))
				{
					for (int i = 0; i < 3; i++)
					{
						bool isSelected = (currentBodyTypeString == bodyTypeStrings[i]);
						if (ImGui::Selectable(bodyTypeStrings[i], isSelected))
							c.Type = (Rigidbody3DComponent::BodyType)i;
						if (isSelected) ImGui::SetItemDefaultFocus();
					}
					ImGui::EndCombo();
				}
				if (c.Type == Rigidbody3DComponent::BodyType::Dynamic)
				{
					ImGui::DragFloat("Mass", &c.Mass, 0.1f, 0.001f, 10000.0f);
					ImGui::DragFloat("Linear Damping", &c.LinearDamping, 0.01f, 0.0f, 10.0f);
					ImGui::DragFloat("Angular Damping", &c.AngularDamping, 0.01f, 0.0f, 10.0f);
					ImGui::DragFloat("Gravity Factor", &c.GravityFactor, 0.05f, -10.0f, 10.0f);
					ImGui::Checkbox("Continuous (CCD)", &c.IsContinuous);
					ImGui::Checkbox("Allow Sleeping", &c.AllowSleeping);
				}
				if (c.Type != Rigidbody3DComponent::BodyType::Static)
				{
					if (ImGui::TreeNode("Constraints"))
					{
						ImGui::Text("Freeze Position:");
						ImGui::SameLine(); ImGui::Checkbox("X##PosX", &c.LockPositionX);
						ImGui::SameLine(); ImGui::Checkbox("Y##PosY", &c.LockPositionY);
						ImGui::SameLine(); ImGui::Checkbox("Z##PosZ", &c.LockPositionZ);

						ImGui::Text("Freeze Rotation:");
						ImGui::SameLine(); ImGui::Checkbox("X##RotX", &c.LockRotationX);
						ImGui::SameLine(); ImGui::Checkbox("Y##RotY", &c.LockRotationY);
						ImGui::SameLine(); ImGui::Checkbox("Z##RotZ", &c.LockRotationZ);
						ImGui::TreePop();
					}
				}
				ImGui::Checkbox("Enable Contact Events", &c.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &c.EnableSensorEvents);
				DrawCollisionLayers3DUI(c);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<Rigidbody3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<Rigidbody3DComponent>(src.GetComponent<Rigidbody3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<Rigidbody3DComponent>();
				out << YAML::Key << "Type" << YAML::Value << (int)c.Type;
				out << YAML::Key << "Mass" << YAML::Value << c.Mass;
				out << YAML::Key << "LinearDamping" << YAML::Value << c.LinearDamping;
				out << YAML::Key << "AngularDamping" << YAML::Value << c.AngularDamping;
				out << YAML::Key << "GravityFactor" << YAML::Value << c.GravityFactor;
				out << YAML::Key << "LockPositionX" << YAML::Value << c.LockPositionX;
				out << YAML::Key << "LockPositionY" << YAML::Value << c.LockPositionY;
				out << YAML::Key << "LockPositionZ" << YAML::Value << c.LockPositionZ;
				out << YAML::Key << "LockRotationX" << YAML::Value << c.LockRotationX;
				out << YAML::Key << "LockRotationY" << YAML::Value << c.LockRotationY;
				out << YAML::Key << "LockRotationZ" << YAML::Value << c.LockRotationZ;
				out << YAML::Key << "AllowSleeping" << YAML::Value << c.AllowSleeping;
				out << YAML::Key << "IsContinuous" << YAML::Value << c.IsContinuous;
				out << YAML::Key << "CategoryBits" << YAML::Value << c.CategoryBits;
				out << YAML::Key << "MaskBits" << YAML::Value << c.MaskBits;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << c.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << c.EnableSensorEvents;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<Rigidbody3DComponent>();
				if (node["Type"]) c.Type = (Rigidbody3DComponent::BodyType)node["Type"].as<int>();
				if (node["Mass"]) c.Mass = node["Mass"].as<float>();
				if (node["LinearDamping"]) c.LinearDamping = node["LinearDamping"].as<float>();
				if (node["AngularDamping"]) c.AngularDamping = node["AngularDamping"].as<float>();
				if (node["GravityFactor"]) c.GravityFactor = node["GravityFactor"].as<float>();
				if (node["LockPositionX"]) c.LockPositionX = node["LockPositionX"].as<bool>();
				if (node["LockPositionY"]) c.LockPositionY = node["LockPositionY"].as<bool>();
				if (node["LockPositionZ"]) c.LockPositionZ = node["LockPositionZ"].as<bool>();
				if (node["LockRotationX"]) c.LockRotationX = node["LockRotationX"].as<bool>();
				if (node["LockRotationY"]) c.LockRotationY = node["LockRotationY"].as<bool>();
				if (node["LockRotationZ"]) c.LockRotationZ = node["LockRotationZ"].as<bool>();
				if (node["AllowSleeping"]) c.AllowSleeping = node["AllowSleeping"].as<bool>();
				if (node["IsContinuous"]) c.IsContinuous = node["IsContinuous"].as<bool>();
				if (node["CategoryBits"]) c.CategoryBits = node["CategoryBits"].as<uint32_t>();
				if (node["MaskBits"]) c.MaskBits = node["MaskBits"].as<uint32_t>();
				if (node["EnableContactEvents"]) c.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) c.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<Rigidbody3DComponent>();
				out.WriteRaw(c.Type);
				out.WriteRaw(c.Mass);
				out.WriteRaw(c.LinearDamping);
				out.WriteRaw(c.AngularDamping);
				out.WriteRaw(c.GravityFactor);
				out.WriteRaw(c.LockPositionX);
				out.WriteRaw(c.LockPositionY);
				out.WriteRaw(c.LockPositionZ);
				out.WriteRaw(c.LockRotationX);
				out.WriteRaw(c.LockRotationY);
				out.WriteRaw(c.LockRotationZ);
				out.WriteRaw(c.AllowSleeping);
				out.WriteRaw(c.IsContinuous);
				out.WriteRaw(c.CategoryBits);
				out.WriteRaw(c.MaskBits);
				out.WriteRaw(c.EnableContactEvents);
				out.WriteRaw(c.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				Rigidbody3DComponent c;
				in.ReadRaw(c.Type);
				in.ReadRaw(c.Mass);
				in.ReadRaw(c.LinearDamping);
				in.ReadRaw(c.AngularDamping);
				in.ReadRaw(c.GravityFactor);
				in.ReadRaw(c.LockPositionX);
				in.ReadRaw(c.LockPositionY);
				in.ReadRaw(c.LockPositionZ);
				in.ReadRaw(c.LockRotationX);
				in.ReadRaw(c.LockRotationY);
				in.ReadRaw(c.LockRotationZ);
				in.ReadRaw(c.AllowSleeping);
				in.ReadRaw(c.IsContinuous);
				in.ReadRaw(c.CategoryBits);
				in.ReadRaw(c.MaskBits);
				in.ReadRaw(c.EnableContactEvents);
				in.ReadRaw(c.EnableSensorEvents);
				e.AddOrReplaceComponent<Rigidbody3DComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"BoxCollider3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<BoxCollider3DComponent>()) e.AddComponent<BoxCollider3DComponent>(); },
			[](Entity e) { return e.HasComponent<BoxCollider3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (!e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextDisabled("Afegeix un Rigidbody3DComponent per simular.");
				auto& c = e.GetComponent<BoxCollider3DComponent>();
				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::DragFloat3("Size", glm::value_ptr(c.Size), 0.05f, 0.01f, 1000.0f);
				ImGui::DragFloat("Friction", &c.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &c.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::Checkbox("Is Trigger", &c.IsTrigger);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<BoxCollider3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<BoxCollider3DComponent>(src.GetComponent<BoxCollider3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<BoxCollider3DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Size" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Size.x << c.Size.y << c.Size.z << YAML::EndSeq;
				out << YAML::Key << "Friction" << YAML::Value << c.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << c.Restitution;
				out << YAML::Key << "IsTrigger" << YAML::Value << c.IsTrigger;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<BoxCollider3DComponent>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Size"]) c.Size = { node["Size"][0].as<float>(), node["Size"][1].as<float>(), node["Size"][2].as<float>() };
				if (node["Friction"]) c.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) c.Restitution = node["Restitution"].as<float>();
				if (node["IsTrigger"]) c.IsTrigger = node["IsTrigger"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<BoxCollider3DComponent>();
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Size);
				out.WriteRaw(c.Friction);
				out.WriteRaw(c.Restitution);
				out.WriteRaw(c.IsTrigger);
			},
			[](BufferStreamReader& in, Entity e) {
				BoxCollider3DComponent c;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Size);
				in.ReadRaw(c.Friction);
				in.ReadRaw(c.Restitution);
				in.ReadRaw(c.IsTrigger);
				e.AddOrReplaceComponent<BoxCollider3DComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"SphereCollider3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<SphereCollider3DComponent>()) e.AddComponent<SphereCollider3DComponent>(); },
			[](Entity e) { return e.HasComponent<SphereCollider3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (!e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextDisabled("Afegeix un Rigidbody3DComponent per simular.");
				auto& c = e.GetComponent<SphereCollider3DComponent>();
				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::DragFloat("Radius", &c.Radius, 0.05f, 0.01f, 1000.0f);
				ImGui::DragFloat("Friction", &c.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &c.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::Checkbox("Is Trigger", &c.IsTrigger);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<SphereCollider3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<SphereCollider3DComponent>(src.GetComponent<SphereCollider3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<SphereCollider3DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Friction" << YAML::Value << c.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << c.Restitution;
				out << YAML::Key << "IsTrigger" << YAML::Value << c.IsTrigger;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<SphereCollider3DComponent>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Friction"]) c.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) c.Restitution = node["Restitution"].as<float>();
				if (node["IsTrigger"]) c.IsTrigger = node["IsTrigger"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<SphereCollider3DComponent>();
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Friction);
				out.WriteRaw(c.Restitution);
				out.WriteRaw(c.IsTrigger);
			},
			[](BufferStreamReader& in, Entity e) {
				SphereCollider3DComponent c;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Friction);
				in.ReadRaw(c.Restitution);
				in.ReadRaw(c.IsTrigger);
				e.AddOrReplaceComponent<SphereCollider3DComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"CapsuleCollider3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<CapsuleCollider3DComponent>()) e.AddComponent<CapsuleCollider3DComponent>(); },
			[](Entity e) { return e.HasComponent<CapsuleCollider3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (!e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextDisabled("Afegeix un Rigidbody3DComponent per simular.");
				auto& c = e.GetComponent<CapsuleCollider3DComponent>();
				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::DragFloat("Radius", &c.Radius, 0.05f, 0.01f, 500.0f);
				ImGui::DragFloat("Height", &c.Height, 0.05f, 0.02f, 1000.0f);
				ImGui::DragFloat("Friction", &c.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &c.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::Checkbox("Is Trigger", &c.IsTrigger);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<CapsuleCollider3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<CapsuleCollider3DComponent>(src.GetComponent<CapsuleCollider3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<CapsuleCollider3DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Height" << YAML::Value << c.Height;
				out << YAML::Key << "Friction" << YAML::Value << c.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << c.Restitution;
				out << YAML::Key << "IsTrigger" << YAML::Value << c.IsTrigger;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<CapsuleCollider3DComponent>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Height"]) c.Height = node["Height"].as<float>();
				if (node["Friction"]) c.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) c.Restitution = node["Restitution"].as<float>();
				if (node["IsTrigger"]) c.IsTrigger = node["IsTrigger"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<CapsuleCollider3DComponent>();
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Height);
				out.WriteRaw(c.Friction);
				out.WriteRaw(c.Restitution);
				out.WriteRaw(c.IsTrigger);
			},
			[](BufferStreamReader& in, Entity e) {
				CapsuleCollider3DComponent c;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Height);
				in.ReadRaw(c.Friction);
				in.ReadRaw(c.Restitution);
				in.ReadRaw(c.IsTrigger);
				e.AddOrReplaceComponent<CapsuleCollider3DComponent>(c);
			},
			true
			});

		ComponentRegistry::Register({
			"MeshCollider3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<MeshCollider3DComponent>()) e.AddComponent<MeshCollider3DComponent>(); },
			[](Entity e) { return e.HasComponent<MeshCollider3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (!e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextDisabled("Afegeix un Rigidbody3DComponent per simular.");

				auto& c = e.GetComponent<MeshCollider3DComponent>();

				ImGui::Text("Collider Mesh");
				ImGui::SameLine();

				std::string buttonLabel = e.HasComponent<MeshComponent>()
					? "Use Entity Mesh (Drop .glb/.obj to override)"
					: "Drop .gltf / .glb / .obj Here";
				if (c.MeshHandle != 0)
				{
					auto assetPath = AssetRegistry::GetFilepath(c.MeshHandle);
					buttonLabel = assetPath.empty() ? std::to_string((uint64_t)c.MeshHandle) : assetPath.filename().string();
				}

				ImGui::Button(buttonLabel.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));

				if (ImGui::BeginDragDropTarget())
				{
					if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
					{
						const char* path = (const char*)payload->Data;
						std::filesystem::path relativePath(path);
						std::string ext = relativePath.extension().string();
						std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

						if (ext == ".obj" || ext == ".gltf" || ext == ".glb")
						{
							std::filesystem::path absolutePath = Project::GetAssetFileSystemPath(relativePath);
							UUID uuid = AssetRegistry::GetUUID(absolutePath);
							if (uuid == 0)
							{
								uuid = UUID();
								AssetRegistry::RegisterAsset(uuid, absolutePath);
							}
							c.MeshHandle = uuid;
							c.MeshAsset = ResourceManager::Get<Mesh>(uuid);
						}
					}
					ImGui::EndDragDropTarget();
				}

				if (c.MeshHandle != 0)
				{
					if (ImGui::Button("Use Entity Mesh"))
					{
						c.MeshHandle = 0;
						c.MeshAsset = nullptr;
					}
				}

				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::Checkbox("Convex", &c.Convex);
				if (!c.Convex && e.HasComponent<Rigidbody3DComponent>() &&
					e.GetComponent<Rigidbody3DComponent>().Type != Rigidbody3DComponent::BodyType::Static)
				{
					ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Dynamic/Kinematic usaran ConvexHull automàticament.");
				}
				Ref<Mesh> targetMesh = c.MeshAsset;
				if (!targetMesh && c.MeshHandle != 0)
				{
					targetMesh = ResourceManager::Get<Mesh>(c.MeshHandle);
					c.MeshAsset = targetMesh;
				}
				if (!targetMesh && e.HasComponent<MeshComponent>())
				{
					auto& mc = e.GetComponent<MeshComponent>();
					if (!mc.MeshAsset && mc.MeshHandle != 0)
						mc.MeshAsset = ResourceManager::Get<Mesh>(mc.MeshHandle);
					targetMesh = mc.MeshAsset;
				}

				if (targetMesh && targetMesh->IsLoaded() && !targetMesh->GetSubmeshes().empty())
				{
					const auto& submeshes = targetMesh->GetSubmeshes();
					const auto& materials = targetMesh->GetMaterials();

					auto buildSubmeshLabel = [&](int idx) -> std::string
						{
							if (idx < 0 || idx >= (int)submeshes.size())
								return "All Submeshes (-1)";
							const auto& sub = submeshes[idx];
							std::string label = "[" + std::to_string(idx) + "] " + (sub.Name.empty() ? "Submesh" : sub.Name);
							if (sub.MaterialIndex < materials.size() && materials[sub.MaterialIndex] && !materials[sub.MaterialIndex]->Name.empty())
								label += " (" + materials[sub.MaterialIndex]->Name + ")";
							return label;
						};

					std::string currentLabel = (c.SubmeshIndex == -1)
						? "All Submeshes (-1)"
						: (c.SubmeshIndex < (int)submeshes.size()
							? buildSubmeshLabel(c.SubmeshIndex)
							: ("Invalid Index (" + std::to_string(c.SubmeshIndex) + ")"));

					if (ImGui::BeginCombo("Submesh", currentLabel.c_str()))
					{
						bool allSelected = (c.SubmeshIndex == -1);
						if (ImGui::Selectable("All Submeshes (-1)", allSelected))
							c.SubmeshIndex = -1;
						if (allSelected)
							ImGui::SetItemDefaultFocus();

						for (int i = 0; i < (int)submeshes.size(); ++i)
						{
							bool isSelected = (c.SubmeshIndex == i);
							std::string itemLabel = buildSubmeshLabel(i) + "##submesh_" + std::to_string(i);
							if (ImGui::Selectable(itemLabel.c_str(), isSelected))
								c.SubmeshIndex = i;
							if (isSelected)
								ImGui::SetItemDefaultFocus();
						}
						ImGui::EndCombo();
					}
				}
				else
				{
					ImGui::DragInt("Submesh Index (-1 = All)", &c.SubmeshIndex, 1.0f, -1, 1024);
					if (c.SubmeshIndex < -1) c.SubmeshIndex = -1;
				}
				ImGui::DragFloat("Friction", &c.Friction, 0.01f, 0.0f, 1.0f);
				ImGui::DragFloat("Restitution", &c.Restitution, 0.01f, 0.0f, 1.0f);
				ImGui::Checkbox("Is Trigger", &c.IsTrigger);
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<MeshCollider3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<MeshCollider3DComponent>(src.GetComponent<MeshCollider3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<MeshCollider3DComponent>();
				out << YAML::Key << "MeshHandle" << YAML::Value << (uint64_t)c.MeshHandle;
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Convex" << YAML::Value << c.Convex;
				out << YAML::Key << "SubmeshIndex" << YAML::Value << c.SubmeshIndex;
				out << YAML::Key << "Friction" << YAML::Value << c.Friction;
				out << YAML::Key << "Restitution" << YAML::Value << c.Restitution;
				out << YAML::Key << "IsTrigger" << YAML::Value << c.IsTrigger;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<MeshCollider3DComponent>();
				if (node["MeshHandle"]) c.MeshHandle = node["MeshHandle"].as<uint64_t>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Convex"]) c.Convex = node["Convex"].as<bool>();
				if (node["SubmeshIndex"]) c.SubmeshIndex = node["SubmeshIndex"].as<int>();
				if (node["Friction"]) c.Friction = node["Friction"].as<float>();
				if (node["Restitution"]) c.Restitution = node["Restitution"].as<float>();
				if (node["IsTrigger"]) c.IsTrigger = node["IsTrigger"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<MeshCollider3DComponent>();
				out.WriteRaw((uint64_t)c.MeshHandle);
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Convex);
				out.WriteRaw(c.SubmeshIndex);
				out.WriteRaw(c.Friction);
				out.WriteRaw(c.Restitution);
				out.WriteRaw(c.IsTrigger);
			},
			[](BufferStreamReader& in, Entity e) {
				MeshCollider3DComponent c;
				uint64_t handle = 0;
				in.ReadRaw(handle);
				c.MeshHandle = handle;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Convex);
				in.ReadRaw(c.SubmeshIndex);
				in.ReadRaw(c.Friction);
				in.ReadRaw(c.Restitution);
				in.ReadRaw(c.IsTrigger);
				e.AddOrReplaceComponent<MeshCollider3DComponent>(c);
			},
			true
			});

			ComponentRegistry::Register({
			"CharacterController3DComponent", "Physics 3D",
			[](Entity e) { if (!e.HasComponent<CharacterController3DComponent>()) e.AddComponent<CharacterController3DComponent>(); },
			[](Entity e) { return e.HasComponent<CharacterController3DComponent>(); },
#ifndef R2D_DIST
			[](Entity e) {
				if (e.HasComponent<Rigidbody3DComponent>())
					ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "Substitueix Rigidbody3DComponent + CapsuleCollider3DComponent!");

				auto& c = e.GetComponent<CharacterController3DComponent>();
				ImGui::DragFloat3("Offset", glm::value_ptr(c.Offset), 0.05f);
				ImGui::DragFloat("Radius", &c.Radius, 0.02f, 0.05f, 50.0f);
				ImGui::DragFloat("Height", &c.Height, 0.05f, 0.1f, 100.0f);
				ImGui::DragFloat("Max Slope Angle", &c.MaxSlopeAngle, 0.5f, 0.0f, 89.0f);
				ImGui::DragFloat("Step Up Height", &c.StepUpHeight, 0.02f, 0.0f, 5.0f);
				ImGui::DragFloat("Step Down Height", &c.StepDownHeight, 0.02f, 0.0f, 5.0f);
				ImGui::DragFloat("Gravity Factor", &c.GravityFactor, 0.05f, 0.0f, 10.0f);
				ImGui::DragFloat("Mass", &c.Mass, 1.0f, 1.0f, 10000.0f);
				ImGui::DragFloat("Max Strength", &c.MaxStrength, 5.0f, 0.0f, 10000.0f);
				ImGui::Checkbox("Enable Contact Events", &c.EnableContactEvents);
				ImGui::Checkbox("Enable Sensor Events", &c.EnableSensorEvents);
				DrawCollisionLayers3DUI(c);
				ImGui::TextDisabled("Grounded: %s", c.IsGrounded ? "Yes" : "No");
			},
#else
			nullptr,
#endif
			[](Entity e) { e.RemoveComponent<CharacterController3DComponent>(); },
			[](Entity src, Entity dst) { dst.AddOrReplaceComponent<CharacterController3DComponent>(src.GetComponent<CharacterController3DComponent>()); },
			[](YAML::Emitter& out, Entity e) {
				auto& c = e.GetComponent<CharacterController3DComponent>();
				out << YAML::Key << "Offset" << YAML::Value << YAML::Flow << YAML::BeginSeq << c.Offset.x << c.Offset.y << c.Offset.z << YAML::EndSeq;
				out << YAML::Key << "Radius" << YAML::Value << c.Radius;
				out << YAML::Key << "Height" << YAML::Value << c.Height;
				out << YAML::Key << "MaxSlopeAngle" << YAML::Value << c.MaxSlopeAngle;
				out << YAML::Key << "StepUpHeight" << YAML::Value << c.StepUpHeight;
				out << YAML::Key << "StepDownHeight" << YAML::Value << c.StepDownHeight;
				out << YAML::Key << "GravityFactor" << YAML::Value << c.GravityFactor;
				out << YAML::Key << "Mass" << YAML::Value << c.Mass;
				out << YAML::Key << "MaxStrength" << YAML::Value << c.MaxStrength;
				out << YAML::Key << "CategoryBits" << YAML::Value << c.CategoryBits;
				out << YAML::Key << "MaskBits" << YAML::Value << c.MaskBits;
				out << YAML::Key << "EnableContactEvents" << YAML::Value << c.EnableContactEvents;
				out << YAML::Key << "EnableSensorEvents" << YAML::Value << c.EnableSensorEvents;
			},
			[](YAML::Node& node, Entity e) {
				auto& c = e.AddComponent<CharacterController3DComponent>();
				if (node["Offset"]) c.Offset = { node["Offset"][0].as<float>(), node["Offset"][1].as<float>(), node["Offset"][2].as<float>() };
				if (node["Radius"]) c.Radius = node["Radius"].as<float>();
				if (node["Height"]) c.Height = node["Height"].as<float>();
				if (node["MaxSlopeAngle"]) c.MaxSlopeAngle = node["MaxSlopeAngle"].as<float>();
				if (node["StepUpHeight"]) c.StepUpHeight = node["StepUpHeight"].as<float>();
				if (node["StepDownHeight"]) c.StepDownHeight = node["StepDownHeight"].as<float>();
				if (node["GravityFactor"]) c.GravityFactor = node["GravityFactor"].as<float>();
				if (node["Mass"]) c.Mass = node["Mass"].as<float>();
				if (node["MaxStrength"]) c.MaxStrength = node["MaxStrength"].as<float>();
				if (node["CategoryBits"]) c.CategoryBits = node["CategoryBits"].as<uint32_t>();
				if (node["MaskBits"]) c.MaskBits = node["MaskBits"].as<uint32_t>();
				if (node["EnableContactEvents"]) c.EnableContactEvents = node["EnableContactEvents"].as<bool>();
				if (node["EnableSensorEvents"]) c.EnableSensorEvents = node["EnableSensorEvents"].as<bool>();
			},
			[](BufferStreamWriter& out, Entity e) {
				auto& c = e.GetComponent<CharacterController3DComponent>();
				out.WriteRaw(c.Offset);
				out.WriteRaw(c.Radius);
				out.WriteRaw(c.Height);
				out.WriteRaw(c.MaxSlopeAngle);
				out.WriteRaw(c.StepUpHeight);
				out.WriteRaw(c.StepDownHeight);
				out.WriteRaw(c.GravityFactor);
				out.WriteRaw(c.Mass);
				out.WriteRaw(c.MaxStrength);
				out.WriteRaw(c.CategoryBits);
				out.WriteRaw(c.MaskBits);
				out.WriteRaw(c.EnableContactEvents);
				out.WriteRaw(c.EnableSensorEvents);
			},
			[](BufferStreamReader& in, Entity e) {
				CharacterController3DComponent c;
				in.ReadRaw(c.Offset);
				in.ReadRaw(c.Radius);
				in.ReadRaw(c.Height);
				in.ReadRaw(c.MaxSlopeAngle);
				in.ReadRaw(c.StepUpHeight);
				in.ReadRaw(c.StepDownHeight);
				in.ReadRaw(c.GravityFactor);
				in.ReadRaw(c.Mass);
				in.ReadRaw(c.MaxStrength);
				in.ReadRaw(c.CategoryBits);
				in.ReadRaw(c.MaskBits);
				in.ReadRaw(c.EnableContactEvents);
				in.ReadRaw(c.EnableSensorEvents);
				e.AddOrReplaceComponent<CharacterController3DComponent>(c);
			},
			true
				});
	}

}