#include "RenderContext.h"
#include "Renderer.h"
#include "RayTracingComponent.h"
#include "ShaderRegistery.h"
#include <Core/GameEntity.h>
#include <Core/Light/Lights.h>
#include <Core/Logger.h>
#include <Core/Mesh.h>
#include <Core/Transform.h>
#include <cstring>
#include <set>

namespace LuxonEngine::Rendering {
	RenderContext::~RenderContext()
	{
		DestroyMainRenderTexture();
	}

	bool RenderContext::InitializeInternal(GPUDeviceManager* deviceManager, const GPUTextureDesc& textureDesc, GPUSwapChain* swapChain)
	{
		if (deviceManager == nullptr)
			return false;

		m_apiTraits = deviceManager->GetApiTraits();
		m_resourceFactory = deviceManager->GetResourceFactory();
		m_pipelineFactory = deviceManager->GetPipelineFactory();
		m_passFactory = deviceManager->GetPassFactory();
		m_assetManager = deviceManager->GetAssetManager();
		m_shaderRegistery = deviceManager->GetShaderRegistery();

		if (m_resourceFactory == nullptr || m_pipelineFactory == nullptr || m_passFactory == nullptr || m_assetManager == nullptr)
			return false;

		m_swapChain = swapChain;
		m_targetDesc = textureDesc;
		m_targetDesc.usage = m_targetDesc.usage | GPUTextureUsage::ShaderResource | GPUTextureUsage::TransferSource;
		AdjustTargetDesc(m_targetDesc);

		return CreateMainRenderTexture() && InitializeCompoents();
	}

	void RenderContext::Render()
	{
		if (m_mainRenderTexture == nullptr)
			return;

		m_resourceFactory->BeginFrame();

		if (RenderToTarget())
			PresentTarget();
	}

	void RenderContext::Resize(UInt32 width, UInt32 height)
	{
		if (width == 0 || height == 0)
			return;

		Flush();
		ReleaseTargetResources();
		DestroyMainRenderTexture();

		m_targetDesc.width = width;
		m_targetDesc.height = height;

		if (m_swapChain != nullptr)
			m_swapChain->Resize(width, height);

		if (CreateMainRenderTexture())
			CreateTargetResources();
	}

	bool RenderContext::CreateMainRenderTexture()
	{
		m_mainRenderTexture = m_resourceFactory->CreateRenderTexture(m_targetDesc);

		if (m_mainRenderTexture == nullptr) {
			Logger::LogError("Failed to create the main render texture");
			return false;
		}

		return true;
	}

	void RenderContext::DestroyMainRenderTexture()
	{
		if (m_mainRenderTexture == nullptr)
			return;

		Ptr<GPUTexture> texture = std::move(m_mainRenderTexture);
		m_resourceFactory->DestroyTexture(texture);
	}

	void RenderContext::PresentTarget()
	{
		if (m_swapChain == nullptr)
			return;

		if (m_swapChain->AcquireNextImage() == false) {
			m_swapChain->Resize(m_swapChain->GetWidth(), m_swapChain->GetHeight());
			return;
		}

		m_swapChain->CopyToBackBuffer(m_mainRenderTexture.get());

		if (m_swapChain->Present() == false)
			m_swapChain->Resize(m_swapChain->GetWidth(), m_swapChain->GetHeight());
	}

