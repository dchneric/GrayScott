// Gray-Scott reaction-diffusion, 2D, drawn directly by fragment shaders.
// Win32 + OpenGL 3.3 core, no third-party dependencies.
//
// The simulation runs on the GPU (ping-pong RG32F textures, 9-point Laplacian
// with optional anisotropic diffusion, toroidal wrap) on a grid with the
// monitor's aspect ratio: full screen resolution or an integer fraction of it.
// Feed/kill, pattern size and diffusion direction can vary across the grid,
// in the spirit of Karl Sims' Reaction-Diffusion Media Wall (Museum of
// Science, Boston). The display pass samples V with a cubic B-spline, maps it
// through a 256-entry colour ramp (smooth, or an anti-aliased threshold) and
// can add an embossed relief. A native Win32 side panel holds the widgets.
//
// Mouse: left-drag pan, wheel zoom, right-drag paint (Shift erases), Ctrl+left paint.
// Keys: Space pause, R reset, D drops, V reset view, N/P next/previous pattern,
// [ ] previous/next palette, S sharp edges, I invert, C hide cursor,
// H show/hide panel, F11 full screen, Esc leave full screen.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <GL/gl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// ---------------------------------------------------------------------------
// Minimal OpenGL 3.3 loader
// ---------------------------------------------------------------------------
typedef char GLchar;

#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_TEXTURE0 0x84C0
#define GL_RG 0x8227
#define GL_RG32F 0x8230
#define GL_CLAMP_TO_EDGE 0x812F

#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001

#define GL_FUNCS(X)                                                                         \
    X(void, glGenVertexArrays, (GLsizei n, GLuint * a))                                     \
    X(void, glBindVertexArray, (GLuint a))                                                  \
    X(GLuint, glCreateShader, (GLenum t))                                                   \
    X(void, glShaderSource, (GLuint s, GLsizei c, const GLchar* const* str, const GLint* len)) \
    X(void, glCompileShader, (GLuint s))                                                    \
    X(void, glGetShaderiv, (GLuint s, GLenum p, GLint * v))                                 \
    X(void, glGetShaderInfoLog, (GLuint s, GLsizei m, GLsizei * l, GLchar * log))           \
    X(GLuint, glCreateProgram, (void))                                                      \
    X(void, glAttachShader, (GLuint p, GLuint s))                                           \
    X(void, glLinkProgram, (GLuint p))                                                      \
    X(void, glGetProgramiv, (GLuint p, GLenum e, GLint * v))                                \
    X(void, glGetProgramInfoLog, (GLuint p, GLsizei m, GLsizei * l, GLchar * log))          \
    X(void, glDeleteShader, (GLuint s))                                                     \
    X(void, glUseProgram, (GLuint p))                                                       \
    X(GLint, glGetUniformLocation, (GLuint p, const GLchar* n))                             \
    X(void, glUniform1i, (GLint l, GLint v))                                                \
    X(void, glUniform1f, (GLint l, GLfloat v))                                              \
    X(void, glUniform2f, (GLint l, GLfloat a, GLfloat b))                                   \
    X(void, glUniform3f, (GLint l, GLfloat a, GLfloat b, GLfloat c))                        \
    X(void, glGenFramebuffers, (GLsizei n, GLuint * f))                                     \
    X(void, glBindFramebuffer, (GLenum t, GLuint f))                                        \
    X(void, glFramebufferTexture2D, (GLenum t, GLenum a, GLenum tt, GLuint tex, GLint lvl)) \
    X(GLenum, glCheckFramebufferStatus, (GLenum t))                                         \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint* f))                             \
    X(void, glActiveTexture, (GLenum t))

#define X(ret, name, args)                   \
    typedef ret(APIENTRY* PFN_##name) args; \
    static PFN_##name name = nullptr;
GL_FUNCS(X)
#undef X

typedef HGLRC(WINAPI* PFN_wglCreateContextAttribsARB)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* PFN_wglSwapIntervalEXT)(int);

static void Fail(const std::string& msg) {
    MessageBoxA(nullptr, msg.c_str(), "Gray-Scott", MB_ICONERROR | MB_OK);
    ExitProcess(1);
}

