// EXPECT: error get_num_samples is available in a fragment function only
#include <metal_stdlib>
using namespace metal;
struct Out { float4 p [[position]]; };
vertex Out v() { Out o; o.p = float4(float(get_num_samples())); return o; }
