#include "pch.h"
#include "Platform/GraphicWindow.h"
#include "DX12GPUDeviceManager.h"
#include "Rendering/RayTracingRenderContext.h"
#include "Rendering/HybridRenderContext.h"
#include "Rendering/EditorRenderContext.h"
#include "DX12AssetManager.h"
#include "DX12ShaderCompiler.h"
#include "DX12MaterialFactory.h"
#include "DX12PipelineFactory.h"
#include "DX12PassFactory.h"
#include "Core/DX12SwapChain.h"
#include "Core/DX12GPUResourceManager.h"

bool LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::Initialize()
{
	// Create Debug layer in Debug build
#ifdef _DEBUG
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&m_d3d12_dubug)))) {
		m_d3d12_dubug->EnableDebugLayer();

		if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&m_dxgi_debug)))) {
			m_dxgi_debug->EnableLeakTrackingForThread();
		}
	}
#endif

	//Find High Performance, DirectX 12 compatible GPU
	if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&m_factory)))) {
		return false;
	}

	bool adapterFound = false;

	//Loop through available adapters
	for (int adapterId = 0; m_factory->EnumAdapterByGpuPreference(adapterId, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&m_adapter)) != DXGI_ERROR_NOT_FOUND; adapterId++) {
		DXGI_ADAPTER_DESC3 desc;
		m_adapter->GetDesc3(&desc);

		if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) // Don't select the Basic Render Driver adapter.
			continue;

		// Checking for Directx 12 capability and creating device at the same time.
		if (SUCCEEDED(D3D12CreateDevice(m_adapter.Get(), D3D_FEATURE_LEVEL_12_2, IID_PPV_ARGS(&m_device)))) {
			adapterFound = true;
			break;
		}
	}

	if (!adapterFound)
		return false;

	m_shaderCompiler = std::make_shared<DX12ShaderCompiler>();
	if(m_shaderCompiler->Initialize(m_device) == false)
		return false;

	m_assetManager = std::make_shared<DX12AssetManager>();

	if (m_assetManager->Initialize(m_device) == false)
		return false;

	m_pipelineFactory = std::make_shared<DX12PipelineFactory>(m_device.Get());
	m_passFactory = std::make_unique<DX12PassFactory>(m_device);
	m_resourceManager = std::make_shared<DX12GPUResourceManager>(m_device.Get(), 2);

	return true;
}

ref<LuxonEngine::Rendering::GraphicContext> LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::CreateHybridContextForWindows(ref<LuxonEngine::Platform::GraphicWindow>& window)
{
	ref<HybridRenderContext> context = std::make_shared<HybridRenderContext>(CreateRenderContextDesc(window));

	if (context->Initialize())
		return context;

	return nullptr;
}

ref<LuxonEngine::Rendering::GraphicContext> LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::CreateRayTracingContextForWindows(ref<LuxonEngine::Platform::GraphicWindow>& window)
{
	SwapChainRenderContextDesc desc = CreateRenderContextDesc(window, GPUTextureUsage::UnorderedAccess | GPUTextureUsage::TransferDestination);
	desc.rayTracingOutputFormat = GPUFormat::R8G8B8A8_UNORM;
	desc.rayTracingOutputUsage = GPUTextureUsage::UnorderedAccess;
	ref<RayTracingRenderContext> context = std::make_shared<RayTracingRenderContext>(std::move(desc));

	if (context->Initialize())
		return context;

	return nullptr;
}

ref<LuxonEngine::Rendering::GraphicContext> LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::CreateEditorContext(ref<LuxonEngine::Platform::GraphicWindow>& window)
{
	ref<EditorRenderContext> context = std::make_shared<EditorRenderContext>(CreateRenderContextDesc(window));

	if (context->Initialize())
		return context;

	return nullptr;
}

LuxonEngine::Rendering::SwapChainRenderContextDesc LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::CreateRenderContextDesc(ref<LuxonEngine::Platform::GraphicWindow>& window, GPUTextureUsage swapChainUsage)
{
	GPUSwapChainDesc swapChainDesc{ .window = window.get(), .bufferCount = 2, .usage = swapChainUsage };

	SwapChainRenderContextDesc desc;
	desc.resourceFactory = m_resourceManager.get();
	desc.pipelineFactory = m_pipelineFactory.get();
	desc.passFactory = m_passFactory.get();
	desc.assetManager = m_assetManager;
	desc.shaderRegistery = m_shaderRegistery;
	desc.swapChain = CreateSwapChain(swapChainDesc);
	desc.flipProjectionY = false;
	desc.solidCullMode = GPUCullMode::Front;
	desc.transformBufferKind = GPUTransformBufferKind::Constant;
	return desc;
}

ref<LuxonEngine::Rendering::GPUAssetManager> LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::CreateAssetManager()
{
	return m_assetManager;
}

ref<LuxonEngine::Rendering::ShaderCompiler> LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::GetShaderCompiler()
{
	return m_shaderCompiler;
}

ref<LuxonEngine::Rendering::MaterialFactory> LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::CreateMaterialFactory()
{
	return std::make_shared<DX12MaterialFactory>();
}

LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::DX12GPUDeviceManager() = default;

LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::~DX12GPUDeviceManager()
{
#ifdef _DEBUG
	if (m_dxgi_debug) {
		OutputDebugStringW(L"Live Object Reports:\n");
		m_dxgi_debug->ReportLiveObjects(DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_FLAGS(DXGI_DEBUG_RLO_DETAIL | DXGI_DEBUG_RLO_IGNORE_INTERNAL));
	}
#endif
}

LuxonEngine::Rendering::GPUResourceFactory* LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::GetResourceFactory()
{
	return m_resourceManager.get();
}

LuxonEngine::Rendering::GPUPipelineFactory* LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::GetPipelineFactory()
{
	return m_pipelineFactory.get();
}

LuxonEngine::Rendering::GPUPassFactory* LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::GetPassFactory()
{
	return m_passFactory.get();
}

Ptr<LuxonEngine::Rendering::GPUSwapChain> LuxonEngine::Rendering::DX12::DX12GPUDeviceManager::CreateSwapChain(const GPUSwapChainDesc& desc)
{
	auto swapChain = std::make_unique<DX12SwapChain>();

	if (swapChain->Initialize(m_factory.Get(), m_device.Get(), desc) == false)
		return nullptr;

	return swapChain;
}
