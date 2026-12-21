implementing keptech;

namespace kt {
static const uint SHADOW_RESOLUTION = 1024;
static const uint SHADOW_ATLAS_SIZE = 4096;
static const uint SHADOWS_PER_ATLAS_ROW = SHADOW_ATLAS_SIZE / SHADOW_RESOLUTION;
static const uint SHADOWS_PER_ATLAS = SHADOWS_PER_ATLAS_ROW * SHADOWS_PER_ATLAS_ROW;
static const float SHADOWS_UV_SCALE = 1.f / SHADOWS_PER_ATLAS_ROW;

enum CubeMapFaceBitmask {
  PosX = 1 << 0,
  NegX = 1 << 1,
  PosY = 1 << 2,
  NegY = 1 << 3,
  PosZ = 1 << 4,
  NegZ = 1 << 5,
};

public struct PointLight {
  public float3 position;
  public float radius;
  public float3 color;
  public uint shadowMapIndex;
  public uint usedFaceMask;
};

public float calculatePointLightOcclusion(float3 worldToLight, float distToLight, PointLight light,
                                          StructuredBuffer<Texture2D<float>.Handle> shadowAtlases) {
  if (light.shadowMapIndex == -1u) {
    return 1.f;
  }

  uint usedFaceMask = light.usedFaceMask;

  uint atlasIndex = light.shadowMapIndex / SHADOWS_PER_ATLAS;
  uint shadowIndex = light.shadowMapIndex % SHADOWS_PER_ATLAS;

  uint faceIndex = 0;
  let dir = normalize(-worldToLight);

  float3 absDir = abs(dir);

  float2 uv = float2(0.f, 0.f);
  float ma = 0.f;
  if (absDir.z >= absDir.x && absDir.z >= absDir.y) {
    faceIndex = dir.z < 0.0 ? 5 : 4;
    ma = 0.5 / absDir.z;
    uv = float2(dir.z < 0.0 ? -dir.x : dir.x, -dir.y);
  } else if (absDir.y >= absDir.x) {
    faceIndex = dir.y < 0.0 ? 3 : 2;
    ma = 0.5 / absDir.y;
    uv = float2(dir.x, dir.y < 0.0 ? -dir.z : dir.z);
  } else {
    faceIndex = dir.x < 0.0 ? 1 : 0;
    ma = 0.5 / absDir.x;
    uv = float2(dir.x < 0.0 ? dir.z : -dir.z, -dir.y);
  }

  uint adjustedFaceIndex = faceIndex;
  for (uint i = 0; i < faceIndex; ++i) {
    if ((usedFaceMask & (1 << i)) == 0) {
      --adjustedFaceIndex;
    }
  }

  shadowIndex += adjustedFaceIndex;

  uint row = shadowIndex / SHADOWS_PER_ATLAS_ROW;
  uint col = shadowIndex % SHADOWS_PER_ATLAS_ROW;

  float2 startUv = float2(col * SHADOWS_UV_SCALE, row * SHADOWS_UV_SCALE);
  uv = uv * ma + 0.5;

  uv = startUv + uv * SHADOWS_UV_SCALE;

  Texture2D<float> shadowMap = shadowAtlases[atlasIndex];

  let shadowMapSample = shadowMap.Sample(kt::samplers::nearestClamp, uv);

  float closestDepth = shadowMapSample * light.radius;
  float currentDepth = distToLight;

  static const float BIAS = 0.05;
  let shadow = currentDepth - BIAS > closestDepth ? 0.0 : 1.0;

  return shadow;
}

public float distributionGGX(float NdotH, float roughness) {
  float a = roughness * roughness;
  float a2 = a * a;
  float NdotH2 = NdotH * NdotH;

  float num = a2;
  float denom = (NdotH2 * (a2 - 1.0) + 1.0);
  denom = PI * denom * denom;

  return num / denom;
}

public float distributionGGX(float3 N, float3 H, float roughness) { return distributionGGX(max(dot(N, H), 0.0), roughness); }

public float3 fresnelSchlick(float cosTheta, float3 F0) { return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0); }

public float3 fresnelSchlickRoughness(float cosTheta, float3 F0, float roughness) {
  return F0 + (max(float3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

public float geometrySchlickGGX(float NdotV, float roughness) {
  float r = (roughness + 1.0);
  float k = (r * r) / 8.0;

  float num = NdotV;
  float denom = NdotV * (1.0 - k) + k;

  return num / denom;
}

public float geometrySmith(float3 N, float3 V, float3 L, float roughness) {
  float NdotV = max(dot(N, V), 0.0);
  float NdotL = max(dot(N, L), 0.0);
  float ggx2 = geometrySchlickGGX(NdotV, roughness);
  float ggx1 = geometrySchlickGGX(NdotL, roughness);

  return ggx1 * ggx2;
}

public float geometrySchlickGGXIbl(float NdotV, float roughness) {
  float k = (roughness * roughness) / 2.0;

  float num = NdotV;
  float denom = NdotV * (1.0 - k) + k;

  return num / denom;
}

public float geometrySmithIbl(float3 N, float3 V, float3 L, float roughness) {
  float NdotV = max(dot(N, V), 0.0);
  float NdotL = max(dot(N, L), 0.0);
  float ggx2 = geometrySchlickGGXIbl(NdotV, roughness);
  float ggx1 = geometrySchlickGGXIbl(NdotL, roughness);

  return ggx1 * ggx2;
}

public float3 importanceSampleGGX(float2 Xi, float3 N, float roughness) {
  float a = roughness * roughness;

  float phi = 2.0 * PI * Xi.x;
  float cosTheta = sqrt((1.0 - Xi.y) / (1.0 + (a * a - 1.0) * Xi.y));
  float sinTheta = sqrt(1.0 - cosTheta * cosTheta);

  // from spherical coordinates to cartesian coordinates
  float3 H;
  H.x = cos(phi) * sinTheta;
  H.y = sin(phi) * sinTheta;
  H.z = cosTheta;

  // from tangent-space vector to world-space sample vector
  float3 up = abs(N.z) < 0.999 ? float3(0.0, 0.0, 1.0) : float3(1.0, 0.0, 0.0);
  float3 tangentX = normalize(cross(up, N));
  float3 tangentY = cross(N, tangentX);

  return normalize(tangentX * H.x + tangentY * H.y + N * H.z);
}

public float3 computeIbl(float3 albedo, float3 normal, float metallic, float roughness, float3 viewDir, kt::Camera camera,
                         Texture2D<float2> integratedBrdf) {
  float3 F0 = float3(0.04);
  F0 = lerp(F0, albedo, metallic);

  let F = kt::fresnelSchlickRoughness(max(dot(normal, viewDir), 0.0), F0, roughness);

  float3 kS = F;
  float3 kD = float3(1.0) - kS;
  kD *= 1.0 - metallic;

  float3 irradiance = camera.envMapIrradiance.Sample(kt::samplers::linearClamp, normal).rgb;
  float3 diffuse = irradiance * albedo;

  float3 reflectDir = reflect(-viewDir, normal);

  static const float MAX_REFLECTION_LOD = 4.0;
  float3 prefilteredColor =
      camera.envMapPreFilter.SampleLevel(kt::samplers::linearMipmapClamp, reflectDir, roughness * MAX_REFLECTION_LOD).rgb;
  float2 brdf = integratedBrdf.Sample(kt::samplers::linearClamp, float2(max(dot(normal, viewDir), 0.0), roughness)).rg;

  float3 specular = prefilteredColor * (F * brdf.x + brdf.y);

  float3 ambient = (kD * diffuse + specular);
  return ambient;
}
}
