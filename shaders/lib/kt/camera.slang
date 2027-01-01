implementing keptech;

public namespace kt {

[endType]
public struct Camera {
  float4x4 projectionMatrix;
  float4x4 viewMatrix;
  float4x4 viewProjectionMatrix;

  float4x4 inverseProjectionMatrix;
  float4x4 inverseViewMatrix;
  float4x4 inverseViewProjectionMatrix;
  Frustum _frustum;
  float2 jitter;
  float nearPlane;
  float farPlane;
  uint environmentMap;
  uint environmentMapIrradiance;
  uint environmentMapPreFilter;

  public float4 worldToView(float4 worldPosition) { return mul(worldPosition, viewMatrix); }
  public float3 worldToViewRot(float3 worldDirection) { return mul(worldDirection, (float3x3)viewMatrix); }

  public float4 viewToWorld(float4 viewPosition) { return mul(viewPosition, inverseViewMatrix); }
  public float3 viewToWorld(float3 viewPosition) { return mul(float4(viewPosition, 1.0), inverseViewMatrix).xyz; }
  public float3 viewToWorldRot(float3 viewDirection) { return mul(viewDirection, (float3x3)inverseViewMatrix); }

  public float4 viewToClip(float4 viewPosition) { return mul(viewPosition, projectionMatrix); }

  public float4 clipToView(float4 clipPosition) { return mul(clipPosition, inverseProjectionMatrix); }

  public float4 worldToClip(float4 worldPosition) { return mul(worldPosition, viewProjectionMatrix); }

  public float4 clipToWorld(float4 clipPosition) { return mul(clipPosition, inverseViewProjectionMatrix); }

  public float ndcDepthToViewDepth(float ndcDepth) { return projectionMatrix[3][2] / (ndcDepth - projectionMatrix[2][2]); }

  public float3 depthToViewPosition(Texture2D<float> depthTex, float2 uv) {
    let depth = depthTex.Sample(kt::samplers::nearestClamp, uv);
    return depthToViewPosition(depth, uv);
  }

  public float3 depthToViewPosition(float depth, float2 uv) { return depthToViewPositionKeepW(depth, uv).xyz; }

  public float4 depthToViewPositionKeepW(Texture2D<float> depthTex, float2 uv) {
    let depth = depthTex.Sample(kt::samplers::nearestClamp, uv);
    return depthToViewPositionKeepW(depth, uv);
  }

  public float4 depthToViewPositionKeepW(float depth, float2 uv) {
    float2 ndcXy = uv * float2(2.f, -2.f) + float2(-1.f, 1.f);
    let clipPos = float4(ndcXy, depth, 1.f);
    let viewPos = clipToView(clipPos);
    return float4(viewPos.xyz / viewPos.w, max(viewPos.w, 1e-5f));
  }

  public float3 depthToWorldPosition(Texture2D<float> depthTex, float2 uv) {
    let depth = depthTex.Sample(kt::samplers::nearestClamp, uv);
    return depthToWorldPosition(depth, uv);
  }

  public float3 depthToWorldPosition(float depth, float2 uv) {
    float2 ndcXy = uv * float2(2.f, -2.f) + float2(-1.f, 1.f);
    let clipPos = float4(ndcXy, depth, 1.f);
    let worldPos = clipToWorld(clipPos);
    return worldPos.xyz / max(worldPos.w, 1e-5f);
  }

  public bool hasDepthWrite(float depth) {
    if (isReverseZ) {
      return depth > 0.0;
    } else {
      return depth < 1.0;
    }
  }

  public property float3 position {
    get { return inverseViewMatrix[3].xyz; }
  }

  public property TextureCube.Handle envMap {
    get { return TextureCube.Handle(uint2(environmentMap, -1u)); }
  }

  public property TextureCube.Handle envMapIrradiance {
    get { return TextureCube.Handle(uint2(environmentMapIrradiance, -1u)); }
  }

  public property TextureCube.Handle envMapPreFilter {
    get { return TextureCube.Handle(uint2(environmentMapPreFilter, -1u)); }
  }

  public property float4x4 projection {
    get { return projectionMatrix; }
  }

  public property float4x4 inverseView {
    get { return inverseViewMatrix; }
  }

  public property float4x4 view {
    get { return viewMatrix; }
  }

  public property float2 jitterOffset {
    get { return jitter; }
  }

  public float3 forward() { return normalize(-inverseViewMatrix[2].xyz); }

  public float3 up() { return normalize(inverseViewMatrix[1].xyz); }

  public float3 right() { return normalize(inverseViewMatrix[0].xyz); }

  public float4x4 makeMvp(float4x4 modelMatrix) { return mul(viewProjectionMatrix, modelMatrix); }

  public property Frustum frustum {
    get { return _frustum; }
  }

  public property bool isReverseZ {
    get {
        return projectionMatrix[2][2] < 0.0;
    }
  }

  public bool canSee(Sphere sphere) { return _frustum.intersects(sphere); }
};
}
