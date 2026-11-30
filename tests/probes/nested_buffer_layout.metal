// EXPECT: valid
// DISASM-MATCH: OpMemberDecorate %_struct_[0-9]+ 1 Offset 16
// DISASM-MATCH: OpDecorate %_runtimearr__struct_[0-9]+ ArrayStride 48
// A struct member of a struct in a buffer is laid out whole, at the nested struct's own alignment (Inner
// is 32 bytes aligned to 16, so O2.v is at 16 and an O2 is 48), as Tint lays out Dawn's uniforms. Member
// access reaches it through the laid-out form, and a whole nested struct is read into, and written from,
// a value of it. Offsets were compared by a lavapipe read-back against Metal's rules, with a negative control.
struct Inner { float a; float4 b; };
struct O2 { float x; Inner v; };
float first(Inner q) { return q.a; }
kernel void k(device O2* out [[buffer(0)]], constant O2* in [[buffer(1)]], constant O2& one [[buffer(2)]],
	uint i [[thread_position_in_grid]])
{
	Inner x = in[i].v;
	O2 o = in[0];
	out[i].v.a = x.a + o.v.b.y + one.v.b.w + first(in[1].v);
	out[i].x = in[i].v.b.z;
	out[i + 1].v = x;
	out[i + 2] = o;
}
