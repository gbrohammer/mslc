// EXPECT: error a dual-source blending input is 0 or 1
#include <metal_stdlib>
using namespace metal;
struct Out { float4 a [[color(0)]] [[index(0)]]; float4 b [[color(0)]] [[index(2)]]; };
fragment Out f() { Out o; o.a = 0.0f; o.b = 1.0f; return o; }
