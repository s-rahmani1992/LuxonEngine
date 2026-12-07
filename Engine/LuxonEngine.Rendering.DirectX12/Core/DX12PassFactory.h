#pragma once
#include "pch.h"
#include "Rendering/GPUPassFactory.h"

namespace LuxonEngine::Rendering::DX12 {
	using namespace Microsoft::WRL;

	class DX12CommandExecuter;

	class DX12PassFactory : public GPUPassFactory
	{
	public:
		explicit DX12PassFactory(const ComPtr<ID3D12Device10>& device);

		Ptr<GPURenderPass> CreateRenderPass(const std::vector<GPURenderTexture*>& colorTargets, const GPURenderPassParams& params) override;
		Ptr<GPURenderPass> CreateRenderPass(GPUSwapChain* swapChain, const GPURenderPassParams& params) override;
		Ptr<GPUComputePass> CreateComputePass() override;
		Ptr<GPUCopyPass> CreateCopyPass(GPUSwapChain* swapChain = nullptr) override;
		Ptr<GPUPassSequence> CreatePassSequence() override;

	private:
		Ptr<DX12CommandExecuter> CreateCommandExecuter();

		ComPtr<ID3D12Device10> m_device;
	};
}
