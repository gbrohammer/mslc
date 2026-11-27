// EXPECT: error a conditional output of another kind is not lowered yet
// [[function_constant(b)]] on a colour output: SPIR-V has no output that exists only under a condition,
// and mslc lowers the condition for [[sample_mask]] alone.
#include <metal_stdlib>
using namespace metal;
constant bool has_second [[function_constant(0)]];
struct out_t
{
    float4 first [[color(0)]];
    float4 second [[color(1), function_constant(has_second)]];
};
fragment out_t function_constant_conditional_color_rejected(float4 position [[position]])
{
    out_t out = {};
    return out;
}
