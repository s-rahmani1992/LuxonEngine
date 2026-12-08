#pragma once
#include "../../export.h"
#include "../GPURendererSetup.h"
#include "../GPURasterizationPipeline.h"
#include "../GPUComputePipeline.h"

namespace LuxonEngine::Rendering {
	class SplineRenderer;
	class Material;
}

namespace LuxonEngine::Rendering {
	// Generates the vertices of the splines with a compute pipeline every frame, and draws them with a rasterization pipeline per material.
	class LUXON_CORE_API SplineRendererSetup : public GPURendererSetup
	{
	public:
		SplineRendererSetup() = default;
		SplineRendererSetup(const SplineRendererSetup&) = delete;
		SplineRendererSetup& operator=(const SplineRendererSetup&) = delete;

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) override;

		// Copies the curve parameters of the splines that changed into the entity constants of the compute module.
		virtual void Update() override;

		virtual void Teardown() override;

	private:
		struct SplineGPUData {
			ref<SplineRenderer> renderer;
			GameEntity* entity = nullptr;
			Ptr<GPUBuffer> vertexBuffer;
			GPURasterizationPipeline* rasterModule = nullptr;
		};

		GPUResourceFactory* m_resourceFactory = nullptr;
		std::vector<SplineGPUData> m_splines;
		Ptr<GPUComputePipeline> m_computeModule;
		std::vector<Ptr<GPURasterizationPipeline>> m_pipelines;
	};
}
