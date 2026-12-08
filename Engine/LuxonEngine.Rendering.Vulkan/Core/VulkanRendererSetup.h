#pragma once
#include "vulkan-pch.h"
#include "BasicTypes.h"
#include "Rendering/GPUTexture.h"
#include "Rendering/GPUPassFactory.h"
#include "Rendering/GPURendererEntity.h"
#include "VulkanBuffer.h"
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

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanPipelineFactory;
	class VulkanBufferFactory;
	class VulkanAssetManager;

	struct VulkanPassSetupContext {
		VkDevice device = VK_NULL_HANDLE;

		VulkanPipelineFactory* pipelineFactory = nullptr;
		VulkanBufferFactory* bufferFactory = nullptr;
		VulkanAssetManager* assetManager = nullptr;
		std::function<ShaderProgram*(const std::string&)> getInternalProgram;

		VkExtent2D renderExtent = {};
		VkFormat depthFormat = VK_FORMAT_D32_SFLOAT;
		GPUFormat mainRenderTargetFormat = GPUFormat::Unknown;
		std::array<float, 4> backgroundColor = {};

		const std::vector<ref<GameEntity>>* sceneEntities = nullptr;
		std::span<const GPURendererEntity> allEntities;

		GPUBuffer* cameraBuffer = nullptr;
		GPUBuffer* lightBuffer = nullptr;

		std::vector<VkBuffer>* meshStorageBuffers = nullptr;
		std::vector<GPUNamedTexture> globalTextures;

		GPUPassFactory* passFactory = nullptr;

		GPUComputePass* computePass = nullptr;
		GPURenderPass* mainRenderPass = nullptr;

		GPURenderPass* gBufferRenderPass = nullptr;
	};

	class IVulkanRendererSetup {
	public:
		virtual ~IVulkanRendererSetup() = default;

		virtual void Setup(std::span<GPURendererEntity> entities, VulkanPassSetupContext& context) = 0;

		virtual void Update() {}

		virtual void Teardown() {}
	};
}
