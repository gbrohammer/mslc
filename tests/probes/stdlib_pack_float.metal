// EXPECT: valid
// DISASM-MATCH: RoundEven
// DISASM-MATCH: NClamp
// pack_float_to_{s,u}norm{4x8,2x16}: clamped, scaled and rounded to nearest even as Metal defines (GLSL.std.450's
// Pack* leave the tie open, so mslc spells it out). A lavapipe read-back with exact ties checked the words.
#include <metal_stdlib>
using namespace metal;
kernel void k(device uint* out [[buffer(0)]], device const float4* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	float4 v = in[i];
	out[i] = pack_float_to_snorm4x8(v) ^ pack_float_to_unorm4x8(v) ^ pack_float_to_snorm2x16(v.xy)
		^ metal::pack_float_to_unorm2x16(v.zw);
}
