#include <thread>
#include <chrono>
#include "R2Dpch.h"
#include "SceneSerializer.h"

#include "Entity.h"
#include "Components/CoreComponents.h"
#include "Components/PhysicsComponents.h"
#include "Components/ComponentRegistry.h"

#include "SceneManager.h"
#include "Runic2D/Project/Project.h"

#include "Runic2D/Assets/ResourceManager.h"
#include "Runic2D/Scripting/ScriptEngine.h"

#include "Runic2D/Renderer/Pipeline/SceneRenderer.h"
#include "Runic2D/Systems/Render/Render2DSystem.h"
#include "Runic2D/Systems/Render/Render3DSystem.h"
#include "Runic2D/Systems/Physics/Physics2DSystem.h"
#include "Runic2D/Systems/Physics/Physics3DSystem.h"
#include "Runic2D/Systems/AI/NavMesh3DSystem.h"

#include <fstream>
#include <yaml-cpp/yaml.h>

#include <unordered_map>

#include "lz4.h"

#define YAML_LOAD(node, key, target) if (node[key]) target = node[key].as<decltype(target)>();

namespace YAML {

	template<>
	struct convert<glm::vec2>
	{
		static Node encode(const glm::vec2& rhs)
		{
			Node node;
			node.push_back(rhs.x);
			node.push_back(rhs.y);
			return node;
		}

		static bool decode(const Node& node, glm::vec2& rhs)
		{
			if (!node.IsSequence() || node.size() != 2)
				return false;

			rhs.x = node[0].as<float>();
			rhs.y = node[1].as<float>();
			return true;
		}
	};

	template<>
	struct convert<glm::vec3> {
		static Node encode(const glm::vec3& rhs) {
			Node node;
			node.push_back(rhs.x);
			node.push_back(rhs.y);
			node.push_back(rhs.z);
			return node;
		}

		static bool decode(const Node& node, glm::vec3& rhs) {
			if (!node.IsSequence() || node.size() != 3)
				return false;
			rhs.x = node[0].as<float>();
			rhs.y = node[1].as<float>();
			rhs.z = node[2].as<float>();
			return true;
		}
	};

	template<>
	struct convert<glm::vec4> {
		static Node encode(const glm::vec4& rhs) {
			Node node;
			node.push_back(rhs.x);
			node.push_back(rhs.y);
			node.push_back(rhs.z);
			node.push_back(rhs.w);
			return node;
		}

		static bool decode(const Node& node, glm::vec4& rhs) {
			if (!node.IsSequence() || node.size() != 4)
				return false;
			rhs.x = node[0].as<float>();
			rhs.y = node[1].as<float>();
			rhs.z = node[2].as<float>();
			rhs.w = node[3].as<float>();
			return true;
		}
	};
} // namespace YAML


namespace Runic2D {

	YAML::Emitter& operator<<(YAML::Emitter& out, const glm::vec2& v)
	{
		out << YAML::Flow;
		out << YAML::BeginSeq << v.x << v.y << YAML::EndSeq;
		return out;
	}

	YAML::Emitter& operator<<(YAML::Emitter& out, const glm::vec3& vec)
	{
		out << YAML::Flow;
		out << YAML::BeginSeq << vec.x << vec.y << vec.z << YAML::EndSeq;
		return out;
	}

	YAML::Emitter& operator<<(YAML::Emitter& out, const glm::vec4& vec)
	{
		out << YAML::Flow;
		out << YAML::BeginSeq << vec.x << vec.y << vec.z << vec.w << YAML::EndSeq;
		return out;
	}

	static std::string RigidBody2DBodyTypeToString(Rigidbody2DComponent::BodyType bodyType)
	{
		switch (bodyType)
		{
		case Rigidbody2DComponent::BodyType::Static:    return "Static";
		case Rigidbody2DComponent::BodyType::Dynamic:   return "Dynamic";
		case Rigidbody2DComponent::BodyType::Kinematic: return "Kinematic";
		}

		R2D_CORE_ASSERT(false, "Unknown body type");
		return {};
	}

	static Rigidbody2DComponent::BodyType RigidBody2DBodyTypeFromString(const std::string& bodyTypeString)
	{
		if (bodyTypeString == "Static")    return Rigidbody2DComponent::BodyType::Static;
		if (bodyTypeString == "Dynamic")   return Rigidbody2DComponent::BodyType::Dynamic;
		if (bodyTypeString == "Kinematic") return Rigidbody2DComponent::BodyType::Kinematic;

		R2D_CORE_ASSERT(false, "Unknown body type");
		return Rigidbody2DComponent::BodyType::Static;
	}

	SceneSerializer::SceneSerializer(const Ref<Scene>& scene)
		: m_Scene(scene)
	{
	}

	static void SerializeEntity(YAML::Emitter& out, Entity entity, Scene* scene)
	{
		out << YAML::BeginMap;
		out << YAML::Key << "EntityID" << YAML::Value << entity.GetUUID();

		if (entity.HasComponent<TagComponent>())
		{
			auto& tagComp = entity.GetComponent<TagComponent>();

			out << YAML::Key << "TagComponent";
			out << YAML::BeginMap;
			out << YAML::Key << "Tag" << YAML::Value << tagComp.Tag;
			out << YAML::Key << "Order" << YAML::Value << tagComp.HierarchyOrder;
			out << YAML::EndMap;
		}

		if(entity.HasComponent<TransformComponent>())
		{
			auto& transform = entity.GetComponent<TransformComponent>();

			out << YAML::Key << "TransformComponent";
			out << YAML::BeginMap;
			out << YAML::Key << "Translation" << YAML::Value << transform.GetTranslation();
			out << YAML::Key << "Rotation" << YAML::Value << transform.GetRotation();
			out << YAML::Key << "Scale" << YAML::Value << transform.GetScale();
			out << YAML::EndMap;
		}

		if (entity.HasComponent<RelationshipComponent>())
		{
			out << YAML::Key << "RelationshipComponent";
			out << YAML::BeginMap;

			auto& rc = entity.GetComponent<RelationshipComponent>();

			UUID parentUUID = 0;
			if (rc.Parent != entt::null)
			{
				Entity parent = { rc.Parent, scene };
				parentUUID = parent.GetUUID();
			}
			out << YAML::Key << "Parent" << YAML::Value << parentUUID;
			out << YAML::EndMap;
		}

		for (const auto& desc : ComponentRegistry::GetAll())
		{
			if (desc.HasOnEntity(entity) && desc.Serialize)
			{
				out << YAML::Key << desc.Name;
				out << YAML::BeginMap;
				desc.Serialize(out, entity); // La DLL sap quines variables escriure!
				out << YAML::EndMap;
			}
		}

		out << YAML::EndMap; // Entity
	}

