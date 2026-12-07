#include "vulkan-pch.h"
#include "VulkanRayTracingContext.h"
#include <set>
#include "Core/GameEntity.h"
#include "Rendering/RayTracingComponent.h"
#include "Core/Scene.h"
#include "Core/VulkanAssetManager.h"
#include "RayTracing/VulkanRayTracingPipelineModule.h"
#include "Core/VulkanBufferFactory.h"
#include "Core/VulkanDeviceManager.h"
#include "Core/Transform.h"
#include "Core/VulkanUtilities.h"
#include "Core/VulkanPipelineFactory.h"
#include "Core/Logger.h"

LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::VulkanRayTracingContext(const VkInstance vkInstance, UInt32 surfaceQueueFamilyIndex, const ref<Platform::GraphicWindow>& window, const ref<VulkanPipelineFactory>& pipelineFactory)
    : VulkanGraphicContext(vkInstance, surfaceQueueFamilyIndex, window),
    m_pipelineFactory(pipelineFactory)
{
    m_swapChainUsageFlags = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
}

LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::~VulkanRayTracingContext()
{
    DestroyOutputImage();
    m_transformBuffers.clear();

    for (auto& storageBuffer : m_meshStorageBuffers)
        vkDestroyBuffer(m_logicDevice, storageBuffer, nullptr);
}

bool LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::Initialize()
{
    if (InitializeSurface() == false)
        return false;

    if (InitializeSwapChain(m_swapChainUsageFlags) == false)
        return false;

    if (InitializeCommandObjects() == false)
        return false;

    if (InitializeFencesAndSemaphores() == false)
        return false;

    CreateOutputImage();

    return true;
}

