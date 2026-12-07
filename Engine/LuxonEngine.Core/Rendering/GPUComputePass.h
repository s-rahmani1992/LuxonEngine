#pragma once
#include "GPUPass.h"

namespace LuxonEngine::Rendering {
	class GPUComputePipeline;
	class GPURayTracingPipeline;

	class GPUComputePass : public virtual GPUPass
	{
	public:
		virtual void AddPipeline(GPUComputePipeline* pipeline) = 0;
		virtual void AddPipeline(GPURayTracingPipeline* pipeline) = 0;
	};
}
