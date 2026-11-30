// EXPECT: error an array of structs field in value struct "Outer" is not lowered yet
// An array of structs inside a struct is laid out in a buffer and reached element by element, but a whole
// Outer as a value is not lowered.
struct Inner { float a; float4 b; };
struct Outer { float x; Inner w[2]; };
kernel void k(device float* out [[buffer(0)]], constant Outer* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	out[i] = in->w[i].b.z;
	Outer o = in[0];
	out[0] = o.x;
}
