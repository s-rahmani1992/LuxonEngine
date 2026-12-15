#pragma once
#include "pch.h"
#include "BasicTypes.h"
#include "Rendering/GPUSwapChain.h"
#include <vector>

namespace LuxonEngine::Rendering::DX12 {
	using namespace Microsoft::WRL;

	class DX12RenderTexture;
	class DX12CommandExecuter;

	class DX12SwapChain : public GPUSwapChain
	{
	public:
		DX12SwapChain();
		~DX12SwapChain() override;

		DX12SwapChain(const DX12SwapChain&) = delete;
		DX12SwapChain& operator=(const DX12SwapChain&) = delete;

		bool Initialize(IDXGIFactory7* factory, ID3D12Device10* device, const GPUSwapChainDesc& desc);

		bool AcquireNextImage() override;
		bool Present() override;
		bool Resize(UInt32 width, UInt32 height) override;

		void CopyToBackBuffer(GPUTexture* sourceTexture) override;


		UInt32 GetWidth() const override { return m_width; }
		UInt32 GetHeight() const override { return m_height; }

	private:
		bool CreateCopyPipeline();
		bool CreateBackBuffers();
		void ReleaseBackBuffers();

		ComPtr<ID3D12Device10> m_device;
		ComPtr<ID3D12CommandQueue> m_queue;
		ComPtr<IDXGISwapChain4> m_swapChain;
		ComPtr<ID3D12DescriptorHeap> m_rtvHeap;
		std::vector<Ptr<DX12RenderTexture>> m_backBuffers;

		ComPtr<ID3D12RootSignature> m_copyRootSignature;
		ComPtr<ID3D12PipelineState> m_copyPipeline;
		ComPtr<ID3D12DescriptorHeap> m_copySourceHeap;
		ComPtr<ID3D12CommandAllocator> m_copyAllocator;
		ComPtr<ID3D12GraphicsCommandList7> m_copyCommandList;
		Ptr<DX12CommandExecuter> m_copyExecuter;

		UInt32 m_bufferCount = 0;
		UInt32 m_width = 0;
		UInt32 m_height = 0;
		GPUFormat m_format = GPUFormat::Unknown;
		UINT m_flags = 0;
		bool m_vsync = true;
		bool m_tearingSupported = false;
	};
}
