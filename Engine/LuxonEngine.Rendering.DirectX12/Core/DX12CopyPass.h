#pragma once
#include "DX12Pass.h"
#include "Rendering/GPUCopyPass.h"
#include <vector>

namespace LuxonEngine::Rendering::DX12 {
	class DX12Buffer;
	class DX12Texture;

#pragma warning(push)
#pragma warning(disable : 4250)
	class DX12CopyPass : public DX12Pass, public GPUCopyPass
	{
	public:
		void CopyTexture(DX12Texture* source, DX12Texture* destination);
		void CopyBuffer(DX12Buffer* source, DX12Buffer* destination);

		void CopyTexture(GPUTexture* source, GPUTexture* destination) override;
		void CopyBuffer(GPUBuffer* source, GPUBuffer* destination) override;

		virtual void Execute(ID3D12GraphicsCommandList7* commandList) override;

	private:
		struct CopyStep
		{
			ID3D12Resource* source = nullptr;
			ID3D12Resource* destination = nullptr;
		};

		std::vector<CopyStep> m_steps;
	};
#pragma warning(pop)
}
