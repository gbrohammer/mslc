// EXPECT: error all takes a bool vector
// all() is lowered for bool2, bool3 and bool4 only; a scalar bool is refused rather than guessed.
#include <metal_stdlib>
using namespace metal;
kernel void k(device float* out [[buffer(0)]], uint i [[thread_position_in_grid]])
{
	out[i] = all(i > 2u) ? 1.0f : 0.0f;
}
