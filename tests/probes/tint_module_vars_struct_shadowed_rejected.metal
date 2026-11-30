// EXPECT: error "a" is declared again while "v" of the struct "Vars" holds it
// &a would name the inner a where a member of v is read inside the block, so the shadowing is refused.
#include <metal_stdlib>
using namespace metal;
struct Vars { thread float* p; };
void put(Vars v) { (*v.p) = 2.0f; }
kernel void k(device float* out [[buffer(0)]])
{
	float a = 0.0f;
	Vars const v = Vars{.p=(&a)};
	{
		float a = 1.0f;
		put(v);
		out[1] = a;
	}
	out[0] = a;
}
