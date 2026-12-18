#include "TransformStructs.hlsli"
#include "LightStructs.hlsli"

CONSTANT_VARIABLES_BEGIN
    float2 areaPosition;
    float2 areaScale;
    float dropSize;
    float waveSize;
    float density;
    float refraction;
    float wetness;
    float dropLife;
    float waveLife;
    float slideSpeed;
    float time;
CONSTANT_VARIABLES_END(RainProps, b0)

CAMERA_VAR(b1)

LIGHT_VAR(b2)

TEXTURE(_PositionTexture, float4, t0)

TEXTURE(_MaskTexture, uint, t1)

TEXTURE(_NormalTexture, float4, t2)

TEXTURE(_LocalPositionTexture, float4, t3)

TEXTURE(_HeightTexture, float4, t4)

TEXTURE(_SceneColorTexture, float4, t5)

#ifdef _VULKAN
[[vk::image_format("rgba8")]] RWTexture2D<float4> _OutputTexture;
#else
RWTexture2D<float4> _OutputTexture : register(u0);
#endif

static const float HeightBias = 0.05f;
static const float WallSampleDistance = 0.15f;
static const int MaxSlideCells = 32;

float3 Hash(int3 cell)
{
    uint3 v = uint3(cell) * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    return float3(v >> 8u) / 16777216.0f;
}

float Visibility(float3 position, out bool inside)
{
    inside = false;
    float2 offset = position.xz - RainProps.areaPosition;
    float2 uv = float2(offset.x, -offset.y) / RainProps.areaScale + 0.5f;

    if (any(uv < 0.0f) || any(uv > 1.0f))
        return 0.0f;

    inside = true;

    uint2 size;
    _HeightTexture.GetDimensions(size.x, size.y);
    int2 texel = int2(uv * size);
    float visibility = 0.0f;

    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            int2 sampleTexel = clamp(texel + int2(x, y), int2(0, 0), int2(size) - 1);
            visibility += position.y >= _HeightTexture.Load(int3(sampleTexel, 0)).r - HeightBias ? 1.0f / 9.0f : 0.0f;
        }
    }

    return visibility;
}

struct Drop
{
    float2 bulge;
    float radius;
    float coverage;
};

struct Hit
{
    float2 position;
    float age;
    float radius;
    float speedFactor;
    bool exists;
};

Hit GetHit(int2 cell, int axis, float size)
{
    float3 timing = Hash(int3(cell, -1 - axis));
    float period = max(max(RainProps.dropLife, RainProps.waveLife), 0.1f) * lerp(1.0f, 1.6f, timing.x);
    float phase = RainProps.time / period + timing.y;
    int cycle = int(floor(phase));

    float3 random = Hash(int3(cell, axis + 6 * cycle));
    float3 shape = Hash(int3(cell, axis + 3 + 6 * cycle));

    Hit hit;
    hit.radius = RainProps.dropSize * lerp(0.2f, 0.4f, shape.x);
    hit.position = float2(cell) * size + float2(hit.radius + random.x * (size - 2.0f * hit.radius), random.y * size);
    hit.age = frac(phase) * period;
    hit.speedFactor = lerp(0.5f, 1.5f, shape.y);
    hit.exists = random.z < RainProps.density;
    return hit;
}

float2 Ripples(float2 surface, int axis, float size)
{
    int2 baseCell = int2(floor(surface / size));
    float width = RainProps.waveSize * 0.12f;
    float2 slope = float2(0.0f, 0.0f);

    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            Hit hit = GetHit(baseCell + int2(x, y), axis, size);
            float age = hit.age / max(RainProps.waveLife, 0.1f);

            if (!hit.exists || age >= 1.0f)
                continue;

            float2 fromCenter = surface - hit.position;
            float distance = length(fromCenter);
            float front = (distance - RainProps.waveSize * age) / width;

            if (abs(front) < 3.0f && distance > 0.0001f)
                slope += fromCenter / distance * sin(front * 3.14159265f) * exp(-front * front) * (1.0f - age) * (1.0f - age);
        }
    }

    return slope;
}

