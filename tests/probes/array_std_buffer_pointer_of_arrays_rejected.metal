// EXPECT: error points at an array of arrays, which is not lowered
#include <metal_stdlib>
using namespace metal;
kernel void k(device array<array<float, 2>, 3>* b [[buffer(0)]], uint i [[thread_position_in_grid]])
{
    (*b)[i][0] = 1.0f;
}
