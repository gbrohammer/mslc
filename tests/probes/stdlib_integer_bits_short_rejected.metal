// EXPECT: error 32-bit integers are lowered
#include <metal_stdlib>
using namespace metal;
kernel void k(device ushort* out [[buffer(0)]]) { out[0] = popcount(out[1]); }
