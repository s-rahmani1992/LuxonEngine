#include "pch.h"
#include "DX12RayTracingContext.h"
#include "Core/GameEntity.h"
#include "Rendering/RayTracingComponent.h"
#include "DX12MeshController.h"
#include "Core/Mesh.h"
#include "HLSLShaderProgram.h"
#include "DX12Utilities.h"
#include "Platform/GraphicWindow.h"
#include "DX12CommandExecuter.h"
#include "Core/Scene.h"
#include "DX12LightManager.h"
#include "DX12PipelineFactory.h"
#include "Core/DX12SwapChain.h"
#include "Core/DX12PassSequence.h"
#include "Core/DX12GPUResourceManager.h"
#include <Rendering/ShaderInternalNames.h>
#include <Core/Transform.h>
#include "RayTracing/DX12RayTracingPipelineModule.h"
#include <Core/Logger.h>

bool LuxonEngine::Rendering::DX12::DX12RayTracingContext::Initialize(const ComPtr<ID3D12Device10>& device)
{
	if (InitializeCommandObjects(device) == false)
		return false;

	m_resourceManager = std::make_shared<DX12GPUResourceManager>(device.Get(), m_bufferCount);

	if (m_gpuSwapChain == nullptr || m_passFactory == nullptr)
		return false;

	m_passSequence = m_passFactory->CreatePassSequence();
	return true;
}

void LuxonEngine::Rendering::DX12::DX12RayTracingContext::Detach()
{
	DX12GraphicContext::Detach();

	m_passSequence.reset();
	m_computePass.reset();
	m_copyPass.reset();
	m_gpuSwapChain.reset();
}

bool LuxonEngine::Rendering::DX12::DX12RayTracingContext::PrepareScene(const ref<Scene>& scene)
{
	if (InitializeCamera(scene->mainCamera, *m_resourceManager) == false)
		return false;

	if (InitializeLight(scene->lightData, *m_resourceManager) == false)
		return false;

	UploadTexturesAndMeshes(scene);
	InitializeEntityGPUData(scene->entities, *m_resourceManager);
	PrepareRayTracingPipeline(scene->rtGlobalMaterial);
    return true;
}

void LuxonEngine::Rendering::DX12::DX12RayTracingContext::Render()
{
	if (m_rayTracingPipeline == nullptr || m_rtOutputTexture == nullptr)
		return;

	if (m_gpuSwapChain->AcquireNextImage() == false)
		return;

	m_resourceManager->BeginFrame();
	UpdateDataHeaps();

	// Reset Commands
	m_commandAllocator->Reset();
	m_commandList->Reset(m_commandAllocator.Get(), nullptr);

	static_cast<DX12PassSequence*>(m_passSequence.get())->Execute(m_commandList.Get());

	m_commandExecuter->ExecuteAndWait(m_commandList.Get());
	m_gpuSwapChain->Present();
}

void LuxonEngine::Rendering::DX12::DX12RayTracingContext::PrepareRayTracingPipeline(const ref<Material>& rtGlobalMaterial)
{
	m_rtGlobalMaterial = rtGlobalMaterial;

	// the output of the global program
	Ptr<GPUTexture> outputTexture = m_resourceManager->CreateTexture(GPUTextureDesc{
		.width = m_window->GetWidth(),
		.height = m_window->GetHeight(),
		.format = GPUFormat::R8G8B8A8_UNORM,
		.usage = GPUTextureUsage::UnorderedAccess,
		.name = L"Ray Tracing Output Texture",
		});
	m_rtOutputTexture.reset(dynamic_cast<DX12Texture*>(outputTexture.release()));

	if (m_rtOutputTexture == nullptr) {
		Logger::LogError("Failed to create the output texture of the ray tracing pipeline");
		return;
	}

	// the pipeline is created with all the entities at once
	std::vector<ref<GameEntity>> sceneEntities;

	for (auto& entity : m_entityGPUData)
		sceneEntities.push_back(entity.gameEntity);

	GPUPipelineFactory* pipelineFactory = m_pipelineFactory.get();
	std::string error;
	auto abstractPipeline = pipelineFactory->CreateRayTracingPipeline(GPURayTracingPipelineProperties{}, m_rtGlobalMaterial.get(), sceneEntities, error);

	if (abstractPipeline == nullptr) {
		Logger::LogError("Failed to create the ray tracing pipeline: " + error);
		return;
	}

	m_rayTracingPipeline.reset(static_cast<RayTracing::DX12RayTracingPipelineModule*>(abstractPipeline.release()));

	m_rayTracingPipeline->SetDimensions(m_window->GetWidth(), m_window->GetHeight());

	// the views of the base context are in non shader visible heaps, so they can be the source of the descriptor copies
	m_rayTracingPipeline->SetDescriptor(INTERNAL_CAMERA_DATA_NAME, m_cameraBuffer->GetReadHandle());
	m_rayTracingPipeline->SetDescriptor(INTERNAL_LIGHT_DATA_NAME, m_lightManager.GetDescriptor());
	m_rayTracingPipeline->SetDescriptor(INTERNAL_RT_OUTPUT_TEXTURE_NAME, m_rtOutputTexture->GetUavHandle());

	for (auto& entity : m_entityGPUData) {
		auto rtComponent = entity.gameEntity->GetRayTracingComponent();

		if (rtComponent == nullptr || rtComponent->GetMesh() == nullptr)
			continue;

		auto meshController = std::dynamic_pointer_cast<DX12MeshController>(rtComponent->GetMesh()->GetGPUHandle());

		if (meshController == nullptr) // the mesh is not uploaded to the GPU, the entity is not traced
			continue;

		GameEntity* gameEntity = entity.gameEntity.get();
		m_rayTracingPipeline->SetEntityDescriptor(gameEntity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, entity.transformBuffer->GetReadHandle());
		m_rayTracingPipeline->SetEntityDescriptor(gameEntity, INTERNAL_VERTEX_BUFFER_NAME, meshController->GetVertexSRVHeap()->GetCPUDescriptorHandleForHeapStart());
		m_rayTracingPipeline->SetEntityDescriptor(gameEntity, INTERNAL_INDEX_BUFFER_NAME, meshController->GetIndexSRVHeap()->GetCPUDescriptorHandleForHeapStart());
	}

	if (CompilePassSequence() == false)
		m_rayTracingPipeline = nullptr;
}

bool LuxonEngine::Rendering::DX12::DX12RayTracingContext::CompilePassSequence()
{
	m_passSequence->Clear();

	m_computePass = m_passFactory->CreateComputePass();
	m_computePass->AddPipeline(m_rayTracingPipeline.get());
	m_computePass->Use(m_rtOutputTexture.get(), GPUResourceUsage::UnorderedAccess, GPUShaderStage::RayTracing);

	m_copyPass = m_passFactory->CreateCopyPass(m_gpuSwapChain.get());

	if (m_copyPass == nullptr) {
		Logger::LogError("Failed to initialize the copy pass of the ray tracing context");
		return false;
	}

	m_copyPass->CopyTextureToBackBuffer(m_rtOutputTexture.get());

	m_passSequence->SetSwapChain(m_gpuSwapChain.get());
	m_passSequence->AddPass(m_computePass.get());
	m_passSequence->AddPass(m_copyPass.get());

	if (m_passSequence->Compile() == false) {
		Logger::LogError("Failed to create the resource barriers of the ray tracing passes");
		return false;
	}

	return true;
}
