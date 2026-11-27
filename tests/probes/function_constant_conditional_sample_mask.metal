// EXPECT: valid
// DISASM: BuiltIn SampleMask
// DISASM-CAPTURE: OpDecorate (%[0-9]+) SpecId 131072
// DISASM-MATCH-CAPTURED: OpSelect %uint $1 %[0-9]+ %uint_4294967295
// [[sample_mask, function_constant(b)]]: the field is an output only while b holds (Apple). bgfx's Metal
// shaders declare it so, with b = is_function_constant_defined(bgfx_sampleMask), and zero-initialise the
// output struct, so a mask stored unconditionally would drop every sample when the constant is not given.
// The stored mask is the field's while b holds and every sample otherwise.
#include <metal_stdlib>
using namespace metal;
constant uint bgfx_sampleMask [[function_constant(0)]];
constant bool bgfx_sampleMaskEnabled = is_function_constant_defined(bgfx_sampleMask);
struct out_t
{
    uint bgfx_metal_sampleMask [[sample_mask, function_constant(bgfx_sampleMaskEnabled)]];
    float4 color [[color(0)]];
};
fragment out_t function_constant_conditional_sample_mask(float4 position [[position]])
{
    out_t out = {};
    if (bgfx_sampleMaskEnabled) { out.bgfx_metal_sampleMask = bgfx_sampleMask; }
    out.color = float4(1.0);
    return out;
}