	static void SerializeEntityBinary(BufferStreamWriter& out, Entity entity, Scene* scene)
	{
		// 1. Guardem el UUID (sempre hi és)
		out.WriteRaw(entity.GetUUID());
		// 2. TagComponent
		bool hasTag = entity.HasComponent<TagComponent>();
		out.WriteRaw(hasTag);
		if (hasTag) {
			out.WriteString(entity.GetComponent<TagComponent>().Tag);
		}
		// 3. TransformComponent
		bool hasTransform = entity.HasComponent<TransformComponent>();
		out.WriteRaw(hasTransform);
		if (hasTransform) {
			auto& transform = entity.GetComponent<TransformComponent>();
			out.WriteRaw(transform.GetTranslation());
			out.WriteRaw(transform.GetRotation());
			out.WriteRaw(transform.GetScale());
		}
		// 4. RelationshipComponent
		bool hasRelationship = entity.HasComponent<RelationshipComponent>();
		out.WriteRaw(hasRelationship);
		if (hasRelationship) {
			auto& rc = entity.GetComponent<RelationshipComponent>();
			UUID parentUUID = 0;
			if (rc.Parent != entt::null) {
				Entity parent = { rc.Parent, scene };
				parentUUID = parent.GetUUID();
			}
			out.WriteRaw(parentUUID);
		}
		// 5. La resta de components via ComponentRegistry
		for (const auto& desc : ComponentRegistry::GetAll())
		{
			if (desc.HasOnEntity(entity) && desc.SerializeBinary)
			{
				// Hashegem el nom per tenir un ID numèric únic i super ràpid
				uint32_t componentHash = (uint32_t)std::hash<std::string>{}(desc.Name);
				out.WriteRaw(componentHash);

				// Cridem al callback binari del registre!
				desc.SerializeBinary(out, entity);
			}
		}
		// Posem un '0' al final per dir-li a la lectura: "S'han acabat els components d'aquesta entitat!"
		out.WriteRaw((uint32_t)0);
	}

	void SceneSerializer::Serialize(const std::string& filepath)
	{
		YAML::Emitter out;
		out << YAML::BeginMap;
		out << YAML::Key << "Scene" << YAML::Value << "Scene Name";
		
		auto renderSys = m_Scene->GetSystem<Render2DSystem>();
		auto sceneRenderer = m_Scene->GetSceneRenderer();
		if (renderSys && sceneRenderer) {
			const auto& pp = sceneRenderer->GetPostProcessSettings();
			out << YAML::Key << "RenderSettings" << YAML::BeginMap;
			out << YAML::Key << "LightingEnabled" << YAML::Value << renderSys->IsLightingEnabled();
			out << YAML::Key << "ShadowsEnabled" << YAML::Value << renderSys->IsShadowsEnabled();
			out << YAML::Key << "BloomEnabled" << YAML::Value << pp.BloomEnabled;
			out << YAML::Key << "BloomIterations" << YAML::Value << pp.BloomIterations;
			out << YAML::Key << "BloomIntensity" << YAML::Value << pp.BloomIntensity;
			out << YAML::Key << "BloomThreshold" << YAML::Value << pp.BloomThreshold;
			out << YAML::Key << "BloomDownsample" << YAML::Value << pp.BloomDownsample;
			out << YAML::Key << "ShadowBlurIterations" << YAML::Value << renderSys->GetShadowBlurIterations();
			out << YAML::Key << "AntiAliasingMode" << YAML::Value << (int)pp.AAMode;
			out << YAML::Key << "AAEdgeThreshold" << YAML::Value << pp.AAEdgeThreshold;
			out << YAML::Key << "AASubpixelBlend" << YAML::Value << pp.AASubpixelBlend;
			out << YAML::Key << "VolumetricEnabled" << YAML::Value << pp.VolumetricEnabled;
			out << YAML::Key << "VolumetricIntensity" << YAML::Value << pp.VolumetricIntensity;
			out << YAML::Key << "VolumetricScattering" << YAML::Value << pp.VolumetricScattering;
			out << YAML::Key << "VolumetricMaxDistance" << YAML::Value << pp.VolumetricMaxDistance;
			out << YAML::Key << "VolumetricSteps" << YAML::Value << pp.VolumetricSteps;
			out << YAML::Key << "SSAOEnabled" << YAML::Value << pp.SSAOEnabled;
			out << YAML::Key << "SSAORadius" << YAML::Value << pp.SSAORadius;
			out << YAML::Key << "SSAOBias" << YAML::Value << pp.SSAOBias;
			out << YAML::Key << "SSAOStrength" << YAML::Value << pp.SSAOStrength;
			out << YAML::Key << "SSAODirectInfluence" << YAML::Value << pp.SSAODirectInfluence;
			out << YAML::Key << "SSAOSamples" << YAML::Value << pp.SSAOSamples;
			out << YAML::Key << "ContactShadowsEnabled" << YAML::Value << pp.ContactShadowsEnabled;
			out << YAML::Key << "ContactShadowLength" << YAML::Value << pp.ContactShadowLength;
			out << YAML::Key << "ContactShadowBias" << YAML::Value << pp.ContactShadowBias;
			out << YAML::Key << "ContactShadowIntensity" << YAML::Value << pp.ContactShadowIntensity;
			out << YAML::Key << "ContactShadowSteps" << YAML::Value << pp.ContactShadowSteps;

			const auto& env = sceneRenderer->GetEnvironmentSettings();
			out << YAML::Key << "Ambient3DColor" << YAML::Value << env.AmbientColor;
			out << YAML::Key << "Ambient3DIntensity" << YAML::Value << env.AmbientIntensity;
			out << YAML::Key << "SkyMode" << YAML::Value << (int)env.SkyMode;
			out << YAML::Key << "SkyZenithColor" << YAML::Value << env.SkyZenithColor;
			out << YAML::Key << "SkyHorizonColor" << YAML::Value << env.SkyHorizonColor;
			out << YAML::Key << "SkyGroundColor" << YAML::Value << env.SkyGroundColor;
			out << YAML::Key << "SkyExposure" << YAML::Value << env.SkyExposure;
			out << YAML::Key << "SkyboxHDRHandle" << YAML::Value << (uint64_t)env.SkyboxHDRHandle;
			out << YAML::Key << "IBLIntensity" << YAML::Value << env.IBLIntensity;

			if (auto render3DSys = m_Scene->GetSystem<Render3DSystem>())
			{
				out << YAML::Key << "SpotShadowMaxDistance" << YAML::Value << render3DSys->GetSpotShadowMaxDistance();
				out << YAML::Key << "SpotShadowFadeStart" << YAML::Value << render3DSys->GetSpotShadowFadeStart();
				out << YAML::Key << "PointShadowMaxDistance" << YAML::Value << render3DSys->GetPointShadowMaxDistance();
				out << YAML::Key << "PointShadowFadeStart" << YAML::Value << render3DSys->GetPointShadowFadeStart();
			}

			if (auto nav3DSys = m_Scene->GetSystem<NavMesh3DSystem>())
			{
				const auto& navCfg = nav3DSys->GetSettings();
				out << YAML::Key << "Nav3DAgentRadius" << YAML::Value << navCfg.AgentRadius;
				out << YAML::Key << "Nav3DAgentHeight" << YAML::Value << navCfg.AgentHeight;
				out << YAML::Key << "Nav3DMaxSlopeDeg" << YAML::Value << navCfg.MaxSlopeDeg;
				out << YAML::Key << "Nav3DMaxClimb" << YAML::Value << navCfg.MaxClimb;
				out << YAML::Key << "Nav3DCellSize" << YAML::Value << navCfg.CellSize;
				out << YAML::Key << "Nav3DCellHeight" << YAML::Value << navCfg.CellHeight;
				out << YAML::Key << "Nav3DAutoBakeOnPlay" << YAML::Value << navCfg.AutoBakeOnPlay;
			}

			out << YAML::EndMap;
		}

		out << YAML::Key << "Entities" << YAML::Value << YAML::BeginSeq;
		
		auto view = m_Scene->m_Registry.view<TagComponent>();

		for (auto it = view.rbegin(); it != view.rend(); ++it) // Iterate in reverse to serialize in creation order
		{
			Entity entity = { *it, m_Scene.get() };
			if (!entity) continue;

			SerializeEntity(out, entity, m_Scene.get());
		}

		out << YAML::EndSeq;
		out << YAML::EndMap;

		std::ofstream fout(filepath);
		fout << out.c_str();

	}

