// EXPECT: valid
// DISASM-MATCH: OpExtInst %float %[0-9]+ Determinant
// DISASM-MATCH: OpTranspose %mat3v2float
// determinant of a float2x2, float3x3, float4x4 or a half matrix (computed in float) and transpose, as
// Skia's PerEdgeAAQuad (sign(determinant(float2x2(...)))) and ANGLE emit. A lavapipe read-back checked values.
#include <metal_stdlib>
using namespace metal;
kernel void k(device float* out [[buffer(0)]], device const float4* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	float4 v = in[i];
	float2x3 r = float2x3(v.xyz, v.yzw);
	float3x2 t = transpose(r);
	out[i] = sign(determinant(float2x2(v.xy, v.zw))) + determinant(float3x3(v.xyz, v.yzw, v.zwx))
		+ determinant(float4x4(v, v.yzwx, v.zwxy, v.wxyz + 1.0f)) + float(determinant(half2x2(half4(v).xy, half4(v).zw)))
		+ t[2][1];
}
