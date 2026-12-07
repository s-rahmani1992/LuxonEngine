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

LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::VulkanGraphicContext(UInt32 surfaceQueueFamilyIndex)
	:m_logicDevice(VulkanDeviceManager::Instance()->GetGraphicDevice()),
	m_graphicsQueueFamilyIndex(VulkanDeviceManager::Instance()->GetGraphicsQueueFamilyIndex())
	, m_bufferFactory(VulkanDeviceManager::Instance()->GetBufferFactory())
{
	vkGetDeviceQueue(m_logicDevice, m_graphicsQueueFamilyIndex, 0, &m_graphicsQueue);
	vkGetDeviceQueue(m_logicDevice, surfaceQueueFamilyIndex, 0, &m_presentQueue);
}

LuxonEngine::Rendering::Vulkan::VulkanGraphicContext::~VulkanGraphicContext()
{
	vkQueueWaitIdle(m_graphicsQueue);
	vkQueueWaitIdle(m_presentQueue);
	
	vkDestroyFence(m_logicDevice, m_fence, nullptr);
	vkDestroyCommandPool(m_logicDevice, m_commandPool, nullptr);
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
	VkFenceCreateInfo fenceInfo{
		.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
		.pNext = nullptr,
		.flags = 0,
	};

	auto result = vkCreateFence(m_logicDevice, &fenceInfo, nullptr, &m_fence);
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
}
