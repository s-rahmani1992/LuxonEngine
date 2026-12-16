#include "SwapChainRenderContext.h"
#include "Renderer.h"
#include "ShaderProgram.h"
#include <Core/GameEntity.h>
#include <Core/Logger.h>

namespace LuxonEngine::Rendering {
	SwapChainRenderContext::~SwapChainRenderContext()
	{
		Flush();
		ReleasePasses();
	}

	bool SwapChainRenderContext::InitializeCompoents()
	{
		RegisterSetups();

		m_passSequence = m_passFactory->CreatePassSequence();

		return m_passSequence != nullptr && InitializeDepthBuffer();
	}

	bool SwapChainRenderContext::RenderToTarget()
	{
		SyncEntities();

		if (m_mainRenderPass == nullptr)
			return false;

		UpdateCameraBuffer();
		UpdateEntityTransforms();

		m_setupRegistry.Update();

		m_passSequence->Execute();
		return true;
	}

	void SwapChainRenderContext::Flush()
	{
		if (m_passSequence != nullptr)
			m_passSequence->WaitForIdle();
	}

	void SwapChainRenderContext::ReleaseTargetResources()
	{
		ReleasePasses();
		m_depthTexture.reset();
	}

	bool SwapChainRenderContext::CreateTargetResources()
	{
		if (InitializeDepthBuffer() == false)
			return false;

		return m_scenePrepared == false || InitializePasses();
	}

	void SwapChainRenderContext::TeardownSetups()
	{
		m_setupRegistry.Teardown();
	}

	bool SwapChainRenderContext::SyncEntities()
	{
		return true;
	}

	bool SwapChainRenderContext::InitializePasses()
	{
		ReleasePasses();

		if (InitializeMainRenderPass() == false)
			return false;

		m_computePass = m_passFactory->CreateComputePass();

		RunRendererSetups();

		m_scenePrepared = true;

		return CompilePassSequence();
	}

	void SwapChainRenderContext::ReleasePasses()
	{
		if (m_passSequence != nullptr)
			m_passSequence->Clear();

		m_computePass.reset();
		m_mainRenderPass.reset();

		TeardownSetups();
	}

	void SwapChainRenderContext::FillSetupContext()
	{
		m_setupContext = GPURendererSetupContext();
		m_setupContext.pipelineFactory = m_pipelineFactory;
		m_setupContext.resourceFactory = m_resourceFactory;
		m_setupContext.assetManager = m_assetManager;
		m_setupContext.getInternalProgram = [this](const std::string& identifier) { return FindInternalProgram(m_shaderRegistery, identifier); };
		m_setupContext.renderWidth = m_mainRenderTexture->GetWidth();
		m_setupContext.renderHeight = m_mainRenderTexture->GetHeight();
		m_setupContext.depthFormat = m_depthFormat;
		m_setupContext.mainRenderTargetFormat = m_mainRenderTexture->GetGPUFormat();
		m_setupContext.solidCullMode = m_apiTraits.solidCullMode;
		m_setupContext.backgroundColor = { m_backgroundColor[0], m_backgroundColor[1], m_backgroundColor[2], m_backgroundColor[3] };
		m_setupContext.cameraBuffer = m_cameraBuffer.get();
		m_setupContext.lightBuffer = m_lightBuffer.get();
		m_setupContext.passFactory = m_passFactory;
		m_setupContext.computePass = m_computePass.get();
		m_setupContext.mainRenderPass = m_mainRenderPass.get();
		m_setupContext.mainRenderTarget = m_mainRenderTexture.get();
	}

	GPURendererEntity SwapChainRenderContext::MakeRendererEntity(GPUEntityData& entityData) const
	{
		return GPURendererEntity{
			.entity = entityData.gameEntity.get(),
			.renderer = entityData.gameEntity->GetRenderer().get(),
			.transformBuffer = entityData.transformBuffer.get(),
		};
	}

	bool SwapChainRenderContext::InitializeDepthBuffer()
	{
		m_depthTexture = m_resourceFactory->CreateDepthTexture(GPUTextureDesc{
			.width = m_mainRenderTexture->GetWidth(),
			.height = m_mainRenderTexture->GetHeight(),
			.format = m_depthFormat,
			.name = L"Main Depth Texture",
			});

		return m_depthTexture != nullptr;
	}

	bool SwapChainRenderContext::InitializeMainRenderPass()
	{
		GPURenderPassParams params;
		params.depthTarget = m_depthTexture.get();
		params.depthStoreOp = GPUStoreOp::DontCare;
		params.clearColors = { { m_backgroundColor[0], m_backgroundColor[1], m_backgroundColor[2], m_backgroundColor[3] } };

		m_mainRenderPass = m_passFactory->CreateRenderPass({ m_mainRenderTexture.get() }, params);

		if (m_mainRenderPass == nullptr) {
			Logger::LogError("Failed to initialize the main render pass");
			return false;
		}

		return true;
	}

	bool SwapChainRenderContext::CompilePassSequence()
	{
		m_passSequence->Clear();
		for (auto* pass : m_setupContext.prePasses)
			m_passSequence->AddPass(pass);

		m_passSequence->AddPass(m_computePass.get());
		m_passSequence->AddPass(m_mainRenderPass.get());

		for (auto* pass : m_setupContext.postPasses)
			m_passSequence->AddPass(pass);

		if (m_passSequence->Compile() == false) {
			Logger::LogError("Failed to create the resource barriers of the passes");
			return false;
		}

		return true;
	}
}
