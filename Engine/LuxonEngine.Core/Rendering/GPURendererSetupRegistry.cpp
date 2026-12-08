#include "GPURendererSetupRegistry.h"
#include "Renderer.h"

namespace LuxonEngine::Rendering {
	void GPURendererSetupRegistry::Register(RendererTypeId typeId, Ptr<GPURendererSetup> setup)
	{
		if (setup == nullptr)
			return;

		for (auto& entry : m_entries) {
			if (entry.typeId == typeId) {
				entry.setup = std::move(setup);
				return;
			}
		}

		m_entries.push_back(Entry{ typeId, std::move(setup) });
	}

	void GPURendererSetupRegistry::Setup(const std::vector<GPURendererEntity>& entities, GPURendererSetupContext& context)
	{
		std::vector<GPURendererEntity> group;

		for (auto& entry : m_entries) {
			group.clear();

			for (auto& rendererEntity : entities) {
				if (rendererEntity.renderer != nullptr && rendererEntity.renderer->GetTypeId() == entry.typeId)
					group.push_back(rendererEntity);
			}

			if (group.empty() == false)
				entry.setup->Setup(group, context);
		}
	}

	void GPURendererSetupRegistry::Update()
	{
		for (auto& entry : m_entries)
			entry.setup->Update();
	}

	void GPURendererSetupRegistry::Teardown()
	{
		for (auto it = m_entries.rbegin(); it != m_entries.rend(); ++it)
			it->setup->Teardown();
	}
}
