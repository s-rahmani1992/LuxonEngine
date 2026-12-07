#include "pch.h"
#include "DX12SwapChain.h"
#include "DX12RenderTexture.h"
#include "DX12ResourceTypes.h"
#include "Platform/GraphicWindow.h"

namespace LuxonEngine::Rendering::DX12 {
	DX12SwapChain::~DX12SwapChain()
	{
		ReleaseBackBuffers();
	}

	bool DX12SwapChain::Initialize(IDXGIFactory7* factory, ID3D12Device10* device, const GPUSwapChainDesc& desc)
	{
		if (factory == nullptr || device == nullptr || desc.window == nullptr)
			return false;

		DXGI_FORMAT format = ToDXGIFormat(desc.format);

		if (format == DXGI_FORMAT_UNKNOWN)
			return false;

		m_device = device;
		m_format = desc.format;
		m_bufferCount = desc.bufferCount;
		m_width = desc.window->GetWidth();
		m_height = desc.window->GetHeight();
		m_vsync = desc.vsync;

		BOOL tearingSupported = FALSE;
		if (SUCCEEDED(factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearingSupported, sizeof(tearingSupported))))
			m_tearingSupported = tearingSupported == TRUE;

		m_flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | (m_tearingSupported ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);

		D3D12_COMMAND_QUEUE_DESC queueDesc{ .Type = D3D12_COMMAND_LIST_TYPE_DIRECT };

		if (FAILED(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_queue))))
			return false;

		DXGI_SWAP_CHAIN_DESC1 swapChainDesc{
			.Width = m_width,
			.Height = m_height,
			.Format = format,
			.Stereo = false,
			.SampleDesc = DXGI_SAMPLE_DESC{ .Count = 1, .Quality = 0 },
			.BufferUsage = DXGI_USAGE_BACK_BUFFER | DXGI_USAGE_RENDER_TARGET_OUTPUT,
			.BufferCount = m_bufferCount,
			.Scaling = DXGI_SCALING_STRETCH,
			.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
			.AlphaMode = DXGI_ALPHA_MODE_IGNORE,
			.Flags = m_flags,
		};

		DXGI_SWAP_CHAIN_FULLSCREEN_DESC fullScreenDesc{};
		fullScreenDesc.Windowed = true;

		ComPtr<IDXGISwapChain1> swapChain1;

		if (FAILED(factory->CreateSwapChainForHwnd(m_queue.Get(), desc.window->GetHandle(), &swapChainDesc, &fullScreenDesc, nullptr, &swapChain1)))
			return false;

		if (FAILED(swapChain1.As(&m_swapChain)))
			return false;

		D3D12_DESCRIPTOR_HEAP_DESC heapDesc{
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
			.NumDescriptors = m_bufferCount,
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
		};

		if (FAILED(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&m_rtvHeap))))
			return false;

		return CreateBackBuffers();
	}

	bool DX12SwapChain::AcquireNextImage()
	{
		return m_swapChain != nullptr;
	}

	bool DX12SwapChain::Present()
	{
		UINT syncInterval = m_vsync ? 1 : 0;
		UINT presentFlags = (m_vsync == false && m_tearingSupported) ? DXGI_PRESENT_ALLOW_TEARING : 0;

		return SUCCEEDED(m_swapChain->Present(syncInterval, presentFlags));
	}

	bool DX12SwapChain::Resize(UInt32 width, UInt32 height)
	{
		ReleaseBackBuffers();

		if (FAILED(m_swapChain->ResizeBuffers(m_bufferCount, width, height, DXGI_FORMAT_UNKNOWN, m_flags)))
			return false;

		DXGI_SWAP_CHAIN_DESC1 desc{};
		if (SUCCEEDED(m_swapChain->GetDesc1(&desc))) {
			m_width = desc.Width;
			m_height = desc.Height;
		}

		return CreateBackBuffers();
	}

	GPURenderTexture* DX12SwapChain::GetCurrentBackBuffer()
	{
		return m_backBuffers[GetCurrentBackBufferIndex()].get();
	}

	UInt32 DX12SwapChain::GetCurrentBackBufferIndex() const
	{
		return m_swapChain->GetCurrentBackBufferIndex();
	}

	bool DX12SwapChain::CreateBackBuffers()
	{
		UInt32 incrementSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_rtvHeap->GetCPUDescriptorHandleForHeapStart();
		DXGI_FORMAT format = ToDXGIFormat(m_format);

		for (UInt32 i = 0; i < m_bufferCount; i++) {
			ComPtr<ID3D12Resource2> resource;

			if (FAILED(m_swapChain->GetBuffer(i, IID_PPV_ARGS(&resource)))) {
				ReleaseBackBuffers();
				return false;
			}

			D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{
				.Format = format,
				.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D,
				.Texture2D = D3D12_TEX2D_RTV{ .MipSlice = 0, .PlaneSlice = 0 },
			};
			m_device->CreateRenderTargetView(resource.Get(), &rtvDesc, rtvHandle);

			m_backBuffers.push_back(std::make_unique<DX12RenderTexture>(resource, m_width, m_height, format,
				D3D12_CPU_DESCRIPTOR_HANDLE{}, D3D12_CPU_DESCRIPTOR_HANDLE{}, rtvHandle));

			rtvHandle.ptr += incrementSize;
		}

		return true;
	}

	void DX12SwapChain::ReleaseBackBuffers()
	{
		m_backBuffers.clear();
	}
}
