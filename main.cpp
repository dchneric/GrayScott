// Gray-Scott reaction-diffusion in 3D
// Win32 + OpenGL 3.3 core, no third-party dependencies.
//
// The simulation runs on the GPU (ping-pong RG32F textures, 9-point Laplacian,
// toroidal wrap). The V concentration is shown either as a flat 2D image
// (pan/zoom, optional tiling and embossed relief) or as a lit, colour-mapped
// 3D plane, torus or sphere. A native Win32 side panel holds the widgets.
//
// Mouse: left-drag orbit (3D) / pan (2D), wheel zoom, right-drag paint V,
// Shift+right-drag erase. Keys: Space pause, R reset, D drops, W wireframe,
// M 2D/3D, H show/hide panel, F11 full screen, Esc leave full screen.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <GL/gl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// ---------------------------------------------------------------------------
// Minimal OpenGL 3.3 loader
// ---------------------------------------------------------------------------
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;

#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW 0x88E4
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_TEXTURE0 0x84C0
#define GL_RG 0x8227
#define GL_RG32F 0x8230
#define GL_RGBA32F 0x8814
#define GL_CLAMP_TO_EDGE 0x812F

#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001

#define GL_FUNCS(X)                                                                                   \
    X(void, glGenBuffers, (GLsizei n, GLuint * b))                                                    \
    X(void, glBindBuffer, (GLenum t, GLuint b))                                                       \
    X(void, glBufferData, (GLenum t, GLsizeiptr s, const void* d, GLenum u))                          \
    X(void, glDeleteBuffers, (GLsizei n, const GLuint* b))                                            \
    X(void, glGenVertexArrays, (GLsizei n, GLuint * a))                                               \
    X(void, glBindVertexArray, (GLuint a))                                                            \
    X(void, glDeleteVertexArrays, (GLsizei n, const GLuint* a))                                       \
    X(void, glEnableVertexAttribArray, (GLuint i))                                                    \
    X(void, glVertexAttribPointer, (GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void* p)) \
    X(GLuint, glCreateShader, (GLenum t))                                                             \
    X(void, glShaderSource, (GLuint s, GLsizei c, const GLchar* const* str, const GLint* len))        \
    X(void, glCompileShader, (GLuint s))                                                              \
    X(void, glGetShaderiv, (GLuint s, GLenum p, GLint * v))                                           \
    X(void, glGetShaderInfoLog, (GLuint s, GLsizei m, GLsizei * l, GLchar * log))                     \
    X(GLuint, glCreateProgram, (void))                                                                \
    X(void, glAttachShader, (GLuint p, GLuint s))                                                     \
    X(void, glLinkProgram, (GLuint p))                                                                \
    X(void, glGetProgramiv, (GLuint p, GLenum e, GLint * v))                                          \
    X(void, glGetProgramInfoLog, (GLuint p, GLsizei m, GLsizei * l, GLchar * log))                    \
    X(void, glDeleteShader, (GLuint s))                                                               \
    X(void, glUseProgram, (GLuint p))                                                                 \
    X(GLint, glGetUniformLocation, (GLuint p, const GLchar* n))                                       \
    X(void, glUniform1i, (GLint l, GLint v))                                                          \
    X(void, glUniform1f, (GLint l, GLfloat v))                                                        \
    X(void, glUniform2f, (GLint l, GLfloat a, GLfloat b))                                             \
    X(void, glUniform3f, (GLint l, GLfloat a, GLfloat b, GLfloat c))                                  \
    X(void, glUniformMatrix4fv, (GLint l, GLsizei c, GLboolean t, const GLfloat* v))                  \
    X(void, glGenFramebuffers, (GLsizei n, GLuint * f))                                               \
    X(void, glBindFramebuffer, (GLenum t, GLuint f))                                                  \
    X(void, glFramebufferTexture2D, (GLenum t, GLenum a, GLenum tt, GLuint tex, GLint lvl))           \
    X(GLenum, glCheckFramebufferStatus, (GLenum t))                                                   \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint* f))                                       \
    X(void, glGenRenderbuffers, (GLsizei n, GLuint * r))                                              \
    X(void, glBindRenderbuffer, (GLenum t, GLuint r))                                                 \
    X(void, glRenderbufferStorage, (GLenum t, GLenum f, GLsizei w, GLsizei h))                        \
    X(void, glFramebufferRenderbuffer, (GLenum t, GLenum a, GLenum rt, GLuint r))                     \
    X(void, glDeleteRenderbuffers, (GLsizei n, const GLuint* r))                                      \
    X(void, glActiveTexture, (GLenum t))

#define X(ret, name, args)                   \
    typedef ret(APIENTRY* PFN_##name) args; \
    static PFN_##name name = nullptr;
GL_FUNCS(X)
#undef X

typedef HGLRC(WINAPI* PFN_wglCreateContextAttribsARB)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* PFN_wglSwapIntervalEXT)(int);

static void Fail(const std::string& msg) {
    MessageBoxA(nullptr, msg.c_str(), "Gray-Scott 3D", MB_ICONERROR | MB_OK);
    ExitProcess(1);
}

