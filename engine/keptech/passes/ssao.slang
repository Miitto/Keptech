import keptech;

extern static const uint SSAO_KERNEL_SIZE = 64;
extern static const uint SSAO_NOISE_SIZE = 4;

struct Kernel {
  float3 samples[SSAO_KERNEL_SIZE];
}

ConstantBuffer<kt::Camera> camera;
ConstantBuffer<Kernel> ssaoKernel;
Texture2D<half4> normalTex;
Texture2D<float> depthTex;
Texture2D<float2> ssaoNoiseTex;
RWTexture2D<float> ssaoOutput;

uniform uint2 imageSize;
uniform float power;
uniform float radius;

[shader("compute")]
[numthreads(32, 32, 1)]
void ssao(uint3 dispatchThreadID: SV_DispatchThreadID) {
  let pointClamp = kt::samplers::nearestClamp;
  let linearRepeat = kt::samplers::linearRepeat;

  kt::Camera camera = camera;

  uint2 pixelCoord = dispatchThreadID.xy;

  if (pixelCoord.x >= imageSize.x || pixelCoord.y >= imageSize.y) {
    return;
  }

  float2 uv = (float2(pixelCoord) + 0.5) / imageSize;

  let noiseScale = float2(imageSize) / float(SSAO_NOISE_SIZE);

  let viewPos = camera.depthToViewPosition(depthTex, uv);
  let normalSample = normalTex.Sample(pointClamp, uv);
  let normalOch = kt::Normal::unpack(normalSample.xyz);
  var worldNormal = normalOch.getVector();

  var normal = normalize(camera.worldToViewRot(worldNormal));

  let noise = normalize(float3(ssaoNoiseTex.Sample(linearRepeat, uv * noiseScale), 0.f));

  let tangent = normalize(noise - normal * dot(noise, normal));
  let bitangent = cross(normal, tangent);
  float3x3 TBN = float3x3(tangent, bitangent, normal);

  float occlusion = 0.f;

  static const float BIAS = 0.025f;

  for (uint i = 0; i < SSAO_KERNEL_SIZE; ++i) {
    float3 samplePos = mul(ssaoKernel.samples[i], TBN);
    samplePos = viewPos + samplePos * radius;

    float3 sampleDir = normalize(samplePos - viewPos);

    float nDotS = max(dot(normal, sampleDir), 0.f);

    float4 offset = camera.viewToClip(float4(samplePos, 1.0));
    offset.xy /= offset.w;
    // Our projection matrix contains a Y-flip, correct for this.
    offset.y = -offset.y;
    float2 sampleUv = offset.xy * 0.5f + 0.5f;

    if (any(sampleUv < 0.f) || any(sampleUv > 1.f))
      continue;

    float3 sampleViewPos = camera.depthToViewPosition(depthTex, sampleUv);
    float sampleDepth = sampleViewPos.z;

    float rangeCheck = smoothstep(0.f, 1.f, radius / abs(viewPos.z - sampleDepth));

    occlusion += rangeCheck * step(sampleDepth, samplePos.z) * nDotS;
  }

  float result = pow(1.f - (occlusion / (float)SSAO_KERNEL_SIZE), power);

  ssaoOutput[pixelCoord] = result;
}
