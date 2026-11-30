// EXPECT: error make_unsigned_t<float> is not lowered
#include <metal_stdlib>
using namespace metal;
kernel void k(device float* out [[buffer(0)]]) { using U = make_unsigned_t<float>; out[0] = U(1); }
