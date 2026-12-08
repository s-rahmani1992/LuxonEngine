#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPUMeshPipeline.h"

namespace LuxonEngine::Rendering {
	// Draws the spike mesh renderers: one mesh shading pipeline per material, added to the main render pass.
	class LUXON_CORE_API SpikeMeshRendererSetup : public GPURendererSetup
	{
	public:
		SpikeMeshRendererSetup() = default;
		SpikeMeshRendererSetup(const SpikeMeshRendererSetup&) = delete;
		SpikeMeshRendererSetup& operator=(const SpikeMeshRendererSetup&) = delete;

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) override;
		virtual void Teardown() override;

	private:
		std::vector<Ptr<GPUMeshPipeline>> m_pipelines;
	};
}
