#pragma once
#include "GPUTexture.h"
#include <vector>

namespace LuxonEngine::Rendering {
	enum class GPUPrimitiveTopology
	{
		Point,
		Line,
		Triangle,
	};

	enum class GPUCullMode
	{
		None,
		Front,
		Back,
	};

	struct GPURasterizationPipelineProperties
	{
		bool enableDepthTest = true;
		bool indexBufferEnabled = true;
		GPUPrimitiveTopology topology = GPUPrimitiveTopology::Triangle;
		bool stripTopology = false;
		GPUCullMode cullMode = GPUCullMode::None;
		std::vector<GPUFormat> renderTargetFormats;
		GPUFormat depthFormat = GPUFormat::D32_FLOAT;
	};

	struct GPUMeshPipelineProperties
	{
		bool enableDepthTest = true;
		std::vector<GPUFormat> renderTargetFormats;
		GPUFormat depthFormat = GPUFormat::D32_FLOAT;
	};

	struct GPURayTracingPipelineProperties
	{
		UInt32 maxPayloadSize = 6 * sizeof(Float);
		UInt32 maxAttributeSize = 2 * sizeof(Float);
		UInt32 maxRecursionDepth = 7;
	};
}
