// EXPECT: valid
// DISASM-MATCH: OpExtInst %v2float %[0-9]+ Sinh
// DISASM-MATCH: OpExtInst %v2float %[0-9]+ Cosh
// DISASM-MATCH: OpExtInst %float %[0-9]+ Tanh
// DISASM-MATCH: OpExtInst %float %[0-9]+ Asinh
// DISASM-MATCH: OpExtInst %float %[0-9]+ Acosh
// DISASM-MATCH: OpExtInst %float %[0-9]+ Atanh
// DISASM-MATCH: OpExtInst %float %[0-9]+ Pow
// DISASM-MATCH: OpExtInst %v3float %[0-9]+ FaceForward
// sinh, cosh, tanh (also precise::), asinh, acosh, atanh, powr and faceforward, which Tint and ANGLE emit,
// are GLSL.std.450's; checked by a lavapipe read-back against the host's math.
#include <metal_stdlib>
using namespace metal;
kernel void k(device float* out [[buffer(0)]], device const float3* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	float3 v = in[i];
	float2 h = sinh(v.xy) + cosh(v.yz);
	out[i] = h.x + h.y + tanh(v.x) + metal::precise::tanh(v.y) + asinh(v.z) + acosh(1.0f + abs(v.x)) + atanh(0.5f)
		+ powr(abs(v.y), 1.5f) + faceforward(v, v.zyx, float3(1.0f)).y;
}
