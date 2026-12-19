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
    float3 normal : NORMAL;
    float3 worldPos : POSITION;
};

struct PSOutput
{
    float4 position : SV_Target0;
    float4 normal : SV_Target1;
    uint mask : SV_Target2;
};

OBJECT_TRANSFORM_VAR(b0)

CAMERA_VAR(b1)

CONSTANT_VARIABLES_BEGIN
    float time;
    float rippleDensity;
    float rippleSize;
    float rippleStrength;
    float rippleSpeed;
CONSTANT_VARIABLES_END(constantVars, b2)

#define time constantVars.time
#define rippleDensity constantVars.rippleDensity
#define rippleSize constantVars.rippleSize
#define rippleStrength constantVars.rippleStrength
#define rippleSpeed constantVars.rippleSpeed

static const float RippleLife = 2.0f;
static const float RippleWidth = 0.35f;

float3 Hash3(float2 p)
{
    float3 q = float3(dot(p, float2(127.1f, 311.7f)), dot(p, float2(269.5f, 183.3f)), dot(p, float2(419.2f, 371.9f)));
    return frac(sin(q) * 43758.5453f);
}

float2 RippleSlope(float2 xz)
{
    float cellSize = max(rippleSize, 0.01f) * 3.0f;
    float2 cell = floor(xz / cellSize);
    float2 slope = float2(0.0f, 0.0f);

    for (int dy = -1; dy <= 1; dy++)
    {
        for (int dx = -1; dx <= 1; dx++)
        {
            float2 id = cell + float2(dx, dy);
            float3 seed = Hash3(id);
            float period = RippleLife * (1.0f + seed.x);
            float phase = time / period + seed.y;
            float age = frac(phase) * period;
            float epoch = floor(phase);

            float3 event = Hash3(id + epoch * float2(7.13f, 3.77f));
            if (event.x >= rippleDensity || age >= RippleLife)
                continue;

            float2 center = (id + event.yz) * cellSize;
            float2 delta = xz - center;
            float dist = length(delta);
            if (dist < 0.0001f)
                continue;

            float radius = age * rippleSpeed * rippleSize;
            float width = RippleWidth * rippleSize;
            float w = dist - radius;
            float k = 6.2831853f / (rippleSize * 0.5f);
            float envelope = exp(-(w * w) / (width * width)) * (1.0f - age / RippleLife);
            float derivative = envelope * (k * cos(k * w) - 2.0f * w / (width * width) * sin(k * w));
            slope += (delta / dist) * derivative * rippleSize * 0.15f;
        }
    }

    return slope;
}

[shader("vertex")]
VS_OUTPUT vs_main(VS_INPUT vertexIn)
{
    VS_OUTPUT vsOut;
    vsOut.pos = mul(float4(vertexIn.pos, 1.0f), mul(transformData.modelViewMatrix, cameraData.projectionMatrix));
    vsOut.normal = mul(float4(vertexIn.norm, 1.0f), transformData.rotationMatrix).xyz;
    vsOut.worldPos = mul(float4(vertexIn.pos, 1.0f), transformData.modelMatrix).xyz;
    return vsOut;
}

[shader("pixel")]
PSOutput ps_main(VS_OUTPUT input)
{
    float3 normal = normalize(input.normal);
    float2 slope = RippleSlope(input.worldPos.xz) * rippleStrength;
    normal = normalize(normal + float3(-slope.x, 0.0f, -slope.y));

    PSOutput psOut;
    psOut.position = float4(input.worldPos, 1.0f);
    psOut.normal = float4(normal * 0.5f + 0.5f, 1.0f);
    psOut.mask = 1;
    return psOut;
}
