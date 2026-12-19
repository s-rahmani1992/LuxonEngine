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
};

OBJECT_TRANSFORM_VAR(b0)

CAMERA_VAR(b1)

CONSTANT_VARIABLES_BEGIN
    float4 waterColor;
    float reflectivity;
    float fresnelPower;
    float rippleDensity;
    float rippleSize;
    float rippleStrength;
    float rippleSpeed;
CONSTANT_VARIABLES_END(constantVars, b2)

#define waterColor constantVars.waterColor
#define reflectivity constantVars.reflectivity
#define fresnelPower constantVars.fresnelPower
#define rippleDensity constantVars.rippleDensity
#define rippleSize constantVars.rippleSize
#define rippleStrength constantVars.rippleStrength
#define rippleSpeed constantVars.rippleSpeed

TEXTURE(_OutputTexture, float4, t0)

TEXTURE(_PositionTexture, float4, t1)

TEXTURE(_NormalTexture, float4, t2)

SAMPLER(mainSampler, s0);

[shader("vertex")]
VS_OUTPUT vs_main(VS_INPUT vertexIn)
{
    VS_OUTPUT vsOut;
    vsOut.pos = mul(float4(vertexIn.pos, 1.0f), mul(transformData.modelViewMatrix, cameraData.projectionMatrix));
    return vsOut;
}

[shader("pixel")]
float4 ps_main(VS_OUTPUT input) : SV_TARGET
{
    uint width, height;
    _OutputTexture.GetDimensions(width, height);
    float2 uv = input.pos.xy / float2(width, height);

    float3 position = _PositionTexture.SampleLevel(mainSampler, uv, 0).xyz;
    float3 normal = normalize(2 * _NormalTexture.SampleLevel(mainSampler, uv, 0).xyz - 1);
    float3 reflection = _OutputTexture.SampleLevel(mainSampler, uv, 0).xyz;

    float3 viewDir = normalize(cameraData.position - position);
    float fresnel = saturate(reflectivity + (1.0f - reflectivity) * pow(1.0f - saturate(dot(normal, viewDir)), fresnelPower));

    return float4(lerp(waterColor.rgb, reflection, fresnel), 1.0f);
}
