import keptech;

struct PushConstants {
  uint2 dstSize;
  float2 texelSize;
}

uniform PushConstants PC;

Texture2DArray<float4> src;
RWTexture2DArray<float4> dst;

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 tid: SV_DispatchThreadID) {
  if (any(tid.xy >= PC.dstSize)) {
    return;
  }

  float2 texcoords = PC.texelSize * (tid.xy + 0.5f);

  let color = src.SampleLevel(kt::samplers::linearClamp, float3(texcoords, tid.z), 0);
  dst[tid] = color;
}
