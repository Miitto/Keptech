module keptech;

__include kt.attribs;
__include kt.buffers;
__include kt.camera;
__include kt.formats;
__include kt.frustum;
__include kt.lighting;
__include kt.material;
__include kt.maths;
__include kt.mesh;
__include kt.packing;
__include kt.samplers;
__include kt.sphere;
__include kt.struct;
__include kt.vertex;

public namespace kt {

public struct DeferredOutput {
  /// The sRGB color of the surface, with material flags in the alpha channel.
  public half4 albedo : SV_Target0;
  /// The world space normals of the surface, octahedral encoded. Alpha currently empty.
  public half4 normal : SV_Target1;
  /// The material properties with occlusion in the alpha channel. R = metallic, G = roughness, B = unused, A = occlusion.
  public half4 material : SV_Target2;
  /// The emissive color of the surface. Will be re-used for light accumulation.
  public float3 emissive : SV_Target3;
  /// Motion vectors for TAA
  public float4 motion : SV_Target4;

};

public bool valid<T>(DescriptorHandle<T> handle)
    where T : IOpaqueDescriptor {
  __target_switch {
  case hlsl:
  case spirv: {
    uint2 handleValue = reinterpret<uint2>(handle);
    return handleValue.x != -1 && (T::kind != DescriptorKind::CombinedTextureSampler || handleValue.y != -1);
  }
  default: {
    static_assert(false, "DescriptorHandle is only supported on SPIR-V targets.");
    return false;
  }
  }
}

public struct PosUv {
  public float4 position : SV_Position;
  public float2 uv : TEXCOORD0;
};

public PosUv fullscreenTri(uint vid) {
  float2 coord = float2((vid << 1) & 2, vid & 2);
  PosUv output = { float4(float2(-1.0, 1.0) + coord * float2(2.0, -2.0), 0.0, 1.0), coord };
  return output;
}
}

public export T getDescriptorFromHandle<T>(DescriptorHandle<T> handle)
    where T : IOpaqueDescriptor { return defaultGetDescriptorFromHandle(handle, BindlessDescriptorOptions::None); }
