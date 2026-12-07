#pragma once
#include "GPUPipelineModule.h"

namespace LuxonEngine::Rendering {
	class GPURayTracingPipeline : public GPUPipelineModule
	{
	public:
		virtual void SetDimensions(UInt32 width, UInt32 height) = 0;
	};
}
