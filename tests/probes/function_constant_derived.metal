// EXPECT: valid
// DISASM-MATCH: OpSpecConstantOp %bool LogicalAnd
// DISASM-MATCH: OpSpecConstantOp %int IMul
// DISASM-MATCH: OpSpecConstantOp %uint Select
// A program-scope constant computed from function constants is a specialization constant of its own
// (OpSpecConstantOp), so it follows the values a pipeline gives them, as ANGLE's ANGLESampleMaskWriteEnabled
// and the like need. A lavapipe draw specialised four ways checked every value, and a mutant that freezes
// the constant fails.
constant bool a [[function_constant(0)]];
constant bool b [[function_constant(1)]];
constant int x [[function_constant(2)]];
constant bool both = a && !b;
constant int y = x * 2 + (a ? 1 : 0);
constant uint z = uint(both) + (is_function_constant_defined(x) ? 4u : 8u);
kernel void k(device int* out [[buffer(0)]]) { out[0] = y + int(z) + (both ? 16 : 0); }
