// EXPECT: error dual-source blending needs both
#include <metal_stdlib>
using namespace metal;
struct Out { float4 b [[color(0)]] [[index(1)]]; };
fragment Out f() { Out o; o.b = 1.0f; return o; }
