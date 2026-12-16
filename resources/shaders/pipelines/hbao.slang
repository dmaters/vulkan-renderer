import definitions.camera;
import samplers;
import math.common;

[vk_binding(0)] ConstantBuffer<Camera> _camera;
[vk_binding(1)] Texture2D _normal;
[vk_binding(2)] Texture2D _depth;
[vk_binding(3)] RWTexture2D _result;



static const uint Samples = 5;
static const uint SampleDistance = 15;
static const uint SampleDirections = 8;



float3 getPosition(uint2 texPos) {

    uint2 resolution;
    _depth.GetDimensions(resolution.x, resolution.y);

    float2 clipSpacePos = float2(texPos.xy) / resolution.xy * 2.0 - 1.0;
    float depth = _depth.Load(uint3(texPos.xy,0)).r;
    float4 position = mul(_camera.invProj, float4(clipSpacePos.xy, depth, 1));
    position.xyz /= position.w;

    return position.xyz;
}


float sampleDirection(uint2 coords, float3 direction, float3 normal){

    direction.xy /= max(abs(direction.x), abs(direction.y));

    float ao = 0;

    uint2 resolution;
    _depth.GetDimensions(resolution.x, resolution.y);

    float3 basePosition = getPosition(coords);

    for(int i = 1; i < Samples; i++){
        int2 sampleCoords =  coords + direction.xy * SampleDistance * i;
        bool2 edgeSample = sampleCoords != clamp(sampleCoords, 0, resolution);
        sampleCoords = clamp(sampleCoords, int2(0), int2(resolution));

        float3 samplePos = getPosition(sampleCoords);
        float3 horizon = samplePos.xyz - basePosition;
        float horizonDistance = length(horizon);

        float r = horizonDistance  / (SampleDistance * Samples);
        float sampleAttuenation = saturate(1 - r * r);
        float sampleAO = dot(normal, horizon / horizonDistance);

        ao += max(sampleAO * sampleAttuenation ,ao );
    }
    return ao;
}


[numthreads(8,4,1)]
[shader("compute")]
void main(uint3 dispatchIndex : SV_GroupID, uint3 threadGroupIndex : SV_GroupThreadID){

    uint2 coords = dispatchIndex.xy * uint2(8,4) + threadGroupIndex.xy;

    float3 normal = _normal.Load(uint3(coords,0)).rgb;
    normal = mul(_camera.view, float4(normal,0)).xyz;

    float ao = 0;
    for(int i = 0; i < SampleDirections; i++){

        float angle = i * PI / (SampleDirections / 2);
        float3 direction = float3(sin(angle), cos(angle), 0);

        float3 bitangent = cross(normal, direction);
        float3 tangent = cross(bitangent, normal);
        ao += sampleDirection(coords, normalize(tangent), normal);
    }

    ao = 1 - ao / (SampleDirections * Samples);
    float3 output = _result.Load(coords).xyz;
    _result.Store(coords, float4(float3(ao * output), 1));
}
