#pragma once
#include "GPUPass.h"

namespace LuxonEngine::Rendering {
	class GPUCopyPass : public virtual GPUPass
	{
	public:
		virtual void CopyTexture(GPUTexture* source, GPUTexture* destination) = 0;
		virtual void CopyBuffer(GPUBuffer* source, GPUBuffer* destination) = 0;
		virtual void CopyTextureToBackBuffer(GPUTexture* source) = 0;
	};
}
