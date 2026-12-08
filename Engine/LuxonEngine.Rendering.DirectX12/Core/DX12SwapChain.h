#pragma once
#include "pch.h"
#include "BasicTypes.h"
#include "Rendering/GPUSwapChain.h"
#include <vector>

namespace LuxonEngine::Rendering::DX12 {
	using namespace Microsoft::WRL;

	class DX12RenderTexture;

	class DX12SwapChain : public GPUSwapChain
	{
	public:
		DX12SwapChain() = default;
		~DX12SwapChain() override;

		DX12SwapChain(const DX12SwapChain&) = delete;
		DX12SwapChain& operator=(const DX12SwapChain&) = delete;

		bool Initialize(IDXGIFactory7* factory, ID3D12Device10* device, const GPUSwapChainDesc& desc);

		bool AcquireNextImage() override;
		bool Present() override;
		bool Resize(UInt32 width, UInt32 height) override;

		GPURenderTexture* GetCurrentBackBuffer() override;
		UInt32 GetCurrentBackBufferIndex() const override;
		UInt32 GetBackBufferCount() const override { return m_bufferCount; }

		inline IDXGISwapChain4* GetDXGISwapChain() const { return m_swapChain.Get(); }
		inline ComPtr<ID3D12CommandQueue> GetQueue() const { return m_queue; }

		UInt32 GetWidth() const override { return m_width; }
		UInt32 GetHeight() const override { return m_height; }
		GPUFormat GetFormat() const override { return m_format; }

	private:
		bool CreateBackBuffers();
		void ReleaseBackBuffers();

		ComPtr<ID3D12Device10> m_device;
		ComPtr<ID3D12CommandQueue> m_queue;
		ComPtr<IDXGISwapChain4> m_swapChain;
		ComPtr<ID3D12DescriptorHeap> m_rtvHeap;
		std::vector<Ptr<DX12RenderTexture>> m_backBuffers;

		UInt32 m_bufferCount = 0;
		UInt32 m_width = 0;
		UInt32 m_height = 0;
		GPUFormat m_format = GPUFormat::Unknown;
		UINT m_flags = 0;
		bool m_vsync = true;
		bool m_tearingSupported = false;
	};
}
