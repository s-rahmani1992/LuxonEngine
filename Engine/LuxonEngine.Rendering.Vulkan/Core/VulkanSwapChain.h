#pragma once
#include "vulkan-pch.h"
#include "BasicTypes.h"
#include "Rendering/GPUSwapChain.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanRenderTexture;

	class VulkanSwapChain : public GPUSwapChain
	{
	public:
		VulkanSwapChain(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, UInt32 presentQueueFamilyIndex);
		~VulkanSwapChain() override;

		VulkanSwapChain(const VulkanSwapChain&) = delete;
		VulkanSwapChain& operator=(const VulkanSwapChain&) = delete;

		bool Initialize(const GPUSwapChainDesc& desc);

		bool AcquireNextImage() override;
		bool Present() override;
		bool Resize(UInt32 width, UInt32 height) override;

		GPURenderTexture* GetCurrentBackBuffer() override;
		UInt32 GetCurrentBackBufferIndex() const override { return m_currentIndex; }
		UInt32 GetBackBufferCount() const override { return (UInt32)m_backBuffers.size(); }

		UInt32 GetWidth() const override { return m_extent.width; }
		UInt32 GetHeight() const override { return m_extent.height; }
		GPUFormat GetFormat() const override;

		std::vector<VkImage> GetImages() const;
		std::vector<VkImageView> GetImageViews() const;
		inline VkFormat GetVkFormat() const { return m_surfaceFormat.format; }

		inline VkSemaphore GetImageAvailableSemaphore() const { return m_imageAvailableSemaphore; }
		inline VkSemaphore GetRenderFinishedSemaphore() const { return m_renderFinishedSemaphore; }

	private:
		bool CreateSwapChain(VkSwapchainKHR oldSwapChain, UInt32 fallbackWidth, UInt32 fallbackHeight);
		void ReleaseBackBuffers();

		VkInstance m_instance;
		VkPhysicalDevice m_physicalDevice;
		VkDevice m_device;
		VkQueue m_presentQueue = VK_NULL_HANDLE;

		VkSurfaceKHR m_surface = VK_NULL_HANDLE;
		VkSwapchainKHR m_swapChain = VK_NULL_HANDLE;
		VkSurfaceFormatKHR m_surfaceFormat = {};
		VkExtent2D m_extent = {};
		VkImageUsageFlags m_imageUsage = 0;
		VkPresentModeKHR m_presentMode = VK_PRESENT_MODE_FIFO_KHR;
		UInt32 m_bufferCount = 0;
		UInt32 m_currentIndex = 0;

		VkSemaphore m_imageAvailableSemaphore = VK_NULL_HANDLE;
		VkSemaphore m_renderFinishedSemaphore = VK_NULL_HANDLE;

		std::vector<Ptr<VulkanRenderTexture>> m_backBuffers;
	};
}
