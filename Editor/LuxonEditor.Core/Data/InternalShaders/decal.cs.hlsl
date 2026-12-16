#include "VariableMacros.hlsli"

CONSTANT_VARIABLES_BEGIN
    float2 decalPosition;
    float2 decalScale;
    float decalAngle;
    float decalAlpha;
CONSTANT_VARIABLES_END(DecalProps, b0)

TEXTURE(_PositionTexture, float4, t0)

TEXTURE(_MaskTexture, uint, t1)

TEXTURE(decalTexture, float4, t2)

TEXTURE(_DecalHeightTexture, float4, t3)

SAMPLER(decalSampler, s0)

#ifdef _VULKAN
[[vk::image_format("rgba8")]] RWTexture2D<float4> _OutputTexture;
#else
RWTexture2D<float4> _OutputTexture : register(u0);
#endif

static const float HeightBias = 0.05f;

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    uint width;
    uint height;
    _OutputTexture.GetDimensions(width, height);

    if (id.x >= width || id.y >= height || _MaskTexture.Load(int3(id.xy, 0)) == 0)
        return;

    float3 position = _PositionTexture.Load(int3(id.xy, 0)).xyz;
    float2 offset = position.xz - DecalProps.decalPosition;
    float s = sin(DecalProps.decalAngle);
    float c = cos(DecalProps.decalAngle);
    float2 local = float2(c * offset.x - s * offset.y, s * offset.x + c * offset.y);
    float2 uv = float2(local.x, -local.y) / DecalProps.decalScale + 0.5f;

    if (any(uv < 0.0f) || any(uv > 1.0f))
        return;

    uint2 heightSize;
    _DecalHeightTexture.GetDimensions(heightSize.x, heightSize.y);
    int2 texel = int2(uv * heightSize);
    float visibility = 0.0f;

    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            int2 sampleTexel = clamp(texel + int2(x, y), int2(0, 0), int2(heightSize) - 1);
            visibility += position.y >= _DecalHeightTexture.Load(int3(sampleTexel, 0)).r - HeightBias ? 1.0f / 9.0f : 0.0f;
        }
    }

    float4 decal = decalTexture.SampleLevel(decalSampler, uv, 0);
    float4 color = _OutputTexture[id.xy];
    _OutputTexture[id.xy] = float4(lerp(color.rgb, decal.rgb, decal.a * DecalProps.decalAlpha * visibility), color.a);
}
