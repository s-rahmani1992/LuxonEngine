#pragma once
#include "RenderContext.h"
#include "GPUPassFactory.h"
#include "GPUPipelineFactory.h"
#include "GPURendererSetup.h"
#include "GPURendererSetupRegistry.h"
#include "GPUSwapChain.h"
#include <vector>

namespace LuxonEngine::Rendering {
	enum class GPUTransformBufferKind
	{
		Constant,
		Structured,
	};

	struct SwapChainRenderContextDesc {
		GPUResourceFactory* resourceFactory = nullptr;
		GPUPipelineFactory* pipelineFactory = nullptr;
		GPUPassFactory* passFactory = nullptr;
		ref<GPUAssetManager> assetManager;
		ShaderRegistery* shaderRegistery = nullptr;
		Ptr<GPUSwapChain> swapChain;
		bool flipProjectionY = false;
		GPUCullMode solidCullMode = GPUCullMode::None;
		GPUTransformBufferKind transformBufferKind = GPUTransformBufferKind::Constant;
		GPUFormat rayTracingOutputFormat = GPUFormat::R8G8B8A8_UNORM;
		GPUTextureUsage rayTracingOutputUsage = GPUTextureUsage::UnorderedAccess;
	};

	class LUXON_CORE_API SwapChainRenderContext : public RenderContext {
	public:
		SwapChainRenderContext(const SwapChainRenderContext&) = delete;
		SwapChainRenderContext& operator=(const SwapChainRenderContext&) = delete;
		~SwapChainRenderContext();

		bool Initialize();
		virtual void Render() override;
		virtual void Flush() override;
		virtual void Resize(UInt32 width, UInt32 height) override;
		virtual void Detach() override;

	protected:
		explicit SwapChainRenderContext(SwapChainRenderContextDesc&& desc);

		virtual Ptr<GPUBuffer> CreateTransformBuffer() override;
		virtual void RegisterSetups() = 0;
		virtual void RunRendererSetups() = 0;
		virtual void TeardownSetups();
		virtual bool SyncEntities();

		bool InitializePasses();
		void ReleasePasses();
		void FillSetupContext();
		GPURendererEntity MakeRendererEntity(GPUEntityData& entityData) const;

		GPUPipelineFactory* m_pipelineFactory;
		GPUPassFactory* m_passFactory;
		ShaderRegistery* m_shaderRegistery;
		GPUCullMode m_solidCullMode;
		GPUTransformBufferKind m_transformBufferKind;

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
