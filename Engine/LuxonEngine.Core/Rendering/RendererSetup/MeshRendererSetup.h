#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPURasterizationPipeline.h"

namespace LuxonEngine::Rendering {
	// Draws the mesh renderers: one rasterization pipeline per material, added to the main render pass.
	class LUXON_CORE_API MeshRendererSetup : public GPURendererSetup
	{
	public:
		MeshRendererSetup() = default;
		MeshRendererSetup(const MeshRendererSetup&) = delete;
		MeshRendererSetup& operator=(const MeshRendererSetup&) = delete;

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) override;
		virtual void Teardown() override;

	private:
		std::vector<Ptr<GPURasterizationPipeline>> m_pipelines;
	};
}
