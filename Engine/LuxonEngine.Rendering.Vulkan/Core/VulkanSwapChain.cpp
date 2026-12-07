#include "vulkan-pch.h"
#include "VulkanSwapChain.h"
#include "VulkanRenderTexture.h"
#include "VulkanResourceTypes.h"
#include "Platform/GraphicWindow.h"
#include <algorithm>

namespace LuxonEngine::Rendering::Vulkan {
	VulkanSwapChain::VulkanSwapChain(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, UInt32 presentQueueFamilyIndex)
		:m_instance(instance), m_physicalDevice(physicalDevice), m_device(device)
	{
		vkGetDeviceQueue(m_device, presentQueueFamilyIndex, 0, &m_presentQueue);
	}

	VulkanSwapChain::~VulkanSwapChain()
	{
		vkQueueWaitIdle(m_presentQueue);

		ReleaseBackBuffers();

		if (m_swapChain != VK_NULL_HANDLE)
			vkDestroySwapchainKHR(m_device, m_swapChain, nullptr);

		if (m_imageAvailableSemaphore != VK_NULL_HANDLE)
			vkDestroySemaphore(m_device, m_imageAvailableSemaphore, nullptr);

		if (m_renderFinishedSemaphore != VK_NULL_HANDLE)
			vkDestroySemaphore(m_device, m_renderFinishedSemaphore, nullptr);

		if (m_surface != VK_NULL_HANDLE)
			vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
	}

