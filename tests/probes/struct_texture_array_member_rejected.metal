// EXPECT: error is an array of textures or samplers, which is not lowered
#include <metal_stdlib>
using namespace metal;
struct S { texture2d<float, access::sample> t[2]; };
fragment float4 f(texture2d<float, access::sample> t [[texture(0)]]) { return float4(1.0f); }
