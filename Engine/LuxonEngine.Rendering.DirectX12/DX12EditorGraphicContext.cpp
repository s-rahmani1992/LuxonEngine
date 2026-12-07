#include "pch.h"
#include "DX12EditorGraphicContext.h"
#include "Platform/GraphicWindow.h"
#include "DX12CommandExecuter.h"
#include "Core/GameEntity.h"
#include "Core/Scene.h"
#include "DX12PipelineFactory.h"
#include "Core/DX12SwapChain.h"
#include "Core/DX12PassSequence.h"
#include "Core/DX12ComputePass.h"
#include "Core/DX12RenderPass.h"
#include "Core/DX12GPUResourceManager.h"
#include "RendererSetup/DX12MeshRendererSetup.h"
#include "RendererSetup/DX12SplineRendererSetup.h"
#include "RendererSetup/DX12SpikeMeshRendererSetup.h"
#include "RendererSetup/DX12EditorSurfaceInstanceRendererSetup.h"
#include "RendererSetup/DX12EditorOverrideRendererSetup.h"
#include <Rendering/MeshRenderer.h>
#include <Rendering/ShaderRegistery.h>
#include <Rendering/SplineRenderer.h>
#include <Rendering/SpikeMeshRenderer.h>
#include <Rendering/SurfaceInstanceRenderer.h>
#include <Core/Logger.h>
#include "DX12LightManager.h"

bool LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::Initialize(const ComPtr<ID3D12Device10>& device)
{
	if (InitializeCommandObjects(device) == false)
		return false;

	m_resourceManager = std::make_shared<DX12GPUResourceManager>(device.Get(), m_bufferCount);

	m_setupRegistry.Register<MeshRenderer, DX12MeshRendererSetup>();
	m_setupRegistry.Register<SplineRenderer, DX12SplineRendererSetup>();
	m_setupRegistry.Register<SpikeMeshRenderer, DX12SpikeMeshRendererSetup>();
	m_setupRegistry.Register<SurfaceInstanceRenderer, DX12EditorSurfaceInstanceRendererSetup>();
	m_overrideSetup = std::make_unique<DX12EditorOverrideRendererSetup>();

	if (m_gpuSwapChain == nullptr || m_passFactory == nullptr)
		return false;

	m_passSequence = m_passFactory->CreatePassSequence();

	if (InitializeDepthBuffer() == false)
		return false;

	return true;
}

void LuxonEngine::Rendering::DX12::DX12EditorGraphicContext::Detach()
{
	DX12GraphicContext::Detach();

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

	// Reset Commands
	m_commandAllocator->Reset();
	m_commandList->Reset(m_commandAllocator.Get(), nullptr);

	m_setupRegistry.Update();

	static_cast<DX12PassSequence*>(m_passSequence.get())->Execute(m_commandList.Get());

	m_commandExecuter->ExecuteAndWait(m_commandList.Get());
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
	m_setupContext = DX12PassSetupContext();
	m_setupContext.pipelineFactory = m_pipelineFactory.get();
	m_setupContext.resourceManager = m_resourceManager.get();
	m_setupContext.assetManager = m_assetManager.get();
	m_setupContext.getInternalProgram = [this](const std::string& identifier) { return GetInternalProgram(identifier); };
	m_setupContext.renderWidth = m_window->GetWidth();
	m_setupContext.renderHeight = m_window->GetHeight();
	m_setupContext.depthFormat = m_depthFormat;
	m_setupContext.backgroundColor = { m_backgroundColor[0], m_backgroundColor[1], m_backgroundColor[2], m_backgroundColor[3] };
	m_setupContext.allEntities = std::span<DX12EntityGPUData>(m_entityGPUData);
	m_setupContext.cameraDescriptor = m_cameraBuffer->GetReadHandle();
	m_setupContext.lightDescriptor = m_lightManager.GetDescriptor();
	m_setupContext.passFactory = m_passFactory;
	m_setupContext.computePass = m_computePass.get();
	m_setupContext.mainRenderPass = m_mainRenderPass.get();

	std::vector<DX12RendererEntity> rendererEntities;
	std::vector<DX12RendererEntity> overrideEntities;

	for (auto& entityGpu : m_entityGPUData) {
		auto renderer = entityGpu.gameEntity->GetRenderer();
		DX12RendererEntity rendererEntity{ entityGpu.gameEntity.get(), renderer.get(), &entityGpu };

		if (renderer != nullptr)
			rendererEntities.push_back(rendererEntity);

		if (renderer == nullptr || renderer->GetTypeId() != MeshRenderer::StaticTypeId())
			overrideEntities.push_back(rendererEntity);
	}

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
