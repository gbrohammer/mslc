// EXPECT: valid
// ANGLE's integer helpers: a block-scope "using U = ...;", make_unsigned_t and make_signed_t, conditional_t over
// is_scalar_v, numeric_limits<T>::min()/max()/lowest() and a hexadecimal float literal.
#include <metal_stdlib>
using namespace metal;
template <typename X, typename Y>
X ilshift(X x, Y y) { using UX = metal::make_unsigned_t<X>; return as_type<X>(UX(x) << (y & Y(31))); }
template <typename X, typename Y, typename Z = metal::conditional_t<metal::is_scalar_v<Y>, X, Y>>
Z subInt(X x, Y y) { using U = metal::make_unsigned_t<Z>; return as_type<Z>(U(Z(x)) - U(Z(y))); }
template <typename X, typename Y>
X ftoi(Y y) {
	Y lo = Y(metal::numeric_limits<X>::min());
	Y hi = Y(metal::numeric_limits<X>::max()) * Y(1.0f - 0x1.0p-24f);
	return X(metal::clamp(y, lo, hi));
}
kernel void k(device int* out [[buffer(0)]], device const float* in [[buffer(1)]], uint i [[thread_position_in_grid]])
{
	using S = make_signed_t<uint>;
	S s = ilshift(int(i), 3) + subInt(5, int(i));
	int2 v = subInt(int2(1, 2), int2(3, 4));
	out[i] = s + v.y + ftoi<int>(in[i]) + int(numeric_limits<short>::lowest()) + int(numeric_limits<half>::max());
}