	void SceneSerializer::SerializeBinary(const std::string& filepath)
	{
		BufferStreamWriter out;

		// 1. Escrivim capçalera i versió numèrica del format binari
		static constexpr uint32_t s_CurrentBinaryVersion = 6;
		out.WriteString("R2DBV");
		out.WriteRaw(s_CurrentBinaryVersion);

		auto renderSys = m_Scene->GetSystem<Render2DSystem>();
		auto sceneRenderer = m_Scene->GetSceneRenderer();
		bool hasRenderSettings = (renderSys != nullptr && sceneRenderer != nullptr);
		out.WriteRaw(hasRenderSettings);
		if (hasRenderSettings) {
			const auto& pp = sceneRenderer->GetPostProcessSettings();
			out.WriteRaw(renderSys->IsLightingEnabled());
			out.WriteRaw(renderSys->IsShadowsEnabled());
			out.WriteRaw(pp.BloomEnabled);

			out.WriteRaw(pp.BloomIterations);
			out.WriteRaw(pp.BloomIntensity);
			out.WriteRaw(pp.BloomThreshold);
			out.WriteRaw(renderSys->GetShadowBlurIterations());
			out.WriteRaw(pp.AAMode);
			out.WriteRaw(pp.AAEdgeThreshold);
			out.WriteRaw(pp.AASubpixelBlend);

			const auto& env = sceneRenderer->GetEnvironmentSettings();
			out.WriteRaw(env.AmbientColor);
			out.WriteRaw(env.AmbientIntensity);
			out.WriteRaw(env.SkyMode);
			out.WriteRaw(env.SkyZenithColor);
			out.WriteRaw(env.SkyHorizonColor);
			out.WriteRaw(env.SkyGroundColor);
			out.WriteRaw(env.SkyExposure);
			out.WriteRaw((uint64_t)env.SkyboxHDRHandle);
			out.WriteRaw(env.IBLIntensity);

			auto render3DSys = m_Scene->GetSystem<Render3DSystem>();
			float spotShadowMaxDist = render3DSys ? render3DSys->GetSpotShadowMaxDistance() : 45.0f;
			float spotShadowFadeStart = render3DSys ? render3DSys->GetSpotShadowFadeStart() : 0.75f;
			out.WriteRaw(spotShadowMaxDist);
			out.WriteRaw(spotShadowFadeStart);
			float pointShadowMaxDist = render3DSys ? render3DSys->GetPointShadowMaxDistance() : 45.0f;
			float pointShadowFadeStart = render3DSys ? render3DSys->GetPointShadowFadeStart() : 0.75f;
			out.WriteRaw(pointShadowMaxDist);
			out.WriteRaw(pointShadowFadeStart);
			out.WriteRaw(pp.VolumetricEnabled);
			out.WriteRaw(pp.VolumetricIntensity);
			out.WriteRaw(pp.VolumetricScattering);
			out.WriteRaw(pp.VolumetricMaxDistance);
			out.WriteRaw(pp.VolumetricSteps);
			out.WriteRaw(pp.SSAOEnabled);
			out.WriteRaw(pp.SSAORadius);
			out.WriteRaw(pp.SSAOBias);
			out.WriteRaw(pp.SSAOStrength);
			out.WriteRaw(pp.SSAODirectInfluence);
			out.WriteRaw(pp.SSAOSamples);
			out.WriteRaw(pp.ContactShadowsEnabled);
			out.WriteRaw(pp.ContactShadowLength);
			out.WriteRaw(pp.ContactShadowBias);
			out.WriteRaw(pp.ContactShadowIntensity);
			out.WriteRaw(pp.ContactShadowSteps);

			auto nav3DSys = m_Scene->GetSystem<NavMesh3DSystem>();
			NavMesh3DSettings navCfg = nav3DSys ? nav3DSys->GetSettings() : NavMesh3DSettings{};
			out.WriteRaw(navCfg.AgentRadius);
			out.WriteRaw(navCfg.AgentHeight);
			out.WriteRaw(navCfg.MaxSlopeDeg);
			out.WriteRaw(navCfg.MaxClimb);
			out.WriteRaw(navCfg.CellSize);
			out.WriteRaw(navCfg.CellHeight);
			out.WriteRaw(navCfg.AutoBakeOnPlay);
			out.WriteRaw(pp.BloomDownsample);
		}

		// 2. Escrivim nombre total d'entitats
		auto view = m_Scene->m_Registry.view<entt::entity>();
		uint32_t entityCount = (uint32_t)view.size();
		out.WriteRaw(entityCount);
		// 3. Serialitzem entitat per entitat en memòria cau
		for (auto it = view.rbegin(); it != view.rend(); ++it)
		{
			Entity entity = { *it, m_Scene.get() };
			if (!entity) continue;
			SerializeEntityBinary(out, entity, m_Scene.get());
		}
		// 4. Tenim tota l'escena crua a la RAM, ara comprimim amb LZ4
		Buffer rawBuffer = out.GetBuffer();

		// Calculem l'espai màxim que pot ocupar un cop comprimit
		int maxCompressedSize = LZ4_compressBound((int)rawBuffer.Size);
		Buffer compressedBuffer(maxCompressedSize);
		// Comprimim (la màgia de la velocitat AAA)
		int compressedSize = LZ4_compress_default(
			(const char*)rawBuffer.Data,
			(char*)compressedBuffer.Data,
			(int)rawBuffer.Size,
			maxCompressedSize
		);
		// 5. Ho bolquem al disc dur final!
		std::ofstream fout(filepath, std::ios::binary);
		// Vital: Guardem la mida original que tenia la RAM per saber com de gran ha de ser en descomprimir-ho
		fout.write((char*)&rawBuffer.Size, sizeof(uint32_t));
		// Guardem l'escena comprimida
		fout.write((char*)compressedBuffer.Data, compressedSize);
		fout.close();
		// Neteja
		R2D_CORE_INFO("Escena guardada en Binari! Mida original: {0} bytes -> Comprimida: {1} bytes", rawBuffer.Size, compressedSize);
		rawBuffer.Release();
		compressedBuffer.Release();
	}

