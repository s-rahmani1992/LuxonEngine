#include "PostProcessSetup.h"
#include "../GPUMeshController.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Logger.h>
#include <Core/PostProcess.h>
#include <Core/Texture2D.h>
#include <Rendering/DecalReceiver.h>
#include <Rendering/RainReceiver.h>
#include <Rendering/GBufferRTReflectionRenderer.h>
#include <Rendering/Material.h>
#include <Rendering/MeshRenderer.h>
#include <Rendering/ShaderInternalNames.h>

namespace LuxonEngine::Rendering {
	namespace {
		constexpr UInt32 DecalHeightMapSize = 512;
		constexpr UInt32 RainHeightMapSize = 1024;
		constexpr float EmptyHeight = -60000.0f;
		constexpr UInt32 DecalBit = 1;
		constexpr UInt32 RainBit = 2;

		Mesh* GetReceiverMesh(const GPURendererEntity& rendererEntity)
		{
			if (auto meshRenderer = RendererCast<MeshRenderer>(rendererEntity.renderer))
				return meshRenderer->GetMesh().get();

			if (auto gBufferRenderer = RendererCast<GBufferRTReflectionRenderer>(rendererEntity.renderer))
				return gBufferRenderer->GetMesh().get();

			return nullptr;
		}

		template<typename TTexture>
		void DestroyTexture(GPUResourceFactory* factory, Ptr<TTexture>& texture)
		{
			Ptr<GPUTexture> released = std::move(texture);

			if (released != nullptr)
				factory->DestroyTexture(released);
		}

		Ptr<GPURenderTexture> CreateTarget(GPURendererSetupContext& context, UInt32 width, UInt32 height, GPUFormat format, float clearRed = 0.0f)
		{
			return context.resourceFactory->CreateRenderTexture(GPUTextureDesc{
				.width = width,
				.height = height,
				.format = format,
				.usage = GPUTextureUsage::ShaderResource,
				.clearColor = std::array<float, 4>{ clearRed, 0.0f, 0.0f, 0.0f },
				});
		}
	}

	PostProcessSetup::~PostProcessSetup()
	{
		Teardown();
	}

	void PostProcessSetup::Setup(std::span<PostProcess* const> postProcesses, GPURendererSetupContext& context)
	{
		Teardown();
		m_resourceFactory = context.resourceFactory;
		m_startTime = std::chrono::steady_clock::now();

		if (postProcesses.empty())
			return;

		std::vector<DrawnEntity> drawn;
		UInt32 receivers = 0;

		for (auto& rendererEntity : context.allEntities) {
			Mesh* mesh = GetReceiverMesh(rendererEntity);

			if (mesh == nullptr || mesh->GetGPUHandle() == nullptr)
				continue;

			UInt32 mask = 0;

			if (rendererEntity.entity->GetComponent<DecalReceiver>() != nullptr)
				mask |= DecalBit;

			if (rendererEntity.entity->GetComponent<RainReceiver>() != nullptr)
				mask |= RainBit;

			drawn.push_back({ &rendererEntity, mesh->GetGPUHandle(), mask });
			receivers |= mask;
		}

		for (auto* postProcess : postProcesses) {
			auto decal = dynamic_cast<const DecalPostProcess*>(postProcess);
			auto rain = dynamic_cast<const RainPostProcess*>(postProcess);
			const bool useDecal = decal != nullptr && decal->texture != nullptr && (receivers & DecalBit) != 0;
			const bool useRain = rain != nullptr && (receivers & RainBit) != 0;

			if (useDecal == false && useRain == false)
				continue;

			if (m_gBufferPass == nullptr && SetupGBuffer(drawn, context) == false) {
				Teardown();
				return;
			}

			Effect effect;
			effect.source = postProcess;
			effect.isRain = useRain;

			const bool created = useRain ? SetupRain(effect, *rain, drawn, context) : SetupDecal(effect, *decal, drawn, context);

			if (created)
				m_effects.push_back(std::move(effect));
			else
				ReleaseEffect(effect);
		}

		if (m_effects.empty()) {
			Teardown();
			return;
		}

		context.prePasses.push_back(m_gBufferPass.get());

		for (auto& effect : m_effects) {
			context.prePasses.push_back(effect.heightMap.pass.get());

			if (effect.copy.pass != nullptr)
				context.postPasses.push_back(effect.copy.pass.get());

			context.postPasses.push_back(effect.apply.pass.get());
		}
	}

