implementing keptech;

public namespace kt {
/// Material flags as stored in `Material.flags`.
public enum MaterialFlags : uint32_t {
  Opaque = 0,
  Mask = 1,
  Blend = 2,
  DoubleSided = 0b0100,
};

/// Material flags as stored in the alpha channel of the albedo texture.
public enum MaterialProperties : uint8_t {

}

[endType]
public struct Material {
  public Texture2D<float4>.Handle albedo;
  public Texture2D<float4>.Handle bump;
  public Texture2D<float3>.Handle emissive;
  public Texture2D<float3>.Handle metRough;
  public Texture2D<float>.Handle ao;
  public float4 albedoFactor;
  public float3 emissiveFactor;
  public float metFactor;
  public float roughFactor;
  public float alphaCutoff;
  public MaterialFlags flags;
};
}