	void SceneSerializer::SerializeRuntime(const std::string& filepath)
	{
		R2D_ASSERT(false, "Not Implemented!");
	}

	static void SerializeEntityRecursively(YAML::Emitter& out, Entity entity, Scene* scene)
	{
		if (!entity) return;

		SerializeEntity(out, entity, scene);

		if (entity.HasComponent<RelationshipComponent>())
		{
			auto& rc = entity.GetComponent<RelationshipComponent>();
			entt::entity currentChildHandle = rc.FirstChild;
			while (currentChildHandle != entt::null)
			{
				Entity child = { currentChildHandle, scene };
				SerializeEntityRecursively(out, child, scene);
				currentChildHandle = child.GetComponent<RelationshipComponent>().NextSibling;
			}
		}
	}

	void SceneSerializer::SerializeEntityToPrefab(Entity entity, const std::filesystem::path& filepath)
	{
		YAML::Emitter out;
		out << YAML::BeginMap;
		out << YAML::Key << "Prefab" << YAML::Value << "Runic2D Prefab";
		out << YAML::Key << "Entities" << YAML::Value << YAML::BeginSeq;

		SerializeEntityRecursively(out, entity, entity.GetScene());

		out << YAML::EndSeq;
		out << YAML::EndMap;

		std::ofstream fout(filepath);
		fout << out.c_str();

		R2D_CORE_INFO("Guardat Prefab a: {0}", filepath.string());
	}

	Entity SceneSerializer::DeserializePrefabToScene(const std::filesystem::path& filepath, Scene* scene)
	{
		YAML::Node data;
		try {
			data = YAML::LoadFile(filepath.string());
		}
		catch (YAML::ParserException& e) {
			R2D_CORE_ERROR("Error llegint el Prefab '{0}': {1}", filepath.string(), e.what());
			return {};
		}

		if (!data["Prefab"]) return {};

		auto entities = data["Entities"];
		if (!entities) return {};

		std::unordered_map<UUID, Entity> newEntityMap;
		std::unordered_map<UUID, UUID> oldToNewUUIDs;
		Entity rootEntity;

		std::unordered_map<UUID, UUID> parentMap;

		for (auto entityNode : entities)
		{
			uint64_t oldUUID = entityNode["EntityID"].as<uint64_t>();

			std::string name;
			auto tagComponent = entityNode["TagComponent"];
			if (tagComponent) name = tagComponent["Tag"].as<std::string>();

			// Generem un NOU UUID
			UUID newUUID = UUID();
			Entity deserializedEntity = scene->CreateEntityWithUUID(newUUID, name);

			oldToNewUUIDs[oldUUID] = newUUID;
			newEntityMap[oldUUID] = deserializedEntity;

			if (!rootEntity)
			{
				rootEntity = deserializedEntity; // La primera entitat a la llista sempre es el Root del Prefab
			}

			auto transformComponent = entityNode["TransformComponent"];
			if (transformComponent)
			{
				auto& tc = deserializedEntity.GetComponent<TransformComponent>();
				glm::vec3 tempTranslation;
				glm::vec3 tempRotation;
				glm::vec3 tempScale;

				YAML_LOAD(transformComponent, "Translation", tempTranslation);
				tc.SetTranslation(tempTranslation);
				YAML_LOAD(transformComponent, "Rotation", tempRotation);
				tc.SetRotation(tempRotation);
				YAML_LOAD(transformComponent, "Scale", tempScale);
				tc.SetScale(tempScale);
			}

			auto relationshipComponent = entityNode["RelationshipComponent"];
			if (relationshipComponent)
			{
				UUID oldParentUUID = relationshipComponent["Parent"].as<uint64_t>();

				if (oldParentUUID != 0)
				{
					parentMap[deserializedEntity.GetUUID()] = oldParentUUID;
				}
			}

			for (const auto& desc : ComponentRegistry::GetAll())
			{
				auto componentNode = entityNode[desc.Name];
				if (componentNode && desc.Deserialize)
				{
					desc.Deserialize(componentNode, deserializedEntity);
				}
			}
		}

		// Re-enllaçar pare-fill fent servir el diccionari antic->nou
		for (auto const& [childNewUUID, oldParentUUID] : parentMap)
		{
			if (oldToNewUUIDs.find(oldParentUUID) != oldToNewUUIDs.end())
			{
				UUID newParentUUID = oldToNewUUIDs[oldParentUUID];
				Entity child = scene->GetEntityByUUID(childNewUUID);
				Entity parent = scene->GetEntityByUUID(newParentUUID);

				if (child && parent)
				{
					auto& tc = child.GetComponent<TransformComponent>();
					glm::vec3 oldTranslation = tc.GetTranslation();
					glm::vec3 oldRotation = tc.GetRotation();
					glm::vec3 oldScale = tc.GetScale();

					child.SetParent(parent);

					tc.SetTranslation(oldTranslation);
					tc.SetRotation(oldRotation);
					tc.SetScale(oldScale);
				}
			}
		}

		auto phys2D = scene->GetSystem<Physics2DSystem>();
		auto phys3D = scene->GetSystem<Physics3DSystem>();
		bool init2D = phys2D && phys2D->HasActiveWorld();
		bool init3D = phys3D && phys3D->HasActiveWorld();

		if (init2D || init3D)
		{
			for (auto& [oldUUID, entity] : newEntityMap)
			{
				if (init2D && entity.HasComponent<Rigidbody2DComponent>())
					phys2D->InstantiatePhysics(entity, scene);
				if (init3D && (entity.HasComponent<Rigidbody3DComponent>() || entity.HasComponent<CharacterController3DComponent>()))
					phys3D->InstantiatePhysics(entity, scene);
			}
		}

		return rootEntity;
	}

