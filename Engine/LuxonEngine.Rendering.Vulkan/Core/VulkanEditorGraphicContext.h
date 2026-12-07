#pragma once
#include "VulkanGraphicContext.h"
#include "VulkanHybridContext.h"
#include "Rendering/GPUPassFactory.h"
#include "Rendering/GPUSwapChain.h"

namespace LuxonEngine {
	class GameEntity;
	class Scene;

	namespace Rendering {
		class Material;
		class ShaderRegistery;
		class ShaderProgram;
	}
}

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanPipelineFactory;
	class VulkanEditorOverrideRendererSetup;

	class VulkanEditorGraphicContext : public VulkanGraphicContext
	{
	public:
		VulkanEditorGraphicContext(UInt32 surfaceQueueFamilyIndex,
			const ref<VulkanPipelineFactory>& pipelineFactory, GPUPassFactory* passFactory, ShaderRegistery* shaderRegistery, Ptr<GPUSwapChain> swapChain);
		~VulkanEditorGraphicContext();

		bool Initialize();
		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Render() override;
		virtual void Resize(UInt32 width, UInt32 height) override;
		virtual void Detach() override;

	private:
		void UploadMeshesToGPU(const std::vector<ref<GameEntity>>& entities);
		ShaderProgram* GetInternalProgram(const std::string& identifier) const;
		bool InitializeDepthBuffer();
		bool InitializeRenderPass();
		bool SyncEntities();
		bool InitializePasses();
		void ReleasePasses();
		void RunRendererSetups();
		bool BuildPassSequence();
		void UpdateEntityTransforms();
		void DestroyMeshStorageBuffers();

	private:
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
		Ptr<VulkanEditorOverrideRendererSetup> m_overrideSetup;
		VulkanPassSetupContext m_setupContext;

		VkClearValue m_clearColor = {};

		ref<Material> m_overrideMaterial;
		ref<Scene> m_scene;

		ShaderRegistery* m_shaderProgramRegistery;

		ref<VulkanPipelineFactory> m_pipelineFactory;
		GPUPassFactory* m_passFactory;
		Ptr<GPUSwapChain> m_gpuSwapChain;
		std::vector<VkBuffer> m_meshStorageBuffers;
	};
}