static void* GetGLProc(const char* name) {
    void* p = (void*)wglGetProcAddress(name);
    if (p == nullptr || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
        p = (void*)GetProcAddress(GetModuleHandleA("opengl32.dll"), name);
    return p;
}

static void LoadGL() {
#define X(ret, name, args)                                         \
    name = (PFN_##name)GetGLProc(#name);                           \
    if (!name) Fail(std::string("Missing OpenGL function: ") + #name);
    GL_FUNCS(X)
#undef X
}

// ---------------------------------------------------------------------------
// Small math helpers
// ---------------------------------------------------------------------------
struct V3 { float x, y, z; };
static V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 Norm(V3 a) { float l = std::sqrt(Dot(a, a)); return {a.x / l, a.y / l, a.z / l}; }

struct M4 { float m[16]; };
static M4 Mul(const M4& a, const M4& b) {
    M4 r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    return r;
}
static M4 Perspective(float fovy, float aspect, float n, float f) {
    M4 r{};
    float t = 1.0f / std::tan(fovy * 0.5f);
    r.m[0] = t / aspect;
    r.m[5] = t;
    r.m[10] = (f + n) / (n - f);
    r.m[11] = -1.0f;
    r.m[14] = 2.0f * f * n / (n - f);
    return r;
}
static M4 LookAt(V3 eye, V3 ctr, V3 up) {
    V3 f = Norm(Sub(ctr, eye)), s = Norm(Cross(f, up)), u = Cross(s, f);
    M4 r{};
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -Dot(s, eye); r.m[13] = -Dot(u, eye); r.m[14] = Dot(f, eye); r.m[15] = 1.0f;
    return r;
}

// ---------------------------------------------------------------------------
// Shaders
// ---------------------------------------------------------------------------
static const char* kFullscreenVS = R"(#version 330 core
out vec2 uv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

// One explicit-Euler Gray-Scott step. R = U, G = V.
static const char* kSimFS = R"(#version 330 core
out vec4 o;
uniform sampler2D state;
uniform float F, K, Du, Dv, dt;
uniform vec3 brush;      // xy = centre (uv), z = radius (uv)
uniform int brushMode;   // 0 none, 1 add V, 2 erase
vec2 at(ivec2 p, ivec2 n) { return texelFetch(state, (p + n) % n, 0).rg; }
void main() {
    ivec2 n = textureSize(state, 0);
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec2 c = at(p, n);
    vec2 lap = -c
        + 0.20 * (at(p + ivec2( 1, 0), n) + at(p + ivec2(-1, 0), n) + at(p + ivec2(0,  1), n) + at(p + ivec2(0, -1), n))
        + 0.05 * (at(p + ivec2( 1, 1), n) + at(p + ivec2(-1, 1), n) + at(p + ivec2(1, -1), n) + at(p + ivec2(-1, -1), n));
    float u = c.r, v = c.g, r = u * v * v;
    float nu = u + dt * (Du * lap.r - r + F * (1.0 - u));
    float nv = v + dt * (Dv * lap.g + r - (F + K) * v);
    if (brushMode != 0) {
        vec2 uv = (vec2(p) + 0.5) / vec2(n);
        vec2 d = uv - brush.xy;
        d -= floor(d + 0.5);   // shortest toroidal offset
        float w = 1.0 - smoothstep(brush.z * 0.6, brush.z, length(d));
        if (brushMode == 1) { nu = mix(nu, 0.5, w); nv = mix(nv, 0.25, w); }
        else                { nu = mix(nu, 1.0, w); nv = mix(nv, 0.0,  w); }
    }
    o = vec4(clamp(nu, 0.0, 1.0), clamp(nv, 0.0, 1.0), 0.0, 1.0);
})";

static const char* kBackgroundFS = R"(#version 330 core
in vec2 uv;
out vec4 o;
void main() {
    vec3 top = vec3(0.13, 0.15, 0.20), bottom = vec3(0.025, 0.028, 0.04);
    vec3 c = mix(bottom, top, uv.y);
    c *= 1.0 - 0.45 * dot(uv - 0.5, uv - 0.5);
    o = vec4(c, 1.0);
})";

static const char* kSurfaceVS = R"(#version 330 core
layout(location = 0) in vec2 aUV;
uniform sampler2D state;
uniform mat4 viewProj;
uniform float height;
uniform int shape;       // 0 plane, 1 torus, 2 sphere
out vec3 wPos;
out vec3 wNrm;
out float vVal;
out vec2 vUV;
const float PI = 3.14159265;
float field(vec2 uv) { return texture(state, uv).g; }
vec3 surf(vec2 uv) {
    float d = field(uv) * height;
    if (shape == 0) return vec3((uv.x - 0.5) * 2.4, d, (uv.y - 0.5) * 2.4);
    if (shape == 1) {
        float th = uv.x * 2.0 * PI, ph = uv.y * 2.0 * PI;
        float R = 1.0, r = 0.42 + d;
        return vec3((R + r * cos(ph)) * cos(th), r * sin(ph), (R + r * cos(ph)) * sin(th));
    }
    float th = uv.x * 2.0 * PI, ph = clamp(uv.y, 0.0, 1.0) * PI;
    float r = 1.0 + d;
    return vec3(r * sin(ph) * cos(th), r * cos(ph), r * sin(ph) * sin(th));
}
void main() {
    vec2 e = 1.0 / vec2(textureSize(state, 0));
    vec3 p = surf(aUV);
    vec3 du = surf(aUV + vec2(e.x, 0.0)) - surf(aUV - vec2(e.x, 0.0));
    vec3 dv = surf(aUV + vec2(0.0, e.y)) - surf(aUV - vec2(0.0, e.y));
    vec3 n = cross(dv, du);
    if (dot(n, n) < 1e-14) n = (shape == 2) ? p : vec3(0.0, 1.0, 0.0);
    wNrm = normalize(n);
    wPos = p;
    vVal = field(aUV);
    vUV = aUV;
    gl_Position = viewProj * vec4(p, 1.0);
})";

// Shared colour ramps, prepended to the surface and 2D fragment shaders.
static const char* kPaletteGLSL = R"(#version 330 core
uniform int palette;
const vec3 P[24] = vec3[24](
    // Ocean
    vec3(0.02, 0.05, 0.12), vec3(0.00, 0.30, 0.46), vec3(0.20, 0.76, 0.80), vec3(0.93, 0.98, 1.00),
    // Magma
    vec3(0.04, 0.02, 0.09), vec3(0.46, 0.10, 0.46), vec3(0.96, 0.42, 0.22), vec3(1.00, 0.93, 0.62),
    // Viridis
    vec3(0.27, 0.00, 0.33), vec3(0.23, 0.32, 0.55), vec3(0.13, 0.66, 0.52), vec3(0.99, 0.91, 0.14),
    // Coral
    vec3(0.96, 0.91, 0.82), vec3(0.96, 0.62, 0.46), vec3(0.80, 0.20, 0.26), vec3(0.34, 0.05, 0.15),
    // Bone
    vec3(0.07, 0.07, 0.08), vec3(0.34, 0.35, 0.37), vec3(0.70, 0.70, 0.68), vec3(0.98, 0.97, 0.94),
    // Neon
    vec3(0.02, 0.00, 0.07), vec3(0.00, 0.50, 0.92), vec3(0.92, 0.12, 0.80), vec3(1.00, 1.00, 0.88));
vec3 pal(float t) {
    t = clamp(t, 0.0, 1.0) * 3.0;
    int i = min(int(t), 2);
    int b = palette * 4;
    return mix(P[b + i], P[b + i + 1], smoothstep(0.0, 1.0, t - float(i)));
}
)";

static const char* kSurfaceFS = R"(
in vec3 wPos;
in vec3 wNrm;
in float vVal;
in vec2 vUV;
out vec4 o;
uniform vec3 eye;
uniform vec3 lightDir;
uniform float spec;
void main() {
    vec3 n = normalize(wNrm);
    vec3 V = normalize(eye - wPos);
    if (dot(n, V) < 0.0) n = -n;          // two-sided lighting
    vec3 L = normalize(lightDir);
    vec3 H = normalize(L + V);
    float t = clamp(vVal / 0.40, 0.0, 1.0);
    vec3 base = pal(t);
    float diff = max(dot(n, L), 0.0);
    float hemi = 0.5 + 0.5 * n.y;
    float ao = mix(0.70, 1.0, t);
    float sp = pow(max(dot(n, H), 0.0), 56.0) * spec;
    float rim = pow(1.0 - max(dot(n, V), 0.0), 3.0) * 0.22;
    vec3 col = base * ao * (0.14 + 0.16 * hemi + 0.85 * diff) + vec3(sp) + rim * vec3(0.55, 0.68, 1.0);
    o = vec4(col, 1.0);
})";

static const char* kPickFS = R"(#version 330 core
in vec2 vUV;
out vec4 o;
void main() { o = vec4(vUV, 0.0, 1.0); })";

