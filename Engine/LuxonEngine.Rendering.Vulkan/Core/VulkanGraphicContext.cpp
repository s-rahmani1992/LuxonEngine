#include "vulkan-pch.h"
#include "VulkanGraphicContext.h"
#include "VulkanMeshController.h"
#include "RayTracing/VulkanRayTracingPipelineModule.h"
#include "Core/GameEntity.h"
#include "Core/Mesh.h"
#include "Rendering/RayTracingComponent.h"
#include "Rendering/ShaderInternalNames.h"
#include "Platform/GraphicWindow.h"
#include "Core/Scene.h"
#include "VulkanBufferFactory.h"
#include "Core/Transform.h"
#include "VulkanUtilities.h"
#include "VulkanAssetManager.h"
#include "VulkanShaderCompiler.h"
#include "Core/VulkanDeviceManager.h"

LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::VulkanGraphicContext(const VkInstance vkInstance, UInt32 surfaceQueueFamilyIndex, const ref<Platform::GraphicWindow>& window)
	:m_instance(vkInstance), 
	m_logicDevice(VulkanDeviceManager::Instance()->GetGraphicDevice()),
	m_physicalDevice(VulkanDeviceManager::Instance()->GetPhysicalDevice()),
	m_graphicsQueueFamilyIndex(VulkanDeviceManager::Instance()->GetGraphicsQueueFamilyIndex()), m_window(window)
	, m_bufferFactory(VulkanDeviceManager::Instance()->GetBufferFactory())
{
	vkGetDeviceQueue(m_logicDevice, m_graphicsQueueFamilyIndex, 0, &m_graphicsQueue);
	vkGetDeviceQueue(m_logicDevice, surfaceQueueFamilyIndex, 0, &m_presentQueue);
}

LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::~VulkanGraphicContext()
{
	vkQueueWaitIdle(m_graphicsQueue);
	vkQueueWaitIdle(m_presentQueue);
	
	vkDestroySemaphore(m_logicDevice, m_imageAvailableSemaphore, nullptr);
	vkDestroySemaphore(m_logicDevice, m_renderFinishedSemaphore, nullptr);
	vkDestroyFence(m_logicDevice, m_fence, nullptr);
	vkDestroyCommandPool(m_logicDevice, m_commandPool, nullptr);

	DestroySwapChainResources();
}

void LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::Flush()
{
	vkQueueWaitIdle(m_graphicsQueue);
	vkQueueWaitIdle(m_presentQueue);
}

void LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::RegisterAssetManager(const ref<GPUAssetManager>& assetManager)
{
	m_assetManager = std::dynamic_pointer_cast<VulkanAssetManager>(assetManager);
}

void LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::RegisterShaderRegistery(const ref<ShaderCompiler>& shaderRegistery)
{
	m_shaderRegistery = std::dynamic_pointer_cast<VulkanShaderCompiler>(shaderRegistery);
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::CreateEntityTransformBuffers(UInt32 count, std::vector<Ptr<GPUBuffer>>& transformBuffers)
{
	transformBuffers.clear();
	transformBuffers.reserve(count);

	GPUResourceFactory* resourceFactory = m_bufferFactory.get();

	for (UInt32 i = 0; i < count; i++) {
		Ptr<GPUBuffer> buffer = resourceFactory->CreateStructuredBuffer<TransformGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload }, 1);

		if (buffer == nullptr)
			return false;

		transformBuffers.push_back(std::move(buffer));
	}

	return true;
}

VkBuffer LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::GetVkBuffer(const Ptr<GPUBuffer>& buffer)
{
	return static_cast<VulkanBuffer*>(buffer.get())->GetBuffer();
}

void LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::BindRayTracingBuffers(RayTracing::VulkanRayTracingPipelineModule& rayTracingModule, const std::vector<ref<GameEntity>>& entities,
	const std::vector<Ptr<GPUBuffer>>& transformBuffers, std::vector<VkBuffer>& meshStorageBuffers)
{
	rayTracingModule.SetBuffer(INTERNAL_CAMERA_DATA_NAME, GetVkBuffer(m_cameraBuffer));
	rayTracingModule.SetBuffer(INTERNAL_LIGHT_DATA_NAME, GetVkBuffer(m_lightBuffer));

	for (UInt32 i = 0; i < entities.size(); i++) {
		auto rtComponent = entities[i]->GetRayTracingComponent();

		if (rtComponent == nullptr)
			continue;

		auto meshController = std::dynamic_pointer_cast<VulkanMeshController>(rtComponent->GetMesh()->GetGPUHandle());

		if (meshController == nullptr)
			continue;

		GameEntity* entity = entities[i].get();

		VkBuffer vertexStorageBuffer = meshController->CreateVertexStorageBuffer();
		VkBuffer indexStorageBuffer = meshController->CreateIndexStorageBuffer();
		meshStorageBuffers.push_back(vertexStorageBuffer);
		meshStorageBuffers.push_back(indexStorageBuffer);

		rayTracingModule.SetEntityBuffer(entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, GetVkBuffer(transformBuffers[i]));
		rayTracingModule.SetEntityBuffer(entity, INTERNAL_VERTEX_BUFFER_NAME, vertexStorageBuffer);
		rayTracingModule.SetEntityBuffer(entity, INTERNAL_INDEX_BUFFER_NAME, indexStorageBuffer);
	}
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::InitializeLightBuffer(const SceneLightData& lightData)
{
	GPUResourceFactory* resourceFactory = m_bufferFactory.get();
	m_lightBuffer = resourceFactory->CreateConstantBuffer<LightGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });

	if (m_lightBuffer == nullptr)
		return false;

	m_lightStride = static_cast<UInt32>(m_lightBuffer->GetSize());

	const LightGPU lightGPU = MakeLightGPU(lightData);
	void* data = m_lightBuffer->Map();
	std::memcpy(data, &lightGPU, sizeof(LightGPU));
	m_lightBuffer->Unmap();
	return true;
}

void LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::UpdateCameraBuffer()
{
	void* data;
	m_cameraGPU.inverseProjectionMatrix = m_camera->GetTransform()->Matrix() * m_camera->InverseProjectionMatrix();
	m_cameraGPU.viewMatrix = m_camera->ViewMatrix();
	m_cameraGPU.position = m_camera->GetTransform()->Position();
	m_cameraGPU.projectionMatrix = m_camera->ProjectionMatrix();
	m_cameraGPU.projectionMatrix.SetValue(1, 1, -m_cameraGPU.projectionMatrix(1, 1));


	data = m_cameraBuffer->Map();
	std::memcpy(data, &m_cameraGPU, sizeof(CameraGPU));
	m_cameraBuffer->Unmap();
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::InitializeSurface()
{
	VkWin32SurfaceCreateInfoKHR surfaceCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
		.hinstance = GetModuleHandle(nullptr),
		.hwnd = m_window->GetHandle(),
	};

	VkResult result = vkCreateWin32SurfaceKHR(m_instance, &surfaceCreateInfo, nullptr, &m_surface);

	if (result != VK_SUCCESS)
		return false;

	uint32_t formatCount;
	std::vector<VkSurfaceFormatKHR> formats;
	vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, nullptr);
	formats.resize(formatCount);
	vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, formats.data());

	for (const auto& availableFormat : formats) {
		if (availableFormat.format == VK_FORMAT_R8G8B8A8_UNORM && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
			m_swapChainFormat = availableFormat;
			break;
		}
	}

	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_physicalDevice, m_surface, &m_swapChainCapability);
	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::InitializeSwapChain(VkImageUsageFlags useFlag, VkSwapchainKHR oldSwapchain)
{
	// Create Swap Chain
	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_physicalDevice, m_surface, &m_swapChainCapability);

	VkSwapchainCreateInfoKHR swapChainCreateInfo{
		.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
		.pNext = nullptr,
		.flags = 0,
		.surface = m_surface,
		.minImageCount = m_swapChainCapability.minImageCount,
		.imageFormat = m_swapChainFormat.format,
		.imageColorSpace = m_swapChainFormat.colorSpace,
		.imageExtent = m_swapChainCapability.currentExtent,
		.imageArrayLayers = 1,
		.imageUsage = useFlag,
		.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.queueFamilyIndexCount = 0,
		.pQueueFamilyIndices = nullptr,
		.preTransform = m_swapChainCapability.currentTransform,
		.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
		.presentMode = VK_PRESENT_MODE_FIFO_KHR,
		.clipped = VK_TRUE,
		.oldSwapchain = oldSwapchain,
	};

	auto result = vkCreateSwapchainKHR(m_logicDevice, &swapChainCreateInfo, nullptr, &m_swapChain);

	if (result != VK_SUCCESS)
		return false;

	// Create Image Views for Swap chain images
	UInt32 imageCount;
	vkGetSwapchainImagesKHR(m_logicDevice, m_swapChain, &imageCount, nullptr);
	m_swapChainImages.resize(imageCount);
	vkGetSwapchainImagesKHR(m_logicDevice, m_swapChain, &imageCount, m_swapChainImages.data());
	m_swapChainImageViews.resize(imageCount);

	for (UInt32 i = 0; i < m_swapChainImages.size(); i++) {
		VkImageViewCreateInfo imageViewCreateInfo{
			.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0, // TODO Check if any flags are needed
			.image = m_swapChainImages[i],
			.viewType = VK_IMAGE_VIEW_TYPE_2D,
			.format = m_swapChainFormat.format,
			.components = {
				.r = VK_COMPONENT_SWIZZLE_IDENTITY,
				.g = VK_COMPONENT_SWIZZLE_IDENTITY,
				.b = VK_COMPONENT_SWIZZLE_IDENTITY,
				.a = VK_COMPONENT_SWIZZLE_IDENTITY,
			},
			.subresourceRange = {
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1,
			},
		};

		vkCreateImageView(m_logicDevice, &imageViewCreateInfo, nullptr, &m_swapChainImageViews[i]);
	}
	return true;
}

void LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::DestroySwapChainResources()
{
	for (auto& imageView : m_swapChainImageViews) {
		vkDestroyImageView(m_logicDevice, imageView, nullptr);
	}

	vkDestroySwapchainKHR(m_logicDevice, m_swapChain, nullptr);
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::RecreateSwapChain(VkImageUsageFlags useFlag)
{
	// Wait only for the queues actually used by this context instead of a full
	// vkDeviceWaitIdle, which would needlessly stall every queue on the device.
	Flush();

	VkSwapchainKHR oldSwapChain = m_swapChain;

	// Only tear down the image views here; the old swap chain handle is kept alive
	// and passed as `oldSwapchain` below so the driver can recycle its internal
	// resources (memory, presentation state, etc.) instead of performing a full,
	// expensive re-allocation from scratch.
	for (auto& imageView : m_swapChainImageViews) {
		vkDestroyImageView(m_logicDevice, imageView, nullptr);
	}
	m_swapChainImageViews.clear();
	m_swapChainImages.clear();

	bool result = InitializeSwapChain(useFlag, oldSwapChain);

	// The old swap chain can only be safely destroyed once the new one has been created.
	if (oldSwapChain != VK_NULL_HANDLE) {
		vkDestroySwapchainKHR(m_logicDevice, oldSwapChain, nullptr);
	}

	return result;
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::InitializeCommandObjects()
{
	// Create Command Pool and Command Buffer
	VkCommandPoolCreateInfo poolInfo{
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.pNext = nullptr,
		.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
		.queueFamilyIndex = m_graphicsQueueFamilyIndex,
	};

	auto result = vkCreateCommandPool(m_logicDevice, &poolInfo, nullptr, &m_commandPool);
	if (result != VK_SUCCESS)
		return false;

	VkCommandBufferAllocateInfo allocInfo{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.pNext = nullptr,
		.commandPool = m_commandPool,
		.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
		.commandBufferCount = 1,
	};

	result = vkAllocateCommandBuffers(m_logicDevice, &allocInfo, &m_commandBuffer);
	if (result != VK_SUCCESS)
		return false;

	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::InitializeFencesAndSemaphores()
{
	// Create Fences and Semaphores
	VkSemaphoreCreateInfo semaphoreInfo{
		.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
		.pNext = nullptr,
		.flags = 0, // TODO Check if any flags are needed
	};

	auto result = vkCreateSemaphore(m_logicDevice, &semaphoreInfo, nullptr, &m_imageAvailableSemaphore);
	if (result != VK_SUCCESS)
		return false;

	result = vkCreateSemaphore(m_logicDevice, &semaphoreInfo, nullptr, &m_renderFinishedSemaphore);
	if (result != VK_SUCCESS)
		return false;

	VkFenceCreateInfo fenceInfo{
		.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
		.pNext = nullptr,
		.flags = 0,
	};

	result = vkCreateFence(m_logicDevice, &fenceInfo, nullptr, &m_fence);
	if (result != VK_SUCCESS)
		return false;

	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::InitializeCameraBuffer(const ref<Camera>& camera)
{
	GPUResourceFactory* resourceFactory = m_bufferFactory.get();
	m_cameraBuffer = resourceFactory->CreateConstantBuffer<CameraGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });

	if (m_cameraBuffer == nullptr)
		return false;

	m_cameraStride = static_cast<UInt32>(m_cameraBuffer->GetSize());

	m_camera = camera;
	m_cameraGPU.viewMatrix = m_camera->ViewMatrix();
	m_cameraGPU.projectionMatrix = m_camera->ProjectionMatrix();
	m_cameraGPU.projectionMatrix.SetValue(1, 1, -m_cameraGPU.projectionMatrix(1, 1));
	m_cameraGPU.inverseProjectionMatrix = m_camera->InverseProjectionMatrix();

	return true;
}

void LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::Detach()
{
	vkQueueWaitIdle(m_graphicsQueue);
	vkQueueWaitIdle(m_presentQueue);

	DestroySwapChainResources();
	m_swapChain = VK_NULL_HANDLE;
	m_swapChainImages.clear();
	m_swapChainImageViews.clear();

	if (m_surface != VK_NULL_HANDLE)
	{
		vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
		m_surface = VK_NULL_HANDLE;
	}
}
