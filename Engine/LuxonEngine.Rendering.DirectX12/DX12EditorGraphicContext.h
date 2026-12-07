#pragma once
#include "DX12GraphicContext.h"
#include "Core/DX12DepthTexture.h"
#include "Core/DX12RenderPass.h"
#include "Core/DX12ComputePass.h"
#include "Core/DX12PassSequence.h"
#include "Core/DX12RendererSetupRegistry.h"
#include "Rendering/GPUSwapChain.h"
#include "RendererSetup/DX12EditorOverrideRendererSetup.h"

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
		DX12EditorGraphicContext(UInt8 bufferCount, const ref<DX12CommandExecuter>& commandExecuter, ref<LuxonEngine::Platform::GraphicWindow>& window, const ref<DX12AssetManager>& assetManager,
			const ref<DX12PipelineFactory>& pipelineFactory, ShaderRegistery* shaderRegistery, Ptr<GPUSwapChain> swapChain)
			: DX12GraphicContext(bufferCount, commandExecuter, window, assetManager), m_gpuSwapChain(std::move(swapChain)), m_pipelineFactory(pipelineFactory), m_shaderProgramRegistery(shaderRegistery) {
		}

		virtual bool Initialize(const ComPtr<ID3D12Device10>& device) override;
		virtual bool PrepareScene(const ref<Scene>& scene) override;
		virtual void Render() override;
		virtual void Detach() override;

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
		ref<DX12GPUResourceManager> m_resourceManager;
		ShaderRegistery* m_shaderProgramRegistery;

		const DXGI_FORMAT m_depthFormat = DXGI_FORMAT_D32_FLOAT;
		Ptr<DX12DepthTexture> m_depthTexture;

		float m_backgroundColor[4] = { 0.2f, 0.4f, 0.6f, 1.0f };

		DX12RendererSetupRegistry m_setupRegistry;
		Ptr<DX12EditorOverrideRendererSetup> m_overrideSetup;

		DX12PassSetupContext m_setupContext;

		Ptr<DX12ComputePass> m_computePass;
		Ptr<DX12RenderPass> m_mainRenderPass;

		DX12PassSequence m_passSequence;

		ref<Material> m_overrideMaterial;
		ref<Scene> m_scene;
	};
}