static void* GetGLProc(const char* name) {
    void* p = (void*)wglGetProcAddress(name);
    if (p == nullptr || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
        p = (void*)GetProcAddress(GetModuleHandleA("opengl32.dll"), name);
    return p;
}

static void LoadGL() {
#define X(ret, name, args)                               \
    name = (PFN_##name)GetGLProc(#name);                 \
    if (!name) Fail(std::string("Missing OpenGL function: ") + #name);
    GL_FUNCS(X)
#undef X
}

// ---------------------------------------------------------------------------
// Shaders
// ---------------------------------------------------------------------------
static const char* kFullscreenVS = R"(#version 330 core
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

// Per-cell diffusion orientation, stored as strength * (cos 2θ, sin 2θ).
// The simulation diffuses faster along θ than across it, so stripes follow the field.
static const char* kFieldFS = R"(#version 330 core
out vec4 o;
uniform vec2 grid;
uniform int mode;          // 0 none, 1 linear, 2 concentric, 3 random swirl
uniform float strength, angle, seed;
float hash(vec2 i) { return fract(sin(dot(i, vec2(127.1, 311.7)) + seed * 91.7) * 43758.5453); }
float pnoise(vec2 x, vec2 per) {   // value noise that tiles with period 'per'
    vec2 i = floor(x), f = x - i, u = f * f * (3.0 - 2.0 * f);
    float a = hash(mod(i, per)), b = hash(mod(i + vec2(1, 0), per));
    float c = hash(mod(i + vec2(0, 1), per)), d = hash(mod(i + vec2(1, 1), per));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}
void main() {
    vec2 uv = gl_FragCoord.xy / grid;
    vec2 q = (uv - 0.5) * vec2(grid.x / grid.y, 1.0);
    float th = angle, a = strength;
    if (mode == 0) a = 0.0;
    else if (mode == 2) { th += atan(q.y, q.x) + 1.5707963; a *= smoothstep(0.0, 0.03, length(q)); }
    else if (mode == 3) {
        vec2 per = max(vec2(1.0), floor(vec2(3.0 * grid.x / grid.y, 3.0) + 0.5));
        float n = 0.65 * pnoise(uv * per, per) + 0.35 * pnoise(uv * per * 2.0, per * 2.0);
        th += 9.42477796 * n;
    }
    o = vec4(a * cos(2.0 * th), a * sin(2.0 * th), 0.0, 1.0);
})";

// One explicit-Euler Gray-Scott step. R = U, G = V.
static const char* kSimFS = R"(#version 330 core
out vec4 o;
uniform sampler2D state;
uniform sampler2D field;
uniform float F, K, Du, Dv, dt, size, sizeVar;
uniform vec2 FK2;          // second pattern for the blend variations
uniform int variation;     // 0 none, 1 feed x kill map, 2 radial blend, 3 horizontal blend
uniform vec3 brush;        // xy = centre (uv), z = radius (fraction of grid height)
uniform int brushMode;     // 0 none, 1 add V (U = V = 0.5), 2 erase
uniform int useField;      // 0 when there is no orientation field
vec2 at(int x, int y) { return texelFetch(state, ivec2(x, y), 0).rg; }
void main() {
    ivec2 n = textureSize(state, 0);
    ivec2 p = ivec2(gl_FragCoord.xy);
    // Toroidal neighbours without a modulo per fetch.
    int x0 = p.x == 0 ? n.x - 1 : p.x - 1, x1 = p.x == n.x - 1 ? 0 : p.x + 1;
    int y0 = p.y == 0 ? n.y - 1 : p.y - 1, y1 = p.y == n.y - 1 ? 0 : p.y + 1;
    vec2 c = at(p.x, p.y);
    vec2 l = at(x0, p.y), r = at(x1, p.y), d = at(p.x, y0), u = at(p.x, y1);
    vec2 ld = at(x0, y0), rd = at(x1, y0), lu = at(x0, y1), ru = at(x1, y1);
    vec2 lap = -c + 0.2 * (l + r + d + u) + 0.05 * (ld + rd + lu + ru);   // ~0.3 * Laplacian
    // Anisotropy: diffusion across θ is reduced by the strength a, so the
    // pattern is stretched along θ by 1/sqrt(1-a) relative to across it and
    // stripes line up with the field. The reaction is slowed by sqrt(1-a) to
    // keep the overall pattern scale roughly unchanged.
    vec2 orient = useField == 1 ? texelFetch(field, p, 0).rg : vec2(0.0);
    float a = length(orient);
    float aniso = 1.0;
    if (a > 0.0) {
        vec2 xx = l + r - 2.0 * c, yy = d + u - 2.0 * c, xy = 0.25 * (ru - lu - rd + ld);
        vec2 along = 0.5 * a * (xx + yy) + 0.5 * orient.x * (xx - yy) + orient.y * xy;   // a * d²/ds² along θ
        lap = (1.0 - a) * lap + 0.3 * along;
        aniso = sqrt(1.0 - a);
    }
    vec2 uv = (vec2(p) + 0.5) / vec2(n);
    float aspect = float(n.x) / float(n.y);
    float rad = length((uv - 0.5) * vec2(aspect, 1.0));
    float f = F, k = K;
    if (variation == 1) {
        // Feed rises bottom to top; kill spans a band around the saddle-node
        // curve k = sqrt(F)/2 - F, where the interesting patterns live. The
        // band narrows at high feed, like the warped map on the exhibit.
        f = mix(0.008, 0.100, uv.y);
        k = 0.5 * sqrt(f) - f + (uv.x - 0.45) * mix(0.020, 0.007, uv.y);
    }
    else if (variation == 2) { float t = smoothstep(0.10, 0.42, rad); f = mix(F, FK2.x, t); k = mix(K, FK2.y, t); }
    else if (variation == 3) { float t = 0.5 - 0.5 * cos(6.2831853 * uv.x); f = mix(F, FK2.x, t); k = mix(K, FK2.y, t); }
    float s = max(0.45, size * exp2(sizeVar * (2.0 * rad - 0.5)));
    float rf = aniso / (s * s);   // slower reaction relative to diffusion = larger pattern
    float cu = c.r, cv = c.g, rr = cu * cv * cv;
    float nu = cu + dt * (Du * lap.r + rf * (-rr + f * (1.0 - cu)));
    float nv = cv + dt * (Dv * lap.g + rf * (rr - (f + k) * cv));
    if (brushMode != 0) {
        vec2 o2 = uv - brush.xy;
        o2 -= floor(o2 + 0.5);   // shortest toroidal offset
        o2.x *= aspect;
        float w = 1.0 - smoothstep(brush.z * 0.6, brush.z, length(o2));
        if (brushMode == 1) { nu = mix(nu, 0.5, w); nv = mix(nv, 0.5, w); }
        else                { nu = mix(nu, 1.0, w); nv = mix(nv, 0.0,  w); }
    }
    o = vec4(clamp(nu, 0.0, 1.0), clamp(nv, 0.0, 1.0), 0.0, 1.0);
})";

// Display: every screen pixel samples V directly (no mesh) with a cubic
// B-spline built from four bilinear taps, so edges stay smooth at any zoom.
static const char* kViewFS = R"(#version 330 core
out vec4 o;
uniform sampler2D state;
uniform sampler2D ramp;
uniform vec2 viewSize, center;   // center in uv
uniform float scale;             // screen pixels per grid cell
uniform int tile, smoothMode, sharp, invert;
uniform float level, contrast, relief, spec, size;
uniform vec3 lightDir, bg;
vec2 grid;
float bilin(vec2 cell) { return texture(state, cell / grid).g; }
float field(vec2 cell) {
    if (smoothMode == 0) return bilin(cell);
    vec2 t = cell - 0.5, i = floor(t), f = t - i;
    vec2 f2 = f * f, f3 = f2 * f;
    vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0;
    vec2 w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0;
    vec2 w2 = (1.0 + 3.0 * f + 3.0 * f2 - 3.0 * f3) / 6.0;
    vec2 w3 = f3 / 6.0;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 p0 = i - 0.5 + w1 / g0, p1 = i + 1.5 + w3 / g1;
    return g0.y * (g0.x * bilin(p0) + g1.x * bilin(vec2(p1.x, p0.y)))
         + g1.y * (g0.x * bilin(vec2(p0.x, p1.y)) + g1.x * bilin(p1));
}
void main() {
    grid = vec2(textureSize(state, 0));
    vec2 cell = center * grid + (gl_FragCoord.xy - 0.5 * viewSize) / scale;
    float v = field(cell);
    float t;
    if (sharp == 1) { float w = max(fwidth(v) * 0.75, 1e-5); t = smoothstep(level - w, level + w, v); }
    else t = clamp(0.5 + (v - level) * contrast * 2.5, 0.0, 1.0);
    if (invert == 1) t = 1.0 - t;
    vec3 col = texture(ramp, vec2(t * (255.0 / 256.0) + 0.5 / 256.0, 0.5)).rgb;
    if (relief > 0.0005) {
        // Bilinear central differences: 4 taps instead of 4 more B-spline lookups.
        float gx = 0.5 * (bilin(cell + vec2(1, 0)) - bilin(cell - vec2(1, 0)));
        float gy = 0.5 * (bilin(cell + vec2(0, 1)) - bilin(cell - vec2(0, 1)));
        float k = relief * 60.0 * size;
        vec3 nrm = normalize(vec3(-gx * k, -gy * k, 1.0));
        vec3 L = normalize(lightDir);
        float shade = clamp(0.3 + 0.7 * max(dot(nrm, L), 0.0) / max(L.z, 0.2), 0.0, 1.6);
        vec3 H = normalize(L + vec3(0.0, 0.0, 1.0));
        col = col * shade + vec3(pow(max(dot(nrm, H), 0.0), 56.0) * spec);
    }
    if (tile == 0 && (any(lessThan(cell, vec2(0.0))) || any(greaterThan(cell, grid)))) col = bg;
    o = vec4(col, 1.0);
})";

// ---------------------------------------------------------------------------
// Data: patterns and palettes
// ---------------------------------------------------------------------------
enum Orient { OR_NONE, OR_LINEAR, OR_CONCENTRIC, OR_RANDOM };
enum Variation { VAR_NONE, VAR_MAP, VAR_RADIAL, VAR_HORIZONTAL };
enum Seed { SEED_SPOTS, SEED_CENTRE, SEED_RING, SEED_NOISE, SEED_SPIRAL, SEED_EMPTY };

