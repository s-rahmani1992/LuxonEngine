#include "MeshRendererSetup.h"
#include "../GPUMeshController.h"
#include "../GPUTexture2DController.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Logger.h>
#include <Rendering/Material.h>
#include <Rendering/MeshRenderer.h>
#include <Rendering/ShaderInternalNames.h>
#include <map>

namespace LuxonEngine::Rendering {
	void MeshRendererSetup::Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context)
	{
		struct MeshEntityData {
			GameEntity* entity;
			GPUBuffer* transformBuffer;
			ref<GPUMeshController> meshController;
		};

		std::map<ref<Material>, std::vector<MeshEntityData>> materialMap;

		// group the entities by their material, one pipeline is created per material
		for (auto& rendererEntity : entities) {
			auto meshRenderer = RendererCast<MeshRenderer>(rendererEntity.renderer);

			if (meshRenderer == nullptr || meshRenderer->GetMesh() == nullptr)
				continue;

			auto material = meshRenderer->GetMaterial();

			if (material == nullptr) {
				Logger::LogWarning("The mesh renderer of " + rendererEntity.entity->GetName() + " has no material and is not drawn");
				continue;
			}

			auto meshController = meshRenderer->GetMesh()->GetGPUHandle();
			if (meshController == nullptr) // the mesh is not uploaded to the GPU
				continue;

			materialMap[material].push_back(MeshEntityData{
				.entity = rendererEntity.entity,
				.transformBuffer = rendererEntity.transformBuffer,
				.meshController = meshController,
				});
		}

		std::string error;
		GPUPipelineFactory* pipelineFactory = context.pipelineFactory;
		GPURasterizationPipelineProperties properties;
		properties.cullMode = context.solidCullMode;

		for (auto& [material, entityList] : materialMap) {
			auto abstractPipeline = pipelineFactory->CreateRasterizationPipeline(material.get(), properties, error);

			if (abstractPipeline == nullptr) {
				Logger::LogError("Failed to create the rasterization pipeline: " + error);
				continue;
			}

			GPURasterizationPipeline* pipeline = abstractPipeline.get();

			if (pipeline->Initialize((UInt32)entityList.size()) == false)
				continue;

			pipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);
			pipeline->SetBuffer(INTERNAL_LIGHT_DATA_NAME, context.lightBuffer);

			for (auto& globalTexture : context.globalTextures)
				pipeline->SetTexture(globalTexture.name, globalTexture.texture);

			for (auto& entityData : entityList) {
				pipeline->SetEntityBuffer(entityData.entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, entityData.transformBuffer);
				pipeline->SetEntityGeometry(entityData.entity, entityData.meshController.get());
			}

			context.mainRenderPass->AddPipeline(pipeline);
			m_pipelines.push_back(std::move(abstractPipeline));
		}
	}

	void MeshRendererSetup::Teardown()
	{
		m_pipelines.clear();
	}
}
