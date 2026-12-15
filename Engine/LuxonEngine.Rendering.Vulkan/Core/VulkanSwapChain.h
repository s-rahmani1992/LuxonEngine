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
		VulkanSwapChain(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, UInt32 graphicsQueueFamilyIndex, UInt32 presentQueueFamilyIndex);
		~VulkanSwapChain() override;

		VulkanSwapChain(const VulkanSwapChain&) = delete;
		VulkanSwapChain& operator=(const VulkanSwapChain&) = delete;

		bool Initialize(const GPUSwapChainDesc& desc);

		bool AcquireNextImage() override;
		bool Present() override;
		bool Resize(UInt32 width, UInt32 height) override;

		void CopyToBackBuffer(GPUTexture* sourceTexture) override;

		UInt32 GetWidth() const override { return m_extent.width; }
		UInt32 GetHeight() const override { return m_extent.height; }

	private:
		bool CreateCopyResources(UInt32 graphicsQueueFamilyIndex);
		bool CreateCopyRenderPass();
		bool CreateCopyPipeline();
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
		VkPresentModeKHR m_presentMode = VK_PRESENT_MODE_FIFO_KHR;
		UInt32 m_bufferCount = 0;
		UInt32 m_currentIndex = 0;

		VkSemaphore m_imageAvailableSemaphore = VK_NULL_HANDLE;
		VkSemaphore m_renderFinishedSemaphore = VK_NULL_HANDLE;

		std::vector<Ptr<VulkanRenderTexture>> m_backBuffers;

		UInt32 m_graphicsQueueFamilyIndex = 0;
		VkQueue m_graphicsQueue = VK_NULL_HANDLE;
		VkCommandPool m_copyCommandPool = VK_NULL_HANDLE;
		VkCommandBuffer m_copyCommandBuffer = VK_NULL_HANDLE;
		VkFence m_copyFence = VK_NULL_HANDLE;
		VkSampler m_copySampler = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_copySetLayout = VK_NULL_HANDLE;
		VkDescriptorPool m_copyDescriptorPool = VK_NULL_HANDLE;
		VkDescriptorSet m_copyDescriptorSet = VK_NULL_HANDLE;
		VkPipelineLayout m_copyPipelineLayout = VK_NULL_HANDLE;
		VkRenderPass m_copyRenderPass = VK_NULL_HANDLE;
		VkPipeline m_copyPipeline = VK_NULL_HANDLE;
		std::vector<VkFramebuffer> m_copyFramebuffers;
	};
}