	void PostProcessSetup::Update(std::span<const Ptr<PostProcess>> postProcesses)
	{
		const Float time = std::chrono::duration<Float>(std::chrono::steady_clock::now() - m_startTime).count();

		for (auto& effect : m_effects) {
			auto it = std::find_if(postProcesses.begin(), postProcesses.end(), [&effect](const Ptr<PostProcess>& entry) { return entry.get() == effect.source; });
			PostProcess* source = it == postProcesses.end() ? nullptr : it->get();

			if (effect.isRain) {
				effect.apply.material->SetValue("time", time);

				if (auto rain = dynamic_cast<const RainPostProcess*>(source))
					SetRainValues(effect, *rain);
				else {
					effect.apply.material->SetValue("density", 0.0f);
					effect.apply.material->SetValue("wetness", 0.0f);
				}
			}
			else {
				if (auto decal = dynamic_cast<const DecalPostProcess*>(source))
					SetDecalValues(effect, *decal);
				else
					effect.apply.material->SetValue("decalAlpha", 0.0f);
			}
		}
	}

	void PostProcessSetup::Teardown()
	{
		for (auto& effect : m_effects)
			ReleaseEffect(effect);

		m_effects.clear();
		m_gBufferPass = nullptr;
		m_gBufferPipeline = nullptr;
		m_gBufferMaterial = nullptr;

		if (m_resourceFactory == nullptr)
			return;

		DestroyTexture(m_resourceFactory, m_positionTexture);
		DestroyTexture(m_resourceFactory, m_maskTexture);
		DestroyTexture(m_resourceFactory, m_normalTexture);
		DestroyTexture(m_resourceFactory, m_localPositionTexture);
		DestroyTexture(m_resourceFactory, m_depthTexture);
	}

	void PostProcessSetup::ReleaseEffect(Effect& effect)
	{
		effect.apply = ComputeStep();
		effect.copy = ComputeStep();
		effect.heightMap.pass = nullptr;
		effect.heightMap.pipeline = nullptr;
		DestroyTexture(m_resourceFactory, effect.heightMap.texture);
		DestroyTexture(m_resourceFactory, effect.heightMap.depth);
		DestroyTexture(m_resourceFactory, effect.sceneColor);
	}

	bool PostProcessSetup::SetupGBuffer(std::span<const DrawnEntity> drawn, GPURendererSetupContext& context)
	{
		auto program = context.getInternalProgram ? context.getInternalProgram("Post_Process_G_Buffer_Program") : nullptr;

		if (program == nullptr) {
			Logger::LogError("The post process g buffer program is not registered, the post processes are not drawn");
			return false;
		}

		m_positionTexture = CreateTarget(context, context.renderWidth, context.renderHeight, GPUFormat::R16G16B16A16_FLOAT);
		m_maskTexture = CreateTarget(context, context.renderWidth, context.renderHeight, GPUFormat::R32_UINT);
		m_normalTexture = CreateTarget(context, context.renderWidth, context.renderHeight, GPUFormat::R16G16B16A16_FLOAT);
		m_localPositionTexture = CreateTarget(context, context.renderWidth, context.renderHeight, GPUFormat::R32G32B32A32_FLOAT);
		m_depthTexture = context.resourceFactory->CreateDepthTexture(GPUTextureDesc{
			.width = context.renderWidth,
			.height = context.renderHeight,
			.format = context.depthFormat,
			});

		if (m_positionTexture == nullptr || m_maskTexture == nullptr || m_normalTexture == nullptr || m_localPositionTexture == nullptr || m_depthTexture == nullptr)
			return false;

		m_gBufferMaterial = std::make_shared<Material>(program);

		GPURasterizationPipelineProperties properties;
		properties.cullMode = context.solidCullMode;
		properties.depthFormat = context.depthFormat;
		properties.renderTargetFormats = { GPUFormat::R16G16B16A16_FLOAT, GPUFormat::R32_UINT, GPUFormat::R16G16B16A16_FLOAT, GPUFormat::R32G32B32A32_FLOAT };

		std::string error;
		m_gBufferPipeline = context.pipelineFactory->CreateRasterizationPipeline(m_gBufferMaterial.get(), properties, error);

		if (m_gBufferPipeline == nullptr) {
			Logger::LogError("Failed to create the post process g buffer pipeline: " + error);
			return false;
		}

		if (m_gBufferPipeline->Initialize((UInt32)drawn.size()) == false)
			return false;

		GPURenderPassParams passParams;
		passParams.depthTarget = m_depthTexture.get();
		passParams.depthStoreOp = GPUStoreOp::DontCare;
		passParams.clearColors = { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };

		m_gBufferPass = context.passFactory->CreateRenderPass({ m_positionTexture.get(), m_maskTexture.get(), m_normalTexture.get(), m_localPositionTexture.get() }, passParams);

		if (m_gBufferPass == nullptr)
			return false;

		m_gBufferPass->AddPipeline(m_gBufferPipeline.get());
		m_gBufferPipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);

