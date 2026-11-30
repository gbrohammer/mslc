// EXPECT: valid
// DISASM-NOT: OpCopyMemory
// A helper "thread T *p" that every call gives &x (or its own such parameter, passed on) takes x by
// reference: *p, p[0] and p->m are x, so a write through p reaches the caller's x. Tint writes its
// out-parameters and its struct results this way. A lavapipe read-back checked the written values.
#include <metal_stdlib>
using namespace metal;
struct R { float4 a; float b; };
void set(thread float *p) { *p = 3.0; }
void bump(thread uint* const p) { p[0] = p[0] + 1u; }
void bumpTwice(thread uint* const p) { bump(p); bump(p); }
void fill(thread R* const r, float v) { r->b = v; (*r).a = float4(v); }
kernel void helper_thread_pointer_address_of_local(device float *out [[buffer(0)]])
{
	float x = 1.0;
	set(&x);
	uint n = 5u;
	bumpTwice(&n);
	R r = {};
	fill((&r), 2.0);
	out[0] = x + float(n) + r.b + r.a.w;
}
