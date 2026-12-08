#include "RayTracingRenderContext.h"
#include "Material.h"
#include "RayTracingComponent.h"
#include "ShaderInternalNames.h"
#include "GPUMeshController.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Scene.h>
#include <Core/Logger.h>

namespace LuxonEngine::Rendering {
	RayTracingRenderContext::RayTracingRenderContext(SwapChainRenderContextDesc&& desc)
		:RenderContext(desc.flipProjectionY), m_pipelineFactory(desc.pipelineFactory), m_passFactory(desc.passFactory), m_outputFormat(desc.rayTracingOutputFormat),
		m_outputUsage(desc.rayTracingOutputUsage), m_transformBufferKind(desc.transformBufferKind), m_swapChain(std::move(desc.swapChain))
	{
		m_resourceFactory = desc.resourceFactory;
		m_assetManager = desc.assetManager;
	}

	RayTracingRenderContext::~RayTracingRenderContext()
	{
		Flush();
		ReleasePasses();
	}

	bool RayTracingRenderContext::Initialize()
	{
		if (m_swapChain == nullptr || m_passFactory == nullptr || m_resourceFactory == nullptr)
			return false;

		m_passSequence = m_passFactory->CreatePassSequence();

		return CreateOutputTexture();
	}

	bool RayTracingRenderContext::PrepareScene(const ref<Scene>& scene)
	{
		if (InitializeCameraBuffer(scene->mainCamera) == false)
			return false;

		if (InitializeLightBuffer(scene->lightData) == false)
			return false;

		m_rtGlobalMaterial = scene->rtGlobalMaterial;
		m_entityGPUData.clear();

		UploadTexturesAndMeshes(scene->entities);

		if (CreateEntityGPUData(scene->entities) == false)
			return false;

		return BuildPipeline();
	}

	void RayTracingRenderContext::Render()
	{
		if (m_rayTracingPipeline == nullptr)
			return;

		m_resourceFactory->BeginFrame();

		if (m_swapChain->AcquireNextImage() == false) {
			Resize(m_swapChain->GetWidth(), m_swapChain->GetHeight());
			return;
		}

		UpdateCameraBuffer();
		UpdateEntityTransforms();

		m_passSequence->Execute();

		if (m_swapChain->Present() == false)
			Resize(m_swapChain->GetWidth(), m_swapChain->GetHeight());
	}

	void RayTracingRenderContext::Flush()
	{
		if (m_passSequence != nullptr)
			m_passSequence->WaitForIdle();
	}

	void RayTracingRenderContext::Resize(UInt32 width, UInt32 height)
	{
		Flush();
		ReleasePasses();

		m_outputTexture.reset();

		m_swapChain->Resize(width, height);

		if (CreateOutputTexture() && m_rtGlobalMaterial != nullptr)
			BuildPipeline();
	}

	void RayTracingRenderContext::Detach()
	{
		Flush();
		ReleasePasses();

		m_passSequence.reset();
		m_swapChain.reset();
	}

	Ptr<GPUBuffer> RayTracingRenderContext::CreateTransformBuffer()
	{
		if (m_transformBufferKind == GPUTransformBufferKind::Structured)
			return m_resourceFactory->CreateStructuredBuffer<TransformGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload }, 1);

		return m_resourceFactory->CreateConstantBuffer<TransformGPU>(GPUBufferDesc{ .memoryType = GPUMemoryType::Upload });
	}

	bool RayTracingRenderContext::CreateOutputTexture()
	{
		m_outputTexture = m_resourceFactory->CreateTexture(GPUTextureDesc{
			.width = m_swapChain->GetWidth(),
			.height = m_swapChain->GetHeight(),
			.format = m_outputFormat,
			.usage = m_outputUsage,
			.name = L"Ray Tracing Output Texture",
			});

		if (m_outputTexture == nullptr) {
			Logger::LogError("Failed to create the output texture of the ray tracing pipeline");
			return false;
		}

		return true;
	}

	bool RayTracingRenderContext::BuildPipeline()
	{
		ReleasePasses();

		std::vector<ref<GameEntity>> sceneEntities;

		for (auto& entityData : m_entityGPUData)
			sceneEntities.push_back(entityData.gameEntity);

		std::string error;
		m_rayTracingPipeline = m_pipelineFactory->CreateRayTracingPipeline(GPURayTracingPipelineProperties{}, m_rtGlobalMaterial.get(), sceneEntities, error);

		if (m_rayTracingPipeline == nullptr) {
			Logger::LogError("Failed to create the ray tracing pipeline: " + error);
			return false;
		}

		m_rayTracingPipeline->SetDimensions(m_swapChain->GetWidth(), m_swapChain->GetHeight());
		m_rayTracingPipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, m_cameraBuffer.get());
		m_rayTracingPipeline->SetBuffer(INTERNAL_LIGHT_DATA_NAME, m_lightBuffer.get());
		m_rayTracingPipeline->SetTexture(INTERNAL_RT_OUTPUT_TEXTURE_NAME, m_outputTexture.get());

		for (auto& entityData : m_entityGPUData) {
			auto rtComponent = entityData.gameEntity->GetRayTracingComponent();

			if (rtComponent == nullptr || rtComponent->GetMesh() == nullptr)
				continue;

			auto meshController = rtComponent->GetMesh()->GetGPUHandle();

			if (meshController == nullptr)
				continue;

			GameEntity* entity = entityData.gameEntity.get();
			m_rayTracingPipeline->SetEntityBuffer(entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, entityData.transformBuffer.get());
			m_rayTracingPipeline->SetEntityBuffer(entity, INTERNAL_VERTEX_BUFFER_NAME, meshController->GetVertexGPUBuffer());
			m_rayTracingPipeline->SetEntityBuffer(entity, INTERNAL_INDEX_BUFFER_NAME, meshController->GetIndexGPUBuffer());
		}

		if (CompilePassSequence() == false) {
			m_rayTracingPipeline = nullptr;
			return false;
		}

		return true;
	}

	bool RayTracingRenderContext::CompilePassSequence()
	{
		m_passSequence->Clear();

		m_computePass = m_passFactory->CreateComputePass();
		m_computePass->AddPipeline(m_rayTracingPipeline.get());
		m_computePass->Use(m_outputTexture.get(), GPUResourceUsage::UnorderedAccess, GPUShaderStage::RayTracing);

		m_copyPass = m_passFactory->CreateCopyPass(m_swapChain.get());

		if (m_copyPass == nullptr) {
			Logger::LogError("Failed to initialize the copy pass of the ray tracing context");
			return false;
		}

		m_copyPass->CopyTextureToBackBuffer(m_outputTexture.get());

		m_passSequence->SetSwapChain(m_swapChain.get());
		m_passSequence->AddPass(m_computePass.get());
		m_passSequence->AddPass(m_copyPass.get());

		if (m_passSequence->Compile() == false) {
			Logger::LogError("Failed to create the resource barriers of the ray tracing passes");
			return false;
		}

		return true;
	}

	void RayTracingRenderContext::ReleasePasses()
	{
		if (m_passSequence != nullptr)
			m_passSequence->Clear();

		m_computePass.reset();
		m_copyPass.reset();
		m_rayTracingPipeline.reset();
	}
}