// Fields after F, K are optional. steps 0 keeps Steps/frame; seed -1 keeps the seed mode.
struct Preset {
    const wchar_t* name;
    float F, K;
    float size = 1.0f, Du = 1.0f, Dv = 0.5f, dt = 1.0f, steps = 0.0f;
    int orient = OR_NONE;
    float strength = 0.6f, dirDeg = 0.0f;
    int variation = VAR_NONE, blendTo = -1;
    float sizeVar = 0.0f;
    int seed = -1;
};
static const Preset kPresets[] = {
    // Classic Gray-Scott regimes (Pearson 1993 / Munafo's xmorphia map).
    {L"Coral growth", 0.0545f, 0.0620f},
    {L"Mitosis", 0.0367f, 0.0649f},
    {L"Fingerprints", 0.0370f, 0.0600f},
    {L"Solitons", 0.0300f, 0.0620f},
    {L"Pulsating solitons", 0.0250f, 0.0600f},
    {L"Worms", 0.0780f, 0.0610f},
    {L"Mazes", 0.0290f, 0.0570f},
    {L"Holes", 0.0390f, 0.0580f},
    {L"Chaos", 0.0260f, 0.0510f},
    {L"Chaos and holes", 0.0340f, 0.0560f},
    {L"Moving spots", 0.0140f, 0.0540f},
    {L"Spots and loops", 0.0180f, 0.0510f},
    {L"Spiral waves", 0.0140f, 0.0450f, 1, 1, .5f, 1, 0, OR_NONE, 0.6f, 0, VAR_NONE, -1, 0, SEED_SPIRAL},
    {L"U-Skate world", 0.0620f, 0.06093f},
    {L"Negative bubbles", 0.0980f, 0.0555f},
    // Natural patterns in the style of the Museum of Science media wall:
    // a stripe/spot regime plus pattern size and diffusion orientation.
    {L"Wall · Fingerprint whorls", 0.0545f, 0.0620f, 1.0f, 1, .5f, 1, 24, OR_RANDOM, 0.9f, 0, VAR_NONE, -1, 0, SEED_NOISE},
    {L"Wall · Tree rings", 0.0545f, 0.0620f, 1.0f, 1, .5f, 1, 32, OR_CONCENTRIC, 0.92f, 0, VAR_NONE, -1, 0, SEED_NOISE},
    {L"Wall · Sunburst rays", 0.0545f, 0.0620f, 1.0f, 1, .5f, 1, 32, OR_CONCENTRIC, 0.92f, 90, VAR_NONE, -1, 0, SEED_NOISE},
    {L"Wall · Spiral", 0.0545f, 0.0620f, 1.0f, 1, .5f, 1, 32, OR_CONCENTRIC, 0.92f, 45, VAR_NONE, -1, 0, SEED_NOISE},
    {L"Wall · Zebra stripes", 0.0545f, 0.0620f, 1.1f, 1, .5f, 1, 24, OR_LINEAR, 0.92f, 90, VAR_NONE, -1, 0, SEED_NOISE},
    {L"Wall · Brain coral", 0.0545f, 0.0620f, 1.8f, 1, .5f, 1, 32, OR_NONE, 0.6f, 0, VAR_NONE, -1, 0, SEED_CENTRE},
    {L"Wall · Cheetah spots", 0.0350f, 0.0650f, 1.5f, 1, .5f, 1, 24, OR_NONE, 0.6f, 0, VAR_NONE, -1, 0, SEED_SPOTS},
    {L"Wall · Pattern map (feed × kill)", 0.0370f, 0.0600f, 1.0f, 1, .5f, 1, 24, OR_NONE, 0.6f, 0, VAR_MAP, -1, 0, SEED_NOISE},
    {L"Wall · Cells to coral (radial)", 0.0367f, 0.0649f, 1.2f, 1, .5f, 1, 24, OR_NONE, 0.6f, 0, VAR_RADIAL, 0, 0, SEED_NOISE},
    {L"Wall · Size gradient", 0.0545f, 0.0620f, 1.2f, 1, .5f, 1, 24, OR_NONE, 0.6f, 0, VAR_NONE, -1, 1.2f, SEED_NOISE},
    {L"Wall · Spots to stripes (bands)", 0.0300f, 0.0620f, 1.2f, 1, .5f, 1, 24, OR_NONE, 0.6f, 0, VAR_HORIZONTAL, 2, 0, SEED_NOISE},
    {L"My pattern", 0.0212f, 0.0526f, 1.0f, 0.60f, 0.39f, 0.56f, 42.0f},
};
static const int kPresetCount = (int)(sizeof(kPresets) / sizeof(kPresets[0]));

// Colour ramps: evenly spaced sRGB stops (0xRRGGBB). An empty list is the
// custom two-colour ramp. 'sharp' palettes switch on the threshold look.
struct Palette { const wchar_t* name; bool sharp; std::vector<uint32_t> c; };
static const std::vector<Palette> kPalettes = {
    {L"UI · Tokyo Night", false, {0x1A1B26, 0x24283B, 0x3D59A1, 0x7AA2F7, 0xBB9AF7, 0xC0CAF5}},
    {L"UI · Nord", false, {0x2E3440, 0x3B4252, 0x5E81AC, 0x88C0D0, 0xECEFF4}},
    {L"UI · Dracula", false, {0x282A36, 0x44475A, 0x6272A4, 0xBD93F9, 0xFF79C6, 0xF8F8F2}},
    {L"UI · Catppuccin Mocha", false, {0x1E1E2E, 0x313244, 0x89B4FA, 0xCBA6F7, 0xF5C2E7, 0xF5E0DC}},
    {L"UI · Rosé Pine", false, {0x191724, 0x26233A, 0x31748F, 0xEB6F92, 0xF6C177, 0xE0DEF4}},
    {L"UI · Solarized", false, {0x002B36, 0x073642, 0x268BD2, 0x2AA198, 0xEEE8D5, 0xFDF6E3}},
    {L"UI · Gruvbox", false, {0x282828, 0x3C3836, 0x458588, 0x98971A, 0xD79921, 0xFBF1C7}},
    {L"UI · One Dark", false, {0x282C34, 0x3E4451, 0x61AFEF, 0xC678DD, 0xE5C07B}},
    {L"UI · GitHub Dark", false, {0x0D1117, 0x161B22, 0x1F6FEB, 0x58A6FF, 0xC9D1D9, 0xF0F6FC}},
    {L"UI · Material Teal", false, {0x263238, 0x00695C, 0x26A69A, 0x80CBC4, 0xE0F2F1}},
    {L"UI · Synthwave", false, {0x241B2F, 0x495495, 0xF92AAD, 0xFF8B39, 0xFEDE5D}},
    {L"UI · Sunset", false, {0x0F172A, 0x4C1D95, 0xDB2777, 0xF97316, 0xFDE68A}},
    {L"UI · Sky", false, {0x0F172A, 0x1E3A8A, 0x0284C7, 0x38BDF8, 0xE0F2FE}},
    {L"UI · Emerald", false, {0x022C22, 0x065F46, 0x10B981, 0x6EE7B7, 0xECFDF5}},
    {L"UI · Aurora", false, {0x0B1020, 0x1E3A8A, 0x7C3AED, 0x22D3EE, 0xA3E635}},
    {L"Light · Paper", false, {0xFAFAF9, 0xE7E5E4, 0xA8A29E, 0x44403C, 0x1C1917}},
    {L"Light · Lavender", false, {0xFAF5FF, 0xE9D5FF, 0xA78BFA, 0x7C3AED, 0x2E1065}},
    {L"Light · Mint", false, {0xF0FDF4, 0xBBF7D0, 0x34D399, 0x059669, 0x064E3B}},
    {L"Light · Peach", false, {0xFFF7ED, 0xFED7AA, 0xFB923C, 0xEA580C, 0x7C2D12}},
    {L"Light · Sky", false, {0xF0F9FF, 0xBAE6FD, 0x38BDF8, 0x0369A1, 0x0C4A6E}},
    {L"Science · Viridis", false, {0x440154, 0x3B528B, 0x21918C, 0x5EC962, 0xFDE725}},
    {L"Science · Inferno", false, {0x000004, 0x420A68, 0x932667, 0xDD513A, 0xFCA50A, 0xFCFFA4}},
    {L"Science · Magma", false, {0x0A0517, 0x751A75, 0xF56B38, 0xFFED9E}},
    {L"Science · Ocean", false, {0x050D1F, 0x004D75, 0x33C2CC, 0xEDFAFF}},
    {L"Science · Coral", false, {0xF5E8D1, 0xF59E75, 0xCC3342, 0x570D26}},
    {L"Science · Neon", false, {0x050012, 0x0080EB, 0xEB1FCC, 0xFFFFE0}},
    {L"Mono · Grayscale", false, {0x000000, 0xFFFFFF}},
    {L"Mono · Graphite", false, {0x1D1D1F, 0x86868B, 0xF5F5F7}},
    {L"Mono · Black & white", true, {0x000000, 0xFFFFFF}},
    {L"Mono · Ink & paper", true, {0x1C1917, 0xF5F0E6}},
    {L"Duo · Blueprint", true, {0x0B3D91, 0xE8F1FF}},
    {L"Duo · Indigo / amber", false, {0x312E81, 0xFBBF24}},
    {L"Duo · Teal / coral", false, {0x134E4A, 0xFB7185}},
    {L"Duo · Two colour (custom)", false, {}},
};
static const int kCustomPalette = (int)kPalettes.size() - 1;

