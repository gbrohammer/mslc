#pragma once

#include "ast.h"

namespace mslc {

// Rewrites three pointer forms into forms the emitter already lowers, before it runs. Tint (the WGSL
// compiler of Chromium's Dawn) writes all three in every shader it gives Metal:
//
// - A struct with a pointer, texture or sampler member (Tint's struct of module-scope variables), held by
//   value: a helper
//   parameter of it becomes one parameter per member, an argument of it one argument per member, and a
//   local of it, built from a braced list of names and &names, stands for those expressions wherever a
//   member is read. Nothing is stored: SPIR-V has no place for a thread pointer, a texture or a sampler in a
//   struct value.
// - A device or constant pointer to array<T, N>: a pointer to T, so (*p)[k] is p[k]. Metal does not check
//   the bound, and Tint relies on that for a runtime-sized array, which it declares as array<T, 1>.
// - A thread pointer parameter given &x at every call: a reference, so *p and p->m name x itself.
//
// Each rewrite takes only the shapes it can prove the same, and throws a CompileError for any other use
// of a value it would have to rewrite. The third is left out for a Linkage object, whose exported
// signatures would change.
void lowerPointerForms(TranslationUnit& unit, bool linkageObject);

}
