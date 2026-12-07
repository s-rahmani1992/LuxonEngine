#pragma once
#include "VulkanTexture.h"

namespace LuxonEngine::Rendering::Vulkan {
#pragma warning(push)
#pragma warning(disable: 4250)
	class VulkanRenderTexture : public VulkanTexture, public GPURenderTexture
	{
	public:
		VulkanRenderTexture(VkDevice device, VkImage image, VkDeviceMemory memory, VkImageView view, UInt32 width, UInt32 height, VkFormat format, VkImageView attachmentView, bool ownsImage = true)
			: VulkanTexture(device, image, memory, view, width, height, format, ownsImage), m_attachmentView(attachmentView) {}
		~VulkanRenderTexture() override { VulkanRenderTexture::Release(); }

		virtual void Release() override
		{
			if (m_attachmentView != VK_NULL_HANDLE) {
				vkDestroyImageView(m_device, m_attachmentView, nullptr);
				m_attachmentView = VK_NULL_HANDLE;
			}
			VulkanTexture::Release();
		}

		inline VkImageView GetAttachmentView() const { return m_attachmentView; }

	private:
		VkImageView m_attachmentView;
	};
#pragma warning(pop)
}
