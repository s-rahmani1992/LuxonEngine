#pragma once
#include "Core/DX12RendererSetup.h"
#include "Core/DX12Buffer.h"
#include "Rendering/GPURasterizationPipeline.h"
#include "Rendering/GPUComputePipeline.h"

namespace LuxonEngine::Rendering {
	class SplineRenderer;
	class Material;
}

namespace LuxonEngine::Rendering::DX12 {
	// Generates the vertices of the splines with a compute pipeline every frame, and draws them with a rasterization pipeline per material.
	class DX12SplineRendererSetup : public IDX12RendererSetup
	{
	public:
		virtual void Setup(std::span<GPURendererEntity> entities, DX12PassSetupContext& context) override;

		// Copies the curve parameters of the splines that changed into the entity constants of the compute module.
		virtual void Update() override;

		virtual void Teardown() override;

	private:
		struct SplineGPUData {
			ref<SplineRenderer> renderer;
			GameEntity* entity = nullptr;
			Ptr<DX12Buffer> vertexBuffer;
			GPURasterizationPipeline* rasterModule = nullptr;
		};

		DX12GPUResourceManager* m_resourceManager = nullptr;
		std::vector<SplineGPUData> m_splines;
		Ptr<GPUComputePipeline> m_computeModule;
		std::vector<Ptr<GPURasterizationPipeline>> m_pipelines;
	};
}
