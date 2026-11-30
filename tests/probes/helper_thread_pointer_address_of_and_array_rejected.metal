// EXPECT: error argument 1 of the call to "f" has to name a local array
// A helper given &x at one call and an array at another keeps its pointer parameter, which takes arrays
// only; the &x call is refused rather than miscompiled.
#include <metal_stdlib>
using namespace metal;
void f(thread float *p) { *p = 3.0; }
kernel void k(device float *out [[buffer(0)]])
{ float x = 1.0; float a[2] = { 0.0, 0.0 }; f(a); f(&x); out[0] = x + a[0]; }