// 2D view: the grid drawn as an image with pan/zoom, optional tiling and
// optional embossed relief (from the V gradient) controlled by "Height".
static const char* kFlatFS = R"(
out vec4 o;
uniform sampler2D state;
uniform vec2 viewSize;
uniform vec2 center;
uniform float zoom;
uniform float relief;
uniform float spec;
uniform int tile;
uniform vec3 lightDir;   // z = towards the viewer
void main() {
    float s = min(viewSize.x, viewSize.y);
    vec2 uv = center + (gl_FragCoord.xy - 0.5 * viewSize) / (s * zoom);
    if (tile == 0 && (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0)) discard;
    vec2 e = 1.0 / vec2(textureSize(state, 0));
    float v = texture(state, uv).g;
    float gx = (texture(state, uv + vec2(e.x, 0.0)).g - texture(state, uv - vec2(e.x, 0.0)).g) / (2.0 * e.x);
    float gy = (texture(state, uv + vec2(0.0, e.y)).g - texture(state, uv - vec2(0.0, e.y)).g) / (2.0 * e.y);
    // Same slope as the 3D height field (2.4 world units across the grid).
    vec3 n = normalize(vec3(-gx * relief / 2.4, -gy * relief / 2.4, 1.0));
    vec3 L = normalize(lightDir);
    float shade = clamp(0.3 + 0.7 * max(dot(n, L), 0.0) / max(L.z, 0.2), 0.0, 1.6);
    float sp = relief > 0.001 ? pow(max(dot(n, normalize(L + vec3(0.0, 0.0, 1.0))), 0.0), 56.0) * spec : 0.0;
    vec3 col = pal(clamp(v / 0.40, 0.0, 1.0)) * shade + vec3(sp);
    o = vec4(col, 1.0);
})";

// ---------------------------------------------------------------------------
// Application state
// ---------------------------------------------------------------------------
enum {
    ID_PRESET = 100, ID_SURFACE, ID_PALETTE, ID_GRID, ID_SEED,
    ID_WIRE = 110, ID_PAUSE, ID_TILE,
    ID_RESET = 120, ID_CLEAR, ID_DROPS, ID_FULLSCREEN,
    ID_SLIDER0 = 200,
};

static struct App {
    HINSTANCE inst = nullptr;
    HWND main = nullptr, panel = nullptr, view = nullptr;
    HDC dc = nullptr;
    HGLRC rc = nullptr;
    bool glReady = false;
    int dpi = 96;
    HFONT font = nullptr, bold = nullptr, title = nullptr;
    HBRUSH panelBrush = nullptr;
    int panelScroll = 0, panelContentH = 0;
    std::vector<HWND> headers;

    // Reaction parameters
    float F = 0.0545f, K = 0.062f, Du = 1.0f, Dv = 0.5f, dt = 1.0f, steps = 12.0f;
    // Display parameters
    float height = 0.25f, rotSpeed = 0.12f, lightAz = 40.0f, spec = 0.55f, brush = 0.025f;
    int surface = 0, palette = 0, seedMode = 0;
    bool wire = false, paused = false;
    bool view2D = false, tile = true;

    // Window state
    bool fullscreen = false, panelVisible = true;
    LONG savedStyle = 0;
    WINDOWPLACEMENT savedPlacement = {sizeof(WINDOWPLACEMENT)};

    // Camera / mouse
    float yaw = 0.6f, pitch = 0.75f, dist = 3.9f;
    float centerX = 0.5f, centerY = 0.5f, zoom2D = 1.0f;   // 2D view
    bool orbiting = false, painting = false, erasing = false;
    int lastX = 0, lastY = 0, mouseX = 0, mouseY = 0;

    // GL objects
    GLuint progSim = 0, progBg = 0, progSurf = 0, progPick = 0, progFlat = 0;
    GLuint emptyVao = 0, meshVao = 0, meshVbo = 0, meshIbo = 0;
    GLsizei meshCount = 0;
    GLuint stateTex[2] = {0, 0}, stateFbo[2] = {0, 0};
    int cur = 0, N = 256;
    GLuint pickFbo = 0, pickTex = 0, pickDepth = 0;
    int pickW = 0, pickH = 0;

    // Widgets
    HWND presetCombo = nullptr, surfaceCombo = nullptr, paletteCombo = nullptr, gridCombo = nullptr,
         seedCombo = nullptr, wireCheck = nullptr, pauseCheck = nullptr, tileCheck = nullptr,
         fullscreenButton = nullptr, status = nullptr;

    long long stepsDone = 0;
    std::mt19937 rng{std::random_device{}()};
} g;

struct Slider {
    const wchar_t* name;
    float* value;
    float lo, hi;
    int decimals;
    bool reaction;
    HWND track, label;
};

static Slider gSliders[] = {
    {L"Feed  F", &g.F, 0.0f, 0.10f, 4, true, nullptr, nullptr},
    {L"Kill  k", &g.K, 0.03f, 0.075f, 4, true, nullptr, nullptr},
    {L"Diffusion U", &g.Du, 0.10f, 1.0f, 2, true, nullptr, nullptr},
    {L"Diffusion V", &g.Dv, 0.05f, 0.60f, 2, true, nullptr, nullptr},
    {L"Time step", &g.dt, 0.10f, 1.40f, 2, true, nullptr, nullptr},
    {L"Steps / frame", &g.steps, 1.0f, 64.0f, 0, false, nullptr, nullptr},
    {L"Height", &g.height, 0.0f, 0.60f, 2, false, nullptr, nullptr},
    {L"Spin speed", &g.rotSpeed, -1.0f, 1.0f, 2, false, nullptr, nullptr},
    {L"Light angle", &g.lightAz, 0.0f, 360.0f, 0, false, nullptr, nullptr},
    {L"Specular", &g.spec, 0.0f, 1.50f, 2, false, nullptr, nullptr},
    {L"Brush size", &g.brush, 0.005f, 0.10f, 3, false, nullptr, nullptr},
};
static const int kSliderCount = (int)(sizeof(gSliders) / sizeof(gSliders[0]));

struct Preset { const wchar_t* name; float F, K; };
static const Preset kPresets[] = {
    {L"Coral growth", 0.0545f, 0.0620f},
    {L"Mitosis", 0.0367f, 0.0649f},
    {L"Fingerprints", 0.0370f, 0.0600f},
    {L"Solitons", 0.0300f, 0.0620f},
    {L"Chaos", 0.0260f, 0.0510f},
    {L"Spiral waves", 0.0140f, 0.0450f},
    {L"Holes", 0.0390f, 0.0580f},
    {L"Negative bubbles", 0.0980f, 0.0555f},
};
static const int kPresetCount = (int)(sizeof(kPresets) / sizeof(kPresets[0]));

static int S(int v) { return MulDiv(v, g.dpi, 96); }

// ---------------------------------------------------------------------------
// GL resources
// ---------------------------------------------------------------------------
static GLuint CompileShader(GLenum type, const char* src, const char* name) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        Fail(std::string("Shader compile failed (") + name + "):\n" + log);
    }
    return s;
}

