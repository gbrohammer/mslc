// EXPECT: valid
// DISASM-MATCH: OpBitcast %uint
// DISASM-MATCH: OpBitcast %float
// DISASM-MATCH: OpBitcast %v2ushort
// as_type<T>(x) is x's bits as a T (MSL 6.13.2), also between vectors of different component counts of the
// same size. bgfx's translated shaders (FidelityFX, APrxLoRcpF1) do the float bit tricks below.
#include <metal_stdlib>
using namespace metal;
float APrxLoRcpF1(thread const float& a)
{
    return as_type<float>(2129690299u - as_type<uint>(a));
}
kernel void as_type_reinterprets_bits(device float* out [[buffer(0)]], device uint* bits [[buffer(1)]])
{
    float x = out[1];
    out[0] = APrxLoRcpF1(x);
    ushort2 halves = metal::as_type<ushort2>(bits[0]);
    bits[1] = uint(halves.x) + uint(halves.y);
    out[2] = as_type<float4>(uint4(bits[2])).w;
}
