#pragma once
#include "GPUPass.h"

namespace LuxonEngine::Rendering {
	class GPUPassSequence
	{
	public:
		virtual ~GPUPassSequence() = default;

		virtual void AddPass(GPUPass* pass) = 0;
		virtual void SetSwapChain(GPUSwapChain* swapChain) = 0;
		virtual void Clear() = 0;
		virtual bool Compile() = 0;
		virtual void Execute() = 0;
		virtual void WaitForIdle() = 0;
	};
}
