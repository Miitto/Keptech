import keptech;
import ssrParams;

extern static const SsrParams params = {};

struct UvCalc {
  ConstantBuffer<kt::Camera> camera;

  kt::NormalTexture normalTex;
  Texture2D<float> depthTex;
  RWTexture2D<float4> outTex;

  uniform float2 texelSize;
};

[shader("compute")]
[numthreads(8, 8, 1)]
void calcUvs(uint3 dtid: SV_DispatchThreadID, uniform UvCalc obj) {
  uint2 dstSize;
  obj.outTex.GetDimensions(dstSize.x, dstSize.y);
  if (any(dtid.xy >= dstSize)) {
    return;
  }

  float2 texSize;
  obj.depthTex.GetDimensions(texSize.x, texSize.y);
  float2 texelSize = 1.0 / texSize;

  float2 uv = (dtid.xy + 0.5f) * obj.texelSize;

  let curDepth = obj.depthTex.Sample(kt::samplers::nearestClamp, uv);
  if (curDepth >= 0.999) {
    obj.outTex[dtid.xy] = float4(0, 0, 0, 0);
    return;
  }

  let viewPosOrigin = obj.camera.depthToViewPositionKeepW(curDepth, uv);

  if (viewPosOrigin.w <= 0) {
    // Set alpha to 0 to indicate we missed
    obj.outTex[dtid.xy] = float4(uv, 0, 0);
    return;
  }

  let dir = normalize(viewPosOrigin.xyz);
  let worldNormal = obj.normalTex.Sample(kt::samplers::nearestClamp, uv);
  let normal = normalize(obj.camera.worldToViewRot(worldNormal));

  let pivot = normalize(reflect(dir, normal));

  let adjustedView = viewPosOrigin.xyz + (normal * 0.2);

  let startView = float4(adjustedView, 1);
  let endView = float4(adjustedView + pivot * params.maxDistance, 1);

  var viewPos = viewPosOrigin;

  var startFrag = startView;
  startFrag = obj.camera.viewToClip(startFrag);
  startFrag.xyz /= startFrag.w;
  startFrag.xy = startFrag.xy * 0.5f + 0.5f;
  startFrag.xy *= texSize;

  var endFrag = endView;
  endFrag = obj.camera.viewToClip(endFrag);
  endFrag.xyz /= endFrag.w;
  endFrag.xy = endFrag.xy * 0.5f + 0.5f;
  endFrag.xy *= texSize;

  // If end frag is off screen, scale it back to the edge of the screen
  let endFragClamped = clamp(endFrag.xy, float2(0, 0), texSize);
  let endFragDelta = endFrag.xy - startFrag.xy;

  if (any(endFragDelta != 0) && any(endFragClamped != endFrag.xy)) {
    let scale = min(abs(endFragClamped.x - startFrag.x) / abs(endFragDelta.x), abs(endFragClamped.y - startFrag.y) / abs(endFragDelta.y));
    endFrag.xy = startFrag.xy + endFragDelta * scale;
  }

  var frag = startFrag.xy;
  uv = frag * texelSize;
  uv.y = 1 - uv.y;

  let deltaXy = endFrag.xy - startFrag.xy;

  let useX = abs(deltaXy.x) >= abs(deltaXy.y) ? 1.f : 0.f;
  var delta = lerp(abs(deltaXy.y), abs(deltaXy.x), useX) * saturate(params.resolution);

  let increment = deltaXy / max(delta, 0.001);

  /// Last miss
  float search0 = 0.f;
  /// Current pos
  float search1 = 0.f;

  /// Hit during first pass
  uint hit0 = 0;
  /// Hit during second pass
  uint hit1 = 0;

  float viewDistance = startView.z;
  float depth = params.thickness;

  // Skip the first increment. Allow the ray to get away from its start point a little.
  frag += increment;

  for (uint i = 1; i < uint(delta); ++i) {
    frag += increment;
    uv = frag * texelSize;
    uv.y = 1 - uv.y;

    viewPos = obj.camera.depthToViewPositionKeepW(obj.depthTex, uv);

    search1 = saturate(lerp((frag.y - startFrag.y) / deltaXy.y, (frag.x - startFrag.x) / deltaXy.x, useX));
    viewDistance = (startView.z * endView.z) / lerp(endView.z, startView.z, search1);
    depth = viewDistance - viewPos.z;

    if (depth > 0.05 && depth < params.thickness) {
      hit0 = 1;
      break;
    } else {
      search0 = search1;
    }
  }

  search1 = search0 + ((search1 - search0) * 0.5f);

  let steps = params.maxSteps * hit0;

  for (uint i = 0; i < steps; ++i) {
    frag = lerp(startFrag.xy, endFrag.xy, search1);
    uv = frag * texelSize;
    uv.y = 1 - uv.y;

    viewPos = obj.camera.depthToViewPositionKeepW(obj.depthTex, uv);

    viewDistance = (startView.z * endView.z) / lerp(endView.z, startView.z, search1);
    depth = viewDistance - viewPos.z;

    if (depth > 0.05 && depth < params.thickness) {
      hit1 = 1;
      search1 = search0 + ((search1 - search0) * 0.5f);
    } else {
      let tmp = search1;
      search1 = search1 + ((search1 - search0) * 0.5f);
      search0 = tmp;
    }
  }

  float dirPivot = max(dot(-dir, pivot), 0);
  float depthThick = saturate(depth / params.thickness);
  float toFrom = saturate(length(viewPos - viewPosOrigin) / params.maxDistance);
  float uvOutOfBounds = uv.x < 0 || uv.x > 1 || uv.y < 0 || uv.y > 1 ? 0 : 1;

  float visibility = saturate(hit1 * viewPos.w * (1 - dirPivot) * (1 - depthThick) * (1 - toFrom) * uvOutOfBounds);

  obj.outTex[dtid.xy] = float4(uv, visibility, uvOutOfBounds);
}

