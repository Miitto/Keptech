import keptech;

struct VertexOutput {
  float4 position : SV_Position;
  float3 normal : NORMAL0;
  float uvX : TEXCOORD0;
  float3 tangent : TANGENT0;
  float uvY : TEXCOORD1;
  float3 bitangent : BITANGENT0;
  float xVel : VELOCITYX;
  float3 worldPosition : POSITION;
  float yVel : VELOCITYY;
  nointerpolation uint materialIndex : MATERIAL_INDEX;
};

struct Object {
  float4x4 modelMatrix;
  float4x4 prevModelMatrix;
  uint meshIndex;
  uint materialIndex;
};

struct Buffers {
  ConstantBuffer<kt::Camera> camera;
  StructuredBuffer<Object> objects;
}

ParameterBlock<Buffers> buffers;
ParameterBlock<kt::EngineBuffers> engineBuffers;

float2 calcScreenSpaceVelocity(float3 worldPos, float3 prevWorldPos) {
    // Need to calculate unjittered clip space position for current frame, and unjittered clip space position for previous frame, then take the difference.

    float4x4 unjitteredProjection = buffers.camera.projection;
    unjitteredProjection[2][0] -= buffers.camera.jitterOffset.x;
    unjitteredProjection[2][1] -= buffers.camera.jitterOffset.y;

    float4 currentPos = mul(unjitteredProjection, mul(buffers.camera.view, float4(worldPos, 1.0)));
    float4 prevPos = mul(unjitteredProjection, mul(buffers.camera.view, float4(prevWorldPos, 1.0)));
    float2 currentNDC = currentPos.xy / currentPos.w;
    float2 currentClip = currentNDC * 0.5 + 0.5; // Convert from NDC to screen space

    float2 prevNDC = prevPos.xy / prevPos.w;
    float2 prevClip = prevNDC * 0.5 + 0.5; // Convert from NDC to screen space

    return currentClip - prevClip;
}




[shader("vertex")]
[topology(kt::PrimitiveTopology::TriangleList)]
[cull(kt::CullMode::Back)]
VertexOutput vert(float3 position: POSITION, [vertexBuffer(1)] kt::VertexAttribs v, uint baseInstance: SV_StartInstanceLocation) {
  VertexOutput output;

  Object obj = buffers.objects[baseInstance];

  let worldPosition = mul(float4(position, 1.0), obj.modelMatrix);

  output.worldPosition = worldPosition.xyz;
  float2 velocity = calcScreenSpaceVelocity(worldPosition.xyz, mul(float4(position, 1.0), obj.prevModelMatrix).xyz);
  output.position = buffers.camera.worldToClip(worldPosition);
  output.uvX = v.uv.x;
  output.uvY = v.uv.y;

  float3x3 modelRotMatrix = (float3x3)obj.modelMatrix;

  output.normal = normalize(mul(v.normal, modelRotMatrix));
  output.tangent = normalize(mul(v.tangent.xyz, modelRotMatrix));
  output.bitangent = normalize(cross(output.normal, output.tangent) * v.tangent.w);
  output.xVel = velocity.x;
  output.yVel = velocity.y;
  output.materialIndex = obj.materialIndex;

  return output;
}

[shader("pixel")]
kt::DeferredOutput frag(VertexOutput input) {
  kt::DeferredOutput output;

  float3 normalSample = float3(0.f, 0.f, 1.f);
  kt::Material mat = engineBuffers.materials[input.materialIndex];

  float2 uv = float2(input.uvX, input.uvY);

  output.albedo = half4(mat.albedoFactor);
  output.material = half4(half(mat.metFactor), half(mat.roughFactor), 0.h, 1.h);
  output.emissive = mat.emissiveFactor;

  if (kt::valid(mat.albedo)) {
    output.albedo *= half4(mat.albedo.Sample(kt::samplers::linearRepeat, uv));
  }

  if (mat.flags & kt::MaterialFlags::Mask && output.albedo.a < mat.alphaCutoff) {
    discard;
  }

  if (kt::valid(mat.bump)) {
    normalSample = mat.bump.Sample(kt::samplers::linearRepeat, uv).xyz * 2.0 - 1.0;
  }

  if (kt::valid(mat.emissive)) {
    output.emissive *= mat.emissive.Sample(kt::samplers::linearRepeat, uv).rgb;
  }

  if (kt::valid(mat.metRough)) {
    float2 metallicRoughnessSample = mat.metRough.Sample(kt::samplers::linearRepeat, uv).bg;
    output.material.r *= half(metallicRoughnessSample.r);
    output.material.g *= half(metallicRoughnessSample.g);
  }

  if (kt::valid(mat.ao)) {
    output.material.a *= half(mat.ao.Sample(kt::samplers::linearRepeat, uv));
  }

  float3x3 TBN = float3x3(normalize(input.tangent), normalize(input.bitangent), normalize(input.normal));
  float3 worldNormal = normalize(mul(normalSample, TBN));

  output.normal.xyz = kt::Normal(worldNormal).pack();

  uint flags = 0;

  output.albedo.a = half(kt::packMaterialFlags(flags));
  output.motion = float4(input.xVel, input.yVel, 0.f, 0.f);  //This is a stub. Actual output is difference in screenspace of object between this and last frame.
  return output;
}
