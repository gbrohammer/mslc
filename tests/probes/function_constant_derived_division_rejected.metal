// EXPECT: error a division or remainder, which mslc does not lower as a specialization constant
// A division by a function constant could divide by zero at pipeline creation, so it is refused.
constant int x [[function_constant(0)]];
constant int y = 12 / x;
kernel void k(device int* out [[buffer(0)]]) { out[0] = y; }
