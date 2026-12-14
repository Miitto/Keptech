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
    return float4(lightingSample.rgb + ((albedo * 0.1) * ssao), 1.0);
  } else {
    float3 world = camera.depthToWorldPosition(depth, uv);

    let normalOct = kt::Normal::unpack(normalSample.xyz);
    let normal = normalize(normalOct.getVector());

    float3 viewDir = normalize(camera.position - world);
    float3 reflectDir = reflect(-viewDir, normal);

    let albedo = srgbToLinear(albedoSample.rgb);
    let matFlags = kt::unpackMaterialFlags(albedoSample.a);

    float3 F0 = float3(0.04);
    float metallic = materialSample.r;
    float roughness = materialSample.g;
    float occlusion = materialSample.a;

    F0 = lerp(F0, albedo, metallic);

    let F = kt::fresnelSchlickRoughness(max(dot(normal, viewDir), 0.0), F0, roughness);

    float3 kS = F;
    float3 kD = float3(1.0) - kS;
    kD *= 1.0 - metallic;

    float3 irradiance = camera.envMapIrradiance.Sample(kt::samplers::linearClamp, normal).rgb;
    float3 diffuse = irradiance * albedo;

    static const float MAX_REFLECTION_LOD = 4.0;
    float3 prefilteredColor =
        camera.envMapPreFilter.SampleLevel(kt::samplers::linearMipmapClamp, reflectDir, roughness * MAX_REFLECTION_LOD).rgb;
    float2 brdf = integratedBrdf.Sample(kt::samplers::linearClamp, float2(max(dot(normal, viewDir), 0.0), roughness)).rg;

    float3 specular = prefilteredColor * (F * brdf.x + brdf.y);

    float3 ambient = (kD * diffuse + specular) * ssao * occlusion;

    float3 lit = ambient + lightingSample.rgb;
    return float4(lit, 1.0);
  }
}
