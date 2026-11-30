// EXPECT: error a vector's component, which a reference cannot bind
#include <metal_stdlib>
using namespace metal;
kernel void k(device float* out [[buffer(0)]]) { float2 w = 0.0f; out[0] = modf(1.5f, w.x) + w.y; }
