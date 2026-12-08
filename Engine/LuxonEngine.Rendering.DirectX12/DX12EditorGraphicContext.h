#pragma once
#include "DX12GraphicContext.h"
#include "Core/DX12DepthTexture.h"
#include "Rendering/GPUPassFactory.h"
#include "Rendering/GPURendererSetupRegistry.h"
#include "Rendering/GPUSwapChain.h"
#include "Rendering/RendererSetup/EditorOverrideRendererSetup.h"

namespace LuxonEngine::Rendering {
	class ShaderRegistery;
	class ShaderProgram;
}

namespace LuxonEngine::Rendering::DX12 {
	class DX12PipelineFactory;
	class DX12GPUResourceManager;

	class DX12EditorGraphicContext : public DX12GraphicContext
	{
	public:
		DX12EditorGraphicContext(UInt8 bufferCount, ref<LuxonEngine::Platform::GraphicWindow>& window, const ref<DX12AssetManager>& assetManager,
			const ref<DX12PipelineFactory>& pipelineFactory, GPUPassFactory* passFactory, ShaderRegistery* shaderRegistery, Ptr<GPUSwapChain> swapChain)
			: DX12GraphicContext(bufferCount, window, assetManager), m_gpuSwapChain(std::move(swapChain)), m_pipelineFactory(pipelineFactory), m_passFactory(passFactory), m_shaderProgramRegistery(shaderRegistery) {
		}

		virtual bool Initialize(const ComPtr<ID3D12Device10>& device) override;
		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Render() override;
		virtual void Detach() override;
		virtual void Flush() override;

	private:
		bool InitializeDepthBuffer();
		bool InitializeMainRenderPass();
		bool CompilePassSequence();
		bool InitializePipelines();
		void RunRendererSetups();
		void SyncEntities();

		ref<ShaderProgram> GetInternalProgram(const std::string& identifier) const;

	private:
		Ptr<GPUSwapChain> m_gpuSwapChain;
		ref<DX12PipelineFactory> m_pipelineFactory;
		GPUPassFactory* m_passFactory;
		ref<DX12GPUResourceManager> m_resourceManager;
		ShaderRegistery* m_shaderProgramRegistery;

		const DXGI_FORMAT m_depthFormat = DXGI_FORMAT_D32_FLOAT;
		Ptr<DX12DepthTexture> m_depthTexture;

		float m_backgroundColor[4] = { 0.2f, 0.4f, 0.6f, 1.0f };

		GPURendererSetupRegistry m_setupRegistry;
		Ptr<EditorOverrideRendererSetup> m_overrideSetup;

		GPURendererSetupContext m_setupContext;
		std::vector<GPURendererEntity> m_allEntities;

		Ptr<GPUComputePass> m_computePass;
		Ptr<GPURenderPass> m_mainRenderPass;

		Ptr<GPUPassSequence> m_passSequence;

		ref<Material> m_overrideMaterial;
		ref<Scene> m_scene;
	};
}