	bool VulkanSwapChain::Initialize(const GPUSwapChainDesc& desc)
	{
		if (desc.window == nullptr)
			return false;

		VkWin32SurfaceCreateInfoKHR surfaceInfo{
			.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
			.hinstance = GetModuleHandle(nullptr),
			.hwnd = desc.window->GetHandle(),
		};

		if (vkCreateWin32SurfaceKHR(m_instance, &surfaceInfo, nullptr, &m_surface) != VK_SUCCESS)
			return false;

		UInt32 formatCount = 0;
		vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, nullptr);
		std::vector<VkSurfaceFormatKHR> formats(formatCount);
		vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, formats.data());

		if (formats.empty())
			return false;

		VkFormat requestedFormat = ToVkFormat(desc.format);
		m_surfaceFormat = formats[0];

		for (const auto& availableFormat : formats) {
			if (availableFormat.format == requestedFormat && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
				m_surfaceFormat = availableFormat;
				break;
			}
		}

		UInt32 presentModeCount = 0;
		vkGetPhysicalDeviceSurfacePresentModesKHR(m_physicalDevice, m_surface, &presentModeCount, nullptr);
		std::vector<VkPresentModeKHR> presentModes(presentModeCount);
		vkGetPhysicalDeviceSurfacePresentModesKHR(m_physicalDevice, m_surface, &presentModeCount, presentModes.data());

		m_presentMode = VK_PRESENT_MODE_FIFO_KHR;

		if (desc.vsync == false) {
			for (VkPresentModeKHR presentMode : { VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR }) {
				if (std::find(presentModes.begin(), presentModes.end(), presentMode) != presentModes.end()) {
					m_presentMode = presentMode;
					break;
				}
			}
		}

		m_imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

		if (HasFlag(desc.usage, GPUTextureUsage::ShaderResource))
			m_imageUsage |= VK_IMAGE_USAGE_SAMPLED_BIT;

		if (HasFlag(desc.usage, GPUTextureUsage::UnorderedAccess))
			m_imageUsage |= VK_IMAGE_USAGE_STORAGE_BIT;

		if (HasFlag(desc.usage, GPUTextureUsage::TransferSource))
			m_imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;

		if (HasFlag(desc.usage, GPUTextureUsage::TransferDestination))
			m_imageUsage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;

		m_bufferCount = desc.bufferCount;

		VkSemaphoreCreateInfo semaphoreInfo{ .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };

		if (vkCreateSemaphore(m_device, &semaphoreInfo, nullptr, &m_imageAvailableSemaphore) != VK_SUCCESS ||
			vkCreateSemaphore(m_device, &semaphoreInfo, nullptr, &m_renderFinishedSemaphore) != VK_SUCCESS)
			return false;

		return CreateSwapChain(VK_NULL_HANDLE, desc.window->GetWidth(), desc.window->GetHeight());
	}

	bool VulkanSwapChain::AcquireNextImage()
	{
		VkResult result = vkAcquireNextImageKHR(m_device, m_swapChain, UINT64_MAX, m_imageAvailableSemaphore, VK_NULL_HANDLE, &m_currentIndex);

		return result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
	}

	bool VulkanSwapChain::Present()
	{
		VkPresentInfoKHR presentInfo{
			.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
			.waitSemaphoreCount = 1,
			.pWaitSemaphores = &m_renderFinishedSemaphore,
			.swapchainCount = 1,
			.pSwapchains = &m_swapChain,
			.pImageIndices = &m_currentIndex,
		};

		VkResult result = vkQueuePresentKHR(m_presentQueue, &presentInfo);
		vkQueueWaitIdle(m_presentQueue);

		return result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
	}

	bool VulkanSwapChain::Resize(UInt32 width, UInt32 height)
	{
		vkDeviceWaitIdle(m_device);

		ReleaseBackBuffers();

		VkSwapchainKHR oldSwapChain = m_swapChain;
		m_swapChain = VK_NULL_HANDLE;

		bool result = CreateSwapChain(oldSwapChain, width, height);

		if (oldSwapChain != VK_NULL_HANDLE)
			vkDestroySwapchainKHR(m_device, oldSwapChain, nullptr);

		return result;
	}

	GPURenderTexture* VulkanSwapChain::GetCurrentBackBuffer()
	{
		return m_backBuffers[m_currentIndex].get();
	}

	std::vector<VkImage> VulkanSwapChain::GetImages() const
	{
		std::vector<VkImage> images;

		for (auto& backBuffer : m_backBuffers)
			images.push_back(backBuffer->GetImage());

		return images;
	}

	std::vector<VkImageView> VulkanSwapChain::GetImageViews() const
	{
		std::vector<VkImageView> views;

		for (auto& backBuffer : m_backBuffers)
			views.push_back(backBuffer->GetAttachmentView());

		return views;
	}

	GPUFormat VulkanSwapChain::GetFormat() const
	{
		return ToGPUFormat(m_surfaceFormat.format);
	}

	bool VulkanSwapChain::CreateSwapChain(VkSwapchainKHR oldSwapChain, UInt32 fallbackWidth, UInt32 fallbackHeight)
	{
		VkSurfaceCapabilitiesKHR capabilities;
		vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_physicalDevice, m_surface, &capabilities);

		m_extent = capabilities.currentExtent;

		if (m_extent.width == 0xFFFFFFFF) {
			m_extent.width = std::clamp(fallbackWidth, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
			m_extent.height = std::clamp(fallbackHeight, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
		}

		UInt32 imageCount = (std::max)(m_bufferCount, capabilities.minImageCount);

		if (capabilities.maxImageCount > 0)
			imageCount = (std::min)(imageCount, capabilities.maxImageCount);

		VkSwapchainCreateInfoKHR swapChainInfo{
			.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
			.surface = m_surface,
			.minImageCount = imageCount,
			.imageFormat = m_surfaceFormat.format,
			.imageColorSpace = m_surfaceFormat.colorSpace,
			.imageExtent = m_extent,
			.imageArrayLayers = 1,
			.imageUsage = m_imageUsage,
			.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
			.preTransform = capabilities.currentTransform,
			.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
			.presentMode = m_presentMode,
			.clipped = VK_TRUE,
			.oldSwapchain = oldSwapChain,
		};

		if (vkCreateSwapchainKHR(m_device, &swapChainInfo, nullptr, &m_swapChain) != VK_SUCCESS)
			return false;

		UInt32 actualCount = 0;
		vkGetSwapchainImagesKHR(m_device, m_swapChain, &actualCount, nullptr);
		std::vector<VkImage> images(actualCount);
		vkGetSwapchainImagesKHR(m_device, m_swapChain, &actualCount, images.data());

		auto createView = [&](VkImage image) {
			VkImageViewCreateInfo viewInfo{
				.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
				.image = image,
				.viewType = VK_IMAGE_VIEW_TYPE_2D,
				.format = m_surfaceFormat.format,
				.subresourceRange = { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1 },
			};

			VkImageView view = VK_NULL_HANDLE;
			vkCreateImageView(m_device, &viewInfo, nullptr, &view);
			return view;
		};

		for (VkImage image : images) {
			m_backBuffers.push_back(std::make_unique<VulkanRenderTexture>(m_device, image, VK_NULL_HANDLE, createView(image),
				m_extent.width, m_extent.height, m_surfaceFormat.format, createView(image), false));
		}

		m_currentIndex = 0;
		return true;
	}

	void VulkanSwapChain::ReleaseBackBuffers()
	{
		m_backBuffers.clear();
	}
}
