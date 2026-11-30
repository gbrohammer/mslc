// EXPECT: valid
// DISASM-MATCH: OpExtInst %v4float %[0-9]+ UnpackSnorm4x8
// DISASM-MATCH: OpExtInst %v4float %[0-9]+ UnpackUnorm4x8
// DISASM-MATCH: OpExtInst %v2float %[0-9]+ UnpackSnorm2x16
// DISASM-MATCH: OpExtInst %v2float %[0-9]+ UnpackUnorm2x16
// unpack_{s,u}norm{4x8,2x16}_to_float, as ANGLE reads its flipXY uniform: GLSL.std.450 defines them alike.
#include <metal_stdlib>
using namespace metal;
kernel void k(device float4* out [[buffer(0)]], device const uint* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	out[i] = metal::unpack_snorm4x8_to_float(in[i]) + unpack_unorm4x8_to_float(in[i])
		+ float4(unpack_snorm2x16_to_float(in[i]), unpack_unorm2x16_to_float(in[i]));
}