static GLuint LinkProgram(const char* vs, const std::string& fs, const char* name) {
    GLuint v = CompileShader(GL_VERTEX_SHADER, vs, name);
    GLuint f = CompileShader(GL_FRAGMENT_SHADER, fs.c_str(), name);
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        Fail(std::string("Program link failed (") + name + "):\n" + log);
    }
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

static GLint Loc(GLuint p, const char* n) { return glGetUniformLocation(p, n); }

static void BuildMesh(int m) {
    if (g.meshVao) {
        glDeleteVertexArrays(1, &g.meshVao);
        glDeleteBuffers(1, &g.meshVbo);
        glDeleteBuffers(1, &g.meshIbo);
    }
    std::vector<float> verts;
    verts.reserve((size_t)(m + 1) * (m + 1) * 2);
    for (int j = 0; j <= m; ++j)
        for (int i = 0; i <= m; ++i) {
            verts.push_back(i / (float)m);
            verts.push_back(j / (float)m);
        }
    std::vector<GLuint> idx;
    idx.reserve((size_t)m * m * 6);
    for (int j = 0; j < m; ++j)
        for (int i = 0; i < m; ++i) {
            GLuint a = j * (m + 1) + i, b = a + 1, c = a + (m + 1), d = c + 1;
            idx.insert(idx.end(), {a, c, b, b, c, d});
        }
    glGenVertexArrays(1, &g.meshVao);
    glBindVertexArray(g.meshVao);
    glGenBuffers(1, &g.meshVbo);
    glBindBuffer(GL_ARRAY_BUFFER, g.meshVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(float)), verts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glGenBuffers(1, &g.meshIbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.meshIbo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(idx.size() * sizeof(GLuint)), idx.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
    g.meshCount = (GLsizei)idx.size();
}

static void CreateSim(int n) {
    if (g.stateTex[0]) {
        glDeleteTextures(2, g.stateTex);
        glDeleteFramebuffers(2, g.stateFbo);
    }
    g.N = n;
    g.cur = 0;
    glGenTextures(2, g.stateTex);
    glGenFramebuffers(2, g.stateFbo);
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_2D, g.stateTex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, n, n, 0, GL_RG, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glBindFramebuffer(GL_FRAMEBUFFER, g.stateFbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.stateTex[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            Fail("RG32F render target is not supported by this GPU/driver.");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    BuildMesh(n);
}

static void UploadState(const std::vector<float>& d) {
    glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, g.N, g.N, GL_RG, GL_FLOAT, d.data());
}

// Paints a seeded disk (U=0.5, V=0.25 with a little noise) into a CPU state buffer.
static void SeedDisk(std::vector<float>& d, float cx, float cy, float r) {
    std::uniform_real_distribution<float> U(-0.05f, 0.05f);
    int n = g.N, R = (int)std::ceil(r);
    for (int dy = -R; dy <= R; ++dy)
        for (int dx = -R; dx <= R; ++dx) {
            if (dx * dx + dy * dy > r * r) continue;
            int x = (((int)cx + dx) % n + n) % n, y = (((int)cy + dy) % n + n) % n;
            size_t i = ((size_t)y * n + x) * 2;
            d[i] = 0.5f + U(g.rng);
            d[i + 1] = 0.25f + U(g.rng);
        }
}

static void SeedState(int mode) {
    int n = g.N;
    std::vector<float> d((size_t)n * n * 2);
    for (size_t i = 0; i < d.size(); i += 2) { d[i] = 1.0f; d[i + 1] = 0.0f; }
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    switch (mode) {
    case 0: {  // random spots
        int count = std::max(8, (int)(22.0f * n * n / (256.0f * 256.0f)));
        for (int k = 0; k < count; ++k) SeedDisk(d, U(g.rng) * n, U(g.rng) * n, n * (0.008f + 0.018f * U(g.rng)));
        break;
    }
    case 1: {  // centre square
        int s = n / 14;
        for (int y = n / 2 - s; y < n / 2 + s; ++y)
            for (int x = n / 2 - s; x < n / 2 + s; ++x) {
                size_t i = ((size_t)y * n + x) * 2;
                d[i] = 0.5f; d[i + 1] = 0.25f;
            }
        break;
    }
    case 2: {  // ring
        float r0 = n * 0.22f, w = std::max(1.5f, n * 0.012f);
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                float rr = std::hypot(x - n * 0.5f, y - n * 0.5f);
                if (std::fabs(rr - r0) < w) SeedDisk(d, (float)x, (float)y, 0.5f);
            }
        break;
    }
    case 3: {  // noise blocks
        int b = std::max(2, n / 64);
        for (int y = 0; y < n; y += b)
            for (int x = 0; x < n; x += b)
                if (U(g.rng) < 0.12f)
                    for (int yy = y; yy < std::min(n, y + b); ++yy)
                        for (int xx = x; xx < std::min(n, x + b); ++xx) {
                            size_t i = ((size_t)yy * n + xx) * 2;
                            d[i] = 0.5f; d[i + 1] = 0.25f;
                        }
        break;
    }
    default: break;  // blank
    }
    UploadState(d);
    g.stepsDone = 0;
}

static void AddDrops() {
    int n = g.N;
    std::vector<float> d((size_t)n * n * 2);
    glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RG, GL_FLOAT, d.data());
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    for (int k = 0; k < 6; ++k) SeedDisk(d, U(g.rng) * n, U(g.rng) * n, n * (0.01f + 0.015f * U(g.rng)));
    UploadState(d);
}

