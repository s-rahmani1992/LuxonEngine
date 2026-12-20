#include "TransformStructs.hlsli"
#include "LightStructs.hlsli"

struct VS_INPUT
{
    float3 pos : POSITION;
    float2 texCoord : TEXCOORD;
    float3 norm : NORMAL;
};

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;
    float2 texCoord : TEXCOORD;
};

OBJECT_TRANSFORM_VAR(b0)

CAMERA_VAR(b1)

CONSTANT_VARIABLES_BEGIN
    float4 color;
CONSTANT_VARIABLES_END(constantVars, b3)

#define color constantVars.color

TEXTURE(mainTexture, float4, t0)

SAMPLER(mainSampler, s0)

[shader("vertex")]
VS_OUTPUT vs_main(VS_INPUT vertexIn)
{
    VS_OUTPUT vsOut;
    vsOut.pos = mul(float4(vertexIn.pos, 1.0f), mul(transformData.modelViewMatrix, cameraData.projectionMatrix));
    vsOut.texCoord = vertexIn.texCoord;
    return vsOut;
}

[shader("pixel")]
float4 ps_main(VS_OUTPUT input) : SV_TARGET
{
    float4 texColor = mainTexture.Sample(mainSampler, input.texCoord);
    return float4(color.xyz * texColor.xyz, 1);
}