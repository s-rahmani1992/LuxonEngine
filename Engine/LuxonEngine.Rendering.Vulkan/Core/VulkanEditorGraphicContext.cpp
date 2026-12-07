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
#include "VulkanPassSequence.h"
#include "VulkanDepthTexture.h"
#include "RendererSetup/VulkanMeshRendererSetup.h"
#include "RendererSetup/VulkanSplineRendererSetup.h"
#include "RendererSetup/VulkanSpikeMeshRendererSetup.h"
#include "RendererSetup/VulkanEditorSurfaceInstanceRendererSetup.h"
#include "RendererSetup/VulkanEditorOverrideRendererSetup.h"
#include "Core/Logger.h"
#include "VulkanSwapChain.h"
#include <set>

LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::VulkanEditorGraphicContext(
	UInt32 surfaceQueueFamilyIndex,
	const ref<VulkanPipelineFactory>& pipelineFactory, GPUPassFactory* passFactory, ShaderRegistery* shaderRegistery, Ptr<GPUSwapChain> swapChain)
	: VulkanGraphicContext(surfaceQueueFamilyIndex)
	, m_shaderProgramRegistery(shaderRegistery)
	, m_pipelineFactory(pipelineFactory)
	, m_passFactory(passFactory)
	, m_gpuSwapChain(std::move(swapChain))
{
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

	if (m_gpuSwapChain == nullptr || m_passFactory == nullptr)
		return false;

	m_passSequence = m_passFactory->CreatePassSequence();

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

	auto* swapChain = static_cast<VulkanSwapChain*>(m_gpuSwapChain.get());

	vkResetFences(m_logicDevice, 1, &m_fence);

	if (swapChain->AcquireNextImage() == false) {
		Resize(swapChain->GetWidth(), swapChain->GetHeight());
		return;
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

	m_setupRegistry.Update();

	static_cast<VulkanSwapChainRenderPass*>(m_mainPass.get())->SetImageIndex(imageIndex);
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

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::Detach()
{
	ReleasePasses();

	VulkanGraphicContext::Detach();

	m_gpuSwapChain.reset();
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::Resize(UInt32 width, UInt32 height)
{
	ReleasePasses();

	m_depthTexture.reset();

	m_gpuSwapChain->Resize(width, height);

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
		.width = m_gpuSwapChain->GetWidth(),
		.height = m_gpuSwapChain->GetHeight(),
		.format = ToGPUFormat(m_depthFormat),
	});
	m_depthTexture.reset(static_cast<VulkanDepthTexture*>(depthTexture.release()));

	return m_depthTexture != nullptr;
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::InitializeRenderPass()
{
	GPURenderPassParams params;
	params.clearColors = { { m_clearColor.color.float32[0], m_clearColor.color.float32[1], m_clearColor.color.float32[2], m_clearColor.color.float32[3] } };
	params.depthTarget = m_depthTexture.get();
	params.depthStoreOp = GPUStoreOp::DontCare;

	m_mainPass = m_passFactory->CreateRenderPass(m_gpuSwapChain.get(), params);

	if (m_mainPass == nullptr) {
		Logger::LogError("Failed to initialize the main render pass");
		return false;
	}

	return true;
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::InitializePasses()
{
	ReleasePasses();

	if (InitializeRenderPass() == false)
		return false;

	m_computePass = m_passFactory->CreateComputePass();

	RunRendererSetups();

	return BuildPassSequence();
}

void LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::ReleasePasses()
{
	if (m_passSequence != nullptr)
		m_passSequence->Clear();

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
	m_setupContext.renderExtent = VkExtent2D{ m_gpuSwapChain->GetWidth(), m_gpuSwapChain->GetHeight() };
	m_setupContext.depthFormat = m_depthFormat;
	m_setupContext.mainRenderTargetFormat = m_gpuSwapChain->GetFormat();
	m_setupContext.backgroundColor = { m_clearColor.color.float32[0], m_clearColor.color.float32[1], m_clearColor.color.float32[2], m_clearColor.color.float32[3] };
	m_setupContext.sceneEntities = &m_sceneEntities;
	m_setupContext.allEntities = std::span<const VulkanRendererEntity>(m_rendererEntities);
	m_setupContext.cameraBuffer = GetVkBuffer(m_cameraBuffer);
	m_setupContext.cameraStride = m_cameraStride;
	m_setupContext.lightBuffer = GetVkBuffer(m_lightBuffer);
	m_setupContext.lightStride = m_lightStride;
	m_setupContext.meshStorageBuffers = &m_meshStorageBuffers;
	m_setupContext.passFactory = m_passFactory;
	m_setupContext.computePass = m_computePass.get();
	m_setupContext.mainRenderPass = m_mainPass.get();

	m_setupRegistry.Setup(m_rendererEntities, m_setupContext);

	m_overrideSetup->SetOverrideMaterial(m_overrideMaterial.get());
	m_overrideSetup->Setup(overrideEntities, m_setupContext);
}

bool LuxonEngine::Rendering::Vulkan::VulkanEditorGraphicContext::BuildPassSequence()
{
	m_passSequence->Clear();
	m_passSequence->SetSwapChain(m_gpuSwapChain.get());

	m_passSequence->AddPass(m_computePass.get());
	m_passSequence->AddPass(m_mainPass.get());

	if (m_passSequence->Compile() == false) {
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
