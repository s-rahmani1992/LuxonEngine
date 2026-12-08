#pragma once
#include "pch.h"
#include "BasicTypes.h"
#include "Rendering/GPUDeviceManager.h"
#include "Rendering/SwapChainRenderContext.h"
#include <map>

using namespace Microsoft::WRL;

namespace LuxonEngine {
	class Mesh;

	namespace Platform {
		class GraphicWindow;
	}

	namespace Rendering {
		class GraphicContext;
	}
}

namespace LuxonEngine::Rendering::DX12 {
	class DX12MeshController;
	class DX12ShaderCompiler;
	class DX12AssetManager;
	class DX12PipelineFactory;
	class DX12PassFactory;
	class DX12GPUResourceManager;

	class DX12GPUDeviceManager : public GPUDeviceManager
	{
	public:
		virtual bool Initialize() override;
		virtual ref<GraphicContext> CreateHybridContextForWindows(ref<LuxonEngine::Platform::GraphicWindow>& window) override;
		virtual ref<GraphicContext> CreateRayTracingContextForWindows(ref<LuxonEngine::Platform::GraphicWindow>& window) override;
		virtual ref<GraphicContext> CreateEditorContext(ref<LuxonEngine::Platform::GraphicWindow>& window) override;
		virtual ref<GPUAssetManager> CreateAssetManager() override;
		virtual ref<ShaderCompiler> GetShaderCompiler() override;
		virtual ref<MaterialFactory> CreateMaterialFactory() override;
		virtual GPUResourceFactory* GetResourceFactory() override;
		virtual GPUPipelineFactory* GetPipelineFactory() override;
		virtual GPUPassFactory* GetPassFactory() override;
		virtual Ptr<GPUSwapChain> CreateSwapChain(const GPUSwapChainDesc& desc) override;
		DX12GPUDeviceManager();
		~DX12GPUDeviceManager();
	private:
		SwapChainRenderContextDesc CreateRenderContextDesc(ref<LuxonEngine::Platform::GraphicWindow>& window, GPUTextureUsage swapChainUsage = GPUTextureUsage::None);

		ComPtr<IDXGIFactory7> m_factory;
		ComPtr<IDXGIAdapter4> m_adapter;
		ComPtr<ID3D12Device10> m_device;

		ref<DX12ShaderCompiler> m_shaderCompiler;
		ref<DX12AssetManager> m_assetManager;
		ref<DX12PipelineFactory> m_pipelineFactory;
		Ptr<DX12PassFactory> m_passFactory;
		ref<DX12GPUResourceManager> m_resourceManager;

#ifdef _DEBUG
		Microsoft::WRL::ComPtr<ID3D12Debug6> m_d3d12_dubug;
		Microsoft::WRL::ComPtr<IDXGIDebug1> m_dxgi_debug;
#endif
	};
}
