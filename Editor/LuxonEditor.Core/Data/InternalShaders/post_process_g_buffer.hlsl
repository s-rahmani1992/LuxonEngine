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
    float3 worldPos : POSITION0;
    float3 worldNormal : NORMAL0;
    float3 localPos : POSITION1;
    float3 localNormal : NORMAL1;
    float3 inverseRotationX : NORMAL2;
    float3 inverseRotationY : NORMAL3;
    float3 inverseRotationZ : NORMAL4;
};

struct PSOutput
{
    float4 position : SV_Target0;
    uint mask : SV_Target1;
    float4 normal : SV_Target2;
    float4 localPosition : SV_Target3;
};

OBJECT_TRANSFORM_VAR(b0)

CAMERA_VAR(b1)

CONSTANT_VARIABLES_BEGIN
    uint _receiverMask;
CONSTANT_VARIABLES_END(ReceiverProps, b2)

[shader("vertex")]
VS_OUTPUT vs_main(VS_INPUT vertexIn)
{
    float3 scale = float3(
        length(mul(float4(1.0f, 0.0f, 0.0f, 0.0f), transformData.modelMatrix).xyz),
        length(mul(float4(0.0f, 1.0f, 0.0f, 0.0f), transformData.modelMatrix).xyz),
        length(mul(float4(0.0f, 0.0f, 1.0f, 0.0f), transformData.modelMatrix).xyz));

    VS_OUTPUT vsOut;
    vsOut.pos = mul(float4(vertexIn.pos, 1.0f), mul(transformData.modelViewMatrix, cameraData.projectionMatrix));
    vsOut.worldPos = mul(float4(vertexIn.pos, 1.0f), transformData.modelMatrix).xyz;
    vsOut.worldNormal = mul(float4(vertexIn.norm, 0.0f), transformData.rotationMatrix).xyz;
    vsOut.localPos = vertexIn.pos * scale;
    vsOut.localNormal = vertexIn.norm;
    vsOut.inverseRotationX = mul(transformData.rotationMatrix, float4(1.0f, 0.0f, 0.0f, 0.0f)).xyz;
    vsOut.inverseRotationY = mul(transformData.rotationMatrix, float4(0.0f, 1.0f, 0.0f, 0.0f)).xyz;
    vsOut.inverseRotationZ = mul(transformData.rotationMatrix, float4(0.0f, 0.0f, 1.0f, 0.0f)).xyz;
    return vsOut;
}

[shader("pixel")]
PSOutput ps_main(VS_OUTPUT input)
{
    float3 axes = abs(input.localNormal);
    int axis = axes.x > axes.y && axes.x > axes.z ? 0 : (axes.y >= axes.z ? 1 : 2);
    float3 normal = normalize(input.worldNormal);
    float3 uphill = float3(0.0f, 1.0f, 0.0f) - normal * normal.y;
    uphill = dot(uphill, uphill) > 0.0025f ? normalize(uphill) : normalize(cross(normal, float3(1.0f, 0.0f, 0.0f)));
    float3 across = cross(normal, uphill);
    float3 localUphill = uphill.x * input.inverseRotationX + uphill.y * input.inverseRotationY + uphill.z * input.inverseRotationZ;
    float3 localAcross = across.x * input.inverseRotationX + across.y * input.inverseRotationY + across.z * input.inverseRotationZ;
    float2 surface = float2(dot(input.localPos, localAcross), dot(input.localPos, localUphill));

    PSOutput psOut;
    psOut.position = float4(input.worldPos, 1.0f);
    psOut.mask = ReceiverProps._receiverMask;
    psOut.normal = float4(normal, 0.0f);
    psOut.localPosition = float4(surface, 0.0f, axis);
    return psOut;
}