struct Reflect {
  ConstantBuffer<kt::Camera> camera;
  Texture2D<float3> albedoTex;
  kt::NormalTexture normalTex;
  Texture2D<half4> materialTex;
  Texture2D<float> depthTex;
  Texture2D<float> ssao;

  Texture2D<float4> uvTex;
  Texture2D<float4> colorTex;
  RWTexture2D<float4> outTex;

  uniform float2 texelSize;
  uniform Texture2D<float2>.Handle integratedBrdf;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void reflections(uint3 dtid: SV_DispatchThreadID, uniform Reflect obj) {
  uint2 dstSize;
  obj.colorTex.GetDimensions(dstSize.x, dstSize.y);
  if (any(dtid.xy >= dstSize)) {
    return;
  }

  float4 uvData = obj.uvTex.Load(int3(dtid.xy, 0));
  float2 uv = uvData.xy;
  float visibility = uvData.z;

  half4 material = obj.materialTex.Sample(kt::samplers::linearClamp, uv);

  let metallic = material.r;
  let roughness = material.g;

  let reflectionStrength = lerp(0.04, 1, metallic) * (1 - roughness);

  float4 color = obj.colorTex.Sample(kt::samplers::linearClamp, uv) * reflectionStrength;

  if (params.enableIbl) {
    let uv = float2(dtid.xy + 0.5f) * obj.texelSize;

    let ssao = obj.ssao.Sample(kt::samplers::linearClamp, uv);
    let albedo = srgbToLinear(obj.albedoTex.Sample(kt::samplers::linearClamp, uv).rgb);
    let normal = obj.normalTex.Sample(kt::samplers::linearClamp, uv);
    let depth = obj.depthTex.Sample(kt::samplers::linearClamp, uv);

    let world = obj.camera.depthToWorldPosition(depth, uv);

    let viewDir = normalize(obj.camera.position - world);

    let ambient = kt::computeIbl(albedo, normal, metallic, roughness, viewDir, obj.camera, obj.integratedBrdf) * ssao * material.a;

    let tonemapped = ambient / (ambient + float3(1.0));
    let gammaCorrected = linearToSrgb(tonemapped);

    let finalColor = lerp(gammaCorrected, color.rgb, visibility);
    obj.outTex[dtid.xy] = float4(finalColor, 1.0);
  } else {
    obj.outTex[dtid.xy] = float4(color.rgb * visibility, color.a);
  }
}

struct Combine {
  Texture2D<float4> colorTex;
  Texture2D<float3> reflectionTex;
  Texture2D<half4> materialTex;
  RWTexture2D<float4> outTex;

  uniform float2 texelSize;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void combine(uint3 dtid: SV_DispatchThreadID, uniform Combine obj) {
  uint2 dstSize;
  obj.colorTex.GetDimensions(dstSize.x, dstSize.y);
  if (any(dtid.xy >= dstSize)) {
    return;
  }

  float2 uv = (dtid.xy + 0.5f) * obj.texelSize;
  float4 color = obj.colorTex.Sample(kt::samplers::linearClamp, uv);
  float3 reflection = obj.reflectionTex.Sample(kt::samplers::linearClamp, uv);

  obj.outTex[dtid.xy] = float4(color.rgb + reflection, color.a);
}
