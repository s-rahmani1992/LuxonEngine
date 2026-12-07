#pragma once
#include "vulkan-pch.h"
#include "VulkanGraphicContext.h"
#include "Rendering/GPUPassFactory.h"
#include "VulkanRendererSetupRegistry.h"
#include "Rendering/GPUSwapChain.h"
#include <vector>

namespace LuxonEngine {
	namespace Rendering
	{
		class ShaderRegistery;
		class ShaderProgram;
	}
}

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanDepthTexture;
	class VulkanPipelineFactory;

	struct VKEntityGPUData {
	public:
		ref<GameEntity> gameEntity;
		UInt32 index;
	};

	class VulkanHybridContext : public VulkanGraphicContext {
	public:
		VulkanHybridContext(UInt32 surfaceQueueFamilyIndex,
			const ref<VulkanPipelineFactory>& pipelineFactory, GPUPassFactory* passFactory, ShaderRegistery* shaderRegistery, Ptr<GPUSwapChain> swapChain);
		~VulkanHybridContext();
		bool Initialize();
		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Render() override;
		virtual void Resize(UInt32 width, UInt32 height) override;
		virtual void Detach() override;
	private:

		void UploadMeshesToGPU(const std::vector<ref<GameEntity>>& entities);
		ShaderProgram* GetInternalProgram(const std::string& identifier) const;
		bool InitializePasses();
		void RunRendererSetups();
		bool BuildPassSequence();
		void DestroyMeshStorageBuffers();

		// not owned. programs retrieved from it are wrapped in non-owning refs
		ShaderRegistery* m_shaderProgramRegistery;

		bool InitializeDepthBuffer();
		bool InitializeRenderPass();
		void UpdateEntityTransforms();

		std::vector<Ptr<GPUBuffer>> m_transformBuffers;
		TransformGPU m_transformData;

		Ptr<GPURenderPass> m_mainPass;
		Ptr<GPUComputePass> m_computePass;
		Ptr<GPUPassSequence> m_passSequence;

		VkFormat m_depthFormat = VK_FORMAT_D32_SFLOAT;
		Ptr<VulkanDepthTexture> m_depthTexture;

		std::vector<ref<GameEntity>> m_sceneEntities;
		std::vector<VKEntityGPUData> m_entityGPUList;
		std::vector<VulkanRendererEntity> m_rendererEntities;

		VulkanRendererSetupRegistry m_setupRegistry;
		VulkanPassSetupContext m_setupContext;

		VkClearValue m_clearColor = {};

		ref<VulkanPipelineFactory> m_pipelineFactory;
		GPUPassFactory* m_passFactory;
		Ptr<GPUSwapChain> m_gpuSwapChain;
		std::vector<VkBuffer> m_meshStorageBuffers; // storage buffer views of the meshes, they share the memory of the mesh buffers
	};
}
