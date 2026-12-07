#pragma once
#include "GPUPipelineModule.h"

namespace LuxonEngine::Rendering {
	class GPUMeshController;

	class GPURasterizationPipeline : public GPUMaterialPipelineModule
	{
	public:
		virtual bool SetEntityGeometry(GameEntity* entity, GPUMeshController* meshController) = 0;
		virtual bool SetEntityGeometry(GameEntity* entity, GPUBuffer* vertexBuffer, UInt32 vertexCount) = 0;
	};
}
