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
	RayTracingRenderContext::~RayTracingRenderContext()
	{
		Flush();
		ReleasePasses();
	}

	bool RayTracingRenderContext::InitializeCompoents()
	{
		m_passSequence = m_passFactory->CreatePassSequence();

		return m_passSequence != nullptr;
	}

	void RayTracingRenderContext::AdjustTargetDesc(GPUTextureDesc& textureDesc) const
	{
		textureDesc.format = m_apiTraits.rayTracingOutputFormat;
		textureDesc.usage = textureDesc.usage | m_apiTraits.rayTracingOutputUsage;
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

	bool RayTracingRenderContext::RenderToTarget()
	{
		if (m_rayTracingPipeline == nullptr)
			return false;

		UpdateCameraBuffer();
		UpdateEntityTransforms();

		m_passSequence->Execute();
		return true;
	}

	void RayTracingRenderContext::Flush()
	{
		if (m_passSequence != nullptr)
			m_passSequence->WaitForIdle();
	}

	void RayTracingRenderContext::ReleaseTargetResources()
	{
		ReleasePasses();
	}

	bool RayTracingRenderContext::CreateTargetResources()
	{
		return m_rtGlobalMaterial == nullptr || BuildPipeline();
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

		m_rayTracingPipeline->SetDimensions(m_mainRenderTexture->GetWidth(), m_mainRenderTexture->GetHeight());
		m_rayTracingPipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, m_cameraBuffer.get());
		m_rayTracingPipeline->SetBuffer(INTERNAL_LIGHT_DATA_NAME, m_lightBuffer.get());
		m_rayTracingPipeline->SetTexture(INTERNAL_RT_OUTPUT_TEXTURE_NAME, m_mainRenderTexture.get());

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
		m_computePass->Use(m_mainRenderTexture.get(), GPUResourceUsage::UnorderedAccess, GPUShaderStage::RayTracing);

		m_passSequence->AddPass(m_computePass.get());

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
		m_rayTracingPipeline.reset();
	}
}
