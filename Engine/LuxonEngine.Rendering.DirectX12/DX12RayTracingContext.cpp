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
#include "Core/DX12GPUResourceManager.h"
#include <Rendering/ShaderInternalNames.h>
#include <Core/Transform.h>
#include "RayTracing/DX12RayTracingPipelineModule.h"
#include <Core/Logger.h>

bool LuxonEngine::Rendering::DX12::DX12RayTracingContext::Initialize(const ComPtr<ID3D12Device10>& device, const ComPtr<IDXGIFactory7>& factory)
{
	if (InitializeCommandObjects(device) == false)
		return false;

	m_resourceManager = std::make_shared<DX12GPUResourceManager>(device.Get(), m_bufferCount);

	if (InitializeSwapChain(factory) == false)
		return false;

	return true;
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

	m_resourceManager->BeginFrame();
	UpdateDataHeaps();

	// Reset Commands
	m_commandAllocator->Reset();
	m_commandList->Reset(m_commandAllocator.Get(), nullptr);

	m_passSequence.Execute(m_commandList.Get());

	m_commandExecuter->ExecuteAndWait(m_commandList.Get());
	m_swapChain->Present(1, 0);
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
	std::vector<RayTracing::RayTracingEntityDesc> entityDescs;

	for (auto& entity : m_entityGPUData) {
		auto rtComponent = entity.gameEntity->GetRayTracingComponent();

		if (rtComponent != nullptr)
			entityDescs.push_back(RayTracing::RayTracingEntityDesc{ rtComponent.get(), entity.gameEntity.get() });
	}

	std::string error;
	m_rayTracingPipeline = m_pipelineFactory->CreateRayTracingPipeline(RayTracing::RayTracingPipelineProperties{}, m_rtGlobalMaterial.get(), entityDescs, error);

	if (m_rayTracingPipeline == nullptr) {
		Logger::LogError("Failed to create the ray tracing pipeline: " + error);
		return;
	}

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
	m_passSequence.Clear();

	m_computePass = std::make_unique<DX12ComputePass>();
	m_computePass->AddPipeline(m_rayTracingPipeline);
	m_computePass->Use(m_rtOutputTexture.get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

	m_copyPass = std::make_unique<DX12CopyPass>();

	if (m_copyPass->Initialize(m_swapChain.Get()) == false) {
		Logger::LogError("Failed to initialize the copy pass of the ray tracing context");
		return false;
	}

	m_copyPass->CopyTextureToBackBuffer(m_rtOutputTexture.get());

	m_passSequence.SetSwapChain(m_swapChain.Get());
	m_passSequence.AddPass(m_computePass.get());
	m_passSequence.AddPass(m_copyPass.get());

	if (m_passSequence.Compile() == false) {
		Logger::LogError("Failed to create the resource barriers of the ray tracing passes");
		return false;
	}

	return true;
}
