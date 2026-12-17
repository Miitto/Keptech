implementing keptech;

namespace kt {
public struct PointLight {
  public float3 position;
  public float radius;
  public float3 color;
  public float intensity;
};

public float calculatePointLightOcclusion(float3 worldToLight, float distToLight, PointLight light) {
  return 1.f;
  // TODO: Shadow mapping
  // if (!valid(light.shadowMap)) {
  //   return 1.f;
  // }
  // let shadowMapSample = light.shadowMap.Sample(worldToLight).r;

  // float closestDepth = shadowMapSample * light.radius;
  // float currentDepth = distToLight;

  // float bias = 0.05;
  // var shadow = currentDepth - bias > closestDepth ? 0.0 : 1.0;

  // return shadow;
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
