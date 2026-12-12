#include "render/Renderer.h"

#include "core/Library.h"
#include "render/Shaders.h"

#include <algorithm>
#include <cmath>
#include <vector>

bool Renderer::Init(std::string& error) {
    if (!view_.Build(shaders::kFullscreenVS, shaders::kViewFS, "view", error)) return false;
    glGenTextures(1, &ramp_);
    glBindTexture(GL_TEXTURE_2D, ramp_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

void Renderer::Release() {
    if (ramp_) glDeleteTextures(1, &ramp_);
    ramp_ = 0;
}

void Renderer::SetPalette(const LookParams& look) {
    const auto& pals = library::Palettes();
    std::vector<uint32_t> stops = pals[std::clamp(look.palette, 0, (int)pals.size() - 1)].stops;
    if (stops.empty()) stops = {look.color[0], look.color[1]};
    unsigned char px[256 * 3];
    const int n = (int)stops.size();
    for (int i = 0; i < 256; ++i) {
        float t = i / 255.0f * (n - 1);
        int k = std::min((int)t, n - 2);
        float f = t - k;
        for (int ch = 0; ch < 3; ++ch) {
            int sh = 16 - 8 * ch;
            float a = (float)((stops[k] >> sh) & 255), b = (float)((stops[k + 1] >> sh) & 255);
            px[i * 3 + ch] = (unsigned char)std::lround(a + (b - a) * f);
        }
    }
    glBindTexture(GL_TEXTURE_2D, ramp_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 256, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, px);
}

void Renderer::Draw(GLuint stateTexture, const LookParams& look, float patternSize, const ViewState& view, int viewW,
                    int viewH, float pixelsPerCell, float fade) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, viewW, viewH);
    view_.Use();
    glActiveTexture(GL_TEXTURE0 + 1);
    glBindTexture(GL_TEXTURE_2D, ramp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, stateTexture);
    view_.SetInt("state", 0);
    view_.SetInt("ramp", 1);
    view_.SetVec2("viewSize", (float)viewW, (float)viewH);
    view_.SetVec2("center", view.cx, view.cy);
    view_.SetFloat("scale", pixelsPerCell);
    view_.SetInt("tile", view.tile ? 1 : 0);
    view_.SetInt("smoothMode", look.smooth ? 1 : 0);
    view_.SetInt("sharp", look.sharp ? 1 : 0);
    view_.SetInt("invert", look.invert ? 1 : 0);
    view_.SetFloat("level", look.level);
    view_.SetFloat("contrast", look.contrast);
    view_.SetFloat("relief", look.relief);
    view_.SetFloat("spec", look.spec);
    view_.SetFloat("size", patternSize);
    view_.SetFloat("fade", std::clamp(fade, 0.0f, 1.0f));
    float az = look.lightAz * 3.14159265f / 180.0f, el = 0.95f;
    view_.SetVec3("lightDir", std::cos(az) * std::cos(el), std::sin(az) * std::cos(el), std::sin(el));
    view_.SetVec3("bg", 0.043f, 0.051f, 0.071f);
    gl::DrawFullscreenTriangle();
}
