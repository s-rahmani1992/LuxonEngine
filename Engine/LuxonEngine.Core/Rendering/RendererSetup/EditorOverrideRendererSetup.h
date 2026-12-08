#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPURasterizationPipeline.h"

namespace LuxonEngine::Rendering {
	class Material;
}

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API EditorOverrideRendererSetup : public GPURendererSetup
	{
	public:
		EditorOverrideRendererSetup() = default;
		EditorOverrideRendererSetup(const EditorOverrideRendererSetup&) = delete;
		EditorOverrideRendererSetup& operator=(const EditorOverrideRendererSetup&) = delete;

		void SetOverrideMaterial(Material* material) { m_overrideMaterial = material; }

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) override;
		virtual void Teardown() override;

	private:
		Material* m_overrideMaterial = nullptr;
		Ptr<GPURasterizationPipeline> m_pipeline;
	};
}
