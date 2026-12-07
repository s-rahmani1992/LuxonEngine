#pragma once
#include "GPUPassTypes.h"
#include "GPUTexture.h"
#include "GPUBuffer.h"

namespace LuxonEngine::Rendering {
	class GPUPass
	{
	public:
		virtual ~GPUPass() = default;

		virtual void Use(GPUTexture* texture, GPUResourceUsage usage, GPUShaderStage stages = GPUShaderStage::None) = 0;
		virtual void Use(GPUBuffer* buffer, GPUResourceUsage usage, GPUShaderStage stages = GPUShaderStage::None) = 0;
		virtual void UseBackBuffer(GPUResourceUsage usage, GPUShaderStage stages = GPUShaderStage::None) = 0;
	};
}
