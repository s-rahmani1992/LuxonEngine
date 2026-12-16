#include "DecalPostProcessSetup.h"
#include "../GPUMeshController.h"
#include <Core/GameEntity.h>
#include <Core/Mesh.h>
#include <Core/Logger.h>
#include <Core/PostProcess.h>
#include <Core/Texture2D.h>
#include <Rendering/DecalReceiver.h>
#include <Rendering/GBufferRTReflectionRenderer.h>
#include <Rendering/Material.h>
#include <Rendering/MeshRenderer.h>
#include <Rendering/ShaderInternalNames.h>

namespace LuxonEngine::Rendering {
	namespace {
		constexpr UInt32 HeightMapSize = 512;
		constexpr float EmptyHeight = -60000.0f;

		Mesh* GetReceiverMesh(const GPURendererEntity& rendererEntity)
		{
			if (auto meshRenderer = RendererCast<MeshRenderer>(rendererEntity.renderer))
				return meshRenderer->GetMesh().get();

			if (auto gBufferRenderer = RendererCast<GBufferRTReflectionRenderer>(rendererEntity.renderer))
				return gBufferRenderer->GetMesh().get();

			return nullptr;
		}
	}

	DecalPostProcessSetup::~DecalPostProcessSetup()
	{
		Teardown();
	}

	void DecalPostProcessSetup::Setup(std::span<PostProcess* const> postProcesses, GPURendererSetupContext& context)
	{
		Teardown();
		m_resourceFactory = context.resourceFactory;

		std::vector<const DecalPostProcess*> decals;

		for (auto* postProcess : postProcesses) {
			auto decal = dynamic_cast<const DecalPostProcess*>(postProcess);

			if (decal != nullptr && decal->texture != nullptr)
				decals.push_back(decal);
		}

		if (decals.empty())
			return;

		std::vector<DrawnEntity> drawn;
		bool hasReceiver = false;

		for (auto& rendererEntity : context.allEntities) {
			Mesh* mesh = GetReceiverMesh(rendererEntity);

			if (mesh == nullptr || mesh->GetGPUHandle() == nullptr)
				continue;

			drawn.push_back({ &rendererEntity, mesh->GetGPUHandle() });
			hasReceiver = hasReceiver || rendererEntity.entity->GetComponent<DecalReceiver>() != nullptr;
		}

		if (hasReceiver == false)
			return;

		m_heightDepthTexture = context.resourceFactory->CreateDepthTexture(GPUTextureDesc{
			.width = HeightMapSize,
			.height = HeightMapSize,
			.format = context.depthFormat,
			});

		if (m_heightDepthTexture == nullptr || SetupGBuffer(drawn, context) == false) {
			Teardown();
			return;
		}

		for (auto* decal : decals)
			SetupDecal(*decal, drawn, context);

		if (m_decals.empty()) {
			Teardown();
			return;
		}

		context.prePasses.push_back(m_gBufferPass.get());

		for (auto& decal : m_decals) {
			context.prePasses.push_back(decal.heightPass.get());
			context.postPasses.push_back(decal.pass.get());
		}
	}

	void DecalPostProcessSetup::Update(std::span<const Ptr<PostProcess>> postProcesses)
	{
		for (auto& decal : m_decals) {
			auto it = std::find_if(postProcesses.begin(), postProcesses.end(), [&decal](const Ptr<PostProcess>& entry) { return entry.get() == decal.source; });

			if (it == postProcesses.end())
				decal.material->SetValue("decalAlpha", 0.0f);
			else {
				SetDecalValues(*decal.material, *decal.source);
				SetDecalValues(*decal.heightMaterial, *decal.source);
			}
		}
	}

	void DecalPostProcessSetup::SetDecalValues(Material& material, const DecalPostProcess& decal)
	{
		material.SetValue("decalPosition", decal.position);
		material.SetValue("decalScale", decal.scale);
		material.SetValue("decalAngle", decal.angleDeg * 3.14159265f / 180.0f);
		material.SetValue("decalAlpha", decal.alpha);
	}

