#pragma once
#include "DX12Pass.h"
#include "Rendering/GPUComputePass.h"
#include <vector>

namespace LuxonEngine::Rendering::DX12 {
	namespace Compute {
		class DX12ComputePipelineModule;
	}

	namespace RayTracing {
		class DX12RayTracingPipelineModule;
	}

#pragma warning(push)
#pragma warning(disable : 4250)
	class DX12ComputePass : public DX12Pass, public GPUComputePass
	{
	public:
		void AddPipeline(GPUComputePipeline* pipeline) override;
		void AddPipeline(GPURayTracingPipeline* pipeline) override;

		virtual void Execute(ID3D12GraphicsCommandList7* commandList) override;

	private:
		std::vector<Compute::DX12ComputePipelineModule*> m_computeSteps;
		std::vector<RayTracing::DX12RayTracingPipelineModule*> m_rayTracingSteps;
	};
#pragma warning(pop)
}
