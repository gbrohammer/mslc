// EXPECT: valid
// DISASM: OpAll %bool
// DISASM: OpAny %bool
// all(v) and any(v) of a bool vector, as Tint writes all((r.xy <= r.zw)): OpAll and OpAny.
#include <metal_stdlib>
using namespace metal;
kernel void k(device float* out [[buffer(0)]], device const float4* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	float4 r = in[i];
	out[i] = all((r.xy <= r.zw)) ? 1.0f : (any(r.xyz > float3(0.0f)) ? 2.0f : 3.0f);
}