	void DecalPostProcessSetup::Teardown()
	{
		for (auto& decal : m_decals) {
			decal.heightPass = nullptr;
			decal.heightPipeline = nullptr;
			Ptr<GPUTexture> height = std::move(decal.heightTexture);
			m_resourceFactory->DestroyTexture(height);
		}

		m_decals.clear();
		m_gBufferPass = nullptr;
		m_gBufferPipeline = nullptr;
		m_gBufferMaterial = nullptr;

		if (m_resourceFactory == nullptr)
			return;

		Ptr<GPUTexture> position = std::move(m_positionTexture);
		Ptr<GPUTexture> mask = std::move(m_maskTexture);
		Ptr<GPUTexture> depth = std::move(m_depthTexture);
		m_resourceFactory->DestroyTexture(position);
		m_resourceFactory->DestroyTexture(mask);
		m_resourceFactory->DestroyTexture(depth);
		Ptr<GPUTexture> heightDepth = std::move(m_heightDepthTexture);
		m_resourceFactory->DestroyTexture(heightDepth);
	}

	bool DecalPostProcessSetup::SetupGBuffer(std::span<const DrawnEntity> drawn, GPURendererSetupContext& context)
	{
		auto program = context.getInternalProgram ? context.getInternalProgram("Decal_G_Buffer_Program") : nullptr;

		if (program == nullptr) {
			Logger::LogError("The decal g buffer program is not registered, the decals are not drawn");
			return false;
		}

		m_positionTexture = context.resourceFactory->CreateRenderTexture(GPUTextureDesc{
			.width = context.renderWidth,
			.height = context.renderHeight,
			.format = GPUFormat::R16G16B16A16_FLOAT,
			.usage = GPUTextureUsage::ShaderResource,
			.clearColor = std::array<float, 4>{ 0.0f, 0.0f, 0.0f, 0.0f },
			});
		m_maskTexture = context.resourceFactory->CreateRenderTexture(GPUTextureDesc{
			.width = context.renderWidth,
			.height = context.renderHeight,
			.format = GPUFormat::R32_UINT,
			.usage = GPUTextureUsage::ShaderResource,
			.clearColor = std::array<float, 4>{ 0.0f, 0.0f, 0.0f, 0.0f },
			});
		m_depthTexture = context.resourceFactory->CreateDepthTexture(GPUTextureDesc{
			.width = context.renderWidth,
			.height = context.renderHeight,
			.format = context.depthFormat,
			});

		if (m_positionTexture == nullptr || m_maskTexture == nullptr || m_depthTexture == nullptr)
			return false;

		m_gBufferMaterial = std::make_shared<Material>(program);

		GPURasterizationPipelineProperties properties;
		properties.cullMode = context.solidCullMode;
		properties.depthFormat = context.depthFormat;
		properties.renderTargetFormats = { GPUFormat::R16G16B16A16_FLOAT, GPUFormat::R32_UINT };

		std::string error;
		m_gBufferPipeline = context.pipelineFactory->CreateRasterizationPipeline(m_gBufferMaterial.get(), properties, error);

		if (m_gBufferPipeline == nullptr) {
			Logger::LogError("Failed to create the decal g buffer pipeline: " + error);
			return false;
		}

		if (m_gBufferPipeline->Initialize((UInt32)drawn.size()) == false)
			return false;

		GPURenderPassParams passParams;
		passParams.depthTarget = m_depthTexture.get();
		passParams.depthStoreOp = GPUStoreOp::DontCare;
		passParams.clearColors = { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };

		m_gBufferPass = context.passFactory->CreateRenderPass({ m_positionTexture.get(), m_maskTexture.get() }, passParams);

		if (m_gBufferPass == nullptr)
			return false;

		m_gBufferPass->AddPipeline(m_gBufferPipeline.get());
		m_gBufferPipeline->SetBuffer(INTERNAL_CAMERA_DATA_NAME, context.cameraBuffer);

		for (auto& [rendererEntity, meshController] : drawn) {
			const UInt32 mask = rendererEntity->entity->GetComponent<DecalReceiver>() != nullptr ? 1u : 0u;
			m_gBufferPipeline->SetEntityConstant(rendererEntity->entity, "_decalMask", mask);
			m_gBufferPipeline->SetEntityBuffer(rendererEntity->entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, rendererEntity->transformBuffer);
			m_gBufferPipeline->SetEntityGeometry(rendererEntity->entity, meshController.get());
		}

		return true;
	}

