// EXPECT: error numeric_limits<float2> is not lowered
#include <metal_stdlib>
using namespace metal;
kernel void k(device float2* out [[buffer(0)]]) { out[0] = numeric_limits<float2>::max(); }
