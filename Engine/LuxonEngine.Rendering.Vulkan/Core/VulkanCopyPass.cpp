#include "vulkan-pch.h"
#include "VulkanCopyPass.h"
#include "VulkanBuffer.h"
#include "VulkanTexture.h"
#include <Core/Logger.h>
#include <algorithm>

namespace LuxonEngine::Rendering::Vulkan {
	namespace {
		VulkanResourceState TransferSource()
		{
			return { VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT };
		}

		VulkanResourceState TransferDestination()
		{
			return { VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT };
		}
	}

	void VulkanCopyPass::Initialize(const std::vector<VkImage>& backBuffers, VkExtent2D extent)
	{
		m_backBuffers = backBuffers;
		m_backBufferExtent = extent;
	}

	void VulkanCopyPass::CopyTexture(GPUTexture* source, GPUTexture* destination)
	{
		CopyTexture(dynamic_cast<VulkanTexture*>(source), dynamic_cast<VulkanTexture*>(destination));
	}

	void VulkanCopyPass::CopyBuffer(GPUBuffer* source, GPUBuffer* destination)
	{
		CopyBuffer(static_cast<VulkanBuffer*>(source), static_cast<VulkanBuffer*>(destination));
	}

	void VulkanCopyPass::CopyTextureToBackBuffer(GPUTexture* source)
	{
		CopyTextureToBackBuffer(dynamic_cast<VulkanTexture*>(source));
	}

	void VulkanCopyPass::CopyTexture(VulkanTexture* source, VulkanTexture* destination)
	{
		if (source == nullptr || destination == nullptr || source->GetImage() == VK_NULL_HANDLE || destination->GetImage() == VK_NULL_HANDLE)
			return;

		Use(source, TransferSource());
		Use(destination, TransferDestination());

		m_textureSteps.push_back(TextureStep{
			.source = source->GetImage(),
			.destination = destination->GetImage(),
			.sourceExtent = { source->GetWidth(), source->GetHeight() },
			.destinationExtent = { destination->GetWidth(), destination->GetHeight() },
		});
	}

	void VulkanCopyPass::CopyBuffer(VulkanBuffer* source, VulkanBuffer* destination)
	{
		if (source == nullptr || destination == nullptr || source->GetBuffer() == VK_NULL_HANDLE || destination->GetBuffer() == VK_NULL_HANDLE)
			return;

		Use(source, { VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT });
		Use(destination, { VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT });

		m_bufferSteps.push_back(BufferStep{
			.source = source->GetBuffer(),
			.destination = destination->GetBuffer(),
			.size = (std::min)(source->GetSize(), destination->GetSize()),
		});
	}

	void VulkanCopyPass::CopyTextureToBackBuffer(VulkanTexture* source)
	{
		if (m_backBuffers.empty()) {
			Logger::LogError("The copy pass is not initialized with back buffers, the copy to the back buffer is ignored");
			return;
		}

		if (source == nullptr || source->GetImage() == VK_NULL_HANDLE)
			return;

		Use(source, TransferSource());
		UseBackBuffer(TransferDestination());

		m_textureSteps.push_back(TextureStep{
			.source = source->GetImage(),
			.sourceExtent = { source->GetWidth(), source->GetHeight() },
			.destinationExtent = m_backBufferExtent,
			.toBackBuffer = true,
		});
	}

	void VulkanCopyPass::SetBackBufferIndex(UInt32 backBufferIndex)
	{
		m_imageIndex = backBufferIndex;
	}

	void VulkanCopyPass::Execute(VkCommandBuffer commandBuffer)
	{
		for (auto& step : m_textureSteps) {
			VkImage destination = step.toBackBuffer ? m_backBuffers[m_imageIndex] : step.destination;

			VkImageBlit blit = {};
			blit.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
			blit.srcOffsets[1] = { (int32_t)step.sourceExtent.width, (int32_t)step.sourceExtent.height, 1 };
			blit.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
			blit.dstOffsets[1] = { (int32_t)step.destinationExtent.width, (int32_t)step.destinationExtent.height, 1 };

			vkCmdBlitImage(commandBuffer, step.source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
		}

		for (auto& step : m_bufferSteps) {
			VkBufferCopy region = { .srcOffset = 0, .dstOffset = 0, .size = step.size };
			vkCmdCopyBuffer(commandBuffer, step.source, step.destination, 1, &region);
		}
	}
}