	bool DecalPostProcessSetup::SetupHeightPass(Decal& data, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context)
	{
		auto program = context.getInternalProgram ? context.getInternalProgram("Decal_Height_Program") : nullptr;

		if (program == nullptr) {
			Logger::LogError("The decal height program is not registered, the decals are not drawn");
			return false;
		}

		data.heightMaterial = std::make_shared<Material>(program);
		SetDecalValues(*data.heightMaterial, *data.source);

		GPURasterizationPipelineProperties properties;
		properties.depthFormat = context.depthFormat;
		properties.renderTargetFormats = { GPUFormat::R16G16B16A16_FLOAT };

		std::string error;
		data.heightPipeline = context.pipelineFactory->CreateRasterizationPipeline(data.heightMaterial.get(), properties, error);

		if (data.heightPipeline == nullptr) {
			Logger::LogError("Failed to create the decal height pipeline: " + error);
			return false;
		}

		if (data.heightPipeline->Initialize((UInt32)drawn.size()) == false)
			return false;

		data.heightTexture = context.resourceFactory->CreateRenderTexture(GPUTextureDesc{
			.width = HeightMapSize,
			.height = HeightMapSize,
			.format = GPUFormat::R16G16B16A16_FLOAT,
			.usage = GPUTextureUsage::ShaderResource,
			.clearColor = std::array<float, 4>{ EmptyHeight, 0.0f, 0.0f, 0.0f },
			});

		if (data.heightTexture == nullptr)
			return false;

		GPURenderPassParams passParams;
		passParams.depthTarget = m_heightDepthTexture.get();
		passParams.depthStoreOp = GPUStoreOp::DontCare;
		passParams.clearColors = { { EmptyHeight, 0.0f, 0.0f, 0.0f } };

		data.heightPass = context.passFactory->CreateRenderPass({ data.heightTexture.get() }, passParams);

		if (data.heightPass == nullptr)
			return false;

		data.heightPass->AddPipeline(data.heightPipeline.get());

		for (auto& [rendererEntity, meshController] : drawn) {
			data.heightPipeline->SetEntityBuffer(rendererEntity->entity, INTERNAL_OBJECT_TRANSFORM_DATA_NAME, rendererEntity->transformBuffer);
			data.heightPipeline->SetEntityGeometry(rendererEntity->entity, meshController.get());
		}

		return true;
	}

	void DecalPostProcessSetup::SetupDecal(const DecalPostProcess& decal, std::span<const DrawnEntity> drawn, GPURendererSetupContext& context)
	{
		auto program = context.getInternalProgram ? context.getInternalProgram("Decal_Compute_Program") : nullptr;

		if (program == nullptr) {
			Logger::LogError("The decal compute program is not registered, the decals are not drawn");
			return;
		}

		if (decal.texture->GetGPUHandle() == nullptr)
			context.assetManager->UploadTextureToGPU(decal.texture);

		Decal data;
		data.source = &decal;

		if (SetupHeightPass(data, drawn, context) == false) {
			Ptr<GPUTexture> height = std::move(data.heightTexture);
			m_resourceFactory->DestroyTexture(height);
			return;
		}

		data.material = std::make_shared<Material>(program);
		SetDecalValues(*data.material, decal);
		data.material->SetTexture2D("decalTexture", decal.texture);

		std::string error;
		data.pipeline = context.pipelineFactory->CreateComputePipeline(data.material.get(), error);

		if (data.pipeline == nullptr) {
			Logger::LogError("Failed to create the decal compute pipeline: " + error);
			return;
		}

		if (data.pipeline->Initialize() == false)
			return;

		data.pipeline->SetTexture(INTERNAL_GBUFFER_POSITION_TEXTURE_NAME, m_positionTexture.get());
		data.pipeline->SetTexture(INTERNAL_GBUFFER_MASK_TEXTURE_NAME, m_maskTexture.get());
		data.pipeline->SetTexture(INTERNAL_RT_OUTPUT_TEXTURE_NAME, context.mainRenderTarget);
		data.pipeline->SetTexture(INTERNAL_DECAL_HEIGHT_TEXTURE_NAME, data.heightTexture.get());

		const UInt32 groupSize = (std::max)(1u, data.pipeline->GetThreadGroupSizeX());
		data.pipeline->SetThreadGroupCount((context.renderWidth + groupSize - 1) / groupSize, (context.renderHeight + groupSize - 1) / groupSize);

		data.pass = context.passFactory->CreateComputePass();

		if (data.pass == nullptr)
			return;

		data.pass->Use(m_positionTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		data.pass->Use(m_maskTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		data.pass->Use(data.heightTexture.get(), GPUResourceUsage::ShaderResource, GPUShaderStage::Compute);
		data.pass->Use(context.mainRenderTarget, GPUResourceUsage::UnorderedAccess, GPUShaderStage::Compute);
		data.pass->AddPipeline(data.pipeline.get());

		m_decals.push_back(std::move(data));
	}
}