	Ptr<GPUBuffer> RenderContext::CreateTransformBuffer()
	{
		if (m_apiTraits.transformBufferKind == GPUTransformBufferKind::Structured)
			return m_resourceFactory->CreateStructuredBuffer<TransformGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload }, 1);

		return m_resourceFactory->CreateConstantBuffer<TransformGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });
	}

	bool RenderContext::InitializeCameraBuffer(const ref<Camera>& camera)
	{
		m_cameraBuffer = m_resourceFactory->CreateConstantBuffer<CameraGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });

		if (m_cameraBuffer == nullptr)
			return false;

		m_camera = camera;
		m_cameraGPU.viewMatrix = m_camera->ViewMatrix();
		m_cameraGPU.projectionMatrix = m_camera->ProjectionMatrix();
		m_cameraGPU.inverseProjectionMatrix = m_camera->InverseProjectionMatrix();

		if (m_apiTraits.flipProjectionY)
			m_cameraGPU.projectionMatrix.SetValue(1, 1, -m_cameraGPU.projectionMatrix(1, 1));

		return true;
	}

	bool RenderContext::InitializeLightBuffer(const SceneLightData& lights)
	{
		m_lightBuffer = m_resourceFactory->CreateConstantBuffer<LightGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });

		if (m_lightBuffer == nullptr)
			return false;

		const LightGPU lightGPU = MakeLightGPU(lights);
		void* data = m_lightBuffer->Map();
		std::memcpy(data, &lightGPU, sizeof(LightGPU));
		m_lightBuffer->Unmap();
		return true;
	}

	bool RenderContext::CreateEntityGPUData(const std::vector<ref<GameEntity>>& entities)
	{
		for (auto& entity : entities) {
			Ptr<GPUBuffer> transformBuffer = CreateTransformBuffer();

			if (transformBuffer == nullptr)
				return false;

			m_entityGPUData.push_back(GPUEntityData{ entity, std::move(transformBuffer) });
		}

		return true;
	}

	void RenderContext::UploadTexturesAndMeshes(const std::vector<ref<GameEntity>>& entities)
	{
		std::set<ref<Mesh>> uniqueMeshes;

		for (auto& entity : entities) {
			auto renderer = entity->GetRenderer();

			if (renderer != nullptr && renderer->GetMesh() != nullptr)
				uniqueMeshes.insert(renderer->GetMesh());

			auto rayTracingComponent = entity->GetRayTracingComponent();

			if (rayTracingComponent != nullptr && rayTracingComponent->GetMesh() != nullptr)
				uniqueMeshes.insert(rayTracingComponent->GetMesh());
		}

		m_assetManager->UploadMeshesToGPU(std::vector<ref<Mesh>>(uniqueMeshes.begin(), uniqueMeshes.end()));
	}

	void RenderContext::UpdateCameraBuffer()
	{
		m_cameraGPU.inverseProjectionMatrix = m_camera->GetTransform()->Matrix() * m_camera->InverseProjectionMatrix();
		m_cameraGPU.viewMatrix = m_camera->ViewMatrix();
		m_cameraGPU.position = m_camera->GetTransform()->Position();
		m_cameraGPU.projectionMatrix = m_camera->ProjectionMatrix();

		if (m_apiTraits.flipProjectionY)
			m_cameraGPU.projectionMatrix.SetValue(1, 1, -m_cameraGPU.projectionMatrix(1, 1));

		void* data = m_cameraBuffer->Map();
		std::memcpy(data, &m_cameraGPU, sizeof(CameraGPU));
		m_cameraBuffer->Unmap();
	}

	void RenderContext::UpdateEntityTransforms()
	{
		for (auto& entityData : m_entityGPUData) {
			auto transform = entityData.gameEntity->GetTransform();
			m_transformData.modelMatrix = transform->Matrix();
			m_transformData.modelViewMatrix = m_cameraGPU.viewMatrix * m_transformData.modelMatrix;
			m_transformData.rotationMatrix = transform->RotateMatrix();

			void* data = entityData.transformBuffer->Map();
			std::memcpy(data, &m_transformData, sizeof(TransformGPU));
			entityData.transformBuffer->Unmap();
		}
	}

	ref<ShaderProgram> RenderContext::FindInternalProgram(const ShaderRegistery* registery, const std::string& identifier)
	{
		if (registery == nullptr)
			return nullptr;

		ShaderProgram* program = registery->GetShaderProgram(identifier);

		if (program == nullptr)
			return nullptr;

		return ref<ShaderProgram>(program, [](ShaderProgram*) {});
	}
}
