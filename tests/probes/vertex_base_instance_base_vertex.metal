// EXPECT: valid
// DISASM-ENTRY-BUILTINS: main0 VertexIndex, InstanceIndex, BaseVertex, BaseInstance, Position
// DISASM: OpCapability DrawParameters
// [[base_vertex]] and [[base_instance]] are BuiltIn BaseVertex and BaseInstance; [[vertex_id]] and [[instance_id]]
// include them, as Metal's do. ANGLE takes base_instance to emulate gl_InstanceID. A lavapipe draw (indexed with
// vertexOffset 7 and firstInstance 5, and plain) checked the values the shader sees.
#include <metal_stdlib>
using namespace metal;
struct Out { float4 p [[position]]; };
vertex Out main0(uint vid [[vertex_id]], uint iid [[instance_id]], uint bv [[base_vertex]], uint bi [[base_instance]])
{
	Out o;
	o.p = float4(float(vid - bv), float(iid - bi), 0.0f, 1.0f);
	return o;
}
