// EXPECT: valid
// DISASM-NOT: OpTypePointer Function %_ptr_PhysicalStorageBuffer
// Tint's struct of module-scope variables: device and constant buffer pointers and a thread pointer to a
// local of the entry point, built once and passed by value through helpers. A helper's parameter of it is
// one parameter per member, and the local stands for the expressions it was built from, so no pointer is
// stored. A lavapipe read-back of two Dawn shaders of this shape checked every output.
#include <metal_stdlib>
using namespace metal;
struct In4 { float4 a; };
struct Items { array<In4, 1> items; };
struct Uniforms { float4 u; uint n; };
struct Vars {
	const device Items* items;
	thread uint* index;
	const device array<uint, 1>* words;
	const constant Uniforms* uniforms;
};
float4 inner(uint k, Vars v) {
	(*v.index) = (*v.words)[k];
	return (*v.items).items[(*v.index)].a * (*v.uniforms).u.x;
}
float4 outer(uint k, Vars v) {
	Vars const w = v;
	return inner(k + 1u, w);
}
kernel void k(device float4* out [[buffer(0)]], const device Items* items [[buffer(1)]],
	const device array<uint, 1>* words [[buffer(2)]], const constant Uniforms* uniforms [[buffer(30)]],
	uint i [[thread_position_in_grid]])
{
	thread uint index = 0u;
	Vars const v = Vars{.items=items, .index=(&index), .words=words, .uniforms=uniforms};
	out[i] = outer(i, v) + float4(float(index));
}
