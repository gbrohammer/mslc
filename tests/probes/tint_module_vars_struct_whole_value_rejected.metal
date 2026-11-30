// EXPECT: error which holds a pointer, is used as a whole value
// A struct holding a pointer is lowered where its members are read or it is passed to a helper's
// parameter of it; assigning it whole would need the pointers stored.
#include <metal_stdlib>
using namespace metal;
struct Vars { device float* out; };
kernel void k(device float* out [[buffer(0)]])
{
	Vars const v = Vars{.out=out};
	Vars w;
	w = v;
	(*w.out) = 1.0f;
}
