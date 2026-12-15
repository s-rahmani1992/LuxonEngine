#pragma once
#include "DX12Pass.h"
#include "Rendering/GPUPassSequence.h"
#include "DX12CommandExecuter.h"
#include <vector>

namespace LuxonEngine::Rendering::DX12 {
	class DX12Buffer;
	class DX12Texture;

	class DX12PassSequence : public GPUPassSequence
	{
	public:
		bool Initialize(const ComPtr<ID3D12Device10>& device, Ptr<DX12CommandExecuter> commandExecuter);

		void AddPass(DX12Pass* pass);

		void AddPass(GPUPass* pass) override;
		void Clear() override;
		bool Compile() override;
		void Execute() override;
		void WaitForIdle() override;

	private:
		void Record(ID3D12GraphicsCommandList7* commandList);

		Ptr<DX12CommandExecuter> m_commandExecuter;
		ComPtr<ID3D12CommandAllocator> m_commandAllocator;
		ComPtr<ID3D12GraphicsCommandList7> m_commandList;

		struct EntryState
		{
			DX12Texture* texture = nullptr;
			DX12Buffer* buffer = nullptr;
			D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
		};

		std::vector<DX12Pass*> m_passes;

		std::vector<std::vector<D3D12_RESOURCE_BARRIER>> m_passBarriers;
		std::vector<D3D12_RESOURCE_BARRIER> m_prologueBarriers;
		std::vector<EntryState> m_entryStates;

		bool m_compiled = false;
		bool m_prologueDone = false;
	};
}
