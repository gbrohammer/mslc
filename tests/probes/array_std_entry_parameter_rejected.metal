// EXPECT: error lowers such a pointer where it is indexed as (*p)[i] or p[0][i]
// A device pointer to array<T, N> is a pointer to its elements, so (*b)[k] is b[k]; b[i][k] with another
// first index (the i-th array of a buffer of arrays) is not lowered.
#include <metal_stdlib>
using namespace metal;
kernel void k(device array<float, 4>* b [[buffer(0)]], uint i [[thread_position_in_grid]])
{
    b[i][0] = 1.0f;
}
