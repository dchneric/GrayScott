#include "gl/GLContext.h"

#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001

typedef HGLRC(WINAPI* PFN_wglCreateContextAttribsARB)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* PFN_wglSwapIntervalEXT)(int);

bool GLContext::Create(HWND window, std::string& error) {
    window_ = window;
    dc_ = GetDC(window);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.iLayerType = PFD_MAIN_PLANE;
    int pf = ChoosePixelFormat(dc_, &pfd);
    if (!pf || !SetPixelFormat(dc_, pf, &pfd)) { error = "Could not set an OpenGL pixel format."; return false; }

    HGLRC legacy = wglCreateContext(dc_);
    if (!legacy || !wglMakeCurrent(dc_, legacy)) { error = "Could not create an OpenGL context."; return false; }
    auto createAttribs = (PFN_wglCreateContextAttribsARB)wglGetProcAddress("wglCreateContextAttribsARB");
    if (!createAttribs) {
        wglDeleteContext(legacy);
        error = "wglCreateContextAttribsARB is unavailable; OpenGL 3.3 is required.";
        return false;
    }
    const int attribs[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3,
                           WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0};
    rc_ = createAttribs(dc_, nullptr, attribs);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(legacy);
    if (!rc_ || !wglMakeCurrent(dc_, rc_)) { error = "Could not create an OpenGL 3.3 core context."; return false; }

    std::string missing;
    if (!gl::LoadFunctions(missing)) { error = "Missing OpenGL function: " + missing; return false; }
    if (auto swapInterval = (PFN_wglSwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT")) swapInterval(1);
    return true;
}

void GLContext::Destroy() {
    if (rc_) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(rc_);
        rc_ = nullptr;
    }
    if (dc_) {
        ReleaseDC(window_, dc_);
        dc_ = nullptr;
    }
}
