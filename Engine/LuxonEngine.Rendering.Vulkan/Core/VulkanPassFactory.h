#pragma once
#include "vulkan-pch.h"
#include "Rendering/GPUPassFactory.h"

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanPassFactory : public GPUPassFactory
	{
	public:
		VulkanPassFactory(VkDevice device, UInt32 graphicsQueueFamilyIndex);

		Ptr<GPURenderPass> CreateRenderPass(const std::vector<GPURenderTexture*>& colorTargets, const GPURenderPassParams& params) override;
		Ptr<GPUComputePass> CreateComputePass() override;
		Ptr<GPUCopyPass> CreateCopyPass() override;
		Ptr<GPUPassSequence> CreatePassSequence() override;

	private:
		VkDevice m_device;
		UInt32 m_graphicsQueueFamilyIndex;
	};
}
