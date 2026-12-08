#include "pch.h"
#include "DX12EditorGraphicContext.h"
#include "DX12AssetManager.h"
#include "Platform/GraphicWindow.h"
#include "Core/GameEntity.h"
#include "Core/Scene.h"
#include "DX12PipelineFactory.h"
#include "Core/DX12SwapChain.h"
#include "Core/DX12ComputePass.h"
#include "Core/DX12RenderPass.h"
#include "Core/DX12GPUResourceManager.h"
#include "Rendering/RendererSetup/MeshRendererSetup.h"
#include "Rendering/RendererSetup/SplineRendererSetup.h"
#include "Rendering/RendererSetup/SpikeMeshRendererSetup.h"
#include "Rendering/RendererSetup/EditorSurfaceInstanceRendererSetup.h"
#include "Rendering/RendererSetup/EditorOverrideRendererSetup.h"
#include <Rendering/MeshRenderer.h>
#include <Rendering/ShaderRegistery.h>
#include <Rendering/SplineRenderer.h>
#include <Rendering/SpikeMeshRenderer.h>
#include <Rendering/SurfaceInstanceRenderer.h>
#include <Core/Logger.h>
#include "DX12LightManager.h"

bool LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::Initialize(const ComPtr<ID3D12Device10>& device)
{
	m_resourceManager = std::make_shared<DX12GPUResourceManager>(device.Get(), m_bufferCount);

	m_setupRegistry.Register<MeshRenderer, MeshRendererSetup>();
	m_setupRegistry.Register<SplineRenderer, SplineRendererSetup>();
	m_setupRegistry.Register<SpikeMeshRenderer, SpikeMeshRendererSetup>();
	m_setupRegistry.Register<SurfaceInstanceRenderer, EditorSurfaceInstanceRendererSetup>();
	m_overrideSetup = std::make_unique<EditorOverrideRendererSetup>();

	if (m_gpuSwapChain == nullptr || m_passFactory == nullptr)
		return false;

	m_passSequence = m_passFactory->CreatePassSequence();

	if (InitializeDepthBuffer() == false)
		return false;

	return true;
}

void LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::Flush()
{
	if (m_passSequence != nullptr)
		m_passSequence->WaitForIdle();
}

void LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::Detach()
{
	Flush();

	m_passSequence.reset();
	m_computePass.reset();
	m_mainRenderPass.reset();
	m_gpuSwapChain.reset();
}

bool LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::PrepareScene(const ref<Scene>& scene)
{
	m_scene = scene;
	m_overrideMaterial = scene->rtGlobalMaterial;

	if (InitializeCamera(scene->mainCamera, *m_resourceManager) == false)
		return false;

	SceneLightData editorLightData;
	editorLightData.directionalLights.push_back(DirectionalLight{
		.color = Color(1.0f, 1.0f, 1.0f, 1.0f),
		.direction = Vector3(2.0f, -6.0f, 2.0f),
		.intensity = 0.5f,
		});

	if (InitializeLight(editorLightData, *m_resourceManager) == false)
		return false;

	UploadTexturesAndMeshes(scene);
	InitializeEntityGPUData(scene->entities, *m_resourceManager);

	return InitializePipelines();
}

void LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::Render()
{
	if (m_gpuSwapChain->AcquireNextImage() == false)
		return;

	m_resourceManager->BeginFrame();

	// Sync entity list before updating GPU data
	if (m_scene)
		SyncEntities();

	UpdateDataHeaps();

	m_setupRegistry.Update();

	m_passSequence->Execute();
	m_gpuSwapChain->Present();
}

bool LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::InitializeDepthBuffer()
{
	Ptr<GPUDepthTexture> depthTexture = m_resourceManager->CreateDepthTexture(GPUTextureDesc{
		.width = m_window->GetWidth(),
		.height = m_window->GetHeight(),
		.format = ToGPUFormat(m_depthFormat),
		.name = L"Editor Depth Texture",
		});
	m_depthTexture.reset(static_cast<DX12DepthTexture*>(depthTexture.release()));

	return m_depthTexture != nullptr;
}

bool LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::InitializeMainRenderPass()
{
	GPURenderPassParams params;
	params.depthTarget = m_depthTexture.get();
	params.clearColors = { { m_backgroundColor[0], m_backgroundColor[1], m_backgroundColor[2], m_backgroundColor[3] } };

	m_mainRenderPass = m_passFactory->CreateRenderPass(m_gpuSwapChain.get(), params);

	if (m_mainRenderPass == nullptr) {
		Logger::LogError("Failed to initialize the main render pass");
		return false;
	}

	return true;
}

