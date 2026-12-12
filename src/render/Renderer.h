// Draws the simulation state to the current framebuffer: every pixel samples V
// with a cubic B-spline and maps it through a 256-entry colour ramp.
#pragma once

#include "core/Params.h"
#include "gl/GLApi.h"
#include "gl/Program.h"

#include <string>

class Renderer {
public:
    bool Init(std::string& error);   // needs a current GL context
    void Release();

    // Rebuilds the colour ramp; call when the palette or custom colours change.
    void SetPalette(const LookParams& look);

    // fade: 0 = black, 1 = full image.
    void Draw(GLuint stateTexture, const LookParams& look, float patternSize, const ViewState& view, int viewW,
              int viewH, float pixelsPerCell, float fade);

private:
    Program view_;
    GLuint ramp_ = 0;
};
