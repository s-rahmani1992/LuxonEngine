#include "GBufferRendererSetup.h"
#include "../GPUMeshController.h"
#include "../GPUTexture2DController.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Logger.h>
#include <Rendering/GBufferRTReflectionRenderer.h>
#include <Rendering/Material.h>
#include <Rendering/RayTracingComponent.h>
#include <Rendering/ShaderInternalNames.h>
#include <boost/uuid/string_generator.hpp>
#include <map>
#include <memory>

namespace LuxonEngine::Rendering {
	namespace {
		bool IsWaterMaterial(const ref<Material>& material)
		{
			static const boost::uuids::uuid waterProgramGuid = boost::uuids::string_generator()(INTERNAL_WATER_PROGRAM_GUID);
			return material != nullptr && material->GetProgramGuid() == waterProgramGuid;
		}
	}

	void GBufferRendererSetup::Setup(std::span<GPURendererEntity> entities, GPURendererSetupContext& context)
	{
		Teardown();
		m_resourceFactory = context.resourceFactory;
		m_startTime = std::chrono::steady_clock::now();

		if (SetupGBuffer(entities, context) == false) {
			Logger::LogError("Failed to initialize the g buffer pipeline, the g buffer renderers are not drawn");
			Teardown();
			return;
		}

		context.prePasses.push_back(m_gBufferRenderPass.get());

		context.globalTextures.push_back({ INTERNAL_GBUFFER_POSITION_TEXTURE_NAME, m_renderTextures[Position].get() });
		context.globalTextures.push_back({ INTERNAL_GBUFFER_NORMAL_TEXTURE_NAME, m_renderTextures[Normal].get() });
		context.globalTextures.push_back({ INTERNAL_GBUFFER_MASK_TEXTURE_NAME, m_renderTextures[Mask].get() });

		SetupRayTracing(context);
		SetupShading(entities, context);
	}

	void GBufferRendererSetup::Update()
	{
		const float time = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_startTime).count();

