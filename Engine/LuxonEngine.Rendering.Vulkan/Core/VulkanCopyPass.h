#pragma once
#include "VulkanPass.h"
#include "Rendering/GPUCopyPass.h"
#include <vector>

namespace LuxonEngine::Rendering::Vulkan {
	class VulkanBuffer;
	class VulkanTexture;

#pragma warning(push)
#pragma warning(disable : 4250)
	class VulkanCopyPass : public VulkanPass, public GPUCopyPass
	{
	public:
		void CopyTexture(VulkanTexture* source, VulkanTexture* destination);
		void CopyBuffer(VulkanBuffer* source, VulkanBuffer* destination);

		void CopyTexture(GPUTexture* source, GPUTexture* destination) override;
		void CopyBuffer(GPUBuffer* source, GPUBuffer* destination) override;

		virtual void Execute(VkCommandBuffer commandBuffer) override;

	private:
		struct TextureStep
		{
			VkImage source = VK_NULL_HANDLE;
			VkImage destination = VK_NULL_HANDLE;
			VkExtent2D sourceExtent = {};
			VkExtent2D destinationExtent = {};
		};

		struct BufferStep
		{
			VkBuffer source = VK_NULL_HANDLE;
			VkBuffer destination = VK_NULL_HANDLE;
			VkDeviceSize size = 0;
		};

		std::vector<TextureStep> m_textureSteps;
		std::vector<BufferStep> m_bufferSteps;
	};
#pragma warning(pop)
}
