#include "vulkan-pch.h"
#include "VulkanEditorOverrideRendererSetup.h"
#include "Core/VulkanPipelineFactory.h"
#include "Core/VulkanRenderPass.h"
#include "Core/VulkanMeshController.h"
#include "Rasterization/VulkanRasterizationPipelineModule.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Logger.h>
#include <Rendering/GBufferRTReflectionRenderer.h>
#include <Rendering/Material.h>
#include <Rendering/MeshRenderer.h>
#include <Rendering/RayTracingComponent.h>
#include <Rendering/ShaderInternalNames.h>

namespace LuxonEngine::Rendering::Vulkan {
	namespace {
		ref<Mesh> GetOverrideMesh(const VulkanRendererEntity& rendererEntity)
		{
			auto* meshRenderer = RendererCast<MeshRenderer>(rendererEntity.renderer);

			if (meshRenderer != nullptr)
				return meshRenderer->GetMesh();

			auto* gBufferRenderer = RendererCast<GBufferRTReflectionRenderer>(rendererEntity.renderer);

			if (gBufferRenderer != nullptr)
				return gBufferRenderer->GetMesh();

			auto rtComponent = rendererEntity.entity->GetRayTracingComponent();

			return rtComponent != nullptr ? rtComponent->GetMesh() : nullptr;
		}
	}

	void VulkanEditorOverrideRendererSetup::Setup(std::span<VulkanRendererEntity> entities, VulkanPassSetupContext& context)
	{
		Teardown();

		if (m_overrideMaterial == nullptr)
			return;

		struct OverrideEntityData {
			GameEntity* entity;
			VkBuffer transformBuffer;
			VulkanMeshController* meshController;
			UInt32 indexCount;
		};

		std::vector<OverrideEntityData> entityList;

		for (auto& rendererEntity : entities) {
			auto mesh = GetOverrideMesh(rendererEntity);

			if (mesh == nullptr)
				continue;

			auto* meshController = dynamic_cast<VulkanMeshController*>(mesh->GetGPUHandle().get());

			if (meshController == nullptr)
				continue;

			entityList.push_back(OverrideEntityData{
				.entity = rendererEntity.entity,
				.transformBuffer = rendererEntity.transformBuffer,
				.meshController = meshController,
				.indexCount = mesh->GetIndexCount(),
				});
		}

		if (entityList.empty())
			return;

		std::string error;
		GPUPipelineFactory* pipelineFactory = context.pipelineFactory;
		GPURasterizationPipelineProperties properties;
		auto abstractPipeline = pipelineFactory->CreateRasterizationPipeline(m_overrideMaterial, properties, error);

		if (abstractPipeline == nullptr) {
			Logger::LogError("Failed to create the override pipeline: " + error);
			return;
		}

		auto* pipeline = static_cast<Rasterization::VulkanRasterizationPipelineModule*>(abstractPipeline.get());

		if (pipeline->Initialize((UInt32)entityList.size()) == false) {
			Logger::LogError("Failed to create the descriptors of the override pipeline");
			return;
		}

		pipeline->SetDescriptor(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer, 0, context.cameraStride);
		pipeline->SetDescriptor(INTERNAL_LIGHT_DATA_NAME, context.lightBuffer, 0, context.lightStride);

		for (auto& entityData : entityList) {
			pipeline->SetEntityDescriptor(entityData.entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, entityData.transformBuffer);
			pipeline->SetEntityGeometry(entityData.entity, entityData.meshController->GetVertexBuffer(), entityData.meshController->GetIndexBuffer(), entityData.indexCount);
		}

		context.mainRenderPass->AddPipeline(pipeline);
		m_pipelines.push_back(std::move(abstractPipeline));
	}

	void VulkanEditorOverrideRendererSetup::Teardown()
	{
		m_pipelines.clear();
	}
}
