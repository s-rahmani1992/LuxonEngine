#include "pch.h"
#include "DX12PassFactory.h"
#include "DX12RenderPass.h"
#include "DX12ComputePass.h"
#include "DX12CopyPass.h"
#include "DX12PassSequence.h"
#include "DX12RenderTexture.h"
#include "DX12DepthTexture.h"
#include "DX12SwapChain.h"

namespace LuxonEngine::Rendering::DX12 {
	namespace {
		DX12LoadOp ToLoadOp(GPULoadOp loadOp)
		{
			switch (loadOp) {
			case GPULoadOp::Load: return DX12LoadOp::Load;
			case GPULoadOp::Clear: return DX12LoadOp::Clear;
			default: return DX12LoadOp::DontCare;
			}
		}

		DX12StoreOp ToStoreOp(GPUStoreOp storeOp)
		{
			return storeOp == GPUStoreOp::Store ? DX12StoreOp::Store : DX12StoreOp::DontCare;
		}
	}

	namespace {
		DX12RenderPassParams ToParams(const GPURenderPassParams& params)
		{
			return DX12RenderPassParams{
				.colorLoadOp = ToLoadOp(params.colorLoadOp),
				.colorStoreOp = ToStoreOp(params.colorStoreOp),
				.clearColors = params.clearColors,
				.depthTarget = static_cast<DX12DepthTexture*>(params.depthTarget),
				.depthLoadOp = ToLoadOp(params.depthLoadOp),
				.depthStoreOp = ToStoreOp(params.depthStoreOp),
				.clearDepth = params.clearDepth,
				.clearStencil = params.clearStencil,
			};
		}
	}

	Ptr<GPURenderPass> DX12PassFactory::CreateRenderPass(const std::vector<GPURenderTexture*>& colorTargets, const GPURenderPassParams& params)
	{
		std::vector<DX12RenderTexture*> renderTargets;
		for (GPURenderTexture* target : colorTargets)
			renderTargets.push_back(static_cast<DX12RenderTexture*>(target));

		auto pass = std::make_unique<DX12TextureRenderPass>();

		if (pass->Initialize(renderTargets, ToParams(params)) == false)
			return nullptr;

		return pass;
	}

	Ptr<GPURenderPass> DX12PassFactory::CreateRenderPass(GPUSwapChain* swapChain, const GPURenderPassParams& params)
	{
		if (swapChain == nullptr)
			return nullptr;

		auto pass = std::make_unique<DX12SwapChainRenderPass>();

		if (pass->Initialize(static_cast<DX12SwapChain*>(swapChain)->GetDXGISwapChain(), ToParams(params)) == false)
			return nullptr;

		return pass;
	}

	Ptr<GPUComputePass> DX12PassFactory::CreateComputePass()
	{
		return std::make_unique<DX12ComputePass>();
	}

	Ptr<GPUCopyPass> DX12PassFactory::CreateCopyPass(GPUSwapChain* swapChain)
	{
		auto pass = std::make_unique<DX12CopyPass>();

		if (swapChain != nullptr && pass->Initialize(static_cast<DX12SwapChain*>(swapChain)->GetDXGISwapChain()) == false)
			return nullptr;

		return pass;
	}

	Ptr<GPUPassSequence> DX12PassFactory::CreatePassSequence()
	{
		return std::make_unique<DX12PassSequence>();
	}
}
