#include "vulkan-pch.h"
#include "VulkanPassFactory.h"
#include "VulkanRenderPass.h"
#include "VulkanComputePass.h"
#include "VulkanCopyPass.h"
#include "VulkanPassSequence.h"
#include "VulkanRenderTexture.h"
#include "VulkanDepthTexture.h"
#include "VulkanSwapChain.h"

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

	VulkanPassFactory::VulkanPassFactory(VkDevice device)
		: m_device(device)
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

	Ptr<GPURenderPass> VulkanPassFactory::CreateRenderPass(GPUSwapChain* swapChain, const GPURenderPassParams& params)
	{
		if (swapChain == nullptr)
			return nullptr;

		auto* vulkanSwapChain = static_cast<VulkanSwapChain*>(swapChain);
		auto pass = std::make_unique<VulkanSwapChainRenderPass>();

		if (pass->Initialize(m_device, vulkanSwapChain->GetVkFormat(), VkExtent2D{ swapChain->GetWidth(), swapChain->GetHeight() }, vulkanSwapChain->GetImageViews(), ToParams(params)) == false)
			return nullptr;

		return pass;
	}

	Ptr<GPUComputePass> VulkanPassFactory::CreateComputePass()
	{
		return std::make_unique<VulkanComputePass>();
	}

	Ptr<GPUCopyPass> VulkanPassFactory::CreateCopyPass(GPUSwapChain* swapChain)
	{
		auto pass = std::make_unique<VulkanCopyPass>();

		if (swapChain != nullptr)
			pass->Initialize(static_cast<VulkanSwapChain*>(swapChain)->GetImages(), VkExtent2D{ swapChain->GetWidth(), swapChain->GetHeight() });

		return pass;
	}

	Ptr<GPUPassSequence> VulkanPassFactory::CreatePassSequence()
	{
		return std::make_unique<VulkanPassSequence>();
	}
}
