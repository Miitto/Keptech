import keptech;

struct PushConstant {
  float2 texelSize;
  uint2 imageSize;
};

uniform PushConstant pc;

Texture2D<float4> ssaoTex;
RWTexture2D<float4> outputTex;

[shader("compute")]
[numthreads(8, 8, 1)]
void blur(uint3 dtid: SV_DispatchThreadID) {
  let sampler = kt::samplers::linearClamp;

  if (any(dtid.xy >= pc.imageSize)) {
    return;
  }

  float2 pixelUv = dtid.xy;

  float result = 0.f;

  let tlUv = (pixelUv + float2(-.5f, -.5f)) * pc.texelSize;
  let trUv = (pixelUv + float2(.5f, -.5f)) * pc.texelSize;
  let blUv = (pixelUv + float2(-.5f, .5f)) * pc.texelSize;
  let brUv = (pixelUv + float2(.5f, .5f)) * pc.texelSize;

  result += ssaoTex.Sample(sampler, tlUv).r;
  result += ssaoTex.Sample(sampler, trUv).r;
  result += ssaoTex.Sample(sampler, blUv).r;
  result += ssaoTex.Sample(sampler, brUv).r;

  outputTex[dtid.xy] = result * 0.25f;
}
