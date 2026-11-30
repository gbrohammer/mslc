// EXPECT: error "x" is assigned while "v" of the struct "Vars" holds it
// The local stands for the names it was built from; a member read after one of them changes would see the
// new value, so the change is refused.
#include <metal_stdlib>
using namespace metal;
struct Vars { thread float* p; };
void put(Vars v) { (*v.p) = 2.0f; }
kernel void k(device float* out [[buffer(0)]])
{
	float a = 0.0f;
	float b = 0.0f;
	thread float* x = &a;
	Vars const v = Vars{.p=x};
	x = &b;
	put(v);
	out[0] = a + b;
}
