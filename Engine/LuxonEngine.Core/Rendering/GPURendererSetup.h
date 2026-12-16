#pragma once
#include "../BasicTypes.h"
#include "GPUBuffer.h"
#include "GPUPassFactory.h"
#include "GPUPipelineFactory.h"
#include "GPUPipelineTypes.h"
#include "GPUResourceFactory.h"
#include "GPUAssetManager.h"
#include "GPURendererEntity.h"
#include <array>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace LuxonEngine {
	class GameEntity;
}

namespace LuxonEngine::Rendering {
	class ShaderProgram;

	struct GPURendererSetupContext {
		GPUPipelineFactory* pipelineFactory = nullptr;
		GPUResourceFactory* resourceFactory = nullptr;
		GPUAssetManager* assetManager = nullptr;
		std::function<ref<ShaderProgram>(const std::string&)> getInternalProgram;

		UInt32 renderWidth = 0;
		UInt32 renderHeight = 0;
		GPUFormat depthFormat = GPUFormat::D32_FLOAT;
		GPUFormat mainRenderTargetFormat = GPUFormat::Unknown;
		GPUCullMode solidCullMode = GPUCullMode::None;
		std::array<float, 4> backgroundColor = {};

		const std::vector<ref<GameEntity>>* sceneEntities = nullptr;
		std::span<const GPURendererEntity> allEntities;

		GPUBuffer* cameraBuffer = nullptr;
		GPUBuffer* lightBuffer = nullptr;

		std::vector<GPUNamedTexture> globalTextures;

		GPUPassFactory* passFactory = nullptr;

		GPUComputePass* computePass = nullptr;
		GPURenderPass* mainRenderPass = nullptr;

		std::vector<GPUPass*> prePasses;
		std::vector<GPUPass*> postPasses;
		GPUTexture* mainRenderTarget = nullptr;
	};

	class GPURendererSetup {
	public:
		virtual ~GPURendererSetup() = default;

		virtual void Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context) = 0;

		virtual void Update() {}

		virtual void Teardown() {}
	};
}