	bool SceneSerializer::Deserialize(const std::string& filepath)
	{
		if (!std::filesystem::exists(filepath))
		{
			R2D_CORE_ERROR("No s'ha pogut carregar l'escena: El fitxer no existeix ({0})", filepath);
			return false;
		}

		YAML::Node data = YAML::LoadFile(filepath);
		if (!data["Scene"])
			return false;

		std::string sceneName = data["Scene"].as<std::string>();
		R2D_CORE_TRACE("Deserializing scene '{0}'", sceneName);

		auto renderSettings = data["RenderSettings"];
		if (renderSettings) {
			auto renderSys = m_Scene->GetSystem<Render2DSystem>();
			if (renderSys) {
				if (renderSettings["LightingEnabled"]) renderSys->SetLightingEnabled(renderSettings["LightingEnabled"].as<bool>());
				if (renderSettings["ShadowsEnabled"]) renderSys->SetShadowsEnabled(renderSettings["ShadowsEnabled"].as<bool>());
				if (renderSettings["ShadowBlurIterations"]) renderSys->SetShadowBlurIterations(renderSettings["ShadowBlurIterations"].as<int>());
			}
			if (auto render3DSys = m_Scene->GetSystem<Render3DSystem>()) {
				if (renderSettings["SpotShadowMaxDistance"]) render3DSys->SetSpotShadowMaxDistance(renderSettings["SpotShadowMaxDistance"].as<float>());
				if (renderSettings["SpotShadowFadeStart"]) render3DSys->SetSpotShadowFadeStart(renderSettings["SpotShadowFadeStart"].as<float>());
				if (renderSettings["PointShadowMaxDistance"]) render3DSys->SetPointShadowMaxDistance(renderSettings["PointShadowMaxDistance"].as<float>());
				if (renderSettings["PointShadowFadeStart"]) render3DSys->SetPointShadowFadeStart(renderSettings["PointShadowFadeStart"].as<float>());
			}

			auto sceneRenderer = m_Scene->GetSceneRenderer();
			if (sceneRenderer) {
				auto& pp = sceneRenderer->GetPostProcessSettings();
				if (renderSettings["BloomEnabled"]) pp.BloomEnabled = renderSettings["BloomEnabled"].as<bool>();
				if (renderSettings["BloomIterations"]) pp.BloomIterations = renderSettings["BloomIterations"].as<int>();
				if (renderSettings["BloomIntensity"]) pp.BloomIntensity = renderSettings["BloomIntensity"].as<float>();
				if (renderSettings["BloomThreshold"]) pp.BloomThreshold = renderSettings["BloomThreshold"].as<float>();
				if (renderSettings["BloomDownsample"]) pp.BloomDownsample = renderSettings["BloomDownsample"].as<int>();
				if (renderSettings["AntiAliasingMode"]) pp.AAMode = (AntiAliasingMode)renderSettings["AntiAliasingMode"].as<int>();
				if (renderSettings["AAEdgeThreshold"]) pp.AAEdgeThreshold = renderSettings["AAEdgeThreshold"].as<float>();
				if (renderSettings["AASubpixelBlend"]) pp.AASubpixelBlend = renderSettings["AASubpixelBlend"].as<float>();
				if (renderSettings["VolumetricEnabled"]) pp.VolumetricEnabled = renderSettings["VolumetricEnabled"].as<bool>();
				if (renderSettings["VolumetricIntensity"]) pp.VolumetricIntensity = renderSettings["VolumetricIntensity"].as<float>();
				if (renderSettings["VolumetricScattering"]) pp.VolumetricScattering = renderSettings["VolumetricScattering"].as<float>();
				if (renderSettings["VolumetricMaxDistance"]) pp.VolumetricMaxDistance = renderSettings["VolumetricMaxDistance"].as<float>();
				if (renderSettings["VolumetricSteps"]) pp.VolumetricSteps = renderSettings["VolumetricSteps"].as<int>();
				if (renderSettings["SSAOEnabled"]) pp.SSAOEnabled = renderSettings["SSAOEnabled"].as<bool>();
				if (renderSettings["SSAORadius"]) pp.SSAORadius = renderSettings["SSAORadius"].as<float>();
				if (renderSettings["SSAOBias"]) pp.SSAOBias = renderSettings["SSAOBias"].as<float>();
				if (renderSettings["SSAOStrength"]) pp.SSAOStrength = renderSettings["SSAOStrength"].as<float>();
				if (renderSettings["SSAODirectInfluence"]) pp.SSAODirectInfluence = renderSettings["SSAODirectInfluence"].as<float>();
				if (renderSettings["SSAOSamples"]) pp.SSAOSamples = renderSettings["SSAOSamples"].as<int>();
				if (renderSettings["ContactShadowsEnabled"]) pp.ContactShadowsEnabled = renderSettings["ContactShadowsEnabled"].as<bool>();
				if (renderSettings["ContactShadowLength"]) pp.ContactShadowLength = renderSettings["ContactShadowLength"].as<float>();
				if (renderSettings["ContactShadowBias"]) pp.ContactShadowBias = renderSettings["ContactShadowBias"].as<float>();
				if (renderSettings["ContactShadowIntensity"]) pp.ContactShadowIntensity = renderSettings["ContactShadowIntensity"].as<float>();
				if (renderSettings["ContactShadowSteps"]) pp.ContactShadowSteps = renderSettings["ContactShadowSteps"].as<int>();

				if (auto nav3DSys = m_Scene->GetSystem<NavMesh3DSystem>())
				{
					auto& navCfg = nav3DSys->GetSettings();
					if (renderSettings["Nav3DAgentRadius"]) navCfg.AgentRadius = renderSettings["Nav3DAgentRadius"].as<float>();
					if (renderSettings["Nav3DAgentHeight"]) navCfg.AgentHeight = renderSettings["Nav3DAgentHeight"].as<float>();
					if (renderSettings["Nav3DMaxSlopeDeg"]) navCfg.MaxSlopeDeg = renderSettings["Nav3DMaxSlopeDeg"].as<float>();
					if (renderSettings["Nav3DMaxClimb"]) navCfg.MaxClimb = renderSettings["Nav3DMaxClimb"].as<float>();
					if (renderSettings["Nav3DCellSize"]) navCfg.CellSize = renderSettings["Nav3DCellSize"].as<float>();
					if (renderSettings["Nav3DCellHeight"]) navCfg.CellHeight = renderSettings["Nav3DCellHeight"].as<float>();
					if (renderSettings["Nav3DAutoBakeOnPlay"]) navCfg.AutoBakeOnPlay = renderSettings["Nav3DAutoBakeOnPlay"].as<bool>();
				}

				auto& env = sceneRenderer->GetEnvironmentSettings();
				if (renderSettings["Ambient3DColor"]) env.AmbientColor = renderSettings["Ambient3DColor"].as<glm::vec3>();
				if (renderSettings["Ambient3DIntensity"]) env.AmbientIntensity = renderSettings["Ambient3DIntensity"].as<float>();
				if (renderSettings["SkyMode"]) env.SkyMode = (SkyboxMode)renderSettings["SkyMode"].as<int>();
				if (renderSettings["SkyZenithColor"]) env.SkyZenithColor = renderSettings["SkyZenithColor"].as<glm::vec3>();
				if (renderSettings["SkyHorizonColor"]) env.SkyHorizonColor = renderSettings["SkyHorizonColor"].as<glm::vec3>();
				if (renderSettings["SkyGroundColor"]) env.SkyGroundColor = renderSettings["SkyGroundColor"].as<glm::vec3>();
				if (renderSettings["SkyExposure"]) env.SkyExposure = renderSettings["SkyExposure"].as<float>();
				if (renderSettings["SkyboxHDRHandle"])
				{
					uint64_t uuid = renderSettings["SkyboxHDRHandle"].as<uint64_t>();
					env.SkyboxHDRHandle = uuid;
					if (uuid != 0)
					{
						auto path = AssetRegistry::GetFilepath(uuid);
						std::filesystem::path resolved = Project::GetActive() ? Project::GetAssetFileSystemPath(path) : path;
						if (!path.empty() && std::filesystem::exists(resolved))
							env.SkyboxHDRTexture = Texture2D::CreateHDR(resolved.string());
					}
				}
				if (renderSettings["IBLIntensity"]) env.IBLIntensity = renderSettings["IBLIntensity"].as<float>();
			}
		}

		auto entities = data["Entities"];

		std::unordered_map<UUID, UUID> parentMap;

		if(entities)
		{
			size_t entityCount = entities.size();
			size_t currentEntity = 0;

			for (auto entityNode : entities)
			{
				SceneManager::SetLoadingProgress((float)currentEntity / (float)entityCount);
				currentEntity++;
				

				uint64_t uuid = entityNode["EntityID"].as<uint64_t>();
				std::string name;
				auto tagComponent = entityNode["TagComponent"];
				if (tagComponent)
					name = tagComponent["Tag"].as<std::string>();
				R2D_CORE_TRACE("Deserialized entity with ID = {0}, name = {1}", uuid, name);

				Entity deserializedEntity = m_Scene->CreateEntityWithUUID(uuid, name);
				if (tagComponent && tagComponent["Order"])
				{
					int order = tagComponent["Order"].as<int>();
					deserializedEntity.GetComponent<TagComponent>().HierarchyOrder = order;
					m_Scene->SyncHierarchyOrderCounter(order);
				}

				auto transformComponent = entityNode["TransformComponent"];
				if (transformComponent)
				{
					auto& tc = deserializedEntity.GetComponent<TransformComponent>();
					glm::vec3 tempTranslation;
					glm::vec3 tempRotation;
					glm::vec3 tempScale;
					
					YAML_LOAD(transformComponent, "Translation", tempTranslation);
					tc.SetTranslation(tempTranslation);
					YAML_LOAD(transformComponent, "Rotation", tempRotation);
					tc.SetRotation(tempRotation);
					YAML_LOAD(transformComponent, "Scale", tempScale);
					tc.SetScale(tempScale);
				}

				auto relationshipComponent = entityNode["RelationshipComponent"];
				if (relationshipComponent)
				{
					UUID parentUUID = relationshipComponent["Parent"].as<uint64_t>();

					if (parentUUID != 0)
					{
						parentMap[deserializedEntity.GetUUID()] = parentUUID;
					}
				}

				for (const auto& desc : ComponentRegistry::GetAll())
				{
					auto componentNode = entityNode[desc.Name];
					if (componentNode && desc.Deserialize)
					{
						desc.Deserialize(componentNode, deserializedEntity);
					}
				}

			}
		}

		for (auto const& [childUUID, parentUUID] : parentMap)
		{
			Entity child = m_Scene->GetEntityByUUID(childUUID);
			Entity parent = m_Scene->GetEntityByUUID(parentUUID);

			if (child && parent)
			{
				auto& tc = child.GetComponent<TransformComponent>();
				glm::vec3 oldTranslation = tc.GetTranslation();
				glm::vec3 oldRotation = tc.GetRotation();
				glm::vec3 oldScale = tc.GetScale();

				child.SetParent(parent);

				tc.SetTranslation(oldTranslation);
				tc.SetRotation(oldRotation);
				tc.SetScale(oldScale);
			}
		}

		SceneManager::SetLoadingProgress(1.0f);
		return true;
	}

