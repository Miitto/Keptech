import keptech;
import cubemapUtil;

uniform Texture2D<float3>.Handle src;
RWTexture2DArray<float3> dst;
uniform uint2 dstSize;
uniform float2 texelSize;

float3 directionFromNdc(float2 ndc, uint layer) {
  switch (layer) {
  case 0:
    return normalize(float3(1, -ndc.y, -ndc.x));
  case 1:
    return normalize(float3(-1, -ndc.y, ndc.x));
  case 2:
    return normalize(float3(ndc.x, 1, ndc.y));
  case 3:
    return normalize(float3(ndc.x, -1, -ndc.y));
  case 4:
    return normalize(float3(ndc.x, -ndc.y, 1));
  case 5:
    return normalize(float3(-ndc.x, -ndc.y, -1));
  default:
    return float3(0, 0, 0); // Should never happen
  }
}

float2 equirectangularFromSpherical(float3 dir) {
  float phi = atan2(dir.z, dir.x);
  float theta = asin(clamp(dir.y, -1.f, 1.f));
  float u = (phi / (2 * PI)) + 0.5;
  float v = 0.5 - (theta / PI);

  return { u, v };
}

[shader("compute")]
[numthreads(8, 8, 6)]
void compute(uint3 tid: SV_DispatchThreadID) {
  if (any(tid.xy >= dstSize)) {
    return;
  }

  let uv = float2(tid.xy + 0.5f) * texelSize;
  let ndc = uv * 2.0 - 1.0;

  let direction = directionFromNdc(ndc, tid.z);
  let equirectangular = equirectangularFromSpherical(direction);

  float3 color = src.SampleLevel(kt::samplers::linearClamp, equirectangular, 0);

  dst[tid] = color;
}
