#include "vulkan-pch.h"
#include "VulkanEditorGraphicContext.h"
#include "Core/Scene.h"
#include "Core/GameEntity.h"
#include "Core/Mesh.h"
#include "Core/Transform.h"
#include "Rendering/Renderer.h"
#include "Rendering/MeshRenderer.h"
#include "Rendering/SplineRenderer.h"
#include "Rendering/SpikeMeshRenderer.h"
#include "Rendering/SurfaceInstanceRenderer.h"
#include "Rendering/RayTracingComponent.h"
#include "Rendering/ShaderRegistery.h"
#include "VulkanAssetManager.h"
#include "VulkanBufferFactory.h"
#include "VulkanPipelineFactory.h"
#include "VulkanRenderPass.h"
#include "VulkanComputePass.h"
#include "VulkanDepthTexture.h"
#include "RendererSetup/VulkanMeshRendererSetup.h"
#include "RendererSetup/VulkanSplineRendererSetup.h"
#include "RendererSetup/VulkanSpikeMeshRendererSetup.h"
#include "RendererSetup/VulkanEditorSurfaceInstanceRendererSetup.h"
#include "RendererSetup/VulkanEditorOverrideRendererSetup.h"
#include "Core/Logger.h"
#include <set>

LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::VulkanEditorGraphicContext(
	const VkInstance vkInstance, UInt32 surfaceQueueFamilyIndex, const ref<Platform::GraphicWindow>& window,
	const ref<VulkanPipelineFactory>& pipelineFactory, ShaderRegistery* shaderRegistery)
	: VulkanGraphicContext(vkInstance, surfaceQueueFamilyIndex, window)
	, m_shaderProgramRegistery(shaderRegistery)
	, m_pipelineFactory(pipelineFactory)
{
	m_swapChainUsageFlags = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	m_clearColor.color = { 0.2f, 0.4f, 0.6f, 1.0f };
}

LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::~VulkanEditorGraphicContext()
{
	ReleasePasses();
	m_transformBuffers.clear();
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::Initialize()
{
	m_setupRegistry.Register<MeshRenderer, VulkanMeshRendererSetup>();
	m_setupRegistry.Register<SplineRenderer, VulkanSplineRendererSetup>();
	m_setupRegistry.Register<SpikeMeshRenderer, VulkanSpikeMeshRendererSetup>();
	m_setupRegistry.Register<SurfaceInstanceRenderer, VulkanEditorSurfaceInstanceRendererSetup>();
	m_overrideSetup = std::make_unique<VulkanEditorOverrideRendererSetup>();

	if (InitializeSurface() == false)
		return false;

	if (InitializeSwapChain(m_swapChainUsageFlags) == false)
		return false;

	if (InitializeDepthBuffer() == false)
		return false;

	if (InitializeCommandObjects() == false)
		return false;

	if (InitializeFencesAndSemaphores() == false)
		return false;

	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::PrepareScene(const ref<Scene>& scene)
{
	m_scene = scene;
	m_overrideMaterial = scene->rtGlobalMaterial;

	if (InitializeCameraBuffer(scene->mainCamera) == false)
		return false;

	SceneLightData editorLightData;
	editorLightData.directionalLights.push_back(DirectionalLight{
		.color = Color(1.0f, 1.0f, 1.0f, 1.0f),
		.direction = Vector3(2.0f, -6.0f, 2.0f),
		.intensity = 0.5f,
		});

	if (InitializeLightBuffer(editorLightData) == false)
		return false;

	return SyncEntities();
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::Render()
{
	if (m_scene)
		SyncEntities();

	if (m_mainPass == nullptr)
		return;

	UpdateCameraBuffer();
	UpdateEntityTransforms();

	vkResetFences(m_logicDevice, 1, &m_fence);

	UInt32 imageIndex = 0;
	VkResult acquireResult = vkAcquireNextImageKHR(m_logicDevice, m_swapChain, UINT64_MAX,
		m_imageAvailableSemaphore, VK_NULL_HANDLE, &imageIndex);

	if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR) {
		Resize(m_swapChainCapability.currentExtent.width, m_swapChainCapability.currentExtent.height);
		return;
	}
	if (acquireResult != VK_SUCCESS && acquireResult != VK_SUBOPTIMAL_KHR)
		return;

	vkResetCommandBuffer(m_commandBuffer, 0);

	VkCommandBufferBeginInfo beginInfo{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
		.pNext = nullptr,
		.flags = 0,
		.pInheritanceInfo = nullptr,
	};

	vkBeginCommandBuffer(m_commandBuffer, &beginInfo);

	m_setupRegistry.Update();

	m_mainPass->SetImageIndex(imageIndex);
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

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::Resize(UInt32 width, UInt32 height)
{
	ReleasePasses();

	m_depthTexture.reset();

	RecreateSwapChain(m_swapChainUsageFlags);

	InitializeDepthBuffer();

	if (m_scene)
		SyncEntities();
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::SyncEntities()
{
	ReleasePasses();
	m_transformBuffers.clear();

	m_sceneEntities = m_scene->entities;
	UploadMeshesToGPU(m_sceneEntities);

	if (CreateEntityTransformBuffers((UInt32)m_sceneEntities.size(), m_transformBuffers) == false)
		return false;

	m_entityGPUList.clear();
	m_entityGPUList.reserve(m_sceneEntities.size());

	UInt32 index = 0;
	for (auto& entity : m_sceneEntities) {
		m_entityGPUList.push_back({ entity, index });
		index++;
	}

	return InitializePasses();
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::UploadMeshesToGPU(const std::vector<ref<GameEntity>>& entities)
{
	std::set<ref<Mesh>> uniqueMeshes;
	for (auto& entity : entities) {
		auto renderer = entity->GetRenderer();
		if (renderer != nullptr) {
			auto mesh = renderer->GetMesh();

			if (mesh != nullptr)
				uniqueMeshes.insert(mesh);
		}

		auto rtcomponent = entity->GetRayTracingComponent();

		if (rtcomponent != nullptr)
			uniqueMeshes.insert(rtcomponent->GetMesh());
	}
	m_assetManager->UploadMeshesToGPU(std::vector<ref<Mesh>>(uniqueMeshes.begin(), uniqueMeshes.end()));
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::InitializeDepthBuffer()
{
	Ptr<GPUDepthTexture> depthTexture = m_bufferFactory->CreateDepthTexture(GPUTextureDesc{
		.width = m_swapChainCapability.currentExtent.width,
		.height = m_swapChainCapability.currentExtent.height,
		.format = ToGPUFormat(m_depthFormat),
	});
	m_depthTexture.reset(static_cast<VulkanDepthTexture*>(depthTexture.release()));

	return m_depthTexture != nullptr;
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::InitializeRenderPass()
{
	m_mainPass = std::make_unique<VulkanRenderPass>();

	VulkanRenderPassParams params;
	params.clearColors = { { m_clearColor.color.float32[0], m_clearColor.color.float32[1], m_clearColor.color.float32[2], m_clearColor.color.float32[3] } };
	params.depthTarget = m_depthTexture.get();
	params.depthStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

	if (m_mainPass->Initialize(m_logicDevice, m_swapChainFormat.format, m_swapChainCapability.currentExtent, m_swapChainImageViews, params) == false) {
		Logger::LogError("Failed to initialize the main render pass");
		m_mainPass.reset();
		return false;
	}

	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::InitializePasses()
{
	ReleasePasses();

	if (InitializeRenderPass() == false)
		return false;

	m_computePass = std::make_unique<VulkanComputePass>();

	RunRendererSetups();

	return BuildPassSequence();
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::ReleasePasses()
{
	m_passSequence.Clear();
	m_computePass.reset();
	m_mainPass.reset();
	m_setupRegistry.Teardown();

	if (m_overrideSetup != nullptr)
		m_overrideSetup->Teardown();

	DestroyMeshStorageBuffers();
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::RunRendererSetups()
{
	m_rendererEntities.clear();

	std::vector<VulkanRendererEntity> overrideEntities;

	for (auto& entityGPU : m_entityGPUList) {
		auto renderer = entityGPU.gameEntity->GetRenderer();

		VulkanRendererEntity rendererEntity{
			.entity = entityGPU.gameEntity.get(),
			.renderer = renderer.get(),
			.transformBuffer = GetVkBuffer(m_transformBuffers[entityGPU.index]),
		};

		auto* meshRenderer = RendererCast<MeshRenderer>(renderer.get());
		bool isSpline = RendererCast<SplineRenderer>(renderer.get()) != nullptr;
		bool meshWithoutMaterial = meshRenderer != nullptr && meshRenderer->GetMaterial() == nullptr;
		bool meshWithMaterial = meshRenderer != nullptr && meshWithoutMaterial == false;

		if (renderer != nullptr && meshWithoutMaterial == false)
			m_rendererEntities.push_back(rendererEntity);

		if (isSpline == false && meshWithMaterial == false)
			overrideEntities.push_back(rendererEntity);
	}

	m_setupContext = VulkanPassSetupContext();
	m_setupContext.device = m_logicDevice;
	m_setupContext.pipelineFactory = m_pipelineFactory.get();
	m_setupContext.bufferFactory = m_bufferFactory.get();
	m_setupContext.assetManager = m_assetManager.get();
	m_setupContext.getInternalProgram = [this](const std::string& identifier) { return GetInternalProgram(identifier); };
	m_setupContext.renderExtent = m_swapChainCapability.currentExtent;
	m_setupContext.depthFormat = m_depthFormat;
	m_setupContext.mainRenderTargetFormat = ToGPUFormat(m_swapChainFormat.format);
	m_setupContext.backgroundColor = { m_clearColor.color.float32[0], m_clearColor.color.float32[1], m_clearColor.color.float32[2], m_clearColor.color.float32[3] };
	m_setupContext.sceneEntities = &m_sceneEntities;
	m_setupContext.allEntities = std::span<const VulkanRendererEntity>(m_rendererEntities);
	m_setupContext.cameraBuffer = GetVkBuffer(m_cameraBuffer);
	m_setupContext.cameraStride = m_cameraStride;
	m_setupContext.lightBuffer = GetVkBuffer(m_lightBuffer);
	m_setupContext.lightStride = m_lightStride;
	m_setupContext.meshStorageBuffers = &m_meshStorageBuffers;
	m_setupContext.computePass = m_computePass.get();
	m_setupContext.mainRenderPass = m_mainPass.get();

	m_setupRegistry.Setup(m_rendererEntities, m_setupContext);

	m_overrideSetup->SetOverrideMaterial(m_overrideMaterial.get());
	m_overrideSetup->Setup(overrideEntities, m_setupContext);
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::BuildPassSequence()
{
	m_passSequence.Clear();
	m_passSequence.SetBackBuffers(m_swapChainImages);

	m_passSequence.AddPass(m_computePass.get());
	m_passSequence.AddPass(m_mainPass.get());

	if (m_passSequence.Compile() == false) {
		Logger::LogError("Failed to create the resource barriers of the passes");
		return false;
	}

	return true;
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::UpdateEntityTransforms()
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

LuxonEngine::Rendering::ShaderProgram* LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::GetInternalProgram(const std::string& identifier) const
{
	if (m_shaderProgramRegistery == nullptr)
		return nullptr;

	return m_shaderProgramRegistery->GetShaderProgram(identifier);
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::DestroyMeshStorageBuffers()
{
	for (auto& storageBuffer : m_meshStorageBuffers)
		vkDestroyBuffer(m_logicDevice, storageBuffer, nullptr);

	m_meshStorageBuffers.clear();
}