	bool SceneSerializer::DeserializeBinary(const std::string& filepath)
	{
		std::ifstream stream(filepath, std::ios::binary);
		if (!stream)
		{
			R2D_CORE_ERROR("No s'ha pogut obrir l'arxiu binari: {0}", filepath);
			return false;
		}

		// 1. Llegim la mida original de RAM que ocupava!
		uint32_t uncompressedSize;
		stream.read((char*)&uncompressedSize, sizeof(uint32_t));

		// 2. Llegim les dades LZ4 comprimides
		stream.seekg(0, std::ios::end);
		std::streamsize compressedSize = stream.tellg() - (std::streamsize)sizeof(uint32_t);
		stream.seekg(sizeof(uint32_t), std::ios::beg);

		Buffer compressedBuffer((uint32_t)compressedSize);
		stream.read((char*)compressedBuffer.Data, compressedSize);
		stream.close();

		// 3. Descomprimim (velocitat de la llum)
		Buffer rawBuffer(uncompressedSize);
		int decompressedSize = LZ4_decompress_safe(
			(const char*)compressedBuffer.Data,
			(char*)rawBuffer.Data,
			(int)compressedSize,
			(int)uncompressedSize
		);

		if (decompressedSize < 0)
		{
			R2D_CORE_ERROR("Error descomprimint l'escena binària!");
			compressedBuffer.Release();
			rawBuffer.Release();
			return false;
		}

		BufferStreamReader in(rawBuffer);

		// 4. Verifiquem Header (Magic Number) i versió numèrica
		std::string header;
		in.ReadString(header);
		if (header != "R2DBV")
		{
			R2D_CORE_WARN("SceneSerializer: capçalera binària antiga o invàlida ('{0}'). Es farà fallback a YAML.", header);
			compressedBuffer.Release();
			rawBuffer.Release();
			return false;
		}

		uint32_t binaryVersion = 0;
		in.ReadRaw(binaryVersion);
		static constexpr uint32_t s_CurrentBinaryVersion = 6;
		if (binaryVersion == 0 || binaryVersion > s_CurrentBinaryVersion)
		{
			R2D_CORE_WARN("SceneSerializer: versió binària no suportada ({0}). Es farà fallback a YAML.", binaryVersion);
			compressedBuffer.Release();
			rawBuffer.Release();
			return false;
		}

		bool hasRenderSettings;
		in.ReadRaw(hasRenderSettings);
		if (hasRenderSettings) {
			bool lighting, shadows, bloom;
			in.ReadRaw(lighting);
			in.ReadRaw(shadows);
			in.ReadRaw(bloom);

			int bIters; float bIntens; float bThresh; int sIters;
			in.ReadRaw(bIters);
			in.ReadRaw(bIntens);
			in.ReadRaw(bThresh);
			in.ReadRaw(sIters);

			AntiAliasingMode aaMode = AntiAliasingMode::None;
			float aaEdgeThreshold = 0.08f;
			float aaSubpixelBlend = 0.75f;
			in.ReadRaw(aaMode);
			in.ReadRaw(aaEdgeThreshold);
			in.ReadRaw(aaSubpixelBlend);

			glm::vec3 ambient3DColor = { 0.15f, 0.17f, 0.22f };
			float ambient3DIntensity = 1.0f;
			in.ReadRaw(ambient3DColor);
			in.ReadRaw(ambient3DIntensity);

			SkyboxMode skyMode = SkyboxMode::None;
			glm::vec3 skyZenith = { 0.12f, 0.34f, 0.72f };
			glm::vec3 skyHorizon = { 0.55f, 0.72f, 0.90f };
			glm::vec3 skyGround = { 0.18f, 0.16f, 0.14f };
			float skyExposure = 1.0f;
			uint64_t skyHDRHandle = 0;
			float iblIntensity = 1.0f;
			in.ReadRaw(skyMode);
			in.ReadRaw(skyZenith);
			in.ReadRaw(skyHorizon);
			in.ReadRaw(skyGround);
			in.ReadRaw(skyExposure);
			in.ReadRaw(skyHDRHandle);
			in.ReadRaw(iblIntensity);

			float spotShadowMaxDist = 45.0f;
			float spotShadowFadeStart = 0.75f;
			float pointShadowMaxDist = 45.0f;
			float pointShadowFadeStart = 0.75f;
			in.ReadRaw(spotShadowMaxDist);
			in.ReadRaw(spotShadowFadeStart);
			in.ReadRaw(pointShadowMaxDist);
			in.ReadRaw(pointShadowFadeStart);

			bool volumetricEnabled = false;
			float volumetricIntensity = 0.35f;
			float volumetricScattering = 0.65f;
			float volumetricMaxDistance = 40.0f;
			int volumetricSteps = 20;
			if (binaryVersion >= 2) {
				in.ReadRaw(volumetricEnabled);
				in.ReadRaw(volumetricIntensity);
				in.ReadRaw(volumetricScattering);
				in.ReadRaw(volumetricMaxDistance);
				in.ReadRaw(volumetricSteps);
			}

			bool ssaoEnabled = false;
			float ssaoRadius = 0.55f;
			float ssaoBias = 0.025f;
			float ssaoStrength = 1.2f;
			float ssaoDirectInfluence = 0.35f;
			int ssaoSamples = 16;
			if (binaryVersion >= 3) {
				in.ReadRaw(ssaoEnabled);
				in.ReadRaw(ssaoRadius);
				in.ReadRaw(ssaoBias);
				in.ReadRaw(ssaoStrength);
				in.ReadRaw(ssaoDirectInfluence);
				in.ReadRaw(ssaoSamples);
			}

			bool contactShadowsEnabled = false;
			float contactShadowLength = 0.35f;
			float contactShadowBias = 0.08f;
			float contactShadowIntensity = 0.85f;
			int contactShadowSteps = 10;
			if (binaryVersion >= 4) {
				in.ReadRaw(contactShadowsEnabled);
				in.ReadRaw(contactShadowLength);
				in.ReadRaw(contactShadowBias);
				in.ReadRaw(contactShadowIntensity);
				in.ReadRaw(contactShadowSteps);
			}

			NavMesh3DSettings navCfg;
			if (binaryVersion >= 5) {
				in.ReadRaw(navCfg.AgentRadius);
				in.ReadRaw(navCfg.AgentHeight);
				in.ReadRaw(navCfg.MaxSlopeDeg);
				in.ReadRaw(navCfg.MaxClimb);
				in.ReadRaw(navCfg.CellSize);
				in.ReadRaw(navCfg.CellHeight);
				in.ReadRaw(navCfg.AutoBakeOnPlay);
			}

			int bloomDownsample = 2;
			if (binaryVersion >= 6) {
				in.ReadRaw(bloomDownsample);
			}

			auto renderSys = m_Scene->GetSystem<Render2DSystem>();
			if (renderSys) {
				renderSys->SetLightingEnabled(lighting);
				renderSys->SetShadowsEnabled(shadows);
				renderSys->SetShadowBlurIterations(sIters);
			}

			if (auto render3DSys = m_Scene->GetSystem<Render3DSystem>()) {
				render3DSys->SetSpotShadowMaxDistance(spotShadowMaxDist);
				render3DSys->SetSpotShadowFadeStart(spotShadowFadeStart);
				render3DSys->SetPointShadowMaxDistance(pointShadowMaxDist);
				render3DSys->SetPointShadowFadeStart(pointShadowFadeStart);
			}

			if (auto nav3DSys = m_Scene->GetSystem<NavMesh3DSystem>()) {
				nav3DSys->GetSettings() = navCfg;
			}

			auto sceneRenderer = m_Scene->GetSceneRenderer();
			if (sceneRenderer) {
				auto& pp = sceneRenderer->GetPostProcessSettings();
				pp.BloomEnabled = bloom;
				pp.BloomIterations = bIters;
				pp.BloomIntensity = bIntens;
				pp.BloomThreshold = bThresh;
				pp.BloomDownsample = (bloomDownsample == 1 || bloomDownsample == 2 || bloomDownsample == 4) ? bloomDownsample : 2;
				pp.AAMode = aaMode;
				pp.AAEdgeThreshold = aaEdgeThreshold;
				pp.AASubpixelBlend = aaSubpixelBlend;
				pp.VolumetricEnabled = volumetricEnabled;
				pp.VolumetricIntensity = volumetricIntensity;
				pp.VolumetricScattering = volumetricScattering;
				pp.VolumetricMaxDistance = volumetricMaxDistance;
				pp.VolumetricSteps = volumetricSteps;
				pp.SSAOEnabled = ssaoEnabled;
				pp.SSAORadius = ssaoRadius;
				pp.SSAOBias = ssaoBias;
				pp.SSAOStrength = ssaoStrength;
				pp.SSAODirectInfluence = ssaoDirectInfluence;
				pp.SSAOSamples = ssaoSamples;
				pp.ContactShadowsEnabled = contactShadowsEnabled;
				pp.ContactShadowLength = contactShadowLength;
				pp.ContactShadowBias = contactShadowBias;
				pp.ContactShadowIntensity = contactShadowIntensity;
				pp.ContactShadowSteps = contactShadowSteps;

				auto& env = sceneRenderer->GetEnvironmentSettings();
				env.AmbientColor = ambient3DColor;
				env.AmbientIntensity = ambient3DIntensity;
				env.SkyMode = skyMode;
				env.SkyZenithColor = skyZenith;
				env.SkyHorizonColor = skyHorizon;
				env.SkyGroundColor = skyGround;
				env.SkyExposure = skyExposure;
				env.SkyboxHDRHandle = skyHDRHandle;
				env.IBLIntensity = iblIntensity;
				if (skyHDRHandle != 0)
				{
					auto path = AssetRegistry::GetFilepath(skyHDRHandle);
					std::filesystem::path resolved = Project::GetActive() ? Project::GetAssetFileSystemPath(path) : path;
					if (!path.empty() && std::filesystem::exists(resolved))
						env.SkyboxHDRTexture = Texture2D::CreateHDR(resolved.string());
				}
			}
		}

		// 5. Creem les entitats
		uint32_t entityCount;
		in.ReadRaw(entityCount);

		std::unordered_map<UUID, UUID> parentMap;

		for (uint32_t i = 0; i < entityCount; i++)
		{
			UUID uuid;
			in.ReadRaw(uuid);

			std::string name = "Entity";
			bool hasTag;
			in.ReadRaw(hasTag);
			if (hasTag) {
				in.ReadString(name);
			}

			// CREEM L'ENTITAT VUIDA AMB EL SEU ID
			Entity deserializedEntity = m_Scene->CreateEntityWithUUID(uuid, name);

			bool hasTransform;
			in.ReadRaw(hasTransform);
			if (hasTransform) {
				auto& tc = deserializedEntity.GetComponent<TransformComponent>();
				glm::vec3 translation, rotation, scale;
				in.ReadRaw(translation);
				in.ReadRaw(rotation);
				in.ReadRaw(scale);
				tc.SetTranslation(translation);
				tc.SetRotation(rotation);
				tc.SetScale(scale);
			}

			bool hasRelationship;
			in.ReadRaw(hasRelationship);
			if (hasRelationship) {
				UUID parentUUID;
				in.ReadRaw(parentUUID);
				if (parentUUID != 0) {
					parentMap[uuid] = parentUUID;
				}
			}

			// AQUI LLEGIM LA RESTA DE COMPONENTS QUE VAS CONFIGURAR!
			while (true)
			{
				uint32_t componentHash;
				in.ReadRaw(componentHash);

				if (componentHash == 0) // El nostre 0 indicava final d'entitat!
					break;

				bool found = false;
				for (const auto& desc : ComponentRegistry::GetAll())
				{
					if ((uint32_t)std::hash<std::string>{}(desc.Name) == componentHash)
					{
						if (desc.DeserializeBinary)
							desc.DeserializeBinary(in, deserializedEntity);
						found = true;
						break;
					}
				}

				R2D_CORE_ASSERT(found, "Corrupció: Component desconegut a l'arxiu binari!");
				if (!found)
				{
					R2D_CORE_ERROR("SceneSerializer: Component desconegut (hash: {0}) a '{1}'. S'avorta la càrrega binària.", componentHash, filepath);
					m_Scene->GetEntityRegistry().clear();
					compressedBuffer.Release();
					rawBuffer.Release();
					return false;
				}
			}
		}

		// 6. Restaurem l'arbre de Relacions (Pares i Fills)
		for (auto const& [childUUID, parentUUID] : parentMap)
		{
			Entity child = m_Scene->GetEntityByUUID(childUUID);
			Entity parent = m_Scene->GetEntityByUUID(parentUUID);

			if (child && parent)
			{
				auto& tc = child.GetComponent<TransformComponent>();
				glm::vec3 oldTrans = tc.GetTranslation();
				glm::vec3 oldRot = tc.GetRotation();
				glm::vec3 oldScale = tc.GetScale();

				child.SetParent(parent);

				tc.SetTranslation(oldTrans);
				tc.SetRotation(oldRot);
				tc.SetScale(oldScale);
			}
		}

		// Neteja final
		compressedBuffer.Release();
		rawBuffer.Release();

		R2D_CORE_INFO("Escena BINÀRIA deserialitzada correctament! ({0} entitats)", entityCount);
		return true;
	}

	bool SceneSerializer::DeserializeRuntime(const std::string& filepath)
	{
		R2D_ASSERT(false, "Not Implemented!");
		return false;
	}
} // namespace Runic2D
