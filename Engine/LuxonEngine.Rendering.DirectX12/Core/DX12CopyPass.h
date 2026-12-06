#pragma once
#include "DX12Pass.h"
#include <vector>

namespace LuxonEngine::Rendering::DX12 {
	class DX12Buffer;
	class DX12Texture;

	class DX12CopyPass : public DX12Pass
	{
	public:
		bool Initialize(IDXGISwapChain3* swapChain);

		void CopyTexture(DX12Texture* source, DX12Texture* destination);
		void CopyBuffer(DX12Buffer* source, DX12Buffer* destination);
		void CopyTextureToBackBuffer(DX12Texture* source);

		virtual void Execute(ID3D12GraphicsCommandList7* commandList) override;

	private:
		struct CopyStep
		{
			ID3D12Resource* source = nullptr;
			ID3D12Resource* destination = nullptr;
			bool toBackBuffer = false;
		};

		std::vector<CopyStep> m_steps;
		IDXGISwapChain3* m_swapChain = nullptr;
		std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> m_backBuffers;
	};
}
