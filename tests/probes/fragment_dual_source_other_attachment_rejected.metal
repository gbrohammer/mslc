// EXPECT: error which is only valid beside [[color(0)]]
#include <metal_stdlib>
using namespace metal;
struct Out { float4 a [[color(0)]]; float4 b [[color(1)]] [[index(1)]]; };
fragment Out f() { Out o; o.a = 0.0f; o.b = 1.0f; return o; }
