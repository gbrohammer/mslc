// EXPECT: valid
// Tint's module-scope private array (Dawn's fullscreen triangle): a struct member "thread array<float2, 3>*"
// built from &local in the entry point and read as (*v.p)[i] in a helper; a helper's own thread pointer to an
// array given &a, written through. Both become references to the caller's array. A lavapipe read-back checked
// the three positions and the writes; a mutant passing the array by value fails.
#include <metal_stdlib>
using namespace metal;
struct Vars { thread array<float2, 3>* p; thread float* s; };
float4 at(uint i, Vars v) { (*v.s) = (*v.s) + 1.0f; return float4((*v.p)[i], 1.0f, 1.0f); }
void put(thread array<float2, 3>* p, uint i) { (*p)[i] = float2(0.5f); }
struct Out { float4 pos [[position]]; };
vertex Out f(uint vid [[vertex_id]]) {
	thread array<float2, 3> a = array<float2, 3>{float2(-1.0f), float2(-1.0f, 3.0f), float2(3.0f, -1.0f)};
	thread float s = 0.0f;
	Vars const v = Vars{.p=(&a), .s=(&s)};
	put(&a, 2u);
	Out o;
	o.pos = at(vid, v) * s;
	return o;
}
