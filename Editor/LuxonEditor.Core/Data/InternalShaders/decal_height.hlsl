#include "TransformStructs.hlsli"

struct VS_INPUT
{
    float3 pos : POSITION;
    float2 texCoord : TEXCOORD;
    float3 norm : NORMAL;
};

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;
    float height : HEIGHT;
};

OBJECT_TRANSFORM_VAR(b0)

CONSTANT_VARIABLES_BEGIN
    float2 decalPosition;
    float2 decalScale;
    float decalAngle;
CONSTANT_VARIABLES_END(DecalProps, b1)

static const float HeightLimit = 1000.0f;

[shader("vertex")]
VS_OUTPUT vs_main(VS_INPUT vertexIn)
{
    float3 worldPos = mul(float4(vertexIn.pos, 1.0f), transformData.modelMatrix).xyz;
    float2 offset = worldPos.xz - DecalProps.decalPosition;
    float s = sin(DecalProps.decalAngle);
    float c = cos(DecalProps.decalAngle);
    float2 local = float2(c * offset.x - s * offset.y, s * offset.x + c * offset.y);

    VS_OUTPUT vsOut;
    vsOut.pos = float4(local / DecalProps.decalScale * 2.0f, 0.5f - worldPos.y / (2.0f * HeightLimit), 1.0f);
#ifdef _VULKAN
    vsOut.pos.y = -vsOut.pos.y;
#endif
    vsOut.height = worldPos.y;
    return vsOut;
}

[shader("pixel")]
float4 ps_main(VS_OUTPUT input) : SV_Target0
{
    return float4(input.height, 0.0f, 0.0f, 1.0f);
}
