// EXPECT: valid
// DISASM: NMin
// DISASM: NClamp
// DISASM: Sqrt
// metal::fast and metal::precise declare the math functions too (Apple's metal_math); a call through either,
// qualified or after a using-directive, is the function in metal. bgfx's translated shaders call fast::min
// and fast::clamp.
#include <metal_stdlib>
using namespace metal;
kernel void math_in_fast_and_precise_namespaces(device float* out [[buffer(0)]], device const float* in [[buffer(1)]])
{
    out[0] = fast::min(in[0], 6.0 - in[0]);
    out[1] = fast::clamp(in[1] / 60.0, 0.0, 1.0);
    out[2] = metal::precise::sqrt(in[2]);
}
