// EXPECT: valid
// DISASM-MATCH: OpBitCount %v2uint
// DISASM-MATCH: OpBitReverse %uint
// DISASM-MATCH: OpBitFieldSExtract %int
// DISASM-MATCH: OpBitFieldUExtract %uint
// DISASM-MATCH: OpBitFieldInsert %uint
// DISASM-MATCH: FindUMsb
// DISASM-MATCH: FindILsb
// clz, ctz (32 for 0, as Metal counts), popcount, reverse_bits, extract_bits (sign extended for int) and
// insert_bits, which Tint emits for WGSL's bit builtins; 32-bit integers. A lavapipe read-back checked values,
// with a mutant that drops the zero case failing.
#include <metal_stdlib>
using namespace metal;
kernel void k(device uint* out [[buffer(0)]], device const uint2* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	uint2 v = in[i];
	int s = as_type<int>(v.x);
	out[i] = clz(v.x) + ctz(v.y) + popcount(v).x + reverse_bits(v.y) + as_type<uint>(extract_bits(s, 4u, 8u))
		+ extract_bits(v.x, 2u, 3u) + insert_bits(v.x, v.y, 8u, 4u) + as_type<uint>(clz(s));
}
