// EXPECT: error determinant takes a square matrix
#include <metal_stdlib>
using namespace metal;
kernel void k(device float* out [[buffer(0)]]) { out[0] = determinant(float2x3(1.0f)); }