static void EnsurePickTarget(int w, int h) {
    if (g.pickFbo && g.pickW == w && g.pickH == h) return;
    if (g.pickFbo) {
        glDeleteFramebuffers(1, &g.pickFbo);
        glDeleteTextures(1, &g.pickTex);
        glDeleteRenderbuffers(1, &g.pickDepth);
    }
    g.pickW = w; g.pickH = h;
    glGenTextures(1, &g.pickTex);
    glBindTexture(GL_TEXTURE_2D, g.pickTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenRenderbuffers(1, &g.pickDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, g.pickDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glGenFramebuffers(1, &g.pickFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g.pickFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.pickTex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g.pickDepth);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// 2D view: client pixel -> grid uv (unwrapped; 0..1 is one copy of the grid).
static void Screen2DToUV(int mx, int my, int w, int h, float& u, float& v) {
    float s = (float)std::min(w, h) * g.zoom2D;
    u = g.centerX + (mx + 0.5f - 0.5f * w) / s;
    v = g.centerY + (0.5f * h - (my + 0.5f)) / s;
}

static void DrawSurface(GLuint prog, const M4& vp, V3 eye) {
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
    glUniform1i(Loc(prog, "state"), 0);
    glUniformMatrix4fv(Loc(prog, "viewProj"), 1, GL_FALSE, vp.m);
    glUniform1f(Loc(prog, "height"), g.height);
    glUniform1i(Loc(prog, "shape"), g.surface);
    glUniform3f(Loc(prog, "eye"), eye.x, eye.y, eye.z);
    float az = g.lightAz * 3.14159265f / 180.0f, el = 0.95f;
    glUniform3f(Loc(prog, "lightDir"), std::cos(az) * std::cos(el), std::sin(el), std::sin(az) * std::cos(el));
    glUniform1i(Loc(prog, "palette"), g.palette);
    glUniform1f(Loc(prog, "spec"), g.spec);
    glBindVertexArray(g.meshVao);
    glDrawElements(GL_TRIANGLES, g.meshCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

static void UpdateStatus(float fps, float stepsPerSec) {
    wchar_t buf[256];
    swprintf(buf, 256, L"%.0f FPS   ·   %d × %d grid\n%.1fk steps/s   ·   %s",
             fps, g.N, g.N, stepsPerSec / 1000.0f, g.paused ? L"paused" : L"running");
    SetWindowTextW(g.status, buf);
}

static void Frame() {
    if (!g.glReady) return;
    static LARGE_INTEGER freq{}, last{}, statT{};
    static int frames = 0;
    static long long statSteps = 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!freq.QuadPart) { QueryPerformanceFrequency(&freq); last = statT = now; }
    float dtSec = std::min(0.1f, (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart);
    last = now;
    g.yaw += g.rotSpeed * dtSec;

    RECT rc;
    GetClientRect(g.view, &rc);
    int w = std::max(1, (int)rc.right), h = std::max(1, (int)rc.bottom);
    V3 eye = {g.dist * std::cos(g.pitch) * std::sin(g.yaw), g.dist * std::sin(g.pitch),
              g.dist * std::cos(g.pitch) * std::cos(g.yaw)};
    M4 vp = Mul(Perspective(0.8f, w / (float)h, 0.05f, 50.0f), LookAt(eye, {0, 0, 0}, {0, 1, 0}));

    // Brush: in 2D map the cursor directly; in 3D find the surface uv under the
    // cursor with an off-screen pick pass.
    int brushMode = 0;
    float bu = 0, bv = 0;
    if (g.painting && g.view2D) {
        float u, v;
        Screen2DToUV(g.mouseX, g.mouseY, w, h, u, v);
        if (g.tile || (u >= 0 && u <= 1 && v >= 0 && v <= 1)) {
            brushMode = g.erasing ? 2 : 1;
            bu = u - std::floor(u);
            bv = v - std::floor(v);
        }
    } else if (g.painting) {
        EnsurePickTarget(w, h);
        glBindFramebuffer(GL_FRAMEBUFFER, g.pickFbo);
        glViewport(0, 0, w, h);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        DrawSurface(g.progPick, vp, eye);
        float px[4] = {};
        int mx = std::clamp(g.mouseX, 0, w - 1), my = std::clamp(h - 1 - g.mouseY, 0, h - 1);
        glReadPixels(mx, my, 1, 1, GL_RGBA, GL_FLOAT, px);
        if (px[3] > 0.5f) { brushMode = g.erasing ? 2 : 1; bu = px[0]; bv = px[1]; }
    }

    // Simulation steps.
    int steps = g.paused ? (brushMode ? 1 : 0) : (int)g.steps;
    if (steps > 0) {
        glDisable(GL_DEPTH_TEST);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glViewport(0, 0, g.N, g.N);
        glUseProgram(g.progSim);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(Loc(g.progSim, "state"), 0);
        glUniform1f(Loc(g.progSim, "F"), g.F);
        glUniform1f(Loc(g.progSim, "K"), g.K);
        glUniform1f(Loc(g.progSim, "Du"), g.Du);
        glUniform1f(Loc(g.progSim, "Dv"), g.Dv);
        glUniform1f(Loc(g.progSim, "dt"), g.paused ? 0.0f : g.dt);
        glUniform3f(Loc(g.progSim, "brush"), bu, bv, g.brush);
        GLint bmLoc = Loc(g.progSim, "brushMode");
        glBindVertexArray(g.emptyVao);
        for (int i = 0; i < steps; ++i) {
            glBindFramebuffer(GL_FRAMEBUFFER, g.stateFbo[1 - g.cur]);
            glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
            glUniform1i(bmLoc, i == 0 ? brushMode : 0);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            g.cur = 1 - g.cur;
        }
        if (!g.paused) { g.stepsDone += steps; statSteps += steps; }
    }

    // Scene.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glUseProgram(g.progBg);
    glBindVertexArray(g.emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    if (g.view2D) {
        glUseProgram(g.progFlat);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
        glUniform1i(Loc(g.progFlat, "state"), 0);
        glUniform2f(Loc(g.progFlat, "viewSize"), (float)w, (float)h);
        glUniform2f(Loc(g.progFlat, "center"), g.centerX, g.centerY);
        glUniform1f(Loc(g.progFlat, "zoom"), g.zoom2D);
        glUniform1f(Loc(g.progFlat, "relief"), g.height);
        glUniform1f(Loc(g.progFlat, "spec"), g.spec);
        glUniform1i(Loc(g.progFlat, "tile"), g.tile ? 1 : 0);
        glUniform1i(Loc(g.progFlat, "palette"), g.palette);
        float az = g.lightAz * 3.14159265f / 180.0f, el = 0.95f;
        glUniform3f(Loc(g.progFlat, "lightDir"), std::cos(az) * std::cos(el), std::sin(az) * std::cos(el), std::sin(el));
        glDrawArrays(GL_TRIANGLES, 0, 3);
    } else {
        glEnable(GL_DEPTH_TEST);
        glPolygonMode(GL_FRONT_AND_BACK, g.wire ? GL_LINE : GL_FILL);
        DrawSurface(g.progSurf, vp, eye);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    SwapBuffers(g.dc);

    ++frames;
    float el = (float)(now.QuadPart - statT.QuadPart) / (float)freq.QuadPart;
    if (el >= 0.5f) {
        UpdateStatus(frames / el, statSteps / el);
        frames = 0; statSteps = 0; statT = now;
    }
}

static void InitGL() {
    g.dc = GetDC(g.view);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;
    int pf = ChoosePixelFormat(g.dc, &pfd);
    if (!pf || !SetPixelFormat(g.dc, pf, &pfd)) Fail("Could not set an OpenGL pixel format.");
    HGLRC legacy = wglCreateContext(g.dc);
    if (!legacy || !wglMakeCurrent(g.dc, legacy)) Fail("Could not create an OpenGL context.");
    auto createAttribs = (PFN_wglCreateContextAttribsARB)wglGetProcAddress("wglCreateContextAttribsARB");
    if (!createAttribs) Fail("wglCreateContextAttribsARB is unavailable; OpenGL 3.3 is required.");
    const int attribs[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3,
                           WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0};
    g.rc = createAttribs(g.dc, nullptr, attribs);
    if (!g.rc) Fail("Could not create an OpenGL 3.3 core context.");
    wglMakeCurrent(g.dc, g.rc);
    wglDeleteContext(legacy);
    LoadGL();
    if (auto swapInterval = (PFN_wglSwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT")) swapInterval(1);

    g.progSim = LinkProgram(kFullscreenVS, kSimFS, "simulation");
    g.progBg = LinkProgram(kFullscreenVS, kBackgroundFS, "background");
    g.progSurf = LinkProgram(kSurfaceVS, std::string(kPaletteGLSL) + kSurfaceFS, "surface");
    g.progPick = LinkProgram(kSurfaceVS, kPickFS, "pick");
    g.progFlat = LinkProgram(kFullscreenVS, std::string(kPaletteGLSL) + kFlatFS, "2D view");
    glGenVertexArrays(1, &g.emptyVao);
    CreateSim(g.N);
    SeedState(g.seedMode);
    g.glReady = true;
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------
static void SetSliderLabel(int i) {
    wchar_t buf[32];
    swprintf(buf, 32, L"%.*f", gSliders[i].decimals, *gSliders[i].value);
    SetWindowTextW(gSliders[i].label, buf);
}

static void SyncSlider(int i) {
    const Slider& s = gSliders[i];
    int pos = (int)std::lround((*s.value - s.lo) / (s.hi - s.lo) * 1000.0f);
    SendMessageW(s.track, TBM_SETPOS, TRUE, std::clamp(pos, 0, 1000));
    SetSliderLabel(i);
}

static void ApplyPreset(int p) {
    g.F = kPresets[p].F;
    g.K = kPresets[p].K;
    g.Du = 1.0f;
    g.Dv = 0.5f;
    g.dt = 1.0f;
    for (int i = 0; i < kSliderCount; ++i) if (gSliders[i].reaction) SyncSlider(i);
    SeedState(g.seedMode);
}

static void SetPaused(bool p) {
    g.paused = p;
    SendMessageW(g.pauseCheck, BM_SETCHECK, p ? BST_CHECKED : BST_UNCHECKED, 0);
}

static void SetWire(bool w) {
    g.wire = w;
    SendMessageW(g.wireCheck, BM_SETCHECK, w ? BST_CHECKED : BST_UNCHECKED, 0);
}

static void ResetCamera() {
    g.pitch = 0.75f;
    g.dist = g.surface == 0 ? 3.9f : 3.6f;
    g.centerX = g.centerY = 0.5f;
    g.zoom2D = 1.0f;
}

// combo index 0 = 2D image, 1..3 = 3D height field / torus / sphere
static void SetViewMode(int sel) {
    g.view2D = sel == 0;
    if (sel > 0) g.surface = sel - 1;
    SendMessageW(g.surfaceCombo, CB_SETCURSEL, sel, 0);
    g.orbiting = g.painting = false;
    ResetCamera();
}

static HWND MakeCtl(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
                    HFONT font = nullptr) {
    HWND hw = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y) - g.panelScroll, S(w), S(h),
                              g.panel, (HMENU)(INT_PTR)id, g.inst, nullptr);
    SendMessageW(hw, WM_SETFONT, (WPARAM)(font ? font : g.font), TRUE);
    return hw;
}

static HWND MakeCombo(const wchar_t* label, int x, int& y, int w, int id, std::initializer_list<const wchar_t*> items,
                      int sel) {
    MakeCtl(L"STATIC", label, SS_LEFT | SS_CENTERIMAGE, x, y, 96, 24, 0);
    HWND c = MakeCtl(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x + 96, y, w - 96, 300, id);
    for (auto it : items) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)it);
    SendMessageW(c, CB_SETCURSEL, sel, 0);
    y += 32;
    return c;
}

static void MakeSlider(int i, int x, int& y, int w) {
    Slider& s = gSliders[i];
    MakeCtl(L"STATIC", s.name, SS_LEFT | SS_CENTERIMAGE, x, y, 96, 26, 0);
    s.track = MakeCtl(TRACKBAR_CLASSW, L"", TBS_HORZ | TBS_NOTICKS | WS_TABSTOP, x + 92, y, w - 92 - 56, 26,
                      ID_SLIDER0 + i);
    SendMessageW(s.track, TBM_SETRANGE, TRUE, MAKELPARAM(0, 1000));
    SendMessageW(s.track, TBM_SETPAGESIZE, 0, 50);
    s.label = MakeCtl(L"STATIC", L"", SS_RIGHT | SS_CENTERIMAGE, x + w - 56, y, 56, 26, 0);
    SyncSlider(i);
    y += 30;
}

static void MakeHeader(const wchar_t* text, int x, int& y, int w) {
    y += 6;
    g.headers.push_back(MakeCtl(L"STATIC", text, SS_LEFT, x, y, w, 20, 0, g.bold));
    MakeCtl(L"STATIC", L"", SS_ETCHEDHORZ, x, y + 21, w, 2, 0);
    y += 28;
}

static const int kPanelW = 330;

static void CreateWidgets() {
    const int x = 14, w = kPanelW - 28;
    int y = 12;
    MakeCtl(L"STATIC", L"Gray-Scott Reaction–Diffusion", SS_LEFT, x, y, w, 26, 0, g.title);
    y += 32;

    MakeHeader(L"Reaction", x, y, w);
    g.presetCombo = MakeCombo(L"Preset", x, y, w, ID_PRESET, {}, 0);
    for (int p = 0; p < kPresetCount; ++p) SendMessageW(g.presetCombo, CB_ADDSTRING, 0, (LPARAM)kPresets[p].name);
    SendMessageW(g.presetCombo, CB_ADDSTRING, 0, (LPARAM)L"Custom");
    SendMessageW(g.presetCombo, CB_SETCURSEL, 0, 0);
    for (int i = 0; i <= 5; ++i) MakeSlider(i, x, y, w);

    MakeHeader(L"Display", x, y, w);
    g.surfaceCombo = MakeCombo(L"View", x, y, w, ID_SURFACE,
                               {L"2D image", L"3D height field", L"3D torus", L"3D sphere"},
                               g.view2D ? 0 : g.surface + 1);
    g.paletteCombo = MakeCombo(L"Palette", x, y, w, ID_PALETTE,
                               {L"Ocean", L"Magma", L"Viridis", L"Coral", L"Bone", L"Neon"}, g.palette);
    for (int i = 6; i <= 9; ++i) MakeSlider(i, x, y, w);
    g.wireCheck = MakeCtl(L"BUTTON", L"Wireframe", BS_AUTOCHECKBOX | WS_TABSTOP, x, y, w / 3, 24, ID_WIRE);
    g.pauseCheck = MakeCtl(L"BUTTON", L"Paused", BS_AUTOCHECKBOX | WS_TABSTOP, x + w / 3, y, w / 3, 24, ID_PAUSE);
    g.tileCheck = MakeCtl(L"BUTTON", L"Tile 2D", BS_AUTOCHECKBOX | WS_TABSTOP, x + 2 * w / 3, y, w / 3, 24, ID_TILE);
    SendMessageW(g.tileCheck, BM_SETCHECK, g.tile ? BST_CHECKED : BST_UNCHECKED, 0);
    y += 30;
    g.fullscreenButton = MakeCtl(L"BUTTON", L"Full screen  (F11)", BS_PUSHBUTTON | WS_TABSTOP, x, y + 2, w, 28,
                                 ID_FULLSCREEN);
    y += 38;

    MakeHeader(L"Simulation", x, y, w);
    g.gridCombo = MakeCombo(L"Grid", x, y, w, ID_GRID, {L"128 × 128", L"256 × 256", L"512 × 512"}, 1);
    g.seedCombo = MakeCombo(L"Seed", x, y, w, ID_SEED,
                            {L"Random spots", L"Centre square", L"Ring", L"Noise", L"Empty"}, g.seedMode);
    MakeSlider(10, x, y, w);
    int bw = (w - 12) / 3;
    MakeCtl(L"BUTTON", L"Reset", BS_PUSHBUTTON | WS_TABSTOP, x, y + 2, bw, 28, ID_RESET);
    MakeCtl(L"BUTTON", L"Clear", BS_PUSHBUTTON | WS_TABSTOP, x + bw + 6, y + 2, bw, 28, ID_CLEAR);
    MakeCtl(L"BUTTON", L"Add drops", BS_PUSHBUTTON | WS_TABSTOP, x + 2 * (bw + 6), y + 2, bw, 28, ID_DROPS);
    y += 40;

    g.status = MakeCtl(L"STATIC", L"", SS_LEFT, x, y, w, 36, 0);
    y += 42;
    MakeCtl(L"STATIC",
            L"3D: left-drag orbit  ·  2D: left-drag pan\n"
            L"Wheel: zoom  ·  Right-drag: paint (Shift: erase)\n"
            L"Space pause · R reset · D drops · W wire\n"
            L"M 2D/3D · F11 full screen · H hide panel\n"
            L"Esc: leave full screen",
            SS_LEFT, x, y, w, 90, 0);
    y += 98;
    g.panelContentH = S(y);
}

// ---------------------------------------------------------------------------
// Panel scrolling
// ---------------------------------------------------------------------------
static void PanelScrollTo(int pos) {
    RECT rc;
    GetClientRect(g.panel, &rc);
    int maxPos = std::max(0, g.panelContentH - (int)rc.bottom);
    pos = std::clamp(pos, 0, maxPos);
    int d = g.panelScroll - pos;
    if (d) {
        ScrollWindowEx(g.panel, 0, d, nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
        g.panelScroll = pos;
    }
    SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL, 0,
                     std::max(0, g.panelContentH - 1), (UINT)rc.bottom, g.panelScroll, 0};
    SetScrollInfo(g.panel, SB_VERT, &si, TRUE);
}

// ---------------------------------------------------------------------------
// Layout and full screen
// ---------------------------------------------------------------------------
static void Layout() {
    RECT rc;
    GetClientRect(g.main, &rc);
    int w = rc.right, h = rc.bottom;
    int pw = g.panelVisible ? S(kPanelW) + GetSystemMetrics(SM_CXVSCROLL) : 0;
    if (g.panel) {
        ShowWindow(g.panel, g.panelVisible ? SW_SHOW : SW_HIDE);
        if (g.panelVisible) MoveWindow(g.panel, 0, 0, pw, h, TRUE);
    }
    if (g.view) MoveWindow(g.view, pw, 0, std::max(1, w - pw), std::max(1, h), TRUE);
}

static void SetPanelVisible(bool v) {
    g.panelVisible = v;
    Layout();
    if (!v || GetFocus() == nullptr) SetFocus(g.view);
}

// Borderless window covering the whole monitor; the panel is hidden by default
// (H brings it back). Leaving restores the previous style and placement.
static void SetFullscreen(bool on) {
    if (on == g.fullscreen) return;
    if (on) {
        g.savedStyle = GetWindowLongW(g.main, GWL_STYLE);
        g.savedPlacement.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(g.main, &g.savedPlacement);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(g.main, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongW(g.main, GWL_STYLE, (g.savedStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        g.fullscreen = true;
        g.panelVisible = false;
        // One pixel taller than the monitor: an exact monitor-sized GL window gets
        // promoted to a direct-flip "fullscreen optimisation" surface, which leaves
        // stale/partial frames when the child view resizes. The extra row is off-screen.
        SetWindowPos(g.main, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top + 1, SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongW(g.main, GWL_STYLE, g.savedStyle);
        g.fullscreen = false;
        g.panelVisible = true;
        SetWindowPlacement(g.main, &g.savedPlacement);
        SetWindowPos(g.main, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    SetWindowTextW(g.fullscreenButton, g.fullscreen ? L"Exit full screen  (F11 / Esc)" : L"Full screen  (F11)");
    Layout();
    SetFocus(g.view);
}

// ---------------------------------------------------------------------------
// Window procedures
// ---------------------------------------------------------------------------
static LRESULT CALLBACK PanelProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_HSCROLL: {
        HWND t = (HWND)lp;
        for (int i = 0; i < kSliderCount; ++i) {
            Slider& s = gSliders[i];
            if (s.track != t) continue;
            int pos = (int)SendMessageW(t, TBM_GETPOS, 0, 0);
            float v = s.lo + (s.hi - s.lo) * pos / 1000.0f;
            if (s.decimals == 0) v = std::round(v);
            *s.value = v;
            SetSliderLabel(i);
            if (s.reaction) SendMessageW(g.presetCombo, CB_SETCURSEL, kPresetCount, 0);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (code == CBN_SELCHANGE) {
            int sel = (int)SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0);
            switch (id) {
            case ID_PRESET: if (sel >= 0 && sel < kPresetCount) ApplyPreset(sel); break;
            case ID_SURFACE: SetViewMode(sel); break;
            case ID_PALETTE: g.palette = sel; break;
            case ID_GRID: CreateSim(sel == 0 ? 128 : sel == 1 ? 256 : 512); SeedState(g.seedMode); break;
            case ID_SEED: g.seedMode = sel; SeedState(sel); break;
            }
        } else if (code == BN_CLICKED) {
            switch (id) {
            case ID_WIRE: g.wire = SendMessageW((HWND)lp, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
            case ID_PAUSE: g.paused = SendMessageW((HWND)lp, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
            case ID_TILE: g.tile = SendMessageW((HWND)lp, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
            case ID_FULLSCREEN: SetFullscreen(!g.fullscreen); break;
            case ID_RESET: SeedState(g.seedMode); break;
            case ID_CLEAR: SeedState(4); break;
            case ID_DROPS: AddDrops(); break;
            default: return 0;
            }
            SetFocus(g.view);  // keep keyboard shortcuts working after a click
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        HWND c = (HWND)lp;
        SetBkMode(dc, TRANSPARENT);
        COLORREF col = RGB(32, 34, 40);
        if (std::find(g.headers.begin(), g.headers.end(), c) != g.headers.end()) col = RGB(30, 96, 170);
        else if (c == g.status) col = RGB(96, 100, 110);
        SetTextColor(dc, col);
        return (LRESULT)g.panelBrush;
    }
    case WM_VSCROLL: {
        SCROLLINFO si = {sizeof(si), SIF_ALL};
        GetScrollInfo(hw, SB_VERT, &si);
        int pos = g.panelScroll;
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= S(24); break;
        case SB_LINEDOWN: pos += S(24); break;
        case SB_PAGEUP: pos -= (int)si.nPage; break;
        case SB_PAGEDOWN: pos += (int)si.nPage; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = g.panelContentH; break;
        }
        PanelScrollTo(pos);
        return 0;
    }
    case WM_MOUSEWHEEL:
        PanelScrollTo(g.panelScroll - GET_WHEEL_DELTA_WPARAM(wp) * S(48) / WHEEL_DELTA);
        return 0;
    case WM_SIZE:
        PanelScrollTo(g.panelScroll);
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

static LRESULT CALLBACK ViewProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hw, &ps);
        EndPaint(hw, &ps);
        Frame();
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetFocus(hw);
        SetCapture(hw);
        if (wp & MK_CONTROL) { g.painting = true; g.erasing = (wp & MK_SHIFT) != 0; }
        else g.orbiting = true;
        g.lastX = g.mouseX = GET_X_LPARAM(lp);
        g.lastY = g.mouseY = GET_Y_LPARAM(lp);
        return 0;
    case WM_RBUTTONDOWN:
        SetFocus(hw);
        SetCapture(hw);
        g.painting = true;
        g.erasing = (wp & MK_SHIFT) != 0;
        g.mouseX = GET_X_LPARAM(lp);
        g.mouseY = GET_Y_LPARAM(lp);
        return 0;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        g.mouseX = x; g.mouseY = y;
        if (g.orbiting && g.view2D) {  // pan
            RECT rc;
            GetClientRect(hw, &rc);
            float s = (float)std::max(1L, std::min(rc.right, rc.bottom)) * g.zoom2D;
            g.centerX -= (x - g.lastX) / s;
            g.centerY += (y - g.lastY) / s;
            if (g.tile) {  // keep the centre near the origin; the image repeats anyway
                g.centerX -= std::floor(g.centerX);
                g.centerY -= std::floor(g.centerY);
            }
        } else if (g.orbiting) {
            g.yaw -= (x - g.lastX) * 0.008f;
            g.pitch = std::clamp(g.pitch + (y - g.lastY) * 0.008f, -1.5f, 1.5f);
        }
        if (g.painting) g.erasing = (wp & MK_SHIFT) != 0;
        g.lastX = x; g.lastY = y;
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        g.orbiting = g.painting = false;
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        g.orbiting = g.painting = false;
        return 0;
    case WM_MOUSEWHEEL: {
        float steps = GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        if (g.view2D) {  // zoom about the cursor
            RECT rc;
            GetClientRect(hw, &rc);
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};  // wheel coordinates are screen-relative
            ScreenToClient(hw, &pt);
            float u0, v0, u1, v1;
            Screen2DToUV(pt.x, pt.y, rc.right, rc.bottom, u0, v0);
            g.zoom2D = std::clamp(g.zoom2D * std::pow(1.15f, steps), 0.2f, 24.0f);
            Screen2DToUV(pt.x, pt.y, rc.right, rc.bottom, u1, v1);
            g.centerX += u0 - u1;
            g.centerY += v0 - v1;
        } else {
            g.dist = std::clamp(g.dist * std::pow(0.88f, steps), 1.2f, 12.0f);
        }
        return 0;
    }
    case WM_KEYDOWN:
        switch (wp) {
        case 'M': SetViewMode(g.view2D ? g.surface + 1 : 0); break;
        case 'H': SetPanelVisible(!g.panelVisible); break;
        case VK_SPACE: SetPaused(!g.paused); break;
        case 'R': SeedState(g.seedMode); break;
        case 'D': AddDrops(); break;
        case 'W': SetWire(!g.wire); break;
        }
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

static LRESULT CALLBACK MainProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        Layout();
        return 0;
    case WM_GETMINMAXINFO: {
        auto mmi = (MINMAXINFO*)lp;
        mmi->ptMinTrackSize.x = S(kPanelW + 360);
        mmi->ptMinTrackSize.y = S(360);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    g.inst = inst;
    HDC sdc = GetDC(nullptr);
    g.dpi = GetDeviceCaps(sdc, LOGPIXELSY);
    ReleaseDC(nullptr, sdc);

    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    NONCLIENTMETRICSW ncm = {sizeof(ncm)};
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    g.font = CreateFontIndirectW(&ncm.lfMessageFont);
    LOGFONTW lf = ncm.lfMessageFont;
    lf.lfWeight = FW_SEMIBOLD;
    g.bold = CreateFontIndirectW(&lf);
    lf.lfHeight = lf.lfHeight * 13 / 10;
    lf.lfWeight = FW_BOLD;
    g.title = CreateFontIndirectW(&lf);
    g.panelBrush = CreateSolidBrush(RGB(248, 249, 251));

    WNDCLASSEXW wc = {sizeof(wc)};
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);

    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"GrayScott3DMain";
    wc.hbrBackground = g.panelBrush;
    RegisterClassExW(&wc);

    wc.lpfnWndProc = PanelProc;
    wc.lpszClassName = L"GrayScott3DPanel";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = ViewProc;
    wc.lpszClassName = L"GrayScott3DView";
    wc.style = CS_OWNDC;
    wc.hbrBackground = nullptr;
    wc.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    RegisterClassExW(&wc);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int ww = std::min(S(1400), (int)((wa.right - wa.left) * 0.92f));
    int wh = std::min(S(920), (int)((wa.bottom - wa.top) * 0.92f));
    g.main = CreateWindowExW(0, L"GrayScott3DMain", L"Gray-Scott Reaction–Diffusion 3D (OpenGL)",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, wa.left + ((wa.right - wa.left) - ww) / 2,
                             wa.top + ((wa.bottom - wa.top) - wh) / 2, ww, wh, nullptr, nullptr, inst, nullptr);
    g.panel = CreateWindowExW(WS_EX_CONTROLPARENT, L"GrayScott3DPanel", L"",
                              WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_CLIPCHILDREN, 0, 0, 10, 10, g.main, nullptr,
                              inst, nullptr);
    g.view = CreateWindowExW(0, L"GrayScott3DView", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10,
                             g.main, nullptr, inst, nullptr);

    InitGL();
    CreateWidgets();
    UpdateStatus(0, 0);

    RECT rc;
    GetClientRect(g.main, &rc);
    SendMessageW(g.main, WM_SIZE, 0, MAKELPARAM(rc.right, rc.bottom));
    ShowWindow(g.main, show);
    UpdateWindow(g.main);
    SetFocus(g.view);

    MSG msg;
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return (int)msg.wParam;
            // Window-wide shortcuts, whichever control has focus.
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_F11) { SetFullscreen(!g.fullscreen); continue; }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && g.fullscreen) { SetFullscreen(false); continue; }
            if (!IsDialogMessageW(g.main, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (IsIconic(g.main)) { Sleep(30); continue; }
        Frame();
    }
}
