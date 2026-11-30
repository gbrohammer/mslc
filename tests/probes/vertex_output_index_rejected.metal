// EXPECT: error which is only valid on a fragment output's [[color(0)]]
#include <metal_stdlib>
using namespace metal;
struct V { float4 p [[position]]; float4 c [[user(locn0)]] [[index(1)]]; };
vertex V v() { V o; o.p = 0.0f; o.c = 1.0f; return o; }