static const int kDivs[] = {1, 2, 3, 4, 6, 8};
static const int kDivCount = (int)(sizeof(kDivs) / sizeof(kDivs[0]));

// ---------------------------------------------------------------------------
// Application state
// ---------------------------------------------------------------------------
enum {
    ID_PRESET = 100, ID_ORIENT, ID_VARIATION, ID_BLEND, ID_PALETTE, ID_GRID, ID_SEED,
    ID_RESEED = 120, ID_SHARP, ID_INVERT, ID_SMOOTH, ID_TILE, ID_HIDECURSOR, ID_PAUSE,
    ID_COLOR1 = 140, ID_COLOR2, ID_FULLSCREEN, ID_RESETVIEW, ID_RESET, ID_CLEAR, ID_DROPS,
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
    HBRUSH panelBrush = nullptr, swatchBrush[2] = {nullptr, nullptr};
    int panelScroll = 0, panelContentH = 0;
    std::vector<HWND> headers;

    // Pattern
    float F = 0.0545f, K = 0.062f, size = 1.0f, Du = 1.0f, Dv = 0.5f, dt = 1.0f, steps = 12.0f;
    int orient = OR_NONE, variation = VAR_NONE, blendTo = 1;
    float strength = 0.6f, dirDeg = 0.0f, sizeVar = 0.0f;
    bool reseed = true;
    // Colour
    int palette = 0;
    bool sharp = false, invert = false;
    float level = 0.2f, contrast = 1.0f;
    COLORREF color[2] = {RGB(15, 23, 42), RGB(56, 189, 248)};
    // Display
    float relief = 0.12f, lightAz = 40.0f, spec = 0.35f;
    bool smooth = true, tile = true, hideCursor = false;
    // Simulation
    float brush = 0.02f;
    int seedMode = SEED_SPOTS, gridDiv = 2;   // 1/3 of the screen resolution
    bool paused = false;
    int monW = 1920, monH = 1080, gw = 960, gh = 540;
    float noiseSeed = 0.37f;

    // Window state
    bool fullscreen = false, panelVisible = true;
    LONG savedStyle = 0;
    WINDOWPLACEMENT savedPlacement = {sizeof(WINDOWPLACEMENT)};

    // View / mouse
    float centerX = 0.5f, centerY = 0.5f, zoom = 1.0f;
    bool panning = false, painting = false, erasing = false;
    int lastX = 0, lastY = 0, mouseX = 0, mouseY = 0;

    // GL objects
    GLuint progSim = 0, progField = 0, progView = 0, vao = 0;
    GLuint stateTex[2] = {0, 0}, stateFbo[2] = {0, 0}, fieldTex = 0, fieldFbo = 0, rampTex = 0;
    int cur = 0;

    // Widgets
    HWND presetCombo = nullptr, orientCombo = nullptr, variationCombo = nullptr, blendCombo = nullptr,
         paletteCombo = nullptr, gridCombo = nullptr, seedCombo = nullptr;
    HWND reseedCheck = nullptr, sharpCheck = nullptr, invertCheck = nullptr, smoothCheck = nullptr,
         tileCheck = nullptr, cursorCheck = nullptr, pauseCheck = nullptr;
    HWND swatch[2] = {nullptr, nullptr}, fullscreenButton = nullptr, status = nullptr;

    long long stepsDone = 0;
    std::mt19937 rng{std::random_device{}()};
} g;

struct Slider {
    const wchar_t* name;
    float* value;
    float lo, hi;
    int decimals;
    bool pattern;   // moving it turns the Pattern combo to "Custom"
    HWND track, label;
};

enum {
    SL_F, SL_K, SL_SIZE, SL_DU, SL_DV, SL_DT, SL_STEPS, SL_STRENGTH, SL_DIR, SL_SIZEVAR,
    SL_LEVEL, SL_CONTRAST, SL_RELIEF, SL_LIGHT, SL_SPEC, SL_BRUSH,
};
static Slider gSliders[] = {
    {L"Feed  F", &g.F, 0.0f, 0.10f, 4, true, nullptr, nullptr},
    {L"Kill  k", &g.K, 0.03f, 0.075f, 4, true, nullptr, nullptr},
    {L"Size", &g.size, 0.5f, 3.0f, 2, true, nullptr, nullptr},
    {L"Diffusion U", &g.Du, 0.10f, 1.0f, 2, true, nullptr, nullptr},
    {L"Diffusion V", &g.Dv, 0.05f, 0.60f, 2, true, nullptr, nullptr},
    {L"Time step", &g.dt, 0.10f, 1.40f, 2, true, nullptr, nullptr},
    {L"Steps / frame", &g.steps, 1.0f, 64.0f, 0, false, nullptr, nullptr},
    {L"Strength", &g.strength, 0.0f, 0.95f, 2, true, nullptr, nullptr},
    {L"Direction °", &g.dirDeg, 0.0f, 180.0f, 0, true, nullptr, nullptr},
    {L"Size variation", &g.sizeVar, -1.5f, 1.5f, 2, true, nullptr, nullptr},
    {L"Level", &g.level, 0.02f, 0.45f, 3, false, nullptr, nullptr},
    {L"Contrast", &g.contrast, 0.25f, 4.0f, 2, false, nullptr, nullptr},
    {L"Relief", &g.relief, 0.0f, 0.60f, 2, false, nullptr, nullptr},
    {L"Light angle", &g.lightAz, 0.0f, 360.0f, 0, false, nullptr, nullptr},
    {L"Specular", &g.spec, 0.0f, 1.50f, 2, false, nullptr, nullptr},
    {L"Brush size", &g.brush, 0.005f, 0.10f, 3, false, nullptr, nullptr},
};
static const int kSliderCount = (int)(sizeof(gSliders) / sizeof(gSliders[0]));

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