		for (auto& water : m_waterGBuffers) {
			water.gBufferMaterial->SetValue("time", time);
			water.gBufferMaterial->SetValue("rippleDensity", water.source->GetValue("rippleDensity", 0.0f));
			water.gBufferMaterial->SetValue("rippleSize", water.source->GetValue("rippleSize", 1.0f));
			water.gBufferMaterial->SetValue("rippleStrength", water.source->GetValue("rippleStrength", 1.0f));
			water.gBufferMaterial->SetValue("rippleSpeed", water.source->GetValue("rippleSpeed", 1.0f));
		}
	}

	void GBufferRendererSetup::Teardown()
	{
		// the passes and the pipelines point to the textures
		m_gBufferRenderPass = nullptr;
		m_gBufferRasterization = nullptr;
		m_waterGBuffers.clear();
		m_shadingPipelines.clear();
		m_gBufferMaterial = nullptr;
		m_rayTracingPipeline = nullptr;
		m_rayTracingMaterial = nullptr;

		if (m_resourceFactory != nullptr) {
			for (auto& renderTexture : m_renderTextures)
				DestroyTexture(renderTexture);

			DestroyTexture(m_depthTexture);
			DestroyTexture(m_rayTracingOutput);
		}
	}

	template<typename TextureType>
	void GBufferRendererSetup::DestroyTexture(Ptr<TextureType>& texture)
	{
		Ptr<GPUTexture> base = std::move(texture);
		texture = nullptr;
		m_resourceFactory->DestroyTexture(base);
	}

	bool GBufferRendererSetup::SetupGBuffer(std::span<GPURendererEntity> entities, GPURendererSetupContext& context)
	{
		auto gBufferProgram = context.getInternalProgram ? context.getInternalProgram("G_Buffer_Program") : nullptr;

		if (gBufferProgram == nullptr)
			return false;

		m_gBufferMaterial = std::make_shared<Material>(gBufferProgram);

		for (UInt32 i = 0; i < TargetCount; i++) {
			Ptr<GPURenderTexture> renderTexture = context.resourceFactory->CreateRenderTexture(GPUTextureDesc{
				.width = context.renderWidth,
				.height = context.renderHeight,
				.format = m_formats[i],
				.usage = GPUTextureUsage::ShaderResource,
				.clearColor = std::array<float, 4>{ m_clearColors[i][0], m_clearColors[i][1], m_clearColors[i][2], m_clearColors[i][3] },
				});

			if (renderTexture == nullptr)
				return false;

			m_renderTextures[i] = std::move(renderTexture);
		}

		Ptr<GPUDepthTexture> depthTexture = context.resourceFactory->CreateDepthTexture(GPUTextureDesc{
			.width = context.renderWidth,
			.height = context.renderHeight,
			.format = context.depthFormat,
			});
		m_depthTexture = std::move(depthTexture);

		if (m_depthTexture == nullptr)
			return false;

		// the rasterization pipeline that draws into the g buffer. the formats of the pixel shader reflection do not describe the g buffer targets
		GPUPipelineFactory* pipelineFactory = context.pipelineFactory;
		GPURasterizationPipelineProperties properties;
		properties.cullMode = context.solidCullMode;
		properties.depthFormat = context.depthFormat;
		properties.renderTargetFormats.assign(std::begin(m_formats), std::end(m_formats));

		std::string error;
		auto gBufferPipeline = pipelineFactory->CreateRasterizationPipeline(m_gBufferMaterial.get(), properties, error);

		if (gBufferPipeline == nullptr) {
			Logger::LogError("Failed to create the g buffer pipeline: " + error);
			return false;
		}

		m_gBufferRasterization = std::move(gBufferPipeline);

		if (m_gBufferRasterization->Initialize((UInt32)entities.size()) == false)
			return false;

		// phase 1: the renderers are drawn into the g buffer textures
		std::vector<GPURenderTexture*> gBufferTargets;
		GPURenderPassParams gBufferPassParams;
		gBufferPassParams.depthTarget = m_depthTexture.get();
		gBufferPassParams.depthStoreOp = GPUStoreOp::DontCare;

		for (UInt32 i = 0; i < TargetCount; i++) {
			gBufferTargets.push_back(m_renderTextures[i].get());
			gBufferPassParams.clearColors.push_back({ m_clearColors[i][0], m_clearColors[i][1], m_clearColors[i][2], m_clearColors[i][3] });
		}

		m_gBufferRenderPass = context.passFactory->CreateRenderPass(gBufferTargets, gBufferPassParams);
		if (m_gBufferRenderPass == nullptr)
			return false;

		m_gBufferRenderPass->AddPipeline(m_gBufferRasterization.get());

		// the camera view of the base context is in a non shader visible heap, so it can be the source of a descriptor copy
		m_gBufferRasterization->SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);

		auto waterProgram = context.getInternalProgram ? context.getInternalProgram("Water_G_Buffer_Program") : nullptr;
		std::map<ref<Material>, std::vector<GPURendererEntity*>> waterEntities;

		for (auto& rendererEntity : entities) {
			auto renderer = RendererCast<GBufferRTReflectionRenderer>(rendererEntity.renderer);

			if (renderer == nullptr || renderer->GetMesh() == nullptr)
				continue;

			auto meshController = renderer->GetMesh()->GetGPUHandle();

			if (meshController == nullptr) // the mesh is not uploaded to the GPU, the entity is not drawn
				continue;

			if (waterProgram != nullptr && IsWaterMaterial(renderer->GetMaterial())) {
				waterEntities[renderer->GetMaterial()].push_back(&rendererEntity);
				continue;
			}

			m_gBufferRasterization->SetEntityBuffer(rendererEntity.entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, rendererEntity.transformBuffer);
			m_gBufferRasterization->SetEntityGeometry(rendererEntity.entity, meshController.get());
		}

		for (auto& [source, waterList] : waterEntities) {
			WaterGBuffer water;
			water.source = source;
			water.gBufferMaterial = std::make_shared<Material>(waterProgram);
			water.pipeline = pipelineFactory->CreateRasterizationPipeline(water.gBufferMaterial.get(), properties, error);

			if (water.pipeline == nullptr || water.pipeline->Initialize((UInt32)waterList.size()) == false) {
				Logger::LogError("Failed to create the water g buffer pipeline: " + error);
				continue;
			}

			water.pipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);

			for (auto* rendererEntity : waterList) {
				auto renderer = RendererCast<GBufferRTReflectionRenderer>(rendererEntity->renderer);
				water.pipeline->SetEntityBuffer(rendererEntity->entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, rendererEntity->transformBuffer);
				water.pipeline->SetEntityGeometry(rendererEntity->entity, renderer->GetMesh()->GetGPUHandle().get());
			}

			m_gBufferRenderPass->AddPipeline(water.pipeline.get());
			m_waterGBuffers.push_back(std::move(water));
		}

		Update();

		// the third phase pipelines of the main render pass sample the g buffer textures
		for (auto& renderTexture : m_renderTextures)
			context.mainRenderPass->Use(renderTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Fragment);

		return true;
	}

	void GBufferRendererSetup::SetupRayTracing(GPURendererSetupContext& context)
	{
		// the output of the ray tracing phase. it is written as an unordered access view and sampled by the third phase
		Ptr<GPUTexture> outputTexture = context.resourceFactory->CreateTexture(GPUTextureDesc{
			.width = context.renderWidth,
			.height = context.renderHeight,
			.format = GPUFormat::R32G32B32A32_FLOAT,
			.usage = GPUTextureUsage::UnorderedAccess | GPUTextureUsage::ShaderResource,
			.name = L"Ray Tracing Output Texture",
			});
		m_rayTracingOutput = std::move(outputTexture);

		auto globalProgram = context.getInternalProgram ? context.getInternalProgram("G_Buffer_RT_Global_Program") : nullptr;

		if (m_rayTracingOutput == nullptr || globalProgram == nullptr) {
			Logger::LogError("Failed to create the resources of the ray tracing stage, the reflections are not traced");
			DestroyTexture(m_rayTracingOutput);
			return;
		}

		m_rayTracingMaterial = std::make_shared<Material>(globalProgram);

		float missColor[4] = { context.backgroundColor[0], context.backgroundColor[1], context.backgroundColor[2], context.backgroundColor[3] };
		m_rayTracingMaterial->SetValue("missColor", missColor, sizeof(missColor));

		GPUPipelineFactory* pipelineFactory = context.pipelineFactory;
		std::string error;
		auto rayTracingPipeline = pipelineFactory->CreateRayTracingPipeline(GPURayTracingPipelineProperties{}, m_rayTracingMaterial.get(), *context.sceneEntities, error);

		if (rayTracingPipeline == nullptr) {
			Logger::LogError("Failed to create the ray tracing pipeline: " + error);
			m_rayTracingMaterial = nullptr;
			DestroyTexture(m_rayTracingOutput);
			return;
		}

		m_rayTracingPipeline = std::move(rayTracingPipeline);

		m_rayTracingPipeline->SetDimensions(context.renderWidth, context.renderHeight);

		// the views are in non shader visible heaps, so they can be the source of the descriptor copies
		m_rayTracingPipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);
		m_rayTracingPipeline->SetBuffer(INTERNAL_LIGHT_DATA_NAME, context.lightBuffer);
		m_rayTracingPipeline->SetTexture(INTERNAL_GBUFFER_POSITION_TEXTURE_NAME, m_renderTextures[Position].get());
		m_rayTracingPipeline->SetTexture(INTERNAL_GBUFFER_NORMAL_TEXTURE_NAME, m_renderTextures[Normal].get());
		m_rayTracingPipeline->SetTexture(INTERNAL_GBUFFER_MASK_TEXTURE_NAME, m_renderTextures[Mask].get());
		m_rayTracingPipeline->SetTexture(INTERNAL_RT_OUTPUT_TEXTURE_NAME, m_rayTracingOutput.get());

		for (auto& entity : context.allEntities) {
			auto rtComponent = entity.entity->GetRayTracingComponent();

			if (rtComponent == nullptr || rtComponent->GetMesh() == nullptr)
				continue;

			auto meshController = rtComponent->GetMesh()->GetGPUHandle();

			if (meshController == nullptr) // the mesh is not uploaded to the GPU, the entity is not traced
				continue;

			GameEntity* gameEntity = entity.entity;
			m_rayTracingPipeline->SetEntityBuffer(gameEntity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, entity.transformBuffer);
			m_rayTracingPipeline->SetEntityBuffer(gameEntity, INTERNAL_VERTEX_BUFFER_NAME, meshController->GetVertexGPUBuffer());
			m_rayTracingPipeline->SetEntityBuffer(gameEntity, INTERNAL_INDEX_BUFFER_NAME, meshController->GetIndexGPUBuffer());
		}

		// the compute pass writes the output and reads the g buffer, the third phase of the main render pass samples the output
		context.computePass->Use(m_rayTracingOutput.get(), GPUResourceUsage::UnorderedAccess, GPUShaderStage::RayTracing);
		context.mainRenderPass->Use(m_rayTracingOutput.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Fragment);

		for (auto& renderTexture : m_renderTextures)
			context.computePass->Use(renderTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Fragment | GPUShaderStage::Compute);

		context.computePass->AddPipeline(m_rayTracingPipeline.get());

		context.globalTextures.push_back({ INTERNAL_RT_OUTPUT_TEXTURE_NAME, m_rayTracingOutput.get() });
	}

	void GBufferRendererSetup::SetupShading(std::span<GPURendererEntity> entities, GPURendererSetupContext& context)
	{
		struct ShadingEntityData {
			GameEntity* entity;
			GPUBuffer* transformBuffer;
			ref<GPUMeshController> meshController;
		};

		std::map<ref<Material>, std::vector<ShadingEntityData>> materialMap;

		// group the entities by their material, one pipeline is created per material
		for (auto& rendererEntity : entities) {
			auto renderer = RendererCast<GBufferRTReflectionRenderer>(rendererEntity.renderer);

			if (renderer == nullptr || renderer->GetMesh() == nullptr)
				continue;

			auto material = renderer->GetMaterial();

			if (material == nullptr) {
				Logger::LogWarning("The g buffer renderer of " + rendererEntity.entity->GetName() + " has no material and is not drawn");
				continue;
			}

			auto meshController = renderer->GetMesh()->GetGPUHandle();
			if (meshController == nullptr) // the mesh is not uploaded to the GPU
				continue;

			materialMap[material].push_back(ShadingEntityData{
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

			// the g buffer and the ray tracing output. a program that does not use them ignores them
			for (auto& globalTexture : context.globalTextures)
				pipeline->SetTexture(globalTexture.name, globalTexture.texture);

			for (auto& entityData : entityList) {
				pipeline->SetEntityBuffer(entityData.entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, entityData.transformBuffer);
				pipeline->SetEntityGeometry(entityData.entity, entityData.meshController.get());
			}

			context.mainRenderPass->AddPipeline(pipeline);
			m_shadingPipelines.push_back(std::move(abstractPipeline));
		}
	}
}
