// SPDX-License-Identifier: GPL-3.0-or-later
// Acquire-hook storage follows TriAevum gfx_opengl.cpp at the pinned revision.
// Deliberately independent of GL: callers own synchronization, as in the donor.
#include "fast/renderer3ds/pica_render_backend.h"

namespace Fast {
using WindowAcquireHook = void (*)(bool after);
namespace {
WindowAcquireHook acquire_hook = nullptr;
}
void SetWindowAcquireHook(WindowAcquireHook hook) { acquire_hook = hook; }
WindowAcquireHook GetWindowAcquireHook() { return acquire_hook; }

namespace Deko3d {
// Explicit build policy: the optional OoT grass enhancement is DISABLED.
// These hooks only observe placements / end enhancement frames; disabling them
// neither accepts a PICA operation nor fabricates mandatory renderer results.
// No OoT scene bridge, meshes, shaders or configuration data is linked.
void GrassObserveDraw(const Renderer3ds::PicaDrawView&, uint64_t) {}
void GrassEndFrame(uint64_t) {}
} // namespace Deko3d
} // namespace Fast
