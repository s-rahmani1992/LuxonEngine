#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPUMeshPipeline.h"

namespace LuxonEngine::Rendering {
	// Draws the surface instance renderers: one mesh shading pipeline per material, added to the main render pass.
	class LUXON_CORE_API SurfaceInstanceRendererSetup : public GPURendererSetup
	{
	public:
		SurfaceInstanceRendererSetup() = default;
		SurfaceInstanceRendererSetup(const SurfaceInstanceRendererSetup&) = delete;
		SurfaceInstanceRendererSetup& operator=(const SurfaceInstanceRendererSetup&) = delete;

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) override;
		virtual void Teardown() override;

	private:
		std::vector<Ptr<GPUMeshPipeline>> m_pipelines;
	};
}
