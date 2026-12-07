#include "pch.h"
#include "DX12EditorOverrideRendererSetup.h"
#include "Core/DX12PipelineFactory.h"
#include "Core/DX12RenderPass.h"
#include "Rasterization/DX12RasterizationPipelineModule.h"
#include "DX12MeshController.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Logger.h>
#include <Rendering/GBufferRTReflectionRenderer.h>
#include <Rendering/Material.h>
#include <Rendering/RayTracingComponent.h>
#include <Rendering/ShaderInternalNames.h>

namespace LuxonEngine::Rendering::DX12 {
	namespace {
		ref<Mesh> GetOverrideMesh(const DX12RendererEntity& rendererEntity)
		{
			auto gBufferRenderer = RendererCast<GBufferRTReflectionRenderer>(rendererEntity.renderer);

			if (gBufferRenderer != nullptr)
				return gBufferRenderer->GetMesh();

			auto rtComponent = rendererEntity.entity->GetRayTracingComponent();

			return rtComponent != nullptr ? rtComponent->GetMesh() : nullptr;
		}
	}

	void DX12EditorOverrideRendererSetup::Setup(std::span<DX12RendererEntity> entities, DX12PassSetupContext& context)
	{
		struct OverrideEntityData {
			GameEntity* entity;
			D3D12_CPU_DESCRIPTOR_HANDLE transformHandle;
			ref<DX12MeshController> meshController;
		};

		std::vector<OverrideEntityData> entityList;

		for (auto& rendererEntity : entities) {
			auto mesh = GetOverrideMesh(rendererEntity);

			if (mesh == nullptr)
				continue;

			if (m_overrideMaterial == nullptr) {
				Logger::LogWarning("There is no override material to draw " + rendererEntity.entity->GetName());
				continue;
			}

			auto meshController = std::dynamic_pointer_cast<DX12MeshController>(mesh->GetGPUHandle());
			if (meshController == nullptr) // the mesh is not uploaded to the GPU
				continue;

			entityList.push_back(OverrideEntityData{
				.entity = rendererEntity.entity,
				.transformHandle = rendererEntity.gpuData->transformBuffer->GetReadHandle(),
				.meshController = meshController,
				});
		}

		if (entityList.empty())
			return;

		std::string error;
		GPUPipelineFactory* pipelineFactory = context.pipelineFactory;
		GPURasterizationPipelineProperties properties;
		properties.cullMode = GPUCullMode::Front;
		auto abstractPipeline = pipelineFactory->CreateRasterizationPipeline(m_overrideMaterial, properties, error);

		if (abstractPipeline == nullptr) {
			Logger::LogError("Failed to create the override pipeline: " + error);
			return;
		}

		auto* pipeline = static_cast<Rasterization::DX12RasterizationPipelineModule*>(abstractPipeline.get());

		if (pipeline->Initialize((UInt32)entityList.size()) == false)
			return;

		pipeline->SetDescriptor(INTERNAL_CAMERA_DATA_NAME, context.cameraDescriptor);
		pipeline->SetDescriptor(INTERNAL_LIGHT_DATA_NAME, context.lightDescriptor);

		for (auto& entityData : entityList) {
			pipeline->SetEntityDescriptor(entityData.entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, entityData.transformHandle);
			pipeline->SetEntityGeometry(entityData.entity, *entityData.meshController->GetVertexView(),
				*entityData.meshController->GetIndexView(), entityData.meshController->GetMesh()->GetIndexCount());
		}

		context.mainRenderPass->AddPipeline(pipeline);
		m_pipeline = std::move(abstractPipeline);
	}

	void DX12EditorOverrideRendererSetup::Teardown()
	{
		m_pipeline = nullptr;
	}
}