static GLuint LinkProgram(const char* vs, const char* fs, const char* name) {
    GLuint v = CompileShader(GL_VERTEX_SHADER, vs, name);
    GLuint f = CompileShader(GL_FRAGMENT_SHADER, fs, name);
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

static void MakeTarget(GLuint& tex, GLuint& fbo, int w, int h, GLint filter, GLint wrap) {
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, w, h, 0, GL_RG, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Fail("RG32F render target is not supported by this GPU/driver.");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void GridSizeFor(int div, int& w, int& h) {
    GLint maxTex = 4096;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
    w = std::clamp((g.monW + div / 2) / div, 16, (int)maxTex);
    h = std::clamp((g.monH + div / 2) / div, 16, (int)maxTex);
}

// The grid has the monitor's aspect ratio: full resolution / kDivs[divIndex].
static void CreateSim(int divIndex) {
    if (g.stateTex[0]) {
        glDeleteTextures(2, g.stateTex);
        glDeleteFramebuffers(2, g.stateFbo);
        glDeleteTextures(1, &g.fieldTex);
        glDeleteFramebuffers(1, &g.fieldFbo);
    }
    g.gridDiv = divIndex;
    GridSizeFor(kDivs[divIndex], g.gw, g.gh);
    g.cur = 0;
    for (int i = 0; i < 2; ++i) MakeTarget(g.stateTex[i], g.stateFbo[i], g.gw, g.gh, GL_LINEAR, GL_REPEAT);
    MakeTarget(g.fieldTex, g.fieldFbo, g.gw, g.gh, GL_NEAREST, GL_CLAMP_TO_EDGE);
}

static void UploadState(const std::vector<float>& d) {
    glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, g.gw, g.gh, GL_RG, GL_FLOAT, d.data());
}

static void BuildRamp() {
    std::vector<uint32_t> stops = kPalettes[g.palette].c;
    if (stops.empty())
        for (COLORREF c : g.color) stops.push_back(((uint32_t)GetRValue(c) << 16) | (GetGValue(c) << 8) | GetBValue(c));
    unsigned char px[256 * 3];
    int n = (int)stops.size();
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
    if (!g.rampTex) {
        glGenTextures(1, &g.rampTex);
        glBindTexture(GL_TEXTURE_2D, g.rampTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, g.rampTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 256, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, px);
}

// ---------------------------------------------------------------------------
// Seeding
// ---------------------------------------------------------------------------
// Seeded cells get U = 0.5, V = 0.5. V = 0.25 decays at high feed (worms,
// negative bubbles), where U*V^2 < (F + k)*V.
static const float kSeedV = 0.5f;

static void SetCell(std::vector<float>& d, int x, int y, float u, float v) {
    x = (x % g.gw + g.gw) % g.gw;
    y = (y % g.gh + g.gh) % g.gh;
    size_t i = ((size_t)y * g.gw + x) * 2;
    d[i] = u;
    d[i + 1] = v;
}

static void SeedDisk(std::vector<float>& d, float cx, float cy, float r) {
    std::uniform_real_distribution<float> N(-0.05f, 0.05f);
    int R = (int)std::ceil(r);
    for (int dy = -R; dy <= R; ++dy)
        for (int dx = -R; dx <= R; ++dx)
            if (dx * dx + dy * dy <= r * r) SetCell(d, (int)cx + dx, (int)cy + dy, 0.5f + N(g.rng), kSeedV + N(g.rng));
}

// Seeds must be comparable to the pattern's feature size or they fade away:
// Size and a strong orientation (slower reaction) both enlarge the features.
static float SeedScale() {
    float s = g.size;
    if (g.orient != OR_NONE) s /= std::pow(std::max(0.05f, 1.0f - g.strength), 0.25f);
    return std::max(1.0f, s);
}

static void SeedState(int mode) {
    int W = g.gw, H = g.gh;
    std::vector<float> d((size_t)W * H * 2);
    for (size_t i = 0; i < d.size(); i += 2) { d[i] = 1.0f; d[i + 1] = 0.0f; }
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    float sz = SeedScale();
    switch (mode) {
    case SEED_SPOTS: {
        int count = std::max(8, (int)(22.0f * W * H / (65536.0f * sz * sz)));
        for (int k = 0; k < count; ++k) SeedDisk(d, U(g.rng) * W, U(g.rng) * H, sz * (2.0f + 4.5f * U(g.rng)));
        break;
    }
    case SEED_CENTRE: {
        int s = (int)(9 * sz);
        for (int y = -s; y < s; ++y)
            for (int x = -s; x < s; ++x) SetCell(d, W / 2 + x, H / 2 + y, 0.5f, kSeedV);
        break;
    }
    case SEED_RING: {
        float r0 = H * 0.3f, w = 1.5f * sz;
        std::uniform_real_distribution<float> N(-0.05f, 0.05f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                if (std::fabs(std::hypot(x - W * 0.5f, y - H * 0.5f) - r0) < w)
                    SetCell(d, x, y, 0.5f + N(g.rng), kSeedV + N(g.rng));
        break;
    }
    case SEED_NOISE: {
        int b = std::max(3, (int)(4 * sz));
        for (int y = 0; y < H; y += b)
            for (int x = 0; x < W; x += b)
                if (U(g.rng) < 0.15f)
                    for (int yy = y; yy < std::min(H, y + b); ++yy)
                        for (int xx = x; xx < std::min(W, x + b); ++xx) SetCell(d, xx, yy, 0.5f, kSeedV);
        break;
    }
    case SEED_SPIRAL: {
        // Broken wave segments: an excited band with depleted substrate (U low)
        // on one side, so each front travels one way and its free ends curl
        // into spirals. Needed in excitable regimes, where closed fronts annihilate.
        int count = std::max(3, W * H / 150000);
        float len = H * 0.22f, w = 2.0f * sz, back = 14.0f * sz;
        for (int k = 0; k < count; ++k) {
            float cx = U(g.rng) * W, cy = U(g.rng) * H, a = U(g.rng) * 6.2831853f;
            float dx = std::cos(a), dy = std::sin(a);
            int R = (int)(len + back + w) + 1;
            for (int y = -R; y <= R; ++y)
                for (int x = -R; x <= R; ++x) {
                    float s = x * dx + y * dy, t = -x * dy + y * dx;
                    if (s < 0 || s > len) continue;
                    if (std::fabs(t) < w) SetCell(d, (int)cx + x, (int)cy + y, 0.5f, kSeedV);
                    else if (t < -w && t > -w - back) SetCell(d, (int)cx + x, (int)cy + y, 0.15f, 0.0f);
                }
        }
        break;
    }
    default: break;
    }
    UploadState(d);
    g.stepsDone = 0;
}

static void AddDrops() {
    std::vector<float> d((size_t)g.gw * g.gh * 2);
    glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RG, GL_FLOAT, d.data());
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    float sz = SeedScale();
    int count = 6 + g.gw * g.gh / 200000;
    for (int k = 0; k < count; ++k)
        SeedDisk(d, U(g.rng) * g.gw, U(g.rng) * g.gh, sz * (3.0f + 4.0f * U(g.rng)));
    UploadState(d);
}

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------
// The grid covers the view (cropping the longer side); zoom 1 = cover.
static float PixelsPerCell(int w, int h) { return std::max(w / (float)g.gw, h / (float)g.gh) * g.zoom; }

static void ScreenToUV(int mx, int my, int w, int h, float& u, float& v) {
    float s = PixelsPerCell(w, h);
    u = g.centerX + (mx + 0.5f - 0.5f * w) / (s * g.gw);
    v = g.centerY + (0.5f * h - (my + 0.5f)) / (s * g.gh);
}

static void UpdateStatus(float fps, float stepsPerSec) {
    wchar_t buf[256];
    swprintf(buf, 256, L"%.0f FPS   ·   %d × %d grid\n%.0f steps/s   ·   %s", fps, g.gw, g.gh, stepsPerSec,
             g.paused ? L"paused" : L"running");
    SetWindowTextW(g.status, buf);
}

static void Frame() {
    if (!g.glReady) return;
    static LARGE_INTEGER freq{}, statT{};
    static int frames = 0;
    static long long statSteps = 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!freq.QuadPart) { QueryPerformanceFrequency(&freq); statT = now; }

    RECT rc;
    GetClientRect(g.view, &rc);
    int w = std::max(1, (int)rc.right), h = std::max(1, (int)rc.bottom);

    int brushMode = 0;
    float bu = 0, bv = 0;
    if (g.painting) {
        float u, v;
        ScreenToUV(g.mouseX, g.mouseY, w, h, u, v);
        if (g.tile || (u >= 0 && u <= 1 && v >= 0 && v <= 1)) {
            brushMode = g.erasing ? 2 : 1;
            bu = u - std::floor(u);
            bv = v - std::floor(v);
        }
    }

    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(g.vao);
    int steps = g.paused ? (brushMode ? 1 : 0) : (int)g.steps;
    if (steps > 0) {
        glViewport(0, 0, g.gw, g.gh);
        // Orientation field (cheap: one pass at grid resolution).
        glBindFramebuffer(GL_FRAMEBUFFER, g.fieldFbo);
        glUseProgram(g.progField);
        glUniform2f(Loc(g.progField, "grid"), (float)g.gw, (float)g.gh);
        glUniform1i(Loc(g.progField, "mode"), g.orient);
        glUniform1f(Loc(g.progField, "strength"), g.strength);
        glUniform1f(Loc(g.progField, "angle"), g.dirDeg * 3.14159265f / 180.0f);
        glUniform1f(Loc(g.progField, "seed"), g.noiseSeed);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        const Preset& b = kPresets[g.blendTo];
        glUseProgram(g.progSim);
        glUniform1i(Loc(g.progSim, "state"), 0);
        glUniform1i(Loc(g.progSim, "field"), 1);
        glUniform1f(Loc(g.progSim, "F"), g.F);
        glUniform1f(Loc(g.progSim, "K"), g.K);
        glUniform1f(Loc(g.progSim, "Du"), g.Du);
        glUniform1f(Loc(g.progSim, "Dv"), g.Dv);
        glUniform1f(Loc(g.progSim, "dt"), g.paused ? 0.0f : g.dt);
        glUniform1f(Loc(g.progSim, "size"), g.size);
        glUniform1f(Loc(g.progSim, "sizeVar"), g.sizeVar);
        glUniform2f(Loc(g.progSim, "FK2"), b.F, b.K);
        glUniform1i(Loc(g.progSim, "variation"), g.variation);
        glUniform1i(Loc(g.progSim, "useField"), g.orient != OR_NONE && g.strength > 0.0f ? 1 : 0);
        glUniform3f(Loc(g.progSim, "brush"), bu, bv, g.brush);
        GLint bmLoc = Loc(g.progSim, "brushMode");
        glActiveTexture(GL_TEXTURE0 + 1);
        glBindTexture(GL_TEXTURE_2D, g.fieldTex);
        glActiveTexture(GL_TEXTURE0);
        for (int i = 0; i < steps; ++i) {
            glBindFramebuffer(GL_FRAMEBUFFER, g.stateFbo[1 - g.cur]);
            glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
            glUniform1i(bmLoc, i == 0 ? brushMode : 0);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            g.cur = 1 - g.cur;
        }
        if (!g.paused) { g.stepsDone += steps; statSteps += steps; }
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glUseProgram(g.progView);
    glActiveTexture(GL_TEXTURE0 + 1);
    glBindTexture(GL_TEXTURE_2D, g.rampTex);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g.stateTex[g.cur]);
    glUniform1i(Loc(g.progView, "state"), 0);
    glUniform1i(Loc(g.progView, "ramp"), 1);
    glUniform2f(Loc(g.progView, "viewSize"), (float)w, (float)h);
    glUniform2f(Loc(g.progView, "center"), g.centerX, g.centerY);
    glUniform1f(Loc(g.progView, "scale"), PixelsPerCell(w, h));
    glUniform1i(Loc(g.progView, "tile"), g.tile ? 1 : 0);
    glUniform1i(Loc(g.progView, "smoothMode"), g.smooth ? 1 : 0);
    glUniform1i(Loc(g.progView, "sharp"), g.sharp ? 1 : 0);
    glUniform1i(Loc(g.progView, "invert"), g.invert ? 1 : 0);
    glUniform1f(Loc(g.progView, "level"), g.level);
    glUniform1f(Loc(g.progView, "contrast"), g.contrast);
    glUniform1f(Loc(g.progView, "relief"), g.relief);
    glUniform1f(Loc(g.progView, "spec"), g.spec);
    glUniform1f(Loc(g.progView, "size"), g.size);
    float az = g.lightAz * 3.14159265f / 180.0f, el = 0.95f;
    glUniform3f(Loc(g.progView, "lightDir"), std::cos(az) * std::cos(el), std::sin(az) * std::cos(el), std::sin(el));
    glUniform3f(Loc(g.progView, "bg"), 0.043f, 0.051f, 0.071f);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    SwapBuffers(g.dc);

    ++frames;
    float el2 = (float)(now.QuadPart - statT.QuadPart) / (float)freq.QuadPart;
    if (el2 >= 0.5f) {
        UpdateStatus(frames / el2, statSteps / el2);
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

    g.progField = LinkProgram(kFullscreenVS, kFieldFS, "orientation field");
    g.progSim = LinkProgram(kFullscreenVS, kSimFS, "simulation");
    g.progView = LinkProgram(kFullscreenVS, kViewFS, "view");
    glGenVertexArrays(1, &g.vao);

    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(MonitorFromWindow(g.main, MONITOR_DEFAULTTONEAREST), &mi);
    g.monW = mi.rcMonitor.right - mi.rcMonitor.left;
    g.monH = mi.rcMonitor.bottom - mi.rcMonitor.top;
    CreateSim(g.gridDiv);
    SeedState(g.seedMode);
    BuildRamp();
    g.glReady = true;
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------
static void SetCheck(HWND c, bool on) { SendMessageW(c, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }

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

static void MarkCustom() { SendMessageW(g.presetCombo, CB_SETCURSEL, kPresetCount, 0); }

static void ApplyPreset(int p) {
    p = (p % kPresetCount + kPresetCount) % kPresetCount;
    const Preset& P = kPresets[p];
    g.F = P.F; g.K = P.K; g.size = P.size;
    g.Du = P.Du; g.Dv = P.Dv; g.dt = P.dt;
    if (P.steps > 0.0f) g.steps = P.steps;
    g.orient = P.orient; g.strength = P.strength; g.dirDeg = P.dirDeg;
    g.variation = P.variation; g.sizeVar = P.sizeVar;
    if (P.blendTo >= 0) g.blendTo = P.blendTo;
    if (P.seed >= 0) g.seedMode = P.seed;
    for (int i = 0; i < kSliderCount; ++i) SyncSlider(i);
    SendMessageW(g.presetCombo, CB_SETCURSEL, p, 0);
    SendMessageW(g.orientCombo, CB_SETCURSEL, g.orient, 0);
    SendMessageW(g.variationCombo, CB_SETCURSEL, g.variation, 0);
    SendMessageW(g.blendCombo, CB_SETCURSEL, g.blendTo, 0);
    SendMessageW(g.seedCombo, CB_SETCURSEL, g.seedMode, 0);
    if (g.reseed) SeedState(g.seedMode);
}

static int CurrentPreset() {
    int sel = (int)SendMessageW(g.presetCombo, CB_GETCURSEL, 0, 0);
    return sel >= 0 && sel < kPresetCount ? sel : -1;
}

static void SetPalette(int p) {
    int n = (int)kPalettes.size();
    g.palette = (p % n + n) % n;
    g.sharp = kPalettes[g.palette].sharp;
    SetCheck(g.sharpCheck, g.sharp);
    SendMessageW(g.paletteCombo, CB_SETCURSEL, g.palette, 0);
    BuildRamp();
}

static void PickColor(int which) {
    static COLORREF custom[16] = {RGB(15, 23, 42), RGB(56, 189, 248), RGB(250, 250, 249), RGB(28, 25, 23),
                                  RGB(124, 58, 237), RGB(236, 72, 153), RGB(16, 185, 129), RGB(245, 158, 11)};
    CHOOSECOLORW cc = {sizeof(cc)};
    cc.hwndOwner = g.main;
    cc.rgbResult = g.color[which];
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return;
    g.color[which] = cc.rgbResult;
    if (g.swatchBrush[which]) DeleteObject(g.swatchBrush[which]);
    g.swatchBrush[which] = CreateSolidBrush(cc.rgbResult);
    InvalidateRect(g.swatch[which], nullptr, TRUE);
    SetPalette(kCustomPalette);
}

static void SetPaused(bool p) { g.paused = p; SetCheck(g.pauseCheck, p); }

static void ApplyCursor() {
    POINT pt;
    GetCursorPos(&pt);
    if (WindowFromPoint(pt) == g.view) SetCursor(g.hideCursor ? nullptr : LoadCursorW(nullptr, IDC_CROSS));
}

static void SetHideCursor(bool on) {
    g.hideCursor = on;
    SetCheck(g.cursorCheck, on);
    ApplyCursor();
}

static void ResetView() {
    g.centerX = g.centerY = 0.5f;
    g.zoom = 1.0f;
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
    HWND c = MakeCtl(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x + 96, y, w - 96, 400, id);
    for (auto it : items) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)it);
    SendMessageW(c, CB_SETMINVISIBLE, 18, 0);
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

static HWND MakeCheck(const wchar_t* text, int x, int y, int w, int id, bool on) {
    HWND c = MakeCtl(L"BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP, x, y, w, 24, id);
    SetCheck(c, on);
    return c;
}

static const int kPanelW = 340;

static void CreateWidgets() {
    const int x = 14, w = kPanelW - 28, w3 = w / 3;
    int y = 12;
    MakeCtl(L"STATIC", L"Gray-Scott Reaction–Diffusion", SS_LEFT, x, y, w, 26, 0, g.title);
    y += 32;

    MakeHeader(L"Pattern", x, y, w);
    g.presetCombo = MakeCombo(L"Pattern", x, y, w, ID_PRESET, {}, 0);
    for (int p = 0; p < kPresetCount; ++p) SendMessageW(g.presetCombo, CB_ADDSTRING, 0, (LPARAM)kPresets[p].name);
    SendMessageW(g.presetCombo, CB_ADDSTRING, 0, (LPARAM)L"Custom");
    SendMessageW(g.presetCombo, CB_SETCURSEL, 0, 0);
    for (int i = SL_F; i <= SL_STEPS; ++i) MakeSlider(i, x, y, w);
    g.reseedCheck = MakeCheck(L"Re-seed when the pattern changes", x, y, w, ID_RESEED, g.reseed);
    y += 30;

    MakeHeader(L"Orientation and variation", x, y, w);
    g.orientCombo = MakeCombo(L"Orientation", x, y, w, ID_ORIENT,
                              {L"None", L"Linear", L"Concentric", L"Random swirl"}, g.orient);
    MakeSlider(SL_STRENGTH, x, y, w);
    MakeSlider(SL_DIR, x, y, w);
    g.variationCombo = MakeCombo(L"Variation", x, y, w, ID_VARIATION,
                                 {L"None", L"Pattern map (feed × kill)", L"Radial blend", L"Horizontal blend"},
                                 g.variation);
    g.blendCombo = MakeCombo(L"Blend to", x, y, w, ID_BLEND, {}, 0);
    for (int p = 0; p < kPresetCount; ++p) SendMessageW(g.blendCombo, CB_ADDSTRING, 0, (LPARAM)kPresets[p].name);
    SendMessageW(g.blendCombo, CB_SETCURSEL, g.blendTo, 0);
    MakeSlider(SL_SIZEVAR, x, y, w);

    MakeHeader(L"Colour", x, y, w);
    g.paletteCombo = MakeCombo(L"Palette", x, y, w, ID_PALETTE, {}, 0);
    for (auto& p : kPalettes) SendMessageW(g.paletteCombo, CB_ADDSTRING, 0, (LPARAM)p.name);
    SendMessageW(g.paletteCombo, CB_SETCURSEL, g.palette, 0);
    {
        int bw = (w - 12) / 2 - 30;
        for (int i = 0; i < 2; ++i) {
            int bx = x + i * (bw + 36);
            MakeCtl(L"BUTTON", i == 0 ? L"Colour 1…" : L"Colour 2…", BS_PUSHBUTTON | WS_TABSTOP, bx, y, bw, 26,
                    ID_COLOR1 + i);
            g.swatchBrush[i] = CreateSolidBrush(g.color[i]);
            g.swatch[i] = MakeCtl(L"STATIC", L"", SS_SUNKEN, bx + bw + 4, y + 1, 24, 24, 0);
        }
        y += 34;
    }
    MakeSlider(SL_LEVEL, x, y, w);
    MakeSlider(SL_CONTRAST, x, y, w);
    g.sharpCheck = MakeCheck(L"Sharp edges", x, y, w3 + 10, ID_SHARP, g.sharp);
    g.invertCheck = MakeCheck(L"Invert", x + w3 + 10, y, w3 - 10, ID_INVERT, g.invert);
    g.smoothCheck = MakeCheck(L"Smooth", x + 2 * w3, y, w3, ID_SMOOTH, g.smooth);
    y += 30;

    MakeHeader(L"Display", x, y, w);
    for (int i = SL_RELIEF; i <= SL_SPEC; ++i) MakeSlider(i, x, y, w);
    g.tileCheck = MakeCheck(L"Tile", x, y, w3 - 20, ID_TILE, g.tile);
    g.cursorCheck = MakeCheck(L"Hide cursor", x + w3 - 20, y, w3 + 20, ID_HIDECURSOR, g.hideCursor);
    g.pauseCheck = MakeCheck(L"Paused", x + 2 * w3, y, w3, ID_PAUSE, g.paused);
    y += 30;
    {
        int bw = (w - 6) / 2;
        g.fullscreenButton = MakeCtl(L"BUTTON", L"Full screen  (F11)", BS_PUSHBUTTON | WS_TABSTOP, x, y + 2, bw + 40,
                                     28, ID_FULLSCREEN);
        MakeCtl(L"BUTTON", L"Reset view  (V)", BS_PUSHBUTTON | WS_TABSTOP, x + bw + 46, y + 2, bw - 40, 28,
                ID_RESETVIEW);
        y += 38;
    }

    MakeHeader(L"Simulation", x, y, w);
    g.gridCombo = MakeCombo(L"Resolution", x, y, w, ID_GRID, {}, 0);
    for (int i = 0; i < kDivCount; ++i) {
        int gw, gh;
        GridSizeFor(kDivs[i], gw, gh);
        wchar_t buf[64];
        if (kDivs[i] == 1) swprintf(buf, 64, L"Full screen  (%d × %d)", gw, gh);
        else swprintf(buf, 64, L"1/%d screen  (%d × %d)", kDivs[i], gw, gh);
        SendMessageW(g.gridCombo, CB_ADDSTRING, 0, (LPARAM)buf);
    }
    SendMessageW(g.gridCombo, CB_SETCURSEL, g.gridDiv, 0);
    g.seedCombo = MakeCombo(L"Seed", x, y, w, ID_SEED,
                            {L"Random spots", L"Centre seed", L"Ring", L"Noise", L"Spiral seeds", L"Empty"}, g.seedMode);
    MakeSlider(SL_BRUSH, x, y, w);
    int bw = (w - 12) / 3;
    MakeCtl(L"BUTTON", L"Reset", BS_PUSHBUTTON | WS_TABSTOP, x, y + 2, bw, 28, ID_RESET);
    MakeCtl(L"BUTTON", L"Clear", BS_PUSHBUTTON | WS_TABSTOP, x + bw + 6, y + 2, bw, 28, ID_CLEAR);
    MakeCtl(L"BUTTON", L"Add drops", BS_PUSHBUTTON | WS_TABSTOP, x + 2 * (bw + 6), y + 2, bw, 28, ID_DROPS);
    y += 40;

    g.status = MakeCtl(L"STATIC", L"", SS_LEFT, x, y, w, 36, 0);
    y += 42;
    MakeCtl(L"STATIC",
            L"Left-drag: pan  ·  Wheel: zoom  ·  V: reset view\n"
            L"Right-drag: paint  (Shift: erase)\n"
            L"Space pause · R reset · D drops · C cursor\n"
            L"N / P pattern · [ ] palette · S sharp · I invert\n"
            L"H panel · F11 full screen · Esc leave",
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
    SetWindowTextW(g.fullscreenButton, g.fullscreen ? L"Exit full screen  (Esc)" : L"Full screen  (F11)");
    Layout();
    SetFocus(g.view);
}

// ---------------------------------------------------------------------------
// Window procedures
// ---------------------------------------------------------------------------
static bool Checked(LPARAM lp) { return SendMessageW((HWND)lp, BM_GETCHECK, 0, 0) == BST_CHECKED; }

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
            if (s.pattern) MarkCustom();
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (code == CBN_SELCHANGE) {
            int sel = (int)SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0);
            if (sel < 0) return 0;
            switch (id) {
            case ID_PRESET: if (sel < kPresetCount) ApplyPreset(sel); break;
            case ID_ORIENT: g.orient = sel; MarkCustom(); break;
            case ID_VARIATION: g.variation = sel; MarkCustom(); break;
            case ID_BLEND: g.blendTo = sel; MarkCustom(); break;
            case ID_PALETTE: SetPalette(sel); break;
            case ID_GRID: CreateSim(sel); SeedState(g.seedMode); break;
            case ID_SEED: g.seedMode = sel; SeedState(sel); break;
            }
        } else if (code == BN_CLICKED) {
            switch (id) {
            case ID_RESEED: g.reseed = Checked(lp); break;
            case ID_SHARP: g.sharp = Checked(lp); break;
            case ID_INVERT: g.invert = Checked(lp); break;
            case ID_SMOOTH: g.smooth = Checked(lp); break;
            case ID_TILE: g.tile = Checked(lp); break;
            case ID_HIDECURSOR: g.hideCursor = Checked(lp); break;
            case ID_PAUSE: g.paused = Checked(lp); break;
            case ID_COLOR1: PickColor(0); break;
            case ID_COLOR2: PickColor(1); break;
            case ID_FULLSCREEN: SetFullscreen(!g.fullscreen); break;
            case ID_RESETVIEW: ResetView(); break;
            case ID_RESET: g.noiseSeed = std::uniform_real_distribution<float>(0, 1)(g.rng); SeedState(g.seedMode); break;
            case ID_CLEAR: SeedState(SEED_EMPTY); break;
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
        for (int i = 0; i < 2; ++i)
            if (c == g.swatch[i]) return (LRESULT)g.swatchBrush[i];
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
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(g.hideCursor ? nullptr : LoadCursorW(nullptr, IDC_CROSS));
            return TRUE;
        }
        break;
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
        else g.panning = true;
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
        if (g.panning) {
            RECT rc;
            GetClientRect(hw, &rc);
            float s = PixelsPerCell(std::max(1L, rc.right), std::max(1L, rc.bottom));
            g.centerX -= (x - g.lastX) / (s * g.gw);
            g.centerY += (y - g.lastY) / (s * g.gh);
            if (g.tile) {  // keep the centre near the origin; the image repeats anyway
                g.centerX -= std::floor(g.centerX);
                g.centerY -= std::floor(g.centerY);
            }
        }
        if (g.painting) g.erasing = (wp & MK_SHIFT) != 0;
        g.lastX = x; g.lastY = y;
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        g.panning = g.painting = false;
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        g.panning = g.painting = false;
        return 0;
    case WM_MOUSEWHEEL: {  // zoom about the cursor
        float steps = GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        RECT rc;
        GetClientRect(hw, &rc);
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};  // wheel coordinates are screen-relative
        ScreenToClient(hw, &pt);
        float u0, v0, u1, v1;
        ScreenToUV(pt.x, pt.y, rc.right, rc.bottom, u0, v0);
        g.zoom = std::clamp(g.zoom * std::pow(1.15f, steps), 0.25f, 32.0f);
        ScreenToUV(pt.x, pt.y, rc.right, rc.bottom, u1, v1);
        g.centerX += u0 - u1;
        g.centerY += v0 - v1;
        return 0;
    }
    case WM_KEYDOWN:
        switch (wp) {
        case 'H': SetPanelVisible(!g.panelVisible); break;
        case 'C': SetHideCursor(!g.hideCursor); break;
        case 'V': ResetView(); break;
        case 'S': g.sharp = !g.sharp; SetCheck(g.sharpCheck, g.sharp); break;
        case 'I': g.invert = !g.invert; SetCheck(g.invertCheck, g.invert); break;
        case 'N': ApplyPreset(CurrentPreset() + 1); break;
        case 'P': { int p = CurrentPreset(); ApplyPreset(p < 0 ? kPresetCount - 1 : p - 1); break; }
        case VK_OEM_4: SetPalette(g.palette - 1); break;   // [
        case VK_OEM_6: SetPalette(g.palette + 1); break;   // ]
        case VK_SPACE: SetPaused(!g.paused); break;
        case 'R': SeedState(g.seedMode); break;
        case 'D': AddDrops(); break;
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
    wc.lpszClassName = L"GrayScottMain";
    wc.hbrBackground = g.panelBrush;
    RegisterClassExW(&wc);

    wc.lpfnWndProc = PanelProc;
    wc.lpszClassName = L"GrayScottPanel";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = ViewProc;
    wc.lpszClassName = L"GrayScottView";
    wc.style = CS_OWNDC;
    wc.hbrBackground = nullptr;
    wc.hCursor = nullptr;   // set in WM_SETCURSOR (crosshair or hidden)
    RegisterClassExW(&wc);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int ww = std::min(S(1400), (int)((wa.right - wa.left) * 0.92f));
    int wh = std::min(S(920), (int)((wa.bottom - wa.top) * 0.92f));
    g.main = CreateWindowExW(0, L"GrayScottMain", L"Gray-Scott Reaction–Diffusion (OpenGL)",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, wa.left + ((wa.right - wa.left) - ww) / 2,
                             wa.top + ((wa.bottom - wa.top) - wh) / 2, ww, wh, nullptr, nullptr, inst, nullptr);
    g.panel = CreateWindowExW(WS_EX_CONTROLPARENT, L"GrayScottPanel", L"",
                              WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_CLIPCHILDREN, 0, 0, 10, 10, g.main, nullptr,
                              inst, nullptr);
    g.view = CreateWindowExW(0, L"GrayScottView", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10,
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
