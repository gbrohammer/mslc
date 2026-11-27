// EXPECT: error has an attribute "texture", which its type float does not suit
// Apple: type 'float' is not valid for attribute 'texture', also on a helper's parameter.
#include <metal_stdlib>
using namespace metal;
float f(float x [[texture(0)]]) { return x; }
kernel void k(device float* out [[buffer(0)]]) { out[0] = f(1.0f); }
