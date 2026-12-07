#include "vulkan-pch.h"
#include "VulkanBufferFactory.h"
#include "VulkanUtilities.h"

LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::VulkanBufferFactory(const VkDevice device, const VkPhysicalDevice physicalDevice)
	:m_device(device), m_physicalDevice(physicalDevice),
	m_uniformFlag(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
{
	vkGetPhysicalDeviceProperties(physicalDevice, &m_physicalDeviceProperties);

	vkGetPhysicalDeviceMemoryProperties(m_physicalDevice, &m_memoryProperties);
}

bool LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateBuffer(UInt32 size, VkBufferUsageFlags usageFlags, VkMemoryPropertyFlags memoryPropertyFlags, VkBuffer* buffers, VkDeviceMemory* memory)
{
	VkBufferCreateInfo bufferCreateInfo{
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.pNext = nullptr,
		.flags = 0,
		.size = size,
		.usage = usageFlags,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.queueFamilyIndexCount = 0,
		.pQueueFamilyIndices = nullptr,
	};

	if (vkCreateBuffer(m_device, &bufferCreateInfo, nullptr, buffers) != VK_SUCCESS)
		return false;

	VkMemoryRequirements bufferMemoryRequirement;
	vkGetBufferMemoryRequirements(m_device, *buffers, &bufferMemoryRequirement);

	VkMemoryAllocateInfo stageAllocInfo{
		.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
		.allocationSize = bufferMemoryRequirement.size,
		.memoryTypeIndex = GetMemoryTypeIndex(&bufferMemoryRequirement, memoryPropertyFlags, &m_memoryProperties),
	};

	if (vkAllocateMemory(m_device, &stageAllocInfo, nullptr, memory) != VK_SUCCESS) {
		return false;
	}

	vkBindBufferMemory(m_device, *buffers, *memory, 0);

	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateBuffer(UInt32 size, UInt32 amount, VkBufferUsageFlags usageFlags, VkMemoryPropertyFlags memoryPropertyFlags, VkBuffer* buffer, VkDeviceMemory* memory, UInt32* stride)
{
	UInt32 alignment = 4;;

	if ((usageFlags & m_uniformFlag) > 0)
		alignment = m_physicalDeviceProperties.limits.minUniformBufferOffsetAlignment;

	if ((usageFlags & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) > 0)
		alignment = m_physicalDeviceProperties.limits.minStorageBufferOffsetAlignment;

	UInt32 objectSize = ALIGN(size, alignment);
	*stride = objectSize;

	VkBufferCreateInfo bufferCreateInfo{
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.pNext = nullptr,
		.flags = 0,
		.size = objectSize * amount,
		.usage = usageFlags,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.queueFamilyIndexCount = 0,
		.pQueueFamilyIndices = nullptr,
	};

	if (vkCreateBuffer(m_device, &bufferCreateInfo, nullptr, buffer) != VK_SUCCESS)
		return false;

	VkMemoryRequirements bufferMemoryRequirement;
	vkGetBufferMemoryRequirements(m_device, *buffer, &bufferMemoryRequirement);

	VkMemoryAllocateInfo stageAllocInfo{
		.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
		.allocationSize = bufferMemoryRequirement.size,
		.memoryTypeIndex = GetMemoryTypeIndex(&bufferMemoryRequirement, memoryPropertyFlags, &m_memoryProperties),
	};

	if (vkAllocateMemory(m_device, &stageAllocInfo, nullptr, memory) != VK_SUCCESS) {
		return false;
	}

	vkBindBufferMemory(m_device, *buffer, *memory, 0);

	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateBuffer(UInt32 size, VkBufferUsageFlags usageFlags, VkMemoryPropertyFlags memoryPropertyFlags, const void* pAllocNext, VkBuffer* buffer, VkDeviceMemory* memory)
{
	VkBufferCreateInfo bufferCreateInfo{
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.pNext = nullptr,
		.flags = 0,
		.size = size,
		.usage = usageFlags,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.queueFamilyIndexCount = 0,
		.pQueueFamilyIndices = nullptr,
	};

	vkCreateBuffer(m_device, &bufferCreateInfo, nullptr, buffer);

	VkMemoryRequirements memReq;
	vkGetBufferMemoryRequirements(m_device, *buffer, &memReq);

	VkMemoryAllocateInfo scratchAlloc{
		.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
		.pNext = pAllocNext,
		.allocationSize = memReq.size,
		.memoryTypeIndex = GetMemoryTypeIndex(&memReq, memoryPropertyFlags, &m_memoryProperties),
	};

	vkAllocateMemory(m_device, &scratchAlloc, nullptr, memory);
	vkBindBufferMemory(m_device, *buffer, *memory, 0);
	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateImage(const VkImageCreateInfo* imageCreateInfo, VkMemoryPropertyFlags memoryPropertyFlags, VkImage* image, VkDeviceMemory* memory)
{
	vkCreateImage(m_device, imageCreateInfo, nullptr, image);

	// Allocate memory
	VkMemoryRequirements memReq;
	vkGetImageMemoryRequirements(m_device, *image, &memReq);

	VkMemoryAllocateInfo allocInfo{
	.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
	.allocationSize = memReq.size,
	.memoryTypeIndex = GetMemoryTypeIndex(&memReq, memoryPropertyFlags, &m_memoryProperties),
	};

	vkAllocateMemory(m_device, &allocInfo, nullptr, memory);
	vkBindImageMemory(m_device, *image, *memory, 0);
	return true;
}

Ptr<LuxonEngine::Rendering::Vulkan::VulkanBuffer> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateBuffer(const VulkanBufferDesc& desc, UInt32 size, VkBufferUsageFlags usage)
{
	VkMemoryPropertyFlags memoryProperties = desc.memoryType == VulkanMemoryType::Upload
		? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
		: VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

	VkBuffer buffer = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;

	if (!CreateBuffer(size, usage, memoryProperties, &buffer, &memory)) {
		if (buffer != VK_NULL_HANDLE)
			vkDestroyBuffer(m_device, buffer, nullptr);
		return nullptr;
	}

	return std::make_unique<VulkanBuffer>(m_device, buffer, memory, size);
}

namespace {
	bool GetDepthAspect(VkFormat format, VkImageAspectFlags& aspect)
	{
		switch (format) {
		case VK_FORMAT_D16_UNORM:
		case VK_FORMAT_X8_D24_UNORM_PACK32:
		case VK_FORMAT_D32_SFLOAT:
			aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
			return true;
		case VK_FORMAT_D16_UNORM_S8_UINT:
		case VK_FORMAT_D24_UNORM_S8_UINT:
		case VK_FORMAT_D32_SFLOAT_S8_UINT:
			aspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
			return true;
		default:
			return false;
		}
	}
}

bool LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateImageView(VkImage image, VkFormat format, VkImageAspectFlags aspect, UInt32 mipLevels, VkImageView& view)
{
	VkImageViewCreateInfo viewInfo{
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = image,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = format,
		.subresourceRange = {
			.aspectMask = aspect,
			.baseMipLevel = 0,
			.levelCount = mipLevels,
			.baseArrayLayer = 0,
			.layerCount = 1,
		},
	};

	return vkCreateImageView(m_device, &viewInfo, nullptr, &view) == VK_SUCCESS;
}

bool LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateTextureResource(const VulkanTextureDesc& desc, VkImageUsageFlags usage, VkImageAspectFlags viewAspect, VkImage& image, VkDeviceMemory& memory, VkImageView& view)
{
	image = VK_NULL_HANDLE;
	memory = VK_NULL_HANDLE;
	view = VK_NULL_HANDLE;

	VkImageCreateInfo imageInfo{
		.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D,
		.format = desc.format,
		.extent = { desc.width, desc.height, 1 },
		.mipLevels = desc.mipLevels,
		.arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_OPTIMAL,
		.usage = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
	};

	CreateImage(&imageInfo, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &image, &memory);

	bool success = image != VK_NULL_HANDLE && memory != VK_NULL_HANDLE;

	if (success && (usage & (VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT)))
		success = CreateImageView(image, desc.format, viewAspect, desc.mipLevels, view);

	if (!success) {
		VulkanTexture cleanup(m_device, image, memory, view, desc.width, desc.height, desc.format);
		image = VK_NULL_HANDLE;
		memory = VK_NULL_HANDLE;
		view = VK_NULL_HANDLE;
	}

	return success;
}

namespace {
	LuxonEngine::Rendering::Vulkan::VulkanBufferDesc ToVulkanBufferDesc(const LuxonEngine::Rendering::GPUBufferDesc& desc, VkBufferUsageFlags& usage)
	{
		using namespace LuxonEngine::Rendering;
		usage = 0;
		if (HasFlag(desc.usage, GPUBufferUsage::UnorderedAccess))
			usage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
		if (HasFlag(desc.usage, GPUBufferUsage::VertexBuffer))
			usage |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
		if (HasFlag(desc.usage, GPUBufferUsage::TransferSource))
			usage |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
		if (HasFlag(desc.usage, GPUBufferUsage::TransferDestination))
			usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;

		LuxonEngine::Rendering::Vulkan::VulkanBufferDesc result;
		result.memoryType = desc.memoryType == GPUMemoryType::Upload ? LuxonEngine::Rendering::Vulkan::VulkanMemoryType::Upload : LuxonEngine::Rendering::Vulkan::VulkanMemoryType::GPUOnly;
		result.usage = usage;
		return result;
	}

	LuxonEngine::Rendering::Vulkan::VulkanTextureDesc ToVulkanTextureDesc(const LuxonEngine::Rendering::GPUTextureDesc& desc)
	{
		using namespace LuxonEngine::Rendering;
		LuxonEngine::Rendering::Vulkan::VulkanTextureDesc result;
		result.width = desc.width;
		result.height = desc.height;
		result.mipLevels = desc.mipLevels;
		result.format = LuxonEngine::Rendering::Vulkan::ToVkFormat(desc.format);
		if (HasFlag(desc.usage, GPUTextureUsage::ShaderResource))
			result.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
		if (HasFlag(desc.usage, GPUTextureUsage::UnorderedAccess))
			result.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
		if (HasFlag(desc.usage, GPUTextureUsage::TransferSource))
			result.usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
		if (HasFlag(desc.usage, GPUTextureUsage::TransferDestination))
			result.usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
		return result;
	}
}

Ptr<LuxonEngine::Rendering::GPUBuffer> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateStructuredBuffer(const GPUBufferDesc& desc, UInt32 stride, UInt32 count)
{
	VkBufferUsageFlags usage;
	const VulkanBufferDesc vulkanDesc = ToVulkanBufferDesc(desc, usage);
	return CreateBuffer(vulkanDesc, stride * count, usage | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
}

Ptr<LuxonEngine::Rendering::GPUBuffer> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateConstantBuffer(const GPUBufferDesc& desc, UInt32 size)
{
	VkBufferUsageFlags usage;
	const VulkanBufferDesc vulkanDesc = ToVulkanBufferDesc(desc, usage);
	const UInt32 alignment = static_cast<UInt32>(m_physicalDeviceProperties.limits.minUniformBufferOffsetAlignment);
	const UInt32 alignedSize = (size + alignment - 1) / alignment * alignment;
	return CreateBuffer(vulkanDesc, alignedSize, usage | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
}

Ptr<LuxonEngine::Rendering::GPUTexture> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateTexture(const GPUTextureDesc& desc)
{
	return CreateTexture(ToVulkanTextureDesc(desc));
}

Ptr<LuxonEngine::Rendering::GPURenderTexture> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateRenderTexture(const GPUTextureDesc& desc)
{
	return CreateRenderTexture(ToVulkanTextureDesc(desc));
}

Ptr<LuxonEngine::Rendering::GPUDepthTexture> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateDepthTexture(const GPUTextureDesc& desc)
{
	return CreateDepthTexture(ToVulkanTextureDesc(desc));
}

Ptr<LuxonEngine::Rendering::Vulkan::VulkanTexture> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateTexture(const VulkanTextureDesc& desc)
{
	if (desc.width == 0 || desc.height == 0 || desc.format == VK_FORMAT_UNDEFINED)
		return nullptr;

	VkImage image;
	VkDeviceMemory memory;
	VkImageView view;
	if (!CreateTextureResource(desc, desc.usage, VK_IMAGE_ASPECT_COLOR_BIT, image, memory, view))
		return nullptr;

	return std::make_unique<VulkanTexture>(m_device, image, memory, view, desc.width, desc.height, desc.format);
}

Ptr<LuxonEngine::Rendering::Vulkan::VulkanRenderTexture> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateRenderTexture(const VulkanTextureDesc& desc)
{
	if (desc.width == 0 || desc.height == 0 || desc.format == VK_FORMAT_UNDEFINED)
		return nullptr;

	VkImage image;
	VkDeviceMemory memory;
	VkImageView view;
	if (!CreateTextureResource(desc, desc.usage | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT, image, memory, view))
		return nullptr;

	VkImageView attachmentView;
	if (!CreateImageView(image, desc.format, VK_IMAGE_ASPECT_COLOR_BIT, 1, attachmentView)) {
		VulkanTexture cleanup(m_device, image, memory, view, desc.width, desc.height, desc.format);
		return nullptr;
	}

	return std::make_unique<VulkanRenderTexture>(m_device, image, memory, view, desc.width, desc.height, desc.format, attachmentView);
}

Ptr<LuxonEngine::Rendering::Vulkan::VulkanDepthTexture> LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::CreateDepthTexture(const VulkanTextureDesc& desc)
{
	if (desc.width == 0 || desc.height == 0)
		return nullptr;

	VkImageAspectFlags attachmentAspect;
	if (!GetDepthAspect(desc.format, attachmentAspect))
		return nullptr;

	// A depth stencil cannot also be a color attachment or storage image. Sampling reads the depth aspect only.
	const VkImageUsageFlags usage = (desc.usage | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
		& ~(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_STORAGE_BIT);

	VkImage image;
	VkDeviceMemory memory;
	VkImageView view;
	if (!CreateTextureResource(desc, usage, VK_IMAGE_ASPECT_DEPTH_BIT, image, memory, view))
		return nullptr;

	VkImageView attachmentView;
	if (!CreateImageView(image, desc.format, attachmentAspect, 1, attachmentView)) {
		VulkanTexture cleanup(m_device, image, memory, view, desc.width, desc.height, desc.format);
		return nullptr;
	}

	return std::make_unique<VulkanDepthTexture>(m_device, image, memory, view, desc.width, desc.height, desc.format, attachmentView);
}

UInt32 LuxonEngine::Rendering::Vulkan::VulkanBufferFactory::GetMemoryTypeIndex(const VkMemoryRequirements* memoryRequirement, VkMemoryPropertyFlags targetFlags, const VkPhysicalDeviceMemoryProperties* memoryProperties)
{
	for (UInt32 i = 0; i < memoryProperties->memoryTypeCount; i++) {
		if ((memoryRequirement->memoryTypeBits & (1 << i)) && (memoryProperties->memoryTypes[i].propertyFlags & targetFlags) == targetFlags) {
			return i;
		}
	}

	return UINT32_MAX;
}
