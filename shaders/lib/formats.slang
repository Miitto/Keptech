implementing keptech;

namespace kt {
public uint3 Float3ToUF16(float3 c) {
  // Clamp to max finite half-float (65504.0) and prevent NaNs
  c = clamp(c, 0.0, 65504.0);
  // f32tof16 returns IEEE FP16 (1 sign, 5 exp, 10 mantissa).
  // BC6H UF16 shifts left by 1 to use 5 exp + 11 mantissa bits.
  return f32tof16(c) << 1;
}

public uint4 EncodeBC6H_Mode11_UF16(float3 texels[16]) {
  // 1. Find min/max bounding endpoints across the 4x4 tile
  float3 minCol = texels[0];
  float3 maxCol = texels[0];
  [unroll]
  for (uint i = 1; i < 16; ++i) {
    minCol = min(minCol, texels[i]);
    maxCol = max(maxCol, texels[i]);
  }

  // 2. Quantize UF16 endpoints (16-bit) down to 10-bit precision
  uint3 e0 = Float3ToUF16(minCol) >> 6;
  uint3 e1 = Float3ToUF16(maxCol) >> 6;

  // 3. Project texels onto the line segment (maxCol - minCol) to get 4-bit indices [0..15]
  float3 dir = maxCol - minCol;
  float lenSq = dot(dir, dir);
  float invLenSq = (lenSq > 1e-12) ? (15.0 / lenSq) : 0.0;

  uint indices[16];
  [unroll]
  for (uint j = 0; j < 16; ++j) {
    float t = dot(texels[j] - minCol, dir) * invLenSq;
    indices[j] = (uint)round(clamp(t, 0.0, 15.0));
  }

  // 4. Anchor bit fixup: texel 0's index MUST have MSB == 0 (i.e., index <= 7).
  // If index[0] >= 8, swap endpoints and invert all 4-bit indices (15 - idx).
  if (indices[0] > 7) {
    uint3 tmp = e0;
    e0 = e1;
    e1 = tmp;

    [unroll]
    for (uint k = 0; k < 16; ++k) {
      indices[k] = 15 - indices[k];
    }
  }

  // 5. Bit-pack into 128-bit uint4
  uint4 block = uint4(0, 0, 0, 0);

  // Mode 11 header (0x03) + Endpoint 0 + Endpoint 1
  block.x = 0x03;
  block.x |= (e0.r & 0x3FF) << 5;
  block.x |= (e0.g & 0x3FF) << 15;
  block.x |= (e0.b & 0x07F) << 25;

  block.y |= (e0.b >> 7) & 0x007;
  block.y |= (e1.r & 0x3FF) << 3;
  block.y |= (e1.g & 0x3FF) << 13;
  block.y |= (e1.b & 0x1FF) << 23;

  block.z |= (e1.b >> 9) & 0x001;

  // Pack index 0 (only lower 3 bits stored; bit 3 is known to be 0)
  block.z |= (indices[0] & 0x7) << 1;

  // Pack indices 1..7 into remaining 28 bits of block.z
  [unroll]
  for (uint m = 1; m < 8; ++m) {
    block.z |= (indices[m] & 0xF) << (m * 4);
  }

  // Pack indices 8..15 into all 32 bits of block.w
  [unroll]
  for (uint n = 0; n < 8; ++n) {
    block.w |= (indices[n + 8] & 0xF) << (n * 4);
  }

  return block;
}

public uint4 encodeBch6UF16(Texture2D<float3> src, SamplerState sampler, float2 uv) {
  let tlr = src.Gather(sampler, uv);
  let tlg = src.GatherGreen(sampler, uv);
  let tlb = src.GatherBlue(sampler, uv);

  let trr = src.Gather(sampler, uv, int2(1, 0));
  let trg = src.GatherGreen(sampler, uv, int2(1, 0));
  let trb = src.GatherBlue(sampler, uv, int2(1, 0));

  let blr = src.Gather(sampler, uv, int2(0, 1));
  let blg = src.GatherGreen(sampler, uv, int2(0, 1));
  let blb = src.GatherBlue(sampler, uv, int2(0, 1));

  let brr = src.Gather(sampler, uv, int2(1, 1));
  let brg = src.GatherGreen(sampler, uv, int2(1, 1));
  let brb = src.GatherBlue(sampler, uv, int2(1, 1));

  float3[16] colors = { { tlr.w, tlg.w, tlb.w }, { tlr.z, tlg.z, tlb.z }, { trr.w, trg.w, trb.w }, { trr.z, trg.z, trb.z },
                        { tlr.x, tlg.x, tlb.x }, { tlr.y, tlg.y, tlb.y }, { trr.x, trg.x, trb.x }, { trr.y, trg.y, trb.y },
                        { blr.w, blg.w, blb.w }, { blr.z, blg.z, blb.z }, { brr.w, brg.w, brb.w }, { brr.z, brg.z, brb.z },
                        { blr.x, blg.x, blb.x }, { blr.y, blg.y, blb.y }, { brr.x, brg.x, brb.x }, { brr.y, brg.y, brb.y } };

  uint4 color = kt::EncodeBC6H_Mode11_UF16(colors);

  return color;
}

public uint4 encodeBch6UF16(Texture2DArray<float3> src, SamplerState sampler, float2 uv, uint layer, float2 texelSize) {
  float2 tl = uv;
  float2 tr = uv + float2(texelSize.x, 0.0);
  float2 bl = uv + float2(0.0, texelSize.y);
  float2 br = uv + texelSize;

  let tlr = src.Gather(sampler, float3(uv, layer));
  let tlg = src.GatherGreen(sampler, float3(uv, layer));
  let tlb = src.GatherBlue(sampler, float3(uv, layer));

  let trr = src.Gather(sampler, float3(tr, layer));
  let trg = src.GatherGreen(sampler, float3(tr, layer));
  let trb = src.GatherBlue(sampler, float3(tr, layer));

  let blr = src.Gather(sampler, float3(bl, layer));
  let blg = src.GatherGreen(sampler, float3(bl, layer));
  let blb = src.GatherBlue(sampler, float3(bl, layer));

  let brr = src.Gather(sampler, float3(br, layer));
  let brg = src.GatherGreen(sampler, float3(br, layer));
  let brb = src.GatherBlue(sampler, float3(br, layer));

  float3[16] colors = { { tlr.w, tlg.w, tlb.w }, { tlr.z, tlg.z, tlb.z }, { trr.w, trg.w, trb.w }, { trr.z, trg.z, trb.z },
                        { tlr.x, tlg.x, tlb.x }, { tlr.y, tlg.y, tlb.y }, { trr.x, trg.x, trb.x }, { trr.y, trg.y, trb.y },
                        { blr.w, blg.w, blb.w }, { blr.z, blg.z, blb.z }, { brr.w, brg.w, brb.w }, { brr.z, brg.z, brb.z },
                        { blr.x, blg.x, blb.x }, { blr.y, blg.y, blb.y }, { brr.x, brg.x, brb.x }, { brr.y, brg.y, brb.y } };

  uint4 color = kt::EncodeBC6H_Mode11_UF16(colors);

  return color;
}
}