bool LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::PrepareScene(const ref<Scene>& scene)
{
	UploadMeshes(scene->entities);

	if (InitializeCameraBuffer(scene->mainCamera) == false)
		return false;

	if (InitializeLightBuffer(scene->lightData) == false)
		return false;

    if (CreateEntityTransformBuffers((UInt32)scene->entities.size(), m_transformBuffers) == false)
        return false;

    UInt32 index = 0;
    m_entityGPUList.reserve(scene->entities.size());

    for (auto& entity : scene->entities) {
        m_entityGPUList.push_back({ entity, index });
        index++;
    }

	std::string error;
	GPUPipelineFactory* pipelineFactory = m_pipelineFactory.get();
	m_rayTracingModule = pipelineFactory->CreateRayTracingPipeline(GPURayTracingPipelineProperties{}, scene->rtGlobalMaterial.get(), scene->entities, error);

	if (m_rayTracingModule == nullptr) {
		Logger::LogError("Failed to create the ray tracing pipeline: " + error);
		return false;
	}

	auto* rayTracingModule = static_cast<VulkanRayTracingPipelineModule*>(m_rayTracingModule.get());
	rayTracingModule->SetExtent(m_swapChainCapability.currentExtent);

	BindRayTracingBuffers(*rayTracingModule, scene->entities, m_transformBuffers, m_meshStorageBuffers);

	rayTracingModule->SetImage(HLSL_RT_OUTPUT_TEXTURE_NAME, m_outputTexture->GetView());

	return BuildPassSequence();
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::Render()
{
    UpdateCameraBuffer();
    UpdateTransforms();

    vkResetFences(m_logicDevice, 1, &m_fence);

    UInt32 imageIndex;
    auto acquireResult = vkAcquireNextImageKHR(m_logicDevice, m_swapChain, UINT64_MAX, m_imageAvailableSemaphore, VK_NULL_HANDLE, &imageIndex);

    if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR) {
        Resize(m_swapChainCapability.currentExtent.width, m_swapChainCapability.currentExtent.height);
        return; // skip this frame
    }
    if (acquireResult != VK_SUCCESS && acquireResult != VK_SUBOPTIMAL_KHR) {
        // log error and bail out
        return;
    }

    vkResetCommandBuffer(m_commandBuffer, 0);

    VkCommandBufferBeginInfo beginInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .pNext = nullptr,
        .flags = 0,
        .pInheritanceInfo = nullptr,
    };

    vkBeginCommandBuffer(m_commandBuffer, &beginInfo);

    m_copyPass->SetImageIndex(imageIndex);
    m_passSequence.Execute(m_commandBuffer, imageIndex);

    vkEndCommandBuffer(m_commandBuffer);

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkSubmitInfo submitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .pNext = nullptr,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &m_imageAvailableSemaphore,
        .pWaitDstStageMask = &waitStage,
        .commandBufferCount = 1,
        .pCommandBuffers = &m_commandBuffer,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &m_renderFinishedSemaphore,
    };

    vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, m_fence);

    VkPresentInfoKHR presentInfo{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .pNext = nullptr,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &m_renderFinishedSemaphore,
        .swapchainCount = 1,
        .pSwapchains = &m_swapChain,
        .pImageIndices = &imageIndex,
    };

    vkQueuePresentKHR(m_presentQueue, &presentInfo);
    vkQueueWaitIdle(m_presentQueue);

    vkWaitForFences(m_logicDevice, 1, &m_fence, VK_TRUE, 20000);
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::Resize(UInt32 width, UInt32 height)
{
    DestroyOutputImage();

    RecreateSwapChain(m_swapChainUsageFlags);

    CreateOutputImage();

    if (m_rayTracingModule != nullptr) {
        auto* rayTracingModule = static_cast<VulkanRayTracingPipelineModule*>(m_rayTracingModule.get());
        rayTracingModule->SetExtent(m_swapChainCapability.currentExtent);
        rayTracingModule->SetImage(HLSL_RT_OUTPUT_TEXTURE_NAME, m_outputTexture->GetView());
        BuildPassSequence();
    }
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::UploadMeshes(const std::vector<ref<GameEntity>>& entities)
{
	std::set<ref<Mesh>> uniqueMeshes;

	for (auto& entity : entities) {
		auto rtcomponent = entity->GetRayTracingComponent();

		if (rtcomponent != nullptr)
			uniqueMeshes.insert(rtcomponent->GetMesh());
	}

	m_assetManager->UploadMeshesToGPU(std::vector<ref<Mesh>>(uniqueMeshes.begin(), uniqueMeshes.end()));
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::UpdateTransforms()
{
    for (auto& entityGPU : m_entityGPUList) {
        m_transformData.modelMatrix = entityGPU.gameEntity->GetTransform()->Matrix();
        m_transformData.modelViewMatrix = m_cameraGPU.viewMatrix * m_transformData.modelMatrix;
        m_transformData.rotationMatrix = entityGPU.gameEntity->GetTransform()->RotateMatrix();

        void* transformData = m_transformBuffers[entityGPU.index]->Map();

        std::memcpy(transformData, &m_transformData, sizeof(TransformGPU));

        m_transformBuffers[entityGPU.index]->Unmap();
    }
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::CreateOutputImage()
{
    Ptr<GPUTexture> outputTexture = m_bufferFactory->CreateTexture(GPUTextureDesc{
        .width = m_swapChainCapability.currentExtent.width,
        .height = m_swapChainCapability.currentExtent.height,
        .format = GPUFormat::R32G32B32A32_FLOAT,
        .usage = GPUTextureUsage::UnorderedAccess | GPUTextureUsage::TransferSource | GPUTextureUsage::ShaderResource,
    });
    m_outputTexture.reset(dynamic_cast<VulkanTexture*>(outputTexture.release()));
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::DestroyOutputImage()
{
    m_outputTexture.reset();
}

bool LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::BuildPassSequence()
{
	m_passSequence.Clear();

	m_computePass = std::make_unique<VulkanComputePass>();
	m_computePass->AddPipeline(static_cast<VulkanRayTracingPipelineModule*>(m_rayTracingModule.get()));
	m_computePass->Use(m_outputTexture.get(), VulkanStates::Storage(VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR));

	m_copyPass = std::make_unique<VulkanCopyPass>();
	m_copyPass->Initialize(m_swapChainImages, m_swapChainCapability.currentExtent);
	m_copyPass->CopyTextureToBackBuffer(m_outputTexture.get());

	m_passSequence.SetBackBuffers(m_swapChainImages);
	m_passSequence.AddPass(m_computePass.get());
	m_passSequence.AddPass(m_copyPass.get());

	if (m_passSequence.Compile() == false) {
		Logger::LogError("Failed to create the resource barriers of the ray tracing passes");
		return false;
	}

	return true;
}
