// EXPECT: valid
// DISASM-MATCH: OpImageSampleImplicitLod %v4float %[0-9]+ %[0-9]+ Bias
// Tint's struct of module-scope variables in a fragment shader holds its textures and samplers by value. A
// helper's parameter of it is one texture or sampler parameter per member, and the local stands for the
// entry point's own texture and sampler parameters. A lavapipe draw with a Skia shader of this shape
// checked that each texture is sampled with its own sampler.
#include <metal_stdlib>
using namespace metal;
struct Vars {
	sampler s0;
	texture2d<float, access::sample> t0;
	sampler s1;
	texture2d<float, access::sample> t1;
};
struct Out { float4 c [[color(0)]]; };
struct In { float2 uv [[user(locn0)]]; float k [[user(locn1)]]; };
float4 pick(float2 uv, int k, texture2d<float, access::sample> a, sampler sa, texture2d<float, access::sample> b, sampler sb) {
	switch (k) {
		case 1: { return b.sample(sb, uv, bias(-0.5f)); }
		default: { return a.sample(sa, uv, bias(-0.5f)); }
	}
}
float4 shade(In i, Vars v) { return pick(i.uv, int(i.k), v.t0, v.s0, v.t1, v.s1); }
fragment Out dawn_entry_point(In i [[stage_in]], sampler s0 [[sampler(0)]], texture2d<float, access::sample> t0 [[texture(0)]],
	sampler s1 [[sampler(1)]], texture2d<float, access::sample> t1 [[texture(1)]])
{
	Vars const v = Vars{.s0=s0, .t0=t0, .s1=s1, .t1=t1};
	Out o = {};
	o.c = shade(i, v);
	return o;
}
