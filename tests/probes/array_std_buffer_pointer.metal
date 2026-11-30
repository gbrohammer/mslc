// EXPECT: valid
// DISASM-MATCH: OpTypeRuntimeArray %uint
// DISASM-MATCH: OpTypeRuntimeArray %float
// A device or constant pointer to array<T, N>, on an entry point or a helper, points at the elements:
// (*p)[k] and p[0][k] are p[k], with no bound on k, as Metal checks none. Tint passes a runtime-sized
// storage buffer as array<uint, 1> and indexes it past 1; a lavapipe read-back checked the values.
#include <metal_stdlib>
using namespace metal;
float word(const device array<uint, 1>* w, uint k) { return as_type<float>((*w)[k]) + float(w[0][k + 1u]); }
void put(device array<float, 4>* b, uint k, float v) { (*b)[k] = v; }
kernel void k(device array<float, 4>* b [[buffer(0)]], const device array<uint, 1>* w [[buffer(1)]],
	uint i [[thread_position_in_grid]])
{
	put(b, i, word(w, i * 3u));
}
