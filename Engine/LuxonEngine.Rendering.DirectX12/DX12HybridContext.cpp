#include "pch.h"
#include "DX12HybridContext.h"
#include "Platform/GraphicWindow.h"
#include "DX12AssetManager.h"
#include "DX12PipelineFactory.h"
#include "Core/DX12SwapChain.h"
#include "Core/DX12ComputePass.h"
#include "Core/DX12RenderPass.h"
#include "Core/DX12GPUResourceManager.h"
#include "Rendering/RendererSetup/GBufferRendererSetup.h"
#include "Rendering/RendererSetup/MeshRendererSetup.h"
#include "Rendering/RendererSetup/SplineRendererSetup.h"
#include "Rendering/RendererSetup/SpikeMeshRendererSetup.h"
#include "Rendering/RendererSetup/SurfaceInstanceRendererSetup.h"
#include <Rendering/GBufferRTReflectionRenderer.h>
#include <Rendering/MeshRenderer.h>
#include <Rendering/ShaderRegistery.h>
#include <Rendering/SplineRenderer.h>
#include <Rendering/SpikeMeshRenderer.h>
#include <Rendering/SurfaceInstanceRenderer.h>
#include <Core/GameEntity.h>
#include <Core/Scene.h>
#include <Core/Logger.h>

bool LuxonEngine::Rendering::DX12::DX12HybridContext::Initialize(const ComPtr<ID3D12Device10>& device)
{
	m_resourceManager = std::make_shared<DX12GPUResourceManager>(device.Get(), m_bufferCount);

	m_setupRegistry.Register<GBufferRTReflectionRenderer, GBufferRendererSetup>();
	m_setupRegistry.Register<MeshRenderer, MeshRendererSetup>();
	m_setupRegistry.Register<SplineRenderer, SplineRendererSetup>();
	m_setupRegistry.Register<SpikeMeshRenderer, SpikeMeshRendererSetup>();
	m_setupRegistry.Register<SurfaceInstanceRenderer, SurfaceInstanceRendererSetup>();

	if (m_gpuSwapChain == nullptr || m_passFactory == nullptr)
		return false;

	m_passSequence = m_passFactory->CreatePassSequence();

	if (InitializeDepthBuffer() == false)
		return false;

	return true;
}

void LuxonEngine::Rendering::DX12::DX12HybridContext::Flush()
{
	if (m_passSequence != nullptr)
		m_passSequence->WaitForIdle();
}

void LuxonEngine::Rendering::DX12::DX12HybridContext::Detach()
{
	Flush();

	m_passSequence.reset();
	m_computePass.reset();
	m_mainRenderPass.reset();
	m_gpuSwapChain.reset();
}

bool LuxonEngine::Rendering::DX12::DX12HybridContext::PrepareScene(const ref<Scene>& scene)
{
	if (InitializeCamera(scene->mainCamera, *m_resourceManager) == false)
		return false;

	if (InitializeLight(scene->lightData, *m_resourceManager) == false)
		return false;

	auto colorArray = scene->hybridBackgroundColor.GetColorArray();
	m_hybridBackgroundColor[0] = colorArray[0];
	m_hybridBackgroundColor[1] = colorArray[1];
	m_hybridBackgroundColor[2] = colorArray[2];
	m_hybridBackgroundColor[3] = colorArray[3];

	if (InitializeMainRenderPass() == false)
		return false;

	UploadTexturesAndMeshes(scene);
	InitializeEntityGPUData(scene->entities, *m_resourceManager);
	InitializePipelines();

	return CompilePassSequence();
}

void LuxonEngine::Rendering::DX12::DX12HybridContext::Render()
{
	if (m_gpuSwapChain->AcquireNextImage() == false)
		return;

	m_resourceManager->BeginFrame();
	UpdateDataHeaps();

	m_setupRegistry.Update();

	m_passSequence->Execute();
	m_gpuSwapChain->Present();
}

