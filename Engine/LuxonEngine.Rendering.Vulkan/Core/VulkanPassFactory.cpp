#include "vulkan-pch.h"
#include "VulkanPassFactory.h"
#include "VulkanRenderPass.h"
#include "VulkanComputePass.h"
#include "VulkanCopyPass.h"
#include "VulkanPassSequence.h"
#include "VulkanRenderTexture.h"
#include "VulkanDepthTexture.h"

namespace LuxonEngine::Rendering::Vulkan {
	namespace {
		VkAttachmentLoadOp ToLoadOp(GPULoadOp loadOp)
		{
			switch (loadOp) {
			case GPULoadOp::Load: return VK_ATTACHMENT_LOAD_OP_LOAD;
			case GPULoadOp::Clear: return VK_ATTACHMENT_LOAD_OP_CLEAR;
			default: return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			}
		}

		VkAttachmentStoreOp ToStoreOp(GPUStoreOp storeOp)
		{
			return storeOp == GPUStoreOp::Store ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
		}
	}

	VulkanPassFactory::VulkanPassFactory(VkDevice device, UInt32 graphicsQueueFamilyIndex)
		: m_device(device), m_graphicsQueueFamilyIndex(graphicsQueueFamilyIndex)
	{
	}

	namespace {
		VulkanRenderPassParams ToParams(const GPURenderPassParams& params)
		{
			return VulkanRenderPassParams{
				.colorLoadOp = ToLoadOp(params.colorLoadOp),
				.colorStoreOp = ToStoreOp(params.colorStoreOp),
				.clearColors = params.clearColors,
				.depthTarget = static_cast<VulkanDepthTexture*>(params.depthTarget),
				.depthLoadOp = ToLoadOp(params.depthLoadOp),
				.depthStoreOp = ToStoreOp(params.depthStoreOp),
				.clearDepth = params.clearDepth,
				.clearStencil = params.clearStencil,
			};
		}
	}

	Ptr<GPURenderPass> VulkanPassFactory::CreateRenderPass(const std::vector<GPURenderTexture*>& colorTargets, const GPURenderPassParams& params)
	{
		std::vector<VulkanRenderTexture*> renderTargets;
		for (GPURenderTexture* target : colorTargets)
			renderTargets.push_back(static_cast<VulkanRenderTexture*>(target));

		auto pass = std::make_unique<VulkanTextureRenderPass>();

		if (pass->Initialize(m_device, renderTargets, ToParams(params)) == false)
			return nullptr;

		return pass;
	}

	Ptr<GPUComputePass> VulkanPassFactory::CreateComputePass()
	{
		return std::make_unique<VulkanComputePass>();
	}

	Ptr<GPUCopyPass> VulkanPassFactory::CreateCopyPass()
	{
		return std::make_unique<VulkanCopyPass>();
	}

	Ptr<GPUPassSequence> VulkanPassFactory::CreatePassSequence()
	{
		VkQueue graphicsQueue = VK_NULL_HANDLE;
		vkGetDeviceQueue(m_device, m_graphicsQueueFamilyIndex, 0, &graphicsQueue);

		auto sequence = std::make_unique<VulkanPassSequence>();

		if (sequence->Initialize(m_device, graphicsQueue, m_graphicsQueueFamilyIndex) == false)
			return nullptr;

		return sequence;
	}
}
