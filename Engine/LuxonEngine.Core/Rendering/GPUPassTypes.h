#pragma once
#include "BasicTypes.h"
#include "GPUSwapChain.h"
#include <array>
#include <vector>

namespace LuxonEngine::Rendering {
	enum class GPUResourceUsage
	{
		RenderTarget,
		DepthTarget,
		ShaderResource,
		UnorderedAccess,
		VertexBuffer,
		CopySource,
		CopyDestination,
		Present,
	};

	enum class GPUShaderStage : UInt32
	{
		None = 0,
		Fragment = 1 << 0,
		Compute = 1 << 1,
		RayTracing = 1 << 2,
	};

	inline constexpr GPUShaderStage operator|(GPUShaderStage a, GPUShaderStage b) { return static_cast<GPUShaderStage>(static_cast<UInt32>(a) | static_cast<UInt32>(b)); }
	inline constexpr bool HasFlag(GPUShaderStage value, GPUShaderStage flag) { return (static_cast<UInt32>(value) & static_cast<UInt32>(flag)) != 0; }

	enum class GPULoadOp
	{
		Load,
		Clear,
		DontCare,
	};

	enum class GPUStoreOp
	{
		Store,
		DontCare,
	};

	struct GPURenderPassParams
	{
		GPULoadOp colorLoadOp = GPULoadOp::Clear;
		GPUStoreOp colorStoreOp = GPUStoreOp::Store;
		std::vector<std::array<float, 4>> clearColors;

		GPUDepthTexture* depthTarget = nullptr;
		GPULoadOp depthLoadOp = GPULoadOp::Clear;
		GPUStoreOp depthStoreOp = GPUStoreOp::Store;
		float clearDepth = 1.0f;
		UInt8 clearStencil = 0;
	};
}
