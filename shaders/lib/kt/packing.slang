implementing keptech;

public namespace kt {

public float packMaterialFlags(uint flags) { return half(flags) * (1.h / 255.h); }

public uint unpackMaterialFlags(float packed) { return uint((packed * 255.h) + .5h); }

// From
// [Unity](https://github.com/Unity-Technologies/Graphics/blob/master/Packages/com.unity.render-pipelines.core/ShaderLibrary/Packing.hlsl)

public uint3 packFloat2To888UInt(float2 value) {
  uint2 i = (uint2)(value * 4095.5);
  uint2 hi = i >> 8;
  uint2 lo = i & 255;

  uint3 cb = uint3(lo.x, lo.y, hi.x | (hi.y << 4));
  return cb;
}

public float3 packFloat2To888(float2 value) { return packFloat2To888UInt(value) / 255.0; }

public float2 unpack888UIntToFloat2(uint3 value) {
  uint hi = value.z >> 4;
  uint lo = value.z & 15;
  uint2 cb = value.xy | uint2(lo << 8, hi << 8);
  return float2(cb) / 4095.0;
}

public float2 unpack888ToFloat2(float3 value) { return unpack888UIntToFloat2((uint3)(value * 255.5)); }
}
