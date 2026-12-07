#include "vulkan-pch.h"
#include "VulkanBuffer.h"

LuxonEngine::Rendering::Vulkan::VulkanBuffer::~VulkanBuffer()
{
	Release();
}

void LuxonEngine::Rendering::Vulkan::VulkanBuffer::Release()
{
	if (m_buffer != VK_NULL_HANDLE) {
		vkDestroyBuffer(m_device, m_buffer, nullptr);
		m_buffer = VK_NULL_HANDLE;
	}

	if (m_memory != VK_NULL_HANDLE) {
		vkFreeMemory(m_device, m_memory, nullptr);
		m_memory = VK_NULL_HANDLE;
	}
}

void* LuxonEngine::Rendering::Vulkan::VulkanBuffer::Map()
{
	void* data = nullptr;
	if (vkMapMemory(m_device, m_memory, 0, VK_WHOLE_SIZE, 0, &data) != VK_SUCCESS)
		return nullptr;
	return data;
}

void LuxonEngine::Rendering::Vulkan::VulkanBuffer::Unmap()
{
	vkUnmapMemory(m_device, m_memory);
}
