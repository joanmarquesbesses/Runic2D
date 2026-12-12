#include "R2Dpch.h"
#include "ComponentRegistry.h"
#include "Registry/ComponentRegistryInternal.h"

namespace Runic2D {

	std::vector<ComponentDescriptor> ComponentRegistry::s_Descriptors;

	void ComponentRegistry::Register(ComponentDescriptor&& descriptor)
	{
		auto it = std::find_if(s_Descriptors.begin(), s_Descriptors.end(),
			[&descriptor](const ComponentDescriptor& d) { return d.Name == descriptor.Name; });

		if (it != s_Descriptors.end())
		{
			R2D_CORE_WARN("ComponentRegistry: '{}' ja registrat, sobreescrivint.", descriptor.Name);
			*it = std::move(descriptor);
			return;
		}

		s_Descriptors.push_back(std::move(descriptor));
		R2D_CORE_TRACE("ComponentRegistry: Component registrat '{0}' [{1}]", s_Descriptors.back().Name, s_Descriptors.back().Category);
	}

	void ComponentRegistry::Clear()
	{
		s_Descriptors.erase(std::remove_if(s_Descriptors.begin(), s_Descriptors.end(),
			[](const ComponentDescriptor& desc) { return !desc.IsEngineComponent; }), s_Descriptors.end());
		R2D_CORE_TRACE("ComponentRegistry: S'han netejat els components registrats del joc.");
	}

	const std::vector<ComponentDescriptor>& ComponentRegistry::GetAll()
	{
		return s_Descriptors;
	}

	std::vector<const ComponentDescriptor*> ComponentRegistry::GetPresentOn(Entity entity)
	{
		std::vector<const ComponentDescriptor*> presentComponents;
		for (const auto& desc : s_Descriptors)
		{
			if (desc.HasOnEntity(entity))
				presentComponents.push_back(&desc);
		}
		return presentComponents;
	}

	void ComponentRegistry::InitEngineComponents()
	{
		RegisterCoreComponents();
		RegisterPhysicsComponents();
		RegisterMotionComponents();
		RegisterRender2DComponents();
		RegisterRender3DComponents();
		RegisterGameplayComponents();
	}

}