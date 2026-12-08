#pragma once
#include "GPUBuffer.h"

namespace LuxonEngine::Rendering {
	class GPUMeshController {
	public:
		virtual ~GPUMeshController() {}

		virtual GPUBuffer* GetVertexGPUBuffer() = 0;
		virtual GPUBuffer* GetIndexGPUBuffer() = 0;
	};
}