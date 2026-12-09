#pragma once
#include "RenderContext.h"
#include "GPUPassFactory.h"
#include "GPUPipelineFactory.h"
#include "GPURendererSetup.h"
#include "GPURendererSetupRegistry.h"
#include "GPUSwapChain.h"
#include "GPUDeviceManager.h"
#include <vector>

namespace LuxonEngine::Rendering {
	class LUXON_CORE_API SwapChainRenderContext : public RenderContext {
	public:
		SwapChainRenderContext(const SwapChainRenderContext&) = delete;
		SwapChainRenderContext& operator=(const SwapChainRenderContext&) = delete;
		~SwapChainRenderContext();

		virtual bool Initialize(GPUDeviceManager* deviceManager, Platform::GraphicWindow* window) override;
		virtual void Render() override;
		virtual void Flush() override;
		virtual void Resize(UInt32 width, UInt32 height) override;
		virtual void Detach() override;

	protected:
		SwapChainRenderContext() = default;

		virtual void RegisterSetups() = 0;
		virtual void RunRendererSetups() = 0;
		virtual void TeardownSetups();
		virtual bool SyncEntities();

		bool InitializePasses();
		void ReleasePasses();
		void FillSetupContext();
		GPURendererEntity MakeRendererEntity(GPUEntityData& entityData) const;

		Ptr<GPUSwapChain> m_swapChain;

		GPUFormat m_depthFormat = GPUFormat::D32_FLOAT;
		Ptr<GPUDepthTexture> m_depthTexture;

		float m_backgroundColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

		GPURendererSetupRegistry m_setupRegistry;
		GPURendererSetupContext m_setupContext;
		std::vector<GPURendererEntity> m_allEntities;

		Ptr<GPUComputePass> m_computePass;
		Ptr<GPURenderPass> m_mainRenderPass;
		Ptr<GPUPassSequence> m_passSequence;

	private:
		bool InitializeDepthBuffer();
		bool InitializeMainRenderPass();
		bool CompilePassSequence();

		bool m_scenePrepared = false;
	};
}
