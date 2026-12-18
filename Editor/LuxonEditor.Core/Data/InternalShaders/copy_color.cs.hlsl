#include "VariableMacros.hlsli"

TEXTURE(_SceneColorTexture, float4, t0)

#ifdef _VULKAN
[[vk::image_format("rgba8")]] RWTexture2D<float4> _OutputTexture;
#else
RWTexture2D<float4> _OutputTexture : register(u0);
#endif

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    uint width;
    uint height;
    _OutputTexture.GetDimensions(width, height);

    if (id.x < width && id.y < height)
        _OutputTexture[id.xy] = _SceneColorTexture.Load(int3(id.xy, 0));
}