		for (auto& [rendererEntity, meshController, mask] : drawn) {
			m_gBufferPipeline->SetEntityConstant(rendererEntity->entity, "_receiverMask", mask);
			m_gBufferPipeline->SetEntityBuffer(rendererEntity->entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, rendererEntity->transformBuffer);
			m_gBufferPipeline->SetEntityGeometry(rendererEntity->entity, meshController.get());
		}

		return true;
	}

	bool PostProcessSetup::SetupHeightMap(HeightMap& heightMap, UInt32 size, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context)
	{
		auto program = context.getInternalProgram ? context.getInternalProgram("Top_Height_Program") : nullptr;

		if (program == nullptr) {
			Logger::LogError("The top height program is not registered, the post processes are not drawn");
			return false;
		}

		heightMap.material = std::make_shared<Material>(program);

		GPURasterizationPipelineProperties properties;
		properties.depthFormat = context.depthFormat;
		properties.renderTargetFormats = { GPUFormat::R16G16B16A16_FLOAT };

		std::string error;
		heightMap.pipeline = context.pipelineFactory->CreateRasterizationPipeline(heightMap.material.get(), properties, error);

		if (heightMap.pipeline == nullptr) {
			Logger::LogError("Failed to create the top height pipeline: " + error);
			return false;
		}

		if (heightMap.pipeline->Initialize((UInt32)drawn.size()) == false)
			return false;

		heightMap.texture = CreateTarget(context, size, size, GPUFormat::R16G16B16A16_FLOAT, EmptyHeight);
		heightMap.depth = context.resourceFactory->CreateDepthTexture(GPUTextureDesc{ .width = size, .height = size, .format = context.depthFormat });

		if (heightMap.texture == nullptr || heightMap.depth == nullptr)
			return false;

		GPURenderPassParams passParams;
		passParams.depthTarget = heightMap.depth.get();
		passParams.depthStoreOp = GPUStoreOp::DontCare;
		passParams.clearColors = { { EmptyHeight, 0.0f, 0.0f, 0.0f } };

		heightMap.pass = context.passFactory->CreateRenderPass({ heightMap.texture.get() }, passParams);

		if (heightMap.pass == nullptr)
			return false;

		heightMap.pass->AddPipeline(heightMap.pipeline.get());

		for (auto& drawnEntity : drawn) {
			auto* rendererEntity = drawnEntity.rendererEntity;
			heightMap.pipeline->SetEntityBuffer(rendererEntity->entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, rendererEntity->transformBuffer);
			heightMap.pipeline->SetEntityGeometry(rendererEntity->entity, drawnEntity.meshController.get());
		}

		return true;
	}

	bool PostProcessSetup::SetupStep(ComputeStep& step, const std::string& programName, GPURendererSetupContext& context)
	{
		auto program = context.getInternalProgram ? context.getInternalProgram(programName) : nullptr;

		if (program == nullptr) {
			Logger::LogError("The program " + programName + " is not registered, the post process is not drawn");
			return false;
		}

		step.material = std::make_shared<Material>(program);

		std::string error;
		step.pipeline = context.pipelineFactory->CreateComputePipeline(step.material.get(), error);

		if (step.pipeline == nullptr) {
			Logger::LogError("Failed to create the pipeline of " + programName + ": " + error);
			return false;
		}

		if (step.pipeline->Initialize() == false)
			return false;

		const UInt32 groupSize = (std::max)(1u, step.pipeline->GetThreadGroupSizeX());
		step.pipeline->SetThreadGroupCount((context.renderWidth + groupSize - 1) / groupSize, (context.renderHeight + groupSize - 1) / groupSize);

		step.pass = context.passFactory->CreateComputePass();

		if (step.pass == nullptr)
			return false;

		step.pass->AddPipeline(step.pipeline.get());
		return true;
	}

	bool PostProcessSetup::SetupDecal(Effect& effect, const DecalPostProcess& decal, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context)
	{
		if (SetupHeightMap(effect.heightMap, DecalHeightMapSize, drawn, context) == false || SetupStep(effect.apply, "Decal_Compute_Program", context) == false)
			return false;

		if (decal.texture->GetGPUHandle() == nullptr)
			context.assetManager->UploadTextureToGPU(decal.texture);

		SetDecalValues(effect, decal);
		effect.apply.material->SetTexture2D("decalTexture", decal.texture);

		auto& pipeline = *effect.apply.pipeline;
		pipeline.SetTexture(INTERNAL_GBUFFER_POSITION_TEXTURE_NAME, m_positionTexture.get());
		pipeline.SetTexture(INTERNAL_GBUFFER_MASK_TEXTURE_NAME, m_maskTexture.get());
		pipeline.SetTexture(INTERNAL_HEIGHT_TEXTURE_NAME, effect.heightMap.texture.get());
		pipeline.SetTexture(INTERNAL_RT_OUTPUT_TEXTURE_NAME, context.mainRenderTarget);

		auto& pass = *effect.apply.pass;
		pass.Use(m_positionTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(m_maskTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(effect.heightMap.texture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(context.mainRenderTarget, GPUResourceUsage::UnorderedAccess, GPUShaderStage::Compute);
		return true;
	}

	bool PostProcessSetup::SetupRain(Effect& effect, const RainPostProcess& rain, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context)
	{
		if (SetupHeightMap(effect.heightMap, RainHeightMapSize, drawn, context) == false
			|| SetupStep(effect.copy, "Copy_Color_Program", context) == false
			|| SetupStep(effect.apply, "Rain_Compute_Program", context) == false)
			return false;

		effect.sceneColor = context.resourceFactory->CreateRenderTexture(GPUTextureDesc{
			.width = context.renderWidth,
			.height = context.renderHeight,
			.format = context.mainRenderTargetFormat,
			.usage = GPUTextureUsage::ShaderResource | GPUTextureUsage::UnorderedAccess,
			});

		if (effect.sceneColor == nullptr)
			return false;

		SetRainValues(effect, rain);
		effect.apply.material->SetValue("time", 0.0f);

		effect.copy.pipeline->SetTexture(INTERNAL_SCENE_COLOR_TEXTURE_NAME, context.mainRenderTarget);
		effect.copy.pipeline->SetTexture(INTERNAL_RT_OUTPUT_TEXTURE_NAME, effect.sceneColor.get());
		effect.copy.pass->Use(context.mainRenderTarget, GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		effect.copy.pass->Use(effect.sceneColor.get(), GPUResourceUsage::UnorderedAccess, GPUShaderStage::Compute);

		auto& pipeline = *effect.apply.pipeline;
		pipeline.SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);
		pipeline.SetBuffer(INTERNAL_LIGHT_DATA_NAME, context.lightBuffer);
		pipeline.SetTexture(INTERNAL_GBUFFER_POSITION_TEXTURE_NAME, m_positionTexture.get());
		pipeline.SetTexture(INTERNAL_GBUFFER_MASK_TEXTURE_NAME, m_maskTexture.get());
		pipeline.SetTexture(INTERNAL_GBUFFER_NORMAL_TEXTURE_NAME, m_normalTexture.get());
		pipeline.SetTexture(INTERNAL_LOCAL_POSITION_TEXTURE_NAME, m_localPositionTexture.get());
		pipeline.SetTexture(INTERNAL_HEIGHT_TEXTURE_NAME, effect.heightMap.texture.get());
		pipeline.SetTexture(INTERNAL_SCENE_COLOR_TEXTURE_NAME, effect.sceneColor.get());
		pipeline.SetTexture(INTERNAL_RT_OUTPUT_TEXTURE_NAME, context.mainRenderTarget);

		auto& pass = *effect.apply.pass;
		pass.Use(m_positionTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(m_maskTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(m_normalTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(m_localPositionTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(effect.heightMap.texture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(effect.sceneColor.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		pass.Use(context.mainRenderTarget, GPUResourceUsage::UnorderedAccess, GPUShaderStage::Compute);
		return true;
	}

	void PostProcessSetup::SetArea(Material& material, const Vector2& position, const Vector2& scale, Float angle)
	{
		material.SetValue("areaPosition", position);
		material.SetValue("areaScale", scale);
		material.SetValue("areaAngle", angle);
	}

	void PostProcessSetup::SetDecalValues(Effect& effect, const DecalPostProcess& decal)
	{
		const Float angle = decal.angleDeg * 3.14159265f / 180.0f;
		SetArea(*effect.heightMap.material, decal.position, decal.scale, angle);

		Material& material = *effect.apply.material;
		material.SetValue("decalPosition", decal.position);
		material.SetValue("decalScale", decal.scale);
		material.SetValue("decalAngle", angle);
		material.SetValue("decalAlpha", decal.alpha);
	}

	void PostProcessSetup::SetRainValues(Effect& effect, const RainPostProcess& rain)
	{
		const Float size = (std::max)(rain.areaSize, 0.1f);
		const Vector2 scale(size, size);
		SetArea(*effect.heightMap.material, rain.areaPosition, scale, 0.0f);

		Material& material = *effect.apply.material;
		material.SetValue("areaPosition", rain.areaPosition);
		material.SetValue("areaScale", scale);
		material.SetValue("dropSize", rain.dropSize);
		material.SetValue("waveSize", rain.waveSize);
		material.SetValue("density", rain.density);
		material.SetValue("refraction", rain.refraction);
		material.SetValue("wetness", rain.wetness);
		material.SetValue("dropLife", rain.dropLife);
		material.SetValue("waveLife", rain.waveLife);
		material.SetValue("slideSpeed", rain.slideSpeed);
	}
}
