// GLSL sources for the orientation field, the simulation step and the display.
#pragma once

namespace shaders {

extern const char* const kFullscreenVS;   // full-screen triangle from gl_VertexID
extern const char* const kFieldFS;        // per-cell diffusion orientation
extern const char* const kSimFS;          // one Gray-Scott step
extern const char* const kViewFS;         // B-spline sampling, colour ramp, relief

}  // namespace shaders
