#include "SpikeMeshRendererSetup.h"
#include "../GPUMeshController.h"
#include "../GPUTexture2DController.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Logger.h>
#include <Rendering/Material.h>
#include <Rendering/SpikeMeshRenderer.h>
#include <Rendering/ShaderInternalNames.h>
#include <map>

namespace LuxonEngine::Rendering {
	void SpikeMeshRendererSetup::Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context)
	{
		struct SpikeData {
			GameEntity* entity;
			GPUBuffer* transformBuffer;
			ref<GPUMeshController> meshController;
			SpikeMeshRenderer* spikeRenderer;
		};

		std::map<ref<Material>, std::vector<SpikeData>> spikeMap;

		// group the spike entities by material, one mesh pipeline is created per material
		for (auto& rendererEntity : entities) {
			auto spikeRenderer = RendererCast<SpikeMeshRenderer>(rendererEntity.renderer);

			if (spikeRenderer == nullptr || spikeRenderer->GetMaterial() == nullptr || spikeRenderer->GetMesh() == nullptr)
				continue;

			auto meshController = spikeRenderer->GetMesh()->GetGPUHandle();
			if (meshController == nullptr) // the mesh is not uploaded to the GPU
				continue;

			spikeMap[spikeRenderer->GetMaterial()].push_back(SpikeData{
				.entity = rendererEntity.entity,
				.transformBuffer = rendererEntity.transformBuffer,
				.meshController = meshController,
				.spikeRenderer = spikeRenderer,
				});
		}

		// the pyramid shader handles 32 mesh groups of 32 triangles in each task group
		constexpr UInt32 trianglesPerTaskGroup = 32 * 32;
		GPUPipelineFactory* pipelineFactory = context.pipelineFactory;
		GPUMeshPipelineProperties properties;
		properties.renderTargetFormats = { context.mainRenderTargetFormat };
		std::string error;

		for (auto& [material, spikeList] : spikeMap) {
			auto abstractPipeline = pipelineFactory->CreateMeshPipeline(material.get(), properties, error);

			if (abstractPipeline == nullptr) {
				Logger::LogError("Failed to create the spike mesh pipeline: " + error);
				continue;
			}

			GPUMeshPipeline* pipeline = abstractPipeline.get();

			if (pipeline->Initialize((UInt32)spikeList.size()) == false)
				continue;

			pipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);
			pipeline->SetBuffer(INTERNAL_LIGHT_DATA_NAME, context.lightBuffer);

			for (auto& spikeData : spikeList) {
				pipeline->SetEntityBuffer(spikeData.entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, spikeData.transformBuffer);
				pipeline->SetEntityBuffer(spikeData.entity, INTERNAL_VERTEX_BUFFER_NAME, spikeData.meshController->GetVertexGPUBuffer());
				pipeline->SetEntityBuffer(spikeData.entity, INTERNAL_INDEX_BUFFER_NAME, spikeData.meshController->GetIndexGPUBuffer());
				pipeline->SetEntityConstant(spikeData.entity, "_height", spikeData.spikeRenderer->GetSpikeHeight());

				// every entity launches only the task groups its own mesh needs
				UInt32 triangleCount = spikeData.spikeRenderer->GetMesh()->GetIndexCount() / 3;
				pipeline->SetEntityThreadGroupCount(spikeData.entity, (triangleCount + trianglesPerTaskGroup - 1) / trianglesPerTaskGroup);
			}

			context.mainRenderPass->AddPipeline(pipeline);
			m_pipelines.push_back(std::move(abstractPipeline));
		}
	}

	void SpikeMeshRendererSetup::Teardown()
	{
		m_pipelines.clear();
	}
}
