// EXPECT: valid
// DISASM: SpecId 262147
// REFLECT: "sample_count_spec_id": 262147
// get_num_samples() has no Vulkan builtin: it is a specialization constant (default 1) the host sets to the
// pipeline's sample count, at the SpecId the reflection names.
#include <metal_stdlib>
using namespace metal;
fragment float4 f() { return float4(float(get_num_samples())); }
