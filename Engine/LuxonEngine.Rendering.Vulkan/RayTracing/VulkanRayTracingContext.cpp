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
#include "Core/VulkanSwapChain.h"
#include "Core/VulkanPassSequence.h"
#include "Core/VulkanCopyPass.h"
#include "Core/Logger.h"

LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::VulkanRayTracingContext(UInt32 surfaceQueueFamilyIndex, const ref<VulkanPipelineFactory>& pipelineFactory, GPUPassFactory* passFactory, Ptr<GPUSwapChain> swapChain)
    : VulkanGraphicContext(surfaceQueueFamilyIndex),
    m_gpuSwapChain(std::move(swapChain)),
    m_pipelineFactory(pipelineFactory),
    m_passFactory(passFactory)
{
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
    if (m_gpuSwapChain == nullptr || m_passFactory == nullptr)
        return false;

    m_passSequence = m_passFactory->CreatePassSequence();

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
	rayTracingModule->SetExtent(VkExtent2D{ m_gpuSwapChain->GetWidth(), m_gpuSwapChain->GetHeight() });

	BindRayTracingBuffers(*rayTracingModule, scene->entities, m_transformBuffers, m_meshStorageBuffers);

	rayTracingModule->SetImage(HLSL_RT_OUTPUT_TEXTURE_NAME, m_outputTexture->GetView());

	return BuildPassSequence();
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::Render()
{
    UpdateCameraBuffer();
    UpdateTransforms();

    auto* swapChain = static_cast<VulkanSwapChain*>(m_gpuSwapChain.get());

    vkResetFences(m_logicDevice, 1, &m_fence);

    if (swapChain->AcquireNextImage() == false) {
        Resize(swapChain->GetWidth(), swapChain->GetHeight());
        return; // skip this frame
    }

    UInt32 imageIndex = swapChain->GetCurrentBackBufferIndex();

    vkResetCommandBuffer(m_commandBuffer, 0);

    VkCommandBufferBeginInfo beginInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .pNext = nullptr,
        .flags = 0,
        .pInheritanceInfo = nullptr,
    };

    vkBeginCommandBuffer(m_commandBuffer, &beginInfo);

    static_cast<VulkanCopyPass*>(m_copyPass.get())->SetImageIndex(imageIndex);
    static_cast<VulkanPassSequence*>(m_passSequence.get())->Execute(m_commandBuffer, imageIndex);

    vkEndCommandBuffer(m_commandBuffer);

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSemaphore imageAvailableSemaphore = swapChain->GetImageAvailableSemaphore();
    VkSemaphore renderFinishedSemaphore = swapChain->GetRenderFinishedSemaphore();

    VkSubmitInfo submitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .pNext = nullptr,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &imageAvailableSemaphore,
        .pWaitDstStageMask = &waitStage,
        .commandBufferCount = 1,
        .pCommandBuffers = &m_commandBuffer,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &renderFinishedSemaphore,
    };

    vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, m_fence);

    bool presented = swapChain->Present();

    vkWaitForFences(m_logicDevice, 1, &m_fence, VK_TRUE, 20000);

    if (presented == false)
        Resize(swapChain->GetWidth(), swapChain->GetHeight());
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::Detach()
{
    m_passSequence.reset();
    m_computePass.reset();
    m_copyPass.reset();

    VulkanGraphicContext::Detach();

    m_gpuSwapChain.reset();
}

void LuxonEngine::Rendering::Vulkan::RayTracing::VulkanRayTracingContext::Resize(UInt32 width, UInt32 height)
{
    DestroyOutputImage();

    m_passSequence->Clear();
    m_copyPass.reset();
    m_computePass.reset();

    m_gpuSwapChain->Resize(width, height);

    CreateOutputImage();

    if (m_rayTracingModule != nullptr) {
        auto* rayTracingModule = static_cast<VulkanRayTracingPipelineModule*>(m_rayTracingModule.get());
        rayTracingModule->SetExtent(VkExtent2D{ m_gpuSwapChain->GetWidth(), m_gpuSwapChain->GetHeight() });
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
        .width = m_gpuSwapChain->GetWidth(),
        .height = m_gpuSwapChain->GetHeight(),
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
	m_passSequence->Clear();

	m_computePass = m_passFactory->CreateComputePass();
	m_computePass->AddPipeline(m_rayTracingModule.get());
	m_computePass->Use(m_outputTexture.get(), GPUResourceUsage::UnorderedAccess, GPUShaderStage::RayTracing);

	m_copyPass = m_passFactory->CreateCopyPass(m_gpuSwapChain.get());
	m_copyPass->CopyTextureToBackBuffer(m_outputTexture.get());

	m_passSequence->SetSwapChain(m_gpuSwapChain.get());
	m_passSequence->AddPass(m_computePass.get());
	m_passSequence->AddPass(m_copyPass.get());

	if (m_passSequence->Compile() == false) {
		Logger::LogError("Failed to create the resource barriers of the ray tracing passes");
		return false;
	}

	return true;
}
