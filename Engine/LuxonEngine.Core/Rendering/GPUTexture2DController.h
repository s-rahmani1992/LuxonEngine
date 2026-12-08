#pragma once
#include "GPUTexture.h"

namespace LuxonEngine::Rendering {
	class GPUTexture2DController {
	public:
		virtual ~GPUTexture2DController(){}

		virtual GPUTexture* GetGPUTexture() = 0;
	};
}