Drop Drops(float2 surface, int axis, float size, float steepness)
{
    Drop drop = (Drop)0;
    float life = RainProps.dropLife * steepness;

    if (life <= 0.15f)
        return drop;

    int2 baseCell = int2(floor(surface / size));
    float maxTravel = RainProps.slideSpeed * 1.5f * steepness * life;
    int rows = min(int(ceil(maxTravel / size)) + 1, MaxSlideCells);

    for (int row = -1; row <= rows; row++)
    {
        Hit hit = GetHit(baseCell + int2(0, row), axis, size);

        if (!hit.exists || hit.age >= life)
            continue;

        float speed = RainProps.slideSpeed * hit.speedFactor * steepness;
        float travel = speed * hit.age * hit.age / (hit.age + 0.3f);
        float wiggle = sin(surface.y / size * 0.9f + hit.speedFactor * 6.2831853f) * size * 0.1f * saturate(travel / size);
        float2 fromHead = surface - (hit.position - float2(0.0f, travel));
        fromHead.x -= wiggle;

        float fade = 1.0f - smoothstep(0.7f, 1.0f, hit.age / life);
        float2 head = float2(fromHead.x, fromHead.y * lerp(1.0f, 0.75f, steepness)) / hit.radius;
        float headCoverage = (1.0f - smoothstep(0.75f, 1.0f, dot(head, head))) * fade;

        float trailLength = min(travel, size * 3.0f);
        float trailCoverage = 0.0f;
        float trailWidth = 0.0f;

        if (fromHead.y > 0.0f && fromHead.y < trailLength)
        {
            float remaining = 1.0f - fromHead.y / trailLength;
            trailWidth = hit.radius * 0.55f * remaining;
            trailCoverage = (1.0f - smoothstep(0.5f, 1.0f, abs(fromHead.x) / max(trailWidth, 0.0001f))) * 0.7f * remaining * fade;
        }

        float coverage = max(headCoverage, trailCoverage);

        if (coverage > drop.coverage)
        {
            drop.coverage = coverage;
            drop.radius = headCoverage >= trailCoverage ? hit.radius : trailWidth;
            drop.bulge = headCoverage >= trailCoverage ? head : float2(fromHead.x / max(trailWidth, 0.0001f), 0.0f);
        }
    }

    return drop;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    uint width;
    uint height;
    _OutputTexture.GetDimensions(width, height);

    if (id.x >= width || id.y >= height || (_MaskTexture.Load(int3(id.xy, 0)) & 2) == 0)
        return;

    float3 position = _PositionTexture.Load(int3(id.xy, 0)).xyz;
    float3 normal = normalize(_NormalTexture.Load(int3(id.xy, 0)).xyz);
    bool inside;
    float visibility = Visibility(position + float3(normal.x, 0.0f, normal.z) * WallSampleDistance, inside);

    if (!inside || normal.y <= -0.3f)
        return;

    float4 source = _SceneColorTexture.Load(int3(id.xy, 0));
    float3 color = source.rgb * (1.0f - RainProps.wetness);

    float4 local = _LocalPositionTexture.Load(int3(id.xy, 0));
    int axis = int(local.w + 0.5f);
    float size = max(max(RainProps.dropSize, RainProps.waveSize), 0.01f);

    float3 toCamera = cameraData.position - position;
    float pixelsPerUnit = abs(cameraData.projectionMatrix._m11) * height * 0.5f / max(length(toCamera), 0.001f);
    float3 tangent = normalize(cross(normal, abs(normal.z) < 0.9f ? float3(0.0f, 0.0f, 1.0f) : float3(1.0f, 0.0f, 0.0f)));
    float3 bitangent = cross(normal, tangent);
    float3 lightDirection = lightData.directionalLightCount > 0 ? normalize(lightData.directionalLights[0].direction) : float3(0.0f, -1.0f, 0.0f);
    float3 lightColor = lightData.directionalLightCount > 0 ? lightData.directionalLights[0].color.rgb * lightData.directionalLights[0].intensity : float3(0.0f, 0.0f, 0.0f);
    float3 halfway = normalize(normalize(toCamera) - lightDirection);

    if (visibility > 0.0f)
    {
        float2 slope = Ripples(local.xy, axis, size) * visibility;
        float strength = saturate(length(slope));

        if (strength > 0.001f)
        {
            int2 offset = int2(round(float2(-slope.x, slope.y) * RainProps.waveSize * 0.2f * pixelsPerUnit * RainProps.refraction));
            int2 sampleTexel = clamp(int2(id.xy) + offset, int2(0, 0), int2(width, height) - 1);
            color = _SceneColorTexture.Load(int3(sampleTexel, 0)).rgb * (1.0f - RainProps.wetness);
            color *= 1.0f + 0.35f * clamp(slope.x + slope.y, -1.0f, 1.0f);

            float3 waveNormal = normalize(normal + (tangent * slope.x + bitangent * slope.y) * 0.6f);
            color += lightColor * pow(saturate(dot(waveNormal, halfway)), 80.0f) * strength;
        }

        Drop drop = Drops(local.xy, axis, size, length(normal.xz));
        float coverage = drop.coverage * visibility;

        if (coverage > 0.0f)
        {
            float distanceSquared = saturate(dot(drop.bulge, drop.bulge));
            int2 offset = int2(round(float2(-drop.bulge.x, drop.bulge.y) * drop.radius * pixelsPerUnit * RainProps.refraction));
            int2 sampleTexel = clamp(int2(id.xy) + offset, int2(0, 0), int2(width, height) - 1);
            float3 dropColor = _SceneColorTexture.Load(int3(sampleTexel, 0)).rgb * (1.0f - RainProps.wetness);
            dropColor *= 1.0f - 0.35f * smoothstep(0.5f, 1.0f, distanceSquared);

            float3 dropNormal = normalize(tangent * drop.bulge.x + bitangent * drop.bulge.y + normal * sqrt(1.0f - distanceSquared));
            dropColor += lightColor * pow(saturate(dot(dropNormal, halfway)), 80.0f);
            color = lerp(color, dropColor, coverage);
        }
    }

    _OutputTexture[id.xy] = float4(color, source.a);
}
