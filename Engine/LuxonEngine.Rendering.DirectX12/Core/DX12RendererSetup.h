#pragma once
#include "pch.h"
#include "BasicTypes.h"
#include "DX12GraphicContext.h"
#include "Rendering/GPUPassFactory.h"
#include "Rendering/GPURendererEntity.h"
#include "DX12Buffer.h"
#include <array>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace LuxonEngine {
	class GameEntity;
}

namespace LuxonEngine::Rendering {
	class Renderer;
	class ShaderProgram;
}

namespace LuxonEngine::Rendering::DX12 {
	class DX12PipelineFactory;
	class DX12GPUResourceManager;
	class DX12AssetManager;

	struct DX12PassSetupContext {
		DX12PipelineFactory* pipelineFactory = nullptr;
		DX12GPUResourceManager* resourceManager = nullptr;

		DX12AssetManager* assetManager = nullptr;
		std::function<ref<ShaderProgram>(const std::string&)> getInternalProgram; // the programs registered by the engine, null when not found

		UInt32 renderWidth = 0;
		UInt32 renderHeight = 0;
		DXGI_FORMAT depthFormat = DXGI_FORMAT_D32_FLOAT;
		std::array<float, 4> backgroundColor = {};

		const std::vector<ref<GameEntity>>* sceneEntities = nullptr;
		std::span<const GPURendererEntity> allEntities;

		GPUBuffer* cameraBuffer = nullptr;
		GPUBuffer* lightBuffer = nullptr;

		std::vector<GPUNamedTexture> globalTextures;

		GPUPassFactory* passFactory = nullptr;

		GPUComputePass* computePass = nullptr;
		GPURenderPass* mainRenderPass = nullptr;

		GPURenderPass* gBufferRenderPass = nullptr;
	};

	class IDX12RendererSetup {
	public:
		virtual ~IDX12RendererSetup() = default;

		virtual void Setup(std::span<GPURendererEntity> entities, DX12PassSetupContext& context) = 0;

		virtual void Update() {}

		virtual void Teardown() {}
	};
}
