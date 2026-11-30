// EXPECT: valid
// DISASM-MATCH: OpIsNan %v2bool
// DISASM-MATCH: OpIsInf %bool
// DISASM-MATCH: Ldexp
// DISASM-MATCH: FrexpStruct
// DISASM-MATCH: ModfStruct
// isnan, isinf, ldexp, and frexp and modf with their thread reference out argument (Tint writes
// modf(x, v.whole) into a struct member). A lavapipe read-back checked the values.
#include <metal_stdlib>
using namespace metal;
struct R { float fract; float whole; };
kernel void k(device float* out [[buffer(0)]], device const float2* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	float2 v = in[i];
	int2 e = 0;
	float2 m = frexp(v, e);
	R r = {};
	r.fract = modf(v.x, r.whole);
	out[i] = float(any(isnan(v))) + float(isinf(v.y)) + ldexp(v.x, e.y) + m.y + r.fract + r.whole + length_squared(v);
}
