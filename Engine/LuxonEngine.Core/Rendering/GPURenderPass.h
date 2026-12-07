#pragma once
#include "GPUPass.h"

namespace LuxonEngine::Rendering {
	class GPURasterizationPipeline;
	class GPUMeshPipeline;

	class GPURenderPass : public virtual GPUPass
	{
	public:
		virtual void AddPipeline(GPURasterizationPipeline* pipeline) = 0;
		virtual void AddPipeline(GPUMeshPipeline* pipeline) = 0;
	};
}
