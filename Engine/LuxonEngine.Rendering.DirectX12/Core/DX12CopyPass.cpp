#include "pch.h"
#include "DX12CopyPass.h"
#include "DX12Buffer.h"
#include "DX12Texture.h"
#include <Core/Logger.h>

namespace LuxonEngine::Rendering::DX12 {
	bool DX12CopyPass::Initialize(IDXGISwapChain3* swapChain)
	{
		DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};

		if (swapChain == nullptr || FAILED(swapChain->GetDesc1(&swapChainDesc)))
			return false;

		m_backBuffers.clear();

		for (UInt32 i = 0; i < swapChainDesc.BufferCount; i++) {
			Microsoft::WRL::ComPtr<ID3D12Resource> backBuffer;

			if (FAILED(swapChain->GetBuffer(i, IID_PPV_ARGS(&backBuffer)))) {
				m_backBuffers.clear();
				return false;
			}

			m_backBuffers.push_back(backBuffer);
		}

		m_swapChain = swapChain;
		return true;
	}

	void DX12CopyPass::CopyTexture(GPUTexture* source, GPUTexture* destination)
	{
		CopyTexture(dynamic_cast<DX12Texture*>(source), dynamic_cast<DX12Texture*>(destination));
	}

	void DX12CopyPass::CopyBuffer(GPUBuffer* source, GPUBuffer* destination)
	{
		CopyBuffer(static_cast<DX12Buffer*>(source), static_cast<DX12Buffer*>(destination));
	}

	void DX12CopyPass::CopyTextureToBackBuffer(GPUTexture* source)
	{
		CopyTextureToBackBuffer(dynamic_cast<DX12Texture*>(source));
	}

	void DX12CopyPass::CopyTexture(DX12Texture* source, DX12Texture* destination)
	{
		if (source == nullptr || destination == nullptr || source->GetResource() == nullptr || destination->GetResource() == nullptr)
			return;

		Use(source, D3D12_RESOURCE_STATE_COPY_SOURCE);
		Use(destination, D3D12_RESOURCE_STATE_COPY_DEST);

		m_steps.push_back(CopyStep{ .source = source->GetResource(), .destination = destination->GetResource() });
	}

	void DX12CopyPass::CopyBuffer(DX12Buffer* source, DX12Buffer* destination)
	{
		if (source == nullptr || destination == nullptr || source->GetResource() == nullptr || destination->GetResource() == nullptr)
			return;

		Use(source, D3D12_RESOURCE_STATE_COPY_SOURCE);
		Use(destination, D3D12_RESOURCE_STATE_COPY_DEST);

		m_steps.push_back(CopyStep{ .source = source->GetResource(), .destination = destination->GetResource() });
	}

	void DX12CopyPass::CopyTextureToBackBuffer(DX12Texture* source)
	{
		if (m_swapChain == nullptr) {
			Logger::LogError("The copy pass is not initialized with a swap chain, the copy to the back buffer is ignored");
			return;
		}

		if (source == nullptr || source->GetResource() == nullptr)
			return;

		Use(source, D3D12_RESOURCE_STATE_COPY_SOURCE);
		UseBackBuffer(D3D12_RESOURCE_STATE_COPY_DEST);

		m_steps.push_back(CopyStep{ .source = source->GetResource(), .toBackBuffer = true });
	}

	void DX12CopyPass::Execute(ID3D12GraphicsCommandList7* commandList)
	{
		for (auto& step : m_steps) {
			ID3D12Resource* destination = step.toBackBuffer ? m_backBuffers[m_swapChain->GetCurrentBackBufferIndex()].Get() : step.destination;
			commandList->CopyResource(destination, step.source);
		}
	}
}
