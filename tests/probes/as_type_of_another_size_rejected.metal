// EXPECT: error as_type needs a type of the same size
// Apple: as_type of a 4-byte uint to an 8-byte uint2 is an error (the sizes must match).
#include <metal_stdlib>
using namespace metal;
kernel void as_type_of_another_size_rejected(device uint2* out [[buffer(0)]])
{
    out[0] = as_type<uint2>(1u);
}
