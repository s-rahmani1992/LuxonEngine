#pragma once
#include "DX12Pass.h"
#include "Rendering/GPURenderPass.h"
#include <array>
#include <vector>

namespace LuxonEngine::Rendering::DX12 {
	using namespace Microsoft::WRL;

	class DX12RenderTexture;
	class DX12DepthTexture;

	namespace Rasterization {
		class DX12RasterizationPipelineModule;
	}

	namespace MeshShading {
		class DX12MeshPipelineModule;
	}

	enum class DX12LoadOp
	{
		Load,
		Clear,
		DontCare,
	};

	enum class DX12StoreOp
	{
		Store,
		DontCare,
	};

	struct DX12RenderPassParams
	{
		DX12LoadOp colorLoadOp = DX12LoadOp::Clear;
		DX12StoreOp colorStoreOp = DX12StoreOp::Store;
		std::vector<std::array<float, 4>> clearColors;

		DX12DepthTexture* depthTarget = nullptr;
		DX12LoadOp depthLoadOp = DX12LoadOp::Clear;
		DX12StoreOp depthStoreOp = DX12StoreOp::Store;
		float clearDepth = 1.0f;
		UInt8 clearStencil = 0;
	};

#pragma warning(push)
#pragma warning(disable : 4250)
	class DX12RenderPass : public DX12Pass, public GPURenderPass
	{
	public:
		static constexpr UInt32 MaxRenderTargets = D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT;

		void AddPipeline(GPURasterizationPipeline* pipeline) override;
		void AddPipeline(GPUMeshPipeline* pipeline) override;

		virtual void Execute(ID3D12GraphicsCommandList7* commandList) override;

	protected:
		void Reset();

		void BuildDepthDesc(const DX12RenderPassParams& params);
		void SetDefaultViewport(UInt32 width, UInt32 height);

		std::vector<D3D12_RENDER_PASS_RENDER_TARGET_DESC> m_renderTargetDescs;
		D3D12_RENDER_PASS_DEPTH_STENCIL_DESC m_depthDesc = {};
		bool m_hasDepth = false;
		UInt32 m_renderTargetCount = 0;

	private:
		void BeginRenderPass(ID3D12GraphicsCommandList7* commandList);
		void EndRenderPass(ID3D12GraphicsCommandList7* commandList);

		D3D12_VIEWPORT m_viewport = {};
		D3D12_RECT m_scissor = {};

		bool m_inRenderPass = false;

		std::vector<Rasterization::DX12RasterizationPipelineModule*> m_pipelines;
		std::vector<MeshShading::DX12MeshPipelineModule*> m_meshPipelines;
	};

	class DX12TextureRenderPass : public DX12RenderPass
	{
	public:
		bool Initialize(const std::vector<DX12RenderTexture*>& renderTargets, const DX12RenderPassParams& params = {});
	};
#pragma warning(pop)
}
