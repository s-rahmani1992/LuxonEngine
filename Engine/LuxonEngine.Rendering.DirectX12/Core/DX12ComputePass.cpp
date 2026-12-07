#include "pch.h"
#include "DX12ComputePass.h"
#include "Compute/DX12ComputePipelineModule.h"
#include "RayTracing/DX12RayTracingPipelineModule.h"

namespace LuxonEngine::Rendering::DX12 {
	void DX12ComputePass::AddPipeline(GPUComputePipeline* pipeline)
	{
		if (pipeline != nullptr)
			m_computeSteps.push_back(static_cast<Compute::DX12ComputePipelineModule*>(pipeline));
	}

	void DX12ComputePass::AddPipeline(GPURayTracingPipeline* pipeline)
	{
		if (pipeline != nullptr)
			m_rayTracingSteps.push_back(static_cast<RayTracing::DX12RayTracingPipelineModule*>(pipeline));
	}

	void DX12ComputePass::Execute(ID3D12GraphicsCommandList7* commandList)
	{
		for (auto& step : m_computeSteps) {
			step->Dispatch(commandList);
		}
		for (auto& step : m_rayTracingSteps) {
			step->Dispatch(commandList);
		}
	}
}
