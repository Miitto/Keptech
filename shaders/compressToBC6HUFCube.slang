import keptech;

struct PushConstants {
  uint2 dstSize;
  float2 texelSize;
}

uniform PushConstants PC;

Texture2DArray<float3> src;
RWTexture2D<uint4>[6] dst;

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 tid: SV_DispatchThreadID) {
  if (any(tid.xy >= PC.dstSize)) {
    return;
  }

  let tl = tid.xy * 4;

  let uv = float2(tl + 0.5f) * PC.texelSize;

  uint4 color = kt::encodeBch6UF16(src, kt::samplers::linearClamp, uv, tid.z, PC.texelSize);
  dst[tid.z][tid.xy] = color;
}
