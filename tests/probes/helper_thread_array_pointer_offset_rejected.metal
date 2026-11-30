// EXPECT: error which mslc lowers only when every call gives it &a
// p[1] on a pointer to an array is the next array, which no reference names.
#include <metal_stdlib>
using namespace metal;
float g(thread array<float, 2>* p) { return p[1][0]; }
kernel void k(device float* out [[buffer(0)]]) { thread array<float, 2> a = {1.0f, 2.0f}; out[0] = g(&a); }
