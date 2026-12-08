#pragma once
#include "../export.h"
#include "GPURendererSetup.h"
#include "RendererType.h"
#include <memory>
#include <utility>
#include <vector>

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API GPURendererSetupRegistry {
	public:
		GPURendererSetupRegistry() = default;
		GPURendererSetupRegistry(const GPURendererSetupRegistry&) = delete;
		GPURendererSetupRegistry& operator=(const GPURendererSetupRegistry&) = delete;

		template<typename RendererType, typename SetupType, typename... Args>
		void Register(Args&&... args)
		{
			Register(RendererType::StaticTypeId(), std::make_unique<SetupType>(std::forward<Args>(args)...));
		}

		void Register(RendererTypeId typeId, Ptr<GPURendererSetup> setup);
		void Setup(const std::vector<GPURendererEntity>& entities, GPURendererSetupContext& context);
		void Update();
		void Teardown();

	private:
		struct Entry {
			RendererTypeId typeId = 0;
			Ptr<GPURendererSetup> setup;
		};

		std::vector<Entry> m_entries;
	};
}