bool LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::CompilePassSequence()
{
	m_passSequence->Clear();
	m_passSequence->SetSwapChain(m_gpuSwapChain.get());

	m_passSequence->AddPass(m_computePass.get());
	m_passSequence->AddPass(m_mainRenderPass.get());

	if (m_passSequence->Compile() == false) {
		Logger::LogError("Failed to create the resource barriers of the passes");
		return false;
	}

	return true;
}

bool LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::InitializePipelines()
{
	m_passSequence->Clear();
	m_setupRegistry.Teardown();

	if (InitializeMainRenderPass() == false)
		return false;

	m_computePass = m_passFactory->CreateComputePass();

	RunRendererSetups();

	return CompilePassSequence();
}

void LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::RunRendererSetups()
{
	m_setupContext = GPURendererSetupContext();
	m_setupContext.pipelineFactory = m_pipelineFactory.get();
	m_setupContext.resourceFactory = m_resourceManager.get();
	m_setupContext.assetManager = m_assetManager.get();
	m_setupContext.getInternalProgram = [this](const std::string& identifier) { return GetInternalProgram(identifier); };
	m_setupContext.renderWidth = m_window->GetWidth();
	m_setupContext.renderHeight = m_window->GetHeight();
	m_setupContext.depthFormat = ToGPUFormat(m_depthFormat);
	m_setupContext.mainRenderTargetFormat = m_gpuSwapChain->GetFormat();
	m_setupContext.solidCullMode = GPUCullMode::Front;
	m_setupContext.backgroundColor = { m_backgroundColor[0], m_backgroundColor[1], m_backgroundColor[2], m_backgroundColor[3] };
	m_setupContext.cameraBuffer = m_cameraBuffer.get();
	m_setupContext.lightBuffer = m_lightManager.GetBuffer();
	m_setupContext.sceneEntities = &m_scene->entities;
	m_setupContext.passFactory = m_passFactory;
	m_setupContext.computePass = m_computePass.get();
	m_setupContext.mainRenderPass = m_mainRenderPass.get();

	std::vector<GPURendererEntity> rendererEntities;
	std::vector<GPURendererEntity> overrideEntities;
	m_allEntities.clear();

	for (auto& entityGpu : m_entityGPUData) {
		auto renderer = entityGpu.gameEntity->GetRenderer();
		GPURendererEntity rendererEntity{ entityGpu.gameEntity.get(), renderer.get(), entityGpu.transformBuffer.get() };

		m_allEntities.push_back(rendererEntity);

		if (renderer != nullptr)
			rendererEntities.push_back(rendererEntity);

		if (renderer == nullptr || renderer->GetTypeId() != MeshRenderer::StaticTypeId())
			overrideEntities.push_back(rendererEntity);
	}

	m_setupContext.allEntities = std::span<const GPURendererEntity>(m_allEntities);

	m_setupRegistry.Setup(rendererEntities, m_setupContext);

	m_overrideSetup->SetOverrideMaterial(m_overrideMaterial.get());
	m_overrideSetup->Setup(overrideEntities, m_setupContext);
}

ref<LuxonEngine::Rendering::ShaderProgram> LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::GetInternalProgram(const std::string& identifier) const
{
	if (m_shaderProgramRegistery == nullptr)
		return nullptr;

	ShaderProgram* program = m_shaderProgramRegistery->GetShaderProgram(identifier);
	if (program == nullptr)
		return nullptr;

	return ref<ShaderProgram>(program, [](ShaderProgram*) {});
}

void LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::SyncEntities()
{
	const auto& sceneEntities = m_scene->entities;

	// Collect current entity set
	std::set<ref<GameEntity>> currentSet(sceneEntities.begin(), sceneEntities.end());
	std::set<ref<GameEntity>> existingSet;
	for (auto& gpuData : m_entityGPUData)
		existingSet.insert(gpuData.gameEntity);

	// Check for any difference
	/*if (currentSet == existingSet)
		return;*/

	// Find removed entities
	std::vector<ref<GameEntity>> removed;
	for (auto& e : existingSet)
		if (currentSet.find(e) == currentSet.end())
			removed.push_back(e);

	// Find added entities
	std::vector<ref<GameEntity>> added;
	for (auto& e : currentSet)
		if (existingSet.find(e) == existingSet.end())
			added.push_back(e);

	// Remove stale GPU data
	for (auto& entity : removed) {
		for (auto& gpuData : m_entityGPUData)
			if (gpuData.gameEntity == entity)
				m_resourceManager->Destroy(gpuData.transformBuffer);

		m_entityGPUData.erase(
			std::remove_if(m_entityGPUData.begin(), m_entityGPUData.end(),
				[&entity](const DX12EntityGPUData& d) { return d.gameEntity == entity; }),
			m_entityGPUData.end());
	}

	UploadTexturesAndMeshes(m_scene);
	InitializeEntityGPUData(added, *m_resourceManager);
	// Rebuild pipelines for the full updated entity list
	InitializePipelines();
}
