// EXPECT: error reuses [[color(0)]] [[index(1)]]
#include <metal_stdlib>
using namespace metal;
struct Out { float4 a [[color(0)]]; float4 b [[color(0)]] [[index(1)]]; float4 c [[color(0)]] [[index(1)]]; };
fragment Out f() { Out o; o.a = 0.0f; o.b = 1.0f; o.c = 2.0f; return o; }
