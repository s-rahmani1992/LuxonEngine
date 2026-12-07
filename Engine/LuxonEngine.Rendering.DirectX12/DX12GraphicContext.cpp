#include "pch.h"
#include "DX12GraphicContext.h"
#include "DX12CommandExecuter.h"
#include "Platform/GraphicWindow.h"
#include "DX12MeshController.h"
#include "Core/GameEntity.h"
#include "Core/Transform.h"
#include "Core/Camera/Camera.h"
#include "DX12Utilities.h"
#include "DX12ShaderCompiler.h"
#include "DX12AssetManager.h"
#include "Rendering/Renderer.h"
#include "Rendering/RayTracingComponent.h"
#include "Core/Scene.h"
#include "Core/Mesh.h"
#include "Core/Logger.h"
#include "Rendering/SpikeMeshRenderer.h"
#include "Rendering/ShaderInternalNames.h"
#include "DX12PipelineFactory.h"
#include "Mesh/DX12MeshPipelineModule.h"
#include <algorithm>

LuxonEngine::Rendering::DX12::DX12GraphicContext::DX12GraphicContext(UInt8 bufferCount, const ref<DX12CommandExecuter>& commandExecuter, ref<LuxonEngine::Platform::GraphicWindow>& window, const ref<DX12AssetManager>& assetManager)
	:m_bufferCount(bufferCount), m_commandExecuter(commandExecuter), 
	m_window(window),m_assetManager(assetManager)
{
}

void LuxonEngine::Rendering::DX12::DX12GraphicContext::Flush()
{
	if (m_commandExecuter)
		m_commandExecuter->WaitForIdle();
}

void LuxonEngine::Rendering::DX12::DX12GraphicContext::RegisterAssetManager(const ref<GPUAssetManager>& assetManager)
{
	m_assetManager = std::dynamic_pointer_cast<DX12AssetManager>(assetManager);
}

void LuxonEngine::Rendering::DX12::DX12GraphicContext::RegisterShaderRegistery(const ref<ShaderCompiler>& shaderRegistery)
{
	m_shaderRegistery = std::dynamic_pointer_cast<DX12ShaderCompiler>(shaderRegistery);
}

void LuxonEngine::Rendering::DX12::DX12GraphicContext::Detach()
{
	if (m_commandExecuter)
		m_commandExecuter->WaitForIdle();
}

bool LuxonEngine::Rendering::DX12::DX12GraphicContext::InitializeCommandObjects(const ComPtr<ID3D12Device10>& device)
{
	m_device = device;

	//command allocator
	if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_commandAllocator))))
		return false;

	//Command List
	if (FAILED(device->CreateCommandList1(0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&m_commandList))))
		return false;

	return true;
}

bool LuxonEngine::Rendering::DX12::DX12GraphicContext::InitializeCamera(const ref<Camera>& camera, GPUResourceFactory& resourceFactory)
{
	m_camera = camera;
	m_camData.projectionMatrix = camera->ProjectionMatrix();
	m_camData.inverseProjectionMatrix = camera->InverseProjectionMatrix();

	Ptr<GPUBuffer> buffer = resourceFactory.CreateConstantBuffer<CameraGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });

	if (buffer == nullptr)
		return false;

	m_cameraBuffer.reset(static_cast<DX12Buffer*>(buffer.release()));
	return true;
}

bool LuxonEngine::Rendering::DX12::DX12GraphicContext::InitializeLight(const SceneLightData& lights, GPUResourceFactory& resourceFactory)
{
	return m_lightManager.Initialize(lights, resourceFactory);
}

void LuxonEngine::Rendering::DX12::DX12GraphicContext::InitializeEntityGPUData(const std::vector<ref<GameEntity>>& gameEntities, GPUResourceFactory& resourceFactory)
{
	for (auto& gameEntity : gameEntities) {
		Ptr<GPUBuffer> buffer = resourceFactory.CreateConstantBuffer<TransformGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });
		if (buffer == nullptr)
			continue;

		DX12EntityGPUData gpuData{
			.gameEntity = gameEntity,
			.transformBuffer = Ptr<DX12Buffer>(static_cast<DX12Buffer*>(buffer.release())),
		};

		m_entityGPUData.push_back(std::move(gpuData));
	}
}

void LuxonEngine::Rendering::DX12::DX12GraphicContext::UploadTexturesAndMeshes(const ref<Scene>& scene)
{
	std::set<ref<Mesh>> uniqueMeshes;

	for (auto& entity : scene->entities) {
		auto renderer = entity->GetRenderer();
		if (renderer != nullptr) {
			auto mesh = renderer->GetMesh();

			if (mesh != nullptr)
				uniqueMeshes.insert(mesh);
		}

		auto rtcomponent = entity->GetRayTracingComponent();

		if(rtcomponent != nullptr)
			uniqueMeshes.insert(rtcomponent->GetMesh());
	}

	m_assetManager->UploadMeshesToGPU(std::vector<ref<Mesh>>(uniqueMeshes.begin(), uniqueMeshes.end()));
}

void LuxonEngine::Rendering::DX12::DX12GraphicContext::UpdateDataHeaps()
{
	m_camData.inverseProjectionMatrix = m_camera->GetTransform()->Matrix() * m_camera->InverseProjectionMatrix();
	m_camData.projectionMatrix = m_camera->ProjectionMatrix();
	m_camData.viewMatrix = m_camera->ViewMatrix();
	m_camData.position = m_camera->GetTransform()->Position();

	void* camData = m_cameraBuffer->Map();
	std::memcpy(camData, &m_camData, sizeof(CameraGPU));
	m_cameraBuffer->Unmap();

	for (auto& entity : m_entityGPUData) {
		m_transformData.modelMatrix = entity.gameEntity->GetTransform()->Matrix();
		m_transformData.modelViewMatrix = m_camData.viewMatrix * m_transformData.modelMatrix;
		m_transformData.rotationMatrix = entity.gameEntity->GetTransform()->RotateMatrix();
		void* data = entity.transformBuffer->Map();
		std::memcpy(data, &m_transformData, sizeof(TransformGPU));
		entity.transformBuffer->Unmap();
	}
}
