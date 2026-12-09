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
  TextureCube.Handle environmentMap;
  TextureCube.Handle environmentMapIrradiance;
  TextureCube.Handle environmentMapPreFilter;
  float2 jitter;

  public float4 worldToCamera(float4 worldPosition) { return mul(worldPosition, viewMatrix); }
  public float3 worldToCameraRot(float3 worldDirection) { return mul(worldDirection, (float3x3)viewMatrix); }

  public float4 cameraToWorld(float4 cameraPosition) { return mul(cameraPosition, inverseViewMatrix); }
  public float3 cameraToWorldRot(float3 cameraDirection) { return mul(cameraDirection, (float3x3)inverseViewMatrix); }

  public float4 cameraToClip(float4 cameraPosition) { return mul(cameraPosition, projectionMatrix); }

  public float4 clipToCamera(float4 clipPosition) { return mul(clipPosition, inverseProjectionMatrix); }

  public float4 worldToClip(float4 worldPosition) { return mul(worldPosition, viewProjectionMatrix); }

  public float4 clipToWorld(float4 clipPosition) { return mul(clipPosition, inverseViewProjectionMatrix); }

  public float ndcDepthToViewDepth(float ndcDepth) { return projectionMatrix[3][2] / (ndcDepth - projectionMatrix[2][2]); }

  public property float3 position {
    get { return inverseViewMatrix[3].xyz; }
  }

  public property TextureCube.Handle envMap {
    get { return environmentMap; }
  }

  public property TextureCube.Handle envMapIrradiance {
    get { return environmentMapIrradiance; }
  }

  public property TextureCube.Handle envMapPreFilter {
    get { return environmentMapPreFilter; }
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

  public bool canSee(Sphere sphere) { return _frustum.intersects(sphere); }
};
}
