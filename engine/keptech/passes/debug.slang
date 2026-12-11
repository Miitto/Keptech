import keptech;

struct VsOutput {
  float4 position : SV_Position;
  float4 uv : TEXCOORD0;
}

enum DebugMode {
  Default = 0,
  GreyScale = 1,
  Normal = 2,
  Depth = 3,
}

uniform Texture2D<float4>.Handle src;
uniform DebugMode mode;

Texture2D<float> dummy;
RWTexture2D<float4> dst;

[shader("compute")]
[numthreads(8, 8, 1)]
void compute(uint3 id: SV_DispatchThreadID) {
  uint width, height;
  dst.GetDimensions(width, height);

  if (id.x >= width || id.y >= height) {
    return;
  }

  float2 texelSize = 1.f / float2(width, height);

  float2 coord = float2(id.xy + 0.5) * texelSize;
  float4 color = src.Sample(kt::samplers::linearClamp, coord);

  switch (mode) {
  case DebugMode::GreyScale: {
    float grey = dot(color.rgb, float3(0.299, 0.587, 0.114));
    color = float4(grey, grey, grey, color.a);
    dst[id.xy] = color;
  } break;
  case DebugMode::Normal: {
    kt::Normal normal = kt::Normal::unpack(half3(color.rgb));
    dst[id.xy] = float4(normalize(normal.getVector()), 1.f);
  } break;
  case DebugMode::Depth: {
    color = float4(color.r, color.r, color.r, 1.f);
    dst[id.xy] = color;
  } break;
  default: {
    dst[id.xy] = color;
  } break;
  }
}
