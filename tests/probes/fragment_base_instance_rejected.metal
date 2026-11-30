// EXPECT: error builtin "base_instance" is not available in a fragment function
#include <metal_stdlib>
using namespace metal;
fragment float4 f(uint bi [[base_instance]]) { return float4(float(bi)); }
