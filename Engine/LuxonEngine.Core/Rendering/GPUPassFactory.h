#pragma once
#include "GPURenderPass.h"
#include "GPUComputePass.h"
#include "GPUCopyPass.h"
#include "GPUPassSequence.h"

namespace LuxonEngine::Rendering {
	class GPUPassFactory
	{
	public:
		virtual ~GPUPassFactory() = default;

		virtual Ptr<GPURenderPass> CreateRenderPass(const std::vector<GPURenderTexture*>& colorTargets, const GPURenderPassParams& params) = 0;
		virtual Ptr<GPURenderPass> CreateRenderPass(GPUSwapChain* swapChain, const GPURenderPassParams& params) = 0;
		virtual Ptr<GPUComputePass> CreateComputePass() = 0;
		virtual Ptr<GPUCopyPass> CreateCopyPass(GPUSwapChain* swapChain = nullptr) = 0;
		virtual Ptr<GPUPassSequence> CreatePassSequence() = 0;
	};
}
