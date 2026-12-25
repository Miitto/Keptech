import keptech;

// 0 for no ambient
// 1 for albedo ambient
// 2 for IBL
extern static const uint AMBIENT_CONFIG = 0;

[shader("vertex")]
[cull(kt::CullMode::None)]
kt::PosUv vert(uint vid: SV_VertexID) { return kt::fullscreenTri(vid); }

ConstantBuffer<kt::Camera> camera;

Texture2D<float4> albedoTex;
Texture2D<half4> normalTex;
Texture2D<float4> materialTex;
Texture2D<float> depthTex;
Texture2D<float> ssaoTex;
Texture2D<float4> lightingTex;

uniform float2 invViewportSize;
uniform Texture2D<float2>.Handle integratedBrdf;
uniform float ambientIntensity;

[shader("pixel")]
float4 frag(kt::PosUv input) : SV_Target {
  let fragCoord = float2(input.position.x, input.position.y);

  float2 uv = fragCoord * invViewportSize;
  let depth = depthTex.Sample(kt::samplers::linearClamp, uv);

  if (depth >= 1.0) {
    return 0;
  }

  let albedoSample = albedoTex.Sample(kt::samplers::linearClamp, uv);
  let materialSample = materialTex.Sample(kt::samplers::linearClamp, uv);
  let normalSample = normalTex.Sample(kt::samplers::linearClamp, uv);
  let ssao = ssaoTex.Sample(kt::samplers::linearClamp, uv);
  let lightingSample = lightingTex.Sample(kt::samplers::linearClamp, uv);

  if (AMBIENT_CONFIG == 0) {
    return float4(lightingSample.rgb, 1.0);
  } else if (AMBIENT_CONFIG == 1) {
    let albedo = srgbToLinear(albedoSample.rgb);
    return float4(lightingSample.rgb + ((albedo * ambientIntensity) * ssao), 1.0);
  } else {
    float3 world = camera.depthToWorldPosition(depth, uv);

    let normalOct = kt::Normal::unpack(normalSample.xyz);
    let normal = normalize(normalOct.getVector());

    float3 viewDir = normalize(camera.position - world);

    let albedo = srgbToLinear(albedoSample.rgb);
    let matFlags = kt::unpackMaterialFlags(albedoSample.a);

    float metallic = materialSample.r;
    float roughness = materialSample.g;
    float occlusion = materialSample.a;

    let ambient =
        kt::computeIbl(albedo, normal, metallic, roughness, viewDir, camera, integratedBrdf).rgb * ssao * occlusion * ambientIntensity;

    float3 lit = ambient + lightingSample.rgb;
    return float4(lit, 1.0);
  }
}
