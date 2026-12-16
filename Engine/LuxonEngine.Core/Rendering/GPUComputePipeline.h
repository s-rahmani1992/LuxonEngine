#pragma once
#include "GPUPipelineModule.h"

namespace LuxonEngine::Rendering {
	class GPUComputePipeline : public GPUMaterialPipelineModule
	{
	public:
		virtual UInt32 GetThreadGroupSizeX() const = 0;
		virtual bool SetEntityThreadGroupCount(GameEntity* entity, UInt32 x, UInt32 y = 1, UInt32 z = 1) = 0;
		virtual void SetThreadGroupCount(UInt32 x, UInt32 y = 1, UInt32 z = 1) = 0;
	};
}
