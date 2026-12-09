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

	bool SwapChainRenderContext::Initialize(GPUDeviceManager* deviceManager, Platform::GraphicWindow* window)
	{
		if (RenderContext::Initialize(deviceManager, window) == false)
			return false;

		m_swapChain = deviceManager->CreateSwapChain(GPUSwapChainDesc{ .window = window, .bufferCount = 2, .usage = GPUTextureUsage::None });

		if (m_swapChain == nullptr)
			return false;

		RegisterSetups();

		m_passSequence = m_passFactory->CreatePassSequence();

		return InitializeDepthBuffer();
	}

	void SwapChainRenderContext::Render()
	{
		if (m_swapChain == nullptr)
			return;

		m_resourceFactory->BeginFrame();

		SyncEntities();

		if (m_mainRenderPass == nullptr)
			return;

		if (m_swapChain->AcquireNextImage() == false) {
			Resize(m_swapChain->GetWidth(), m_swapChain->GetHeight());
			return;
		}

		UpdateCameraBuffer();
		UpdateEntityTransforms();

		m_setupRegistry.Update();

		m_passSequence->Execute();

		if (m_swapChain->Present() == false)
			Resize(m_swapChain->GetWidth(), m_swapChain->GetHeight());
	}

	void SwapChainRenderContext::Flush()
	{
		if (m_passSequence != nullptr)
			m_passSequence->WaitForIdle();
	}

	void SwapChainRenderContext::Resize(UInt32 width, UInt32 height)
	{
		if (m_swapChain == nullptr)
			return;

		Flush();
		ReleasePasses();

		m_depthTexture.reset();

		m_swapChain->Resize(width, height);

		InitializeDepthBuffer();

		if (m_scenePrepared)
			InitializePasses();
	}

	void SwapChainRenderContext::Detach()
	{
		Flush();
		ReleasePasses();

		m_passSequence.reset();
		m_swapChain.reset();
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
		m_setupContext.renderWidth = m_swapChain->GetWidth();
		m_setupContext.renderHeight = m_swapChain->GetHeight();
		m_setupContext.depthFormat = m_depthFormat;
		m_setupContext.mainRenderTargetFormat = m_swapChain->GetFormat();
		m_setupContext.solidCullMode = m_apiTraits.solidCullMode;
		m_setupContext.backgroundColor = { m_backgroundColor[0], m_backgroundColor[1], m_backgroundColor[2], m_backgroundColor[3] };
		m_setupContext.cameraBuffer = m_cameraBuffer.get();
		m_setupContext.lightBuffer = m_lightBuffer.get();
		m_setupContext.passFactory = m_passFactory;
		m_setupContext.computePass = m_computePass.get();
		m_setupContext.mainRenderPass = m_mainRenderPass.get();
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
			.width = m_swapChain->GetWidth(),
			.height = m_swapChain->GetHeight(),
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

		m_mainRenderPass = m_passFactory->CreateRenderPass(m_swapChain.get(), params);

		if (m_mainRenderPass == nullptr) {
			Logger::LogError("Failed to initialize the main render pass");
			return false;
		}

		return true;
	}

	bool SwapChainRenderContext::CompilePassSequence()
	{
		m_passSequence->Clear();
		m_passSequence->SetSwapChain(m_swapChain.get());

		if (m_setupContext.gBufferRenderPass != nullptr)
			m_passSequence->AddPass(m_setupContext.gBufferRenderPass);

		m_passSequence->AddPass(m_computePass.get());
		m_passSequence->AddPass(m_mainRenderPass.get());

		if (m_passSequence->Compile() == false) {
			Logger::LogError("Failed to create the resource barriers of the passes");
			return false;
		}

		return true;
	}
}
