#pragma once

#include "ast.h"

namespace mslc {

// Rewrites pointer forms into forms the emitter already lowers, before it runs. Tint (the WGSL compiler of
// Chromium's Dawn) writes them in every shader it gives Metal:
//
// - A device or constant pointer to array<T, N>: a pointer to T, so (*p)[k] is p[k]. Metal does not check
//   the bound, and Tint relies on that for a runtime-sized array, which it declares as array<T, 1>.
//
// Each rewrite takes only the shapes it can prove the same, and throws a CompileError for any other use
// of a value it would have to rewrite. linkageObject is for the rewrites that change a helper's signature.
void lowerPointerForms(TranslationUnit& unit, bool linkageObject);

}
