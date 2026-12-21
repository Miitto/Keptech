import keptech;

struct Object {
  float4x4 modelMatrix;
  float4x4 prevModelMatrix;
  uint meshIndex;
  uint materialIndex;
};

struct Buffers {
  StructuredBuffer<float4x4> shadowMatrices;
  StructuredBuffer<Object> objects;
}

Buffers buffers;
ParameterBlock<kt::EngineBuffers> engineBuffers;

uniform float3 lightPosition;
uniform float radius;
uniform uint shadowIndex;

struct v2f {
  float4 position : SV_POSITION;
  float3 worldPosition : WORLD_POSITION;
}

[shader("vertex")]
[topology(kt::PrimitiveTopology::TriangleList)]
[cull(kt::CullMode::Back)]
v2f vert(float3 position: POSITION, uint baseInstance: SV_StartInstanceLocation) {
  v2f output;

  Object obj = buffers.objects[baseInstance];

  let worldPosition = mul(float4(position, 1.0), obj.modelMatrix);

  let mat = buffers.shadowMatrices[shadowIndex];

  output.position = mul(worldPosition, mat);

  output.worldPosition = worldPosition.xyz;
  return output;
}

[shader("pixel")]
float frag(v2f input) : SV_Depth {
  float dist = distance(input.worldPosition, lightPosition);
  return dist / radius;
}
