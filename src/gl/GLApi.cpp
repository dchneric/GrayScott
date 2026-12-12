#include "gl/GLApi.h"

#define X(ret, name, args) PFN_##name name = nullptr;
GL_FUNCS(X)
#undef X

namespace gl {

static void* GetProc(const char* name) {
    void* p = (void*)wglGetProcAddress(name);
    if (p == nullptr || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
        p = (void*)GetProcAddress(GetModuleHandleA("opengl32.dll"), name);
    return p;
}

bool LoadFunctions(std::string& missing) {
#define X(ret, name, args)                   \
    name = (PFN_##name)GetProc(#name);       \
    if (!name) { missing = #name; return false; }
    GL_FUNCS(X)
#undef X
    return true;
}

void DrawFullscreenTriangle() {
    static GLuint vao = 0;   // VAOs are per context; each process here uses one context
    if (!vao) glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace gl
