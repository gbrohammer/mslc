// EXPECT: valid
// Apple ignores the attributes of a helper function's parameters, [[stage_in]] and bindings that suit the
// type alike, and an unknown one too (macOS 27.2.1). Microsoft Teams' NV12 shader shares one helper between
// its fragment functions and declares its parameters as the entry points do.
#include <metal_stdlib>
using namespace metal;
struct Rasterized { float4 position [[position]]; float2 texcoord; };
struct Params { float opacity; };
float4 shade(Rasterized in [[stage_in]], constant Params& params [[buffer(0)]],
             texture2d<float> plane [[texture(0)]], float scale [[user(scale)]], float extra [[bogus]])
{
    return plane.read(uint2(in.texcoord)) * params.opacity * scale + extra;
}
fragment float4 helper_parameter_attributes_ignored(Rasterized in [[stage_in]],
    constant Params& params [[buffer(0)]], texture2d<float> plane [[texture(0)]])
{
    return shade(in, params, plane, 1.0, 0.0);
}
