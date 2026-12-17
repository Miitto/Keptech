implementing keptech;

namespace kt {

public struct NormalTextureHandle {
  Texture2D<half4>.Handle normalTex;

  float3 Sample(SamplerState sampler, float2 uv) {
    kt::Normal packed = kt::Normal::unpack(normalTex.Sample(sampler, uv).xyz);
    return safeNormalize(packed.getVector());
  }
}

public struct NormalTexture {
  public typedef NormalTextureHandle Handle;

  Texture2D<half4> normalTex;

  public float3 Sample(SamplerState sampler, float2 uv) {
    kt::Normal packed = kt::Normal::unpack(normalTex.Sample(sampler, uv).xyz);
    let normal = packed.getVector();
    return safeNormalize(normal);
  }
}

namespace samplers {
public property SamplerState linearClamp {
  get { return SamplerState.Handle(uint2(0, 0)); }
}

public property SamplerState linearRepeat {
  get { return SamplerState.Handle(uint2(1, 0)); }
}

public property SamplerState linearMirror {
  get { return SamplerState.Handle(uint2(2, 0)); }
}

public property SamplerState linearMipmapClamp {
  get { return SamplerState.Handle(uint2(3, 0)); }
}

public property SamplerState linearMipmapRepeat {
  get { return SamplerState.Handle(uint2(4, 0)); }
}

public property SamplerState linearMipmapMirror {
  get { return SamplerState.Handle(uint2(5, 0)); }
}

public property SamplerState nearestClamp {
  get { return SamplerState.Handle(uint2(6, 0)); }
}

public property SamplerState nearestRepeat {
  get { return SamplerState.Handle(uint2(7, 0)); }
}

public property SamplerState nearestMirror {
  get { return SamplerState.Handle(uint2(8, 0)); }
}
}
}
