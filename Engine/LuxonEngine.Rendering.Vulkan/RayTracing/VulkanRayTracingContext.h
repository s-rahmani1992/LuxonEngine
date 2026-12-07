#pragma once
#include "vulkan-pch.h"
#include "Core/VulkanGraphicContext.h"
#include "Core/VulkanComputePass.h"
#include "Core/VulkanCopyPass.h"
#include "Core/VulkanPassSequence.h"
#include "Rendering/GPURayTracingPipeline.h"
#include "Rendering/GPUSwapChain.h"

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanTexture;
	class VulkanDepthTexture;
	class VulkanPipelineFactory;
}

namespace LuxonEngine::Rendering::Vulkan::RayTracing {
	class VulkanRayTracingPipelineModule;

	class VulkanRayTracingContext : public VulkanGraphicContext {
	public:
		VulkanRayTracingContext(UInt32 surfaceQueueFamilyIndex, const ref<VulkanPipelineFactory>& pipelineFactory, Ptr<GPUSwapChain> swapChain);
		virtual ~VulkanRayTracingContext();
		bool Initialize();
		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Render() override;
		virtual void Resize(UInt32 width, UInt32 height) override;
		virtual void Detach() override;
	private:
		struct VKEntityGPUData {
		public:
			ref<GameEntity> gameEntity;
			UInt32 index;
		};

		void UploadMeshes(const std::vector<ref<GameEntity>>& entities);
		void UpdateTransforms();
		void CreateOutputImage();
		void DestroyOutputImage();
		bool BuildPassSequence();

		std::vector<Ptr<GPUBuffer>> m_transformBuffers;
		std::vector<VkBuffer> m_meshStorageBuffers;
		TransformGPU m_transformData;

		Ptr<VulkanTexture> m_outputTexture;

		std::vector<VKEntityGPUData> m_entityGPUList;

		Ptr<GPUSwapChain> m_gpuSwapChain;

		ref<VulkanPipelineFactory> m_pipelineFactory;
		Ptr<GPURayTracingPipeline> m_rayTracingModule;

		Ptr<VulkanComputePass> m_computePass;
		Ptr<VulkanCopyPass> m_copyPass;
		VulkanPassSequence m_passSequence;
	};
}