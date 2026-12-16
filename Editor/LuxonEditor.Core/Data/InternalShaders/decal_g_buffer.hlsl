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
    float3 worldPos : POSITION;
};

struct PSOutput
{
    float4 position : SV_Target0;
    uint mask : SV_Target1;
};

OBJECT_TRANSFORM_VAR(b0)

CAMERA_VAR(b1)

CONSTANT_VARIABLES_BEGIN
    uint _decalMask;
CONSTANT_VARIABLES_END(ReceiverProps, b2)

[shader("vertex")]
VS_OUTPUT vs_main(VS_INPUT vertexIn)
{
    VS_OUTPUT vsOut;
    vsOut.pos = mul(float4(vertexIn.pos, 1.0f), mul(transformData.modelViewMatrix, cameraData.projectionMatrix));
    vsOut.worldPos = mul(float4(vertexIn.pos, 1.0f), transformData.modelMatrix).xyz;
    return vsOut;
}

[shader("pixel")]
PSOutput ps_main(VS_OUTPUT input)
{
    PSOutput psOut;
    psOut.position = float4(input.worldPos, 1.0f);
    psOut.mask = ReceiverProps._decalMask;
    return psOut;
}
