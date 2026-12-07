#pragma once
#include "Core/DX12RendererSetup.h"
#include "Rendering/GPUMeshPipeline.h"

namespace LuxonEngine::Rendering::DX12 {
	// Draws the surface instance renderers: one mesh shading pipeline per material, added to the main render pass.
	class DX12SurfaceInstanceRendererSetup : public IDX12RendererSetup
	{
	public:
		virtual void Setup(std::span<DX12RendererEntity> entities, DX12PassSetupContext& context) override;
		virtual void Teardown() override;

	private:
		std::vector<Ptr<GPUMeshPipeline>> m_pipelines;
	};
}
