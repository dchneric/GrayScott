// An OpenGL 3.3 core context bound to one window (whose class must use CS_OWNDC).
#pragma once

#include "gl/GLApi.h"

#include <string>

class GLContext {
public:
    GLContext() = default;
    GLContext(const GLContext&) = delete;
    GLContext& operator=(const GLContext&) = delete;
    ~GLContext() { Destroy(); }

    // Creates the context, makes it current, loads GL functions and enables vsync.
    bool Create(HWND window, std::string& error);
    void Destroy();
    void Swap() const { SwapBuffers(dc_); }

private:
    HWND window_ = nullptr;
    HDC dc_ = nullptr;
    HGLRC rc_ = nullptr;
};
