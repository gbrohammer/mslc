// EXPECT: error lowers such a constant as a bool, int or uint only
constant bool a [[function_constant(0)]];
constant float y = a ? 1.0f : 2.0f;
kernel void k(device float* out [[buffer(0)]]) { out[0] = y; }
