#pragma once
#include "VulkanPass.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanBuffer;
	class VulkanTexture;

	class VulkanCopyPass : public VulkanPass
	{
	public:
		void Initialize(const std::vector<VkImage>& backBuffers, VkExtent2D extent);

		void CopyTexture(VulkanTexture* source, VulkanTexture* destination);
		void CopyBuffer(VulkanBuffer* source, VulkanBuffer* destination);
		void CopyTextureToBackBuffer(VulkanTexture* source);

		void SetImageIndex(UInt32 imageIndex);

		virtual void Execute(VkCommandBuffer commandBuffer) override;

	private:
		struct TextureStep
		{
			VkImage source = VK_NULL_HANDLE;
			VkImage destination = VK_NULL_HANDLE;
			VkExtent2D sourceExtent = {};
			VkExtent2D destinationExtent = {};
			bool toBackBuffer = false;
		};

		struct BufferStep
		{
			VkBuffer source = VK_NULL_HANDLE;
			VkBuffer destination = VK_NULL_HANDLE;
			VkDeviceSize size = 0;
		};

		std::vector<TextureStep> m_textureSteps;
		std::vector<BufferStep> m_bufferSteps;
		std::vector<VkImage> m_backBuffers;
		VkExtent2D m_backBufferExtent = {};
		UInt32 m_imageIndex = 0;
	};
}
