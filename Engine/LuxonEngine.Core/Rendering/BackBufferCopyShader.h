#pragma once

namespace LuxonEngine::Rendering {
	inline constexpr char BACK_BUFFER_COPY_SHADER[] = R"(
#ifdef _VULKAN
#define BINDING(index) [[vk::binding(index, 0)]]
#else
#define BINDING(index)
#endif

BINDING(0) Texture2D<float4> SourceTexture : register(t0);
BINDING(1) SamplerState LinearSampler : register(s0);

struct VSOutput
{
	float4 position : SV_Position;
	float2 uv : TEXCOORD0;
};

VSOutput VSMain(uint vertexId : SV_VertexID)
{
	VSOutput output;
	output.uv = float2((vertexId << 1) & 2, vertexId & 2);
#ifdef _VULKAN
	output.position = float4(output.uv * 2.0 - 1.0, 0.0, 1.0);
#else
	output.position = float4(output.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
#endif
	return output;
}

float4 PSMain(VSOutput input) : SV_Target
{
	return float4(SourceTexture.Sample(LinearSampler, input.uv).rgb, 1.0);
}
)";
}
