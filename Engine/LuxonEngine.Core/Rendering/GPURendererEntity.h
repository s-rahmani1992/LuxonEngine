#pragma once
#include "GPUBuffer.h"
#include "GPUTexture.h"

namespace LuxonEngine {
	class GameEntity;
}

namespace LuxonEngine::Rendering {
	class Renderer;

	struct GPUNamedTexture
	{
		const char* name = nullptr;
		GPUTexture* texture = nullptr;
	};

	struct GPURendererEntity
	{
		GameEntity* entity = nullptr;
		Renderer* renderer = nullptr;
		GPUBuffer* transformBuffer = nullptr;
	};
}
