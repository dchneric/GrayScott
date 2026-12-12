// GLSL sources. Each fragment shader runs over a full-screen triangle.
#include "render/Shaders.h"

namespace shaders {

const char* const kFullscreenVS = R"(#version 330 core
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

// Per-cell diffusion orientation, stored as strength * (cos 2θ, sin 2θ).
// The simulation diffuses faster along θ than across it, so stripes follow the field.
const char* const kFieldFS = R"(#version 330 core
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
const char* const kSimFS = R"(#version 330 core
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
const char* const kViewFS = R"(#version 330 core
out vec4 o;
uniform sampler2D state;
uniform sampler2D ramp;
uniform vec2 viewSize, center;   // center in uv
uniform float scale;             // screen pixels per grid cell
uniform int tile, smoothMode, sharp, invert;
uniform float level, contrast, relief, spec, size;
uniform float fade;              // 0 = black, 1 = full image (screensaver transitions)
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
    o = vec4(col * fade, 1.0);
})";

}  // namespace shaders
