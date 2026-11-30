// EXPECT: valid
// DISASM-CAPTURE: OpDecorate (%[0-9]+) Index 1
// DISASM-MATCH-CAPTURED: OpDecorate $1 Location 0
// DISASM-MATCH: OpDecorate %[0-9]+ Index 0
// [[color(0)]] [[index(0)]] and [[color(0)]] [[index(1)]], as Tint writes WGSL's @blend_src: two outputs at
// Location 0 with Index 0 and 1, the second being what the SRC1_* blend factors read. A lavapipe draw blending
// src * ONE + dst * SRC1 checked the result; without the Index decorations it fails.
#include <metal_stdlib>
using namespace metal;
struct Out {
	float4 c0 [[color(0)]] [[index(0)]];
	float4 c1 [[color(0)]] [[index(1)]];
};
fragment Out f(float4 p [[position]]) { Out o; o.c0 = p; o.c1 = p.yxwz; return o; }
