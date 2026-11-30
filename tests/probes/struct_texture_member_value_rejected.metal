// EXPECT: error holds the texture2d<float> "t"
// A texture member is read so that Tint's struct of module-scope variables can be taken apart; a struct
// holding one is not a value mslc lowers otherwise.
#include <metal_stdlib>
using namespace metal;
struct S { texture2d<float, access::sample> t; float x; };
fragment float4 f(texture2d<float, access::sample> t [[texture(0)]])
{
	S s;
	s.x = 1.0f;
	return float4(s.x);
}
