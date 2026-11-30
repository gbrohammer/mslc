// EXPECT: error the struct "S" holds the texture2d<float> "t"
// A texture in a struct reached through a buffer is an argument buffer, which is not lowered. (A struct
// holding a texture is read, so Tint's struct of module-scope variables can be taken apart.)
#include <metal_stdlib>
using namespace metal;
struct S { texture2d<float> t; };
fragment float4 f(constant S& s [[buffer(0)]], sampler smp [[sampler(0)]]) {
  return s.t.sample(smp, float2(0.5));
}