bool LuxonEngine::Rendering::DX12::DX12HybridContext::InitializeDepthBuffer()
{
	Ptr<GPUDepthTexture> depthTexture = m_resourceManager->CreateDepthTexture(GPUTextureDesc{
		.width = m_window->GetWidth(),
		.height = m_window->GetHeight(),
		.format = ToGPUFormat(m_depthFormat),
		.name = L"Main Depth Texture",
		});
	m_depthTexture.reset(static_cast<DX12DepthTexture*>(depthTexture.release()));

	return m_depthTexture != nullptr;
}

bool LuxonEngine::Rendering::DX12::DX12HybridContext::InitializeMainRenderPass()
{
	GPURenderPassParams params;
	params.depthTarget = m_depthTexture.get();
	params.clearColors = { { m_hybridBackgroundColor[0], m_hybridBackgroundColor[1], m_hybridBackgroundColor[2], m_hybridBackgroundColor[3] } };

	m_mainRenderPass = m_passFactory->CreateRenderPass(m_gpuSwapChain.get(), params);

	if (m_mainRenderPass == nullptr) {
		Logger::LogError("Failed to initialize the main render pass");
		return false;
	}

	return true;
}

bool LuxonEngine::Rendering::DX12::DX12HybridContext::CompilePassSequence()
{
	m_passSequence->Clear();
	m_passSequence->SetSwapChain(m_gpuSwapChain.get());

	// which passes run is decided here, the barriers are created for exactly these
	if (m_setupContext.gBufferRenderPass != nullptr)
		m_passSequence->AddPass(m_setupContext.gBufferRenderPass);

	m_passSequence->AddPass(m_computePass.get());
	m_passSequence->AddPass(m_mainRenderPass.get());

	if (m_passSequence->Compile() == false) {
		Logger::LogError("Failed to create the resource barriers of the passes");
		return false;
	}

	return true;
}

void LuxonEngine::Rendering::DX12::DX12HybridContext::RunRendererSetups()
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
	m_setupContext.backgroundColor = { m_hybridBackgroundColor[0], m_hybridBackgroundColor[1], m_hybridBackgroundColor[2], m_hybridBackgroundColor[3] };
	m_setupContext.cameraBuffer = m_cameraBuffer.get();
	m_setupContext.lightBuffer = m_lightManager.GetBuffer();
	m_setupContext.sceneEntities = &m_sceneEntities;
	m_setupContext.passFactory = m_passFactory;
	m_setupContext.computePass = m_computePass.get();
	m_setupContext.mainRenderPass = m_mainRenderPass.get();

	std::vector<GPURendererEntity> rendererEntities;
	m_allEntities.clear();
	m_sceneEntities.clear();

	for (auto& entityGpu : m_entityGPUData) {
		auto renderer = entityGpu.gameEntity->GetRenderer();
		GPURendererEntity rendererEntity{ entityGpu.gameEntity.get(), renderer.get(), entityGpu.transformBuffer.get() };

		m_allEntities.push_back(rendererEntity);
		m_sceneEntities.push_back(entityGpu.gameEntity);

		if (renderer != nullptr)
			rendererEntities.push_back(rendererEntity);
	}

	m_setupContext.allEntities = std::span<const GPURendererEntity>(m_allEntities);

	m_setupRegistry.Setup(rendererEntities, m_setupContext);
}

void LuxonEngine::Rendering::DX12::DX12HybridContext::InitializePipelines()
{
	// the setups release the resources of the previous scene first
	m_setupRegistry.Teardown();

	// the pass points to the resources and the pipelines that the setups create again below, so it is replaced first
	m_computePass = m_passFactory->CreateComputePass();

	RunRendererSetups();
}

ref<LuxonEngine::Rendering::ShaderProgram> LuxonEngine::Rendering::DX12::DX12HybridContext::GetInternalProgram(const std::string& identifier) const
{
	if (m_shaderProgramRegistery == nullptr)
		return nullptr;

	ShaderProgram* program = m_shaderProgramRegistery->GetShaderProgram(identifier);
	if (program == nullptr)
		return nullptr;

	// the registery owns the program. the empty deleter keeps the ref from deleting it
	return ref<ShaderProgram>(program, [](ShaderProgram*) {});
}
