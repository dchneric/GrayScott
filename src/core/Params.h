// Plain data describing a pattern, its look, the view and the brush.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

enum Orient { OR_NONE, OR_LINEAR, OR_CONCENTRIC, OR_RANDOM, OR_COUNT };
enum Variation { VAR_NONE, VAR_MAP, VAR_RADIAL, VAR_HORIZONTAL, VAR_COUNT };
enum SeedMode { SEED_SPOTS, SEED_CENTRE, SEED_RING, SEED_NOISE, SEED_SPIRAL, SEED_EMPTY, SEED_COUNT };

// Everything that drives the simulation.
struct PatternParams {
    float F = 0.0545f, K = 0.062f;   // feed, kill
    float size = 1.0f;               // pattern scale (reaction slowed by 1/size²)
    float Du = 1.0f, Dv = 0.5f, dt = 1.0f;
    float steps = 12.0f;             // simulation steps per frame; <= 0 in a preset = keep current
    int orient = OR_NONE;
    float strength = 0.6f, dirDeg = 0.0f;
    int variation = VAR_NONE;
    float blendF = 0.0367f, blendK = 0.0649f;   // second pattern for the blend variations
    float sizeVar = 0.0f;
    int seed = SEED_SPOTS;           // < 0 in a preset = keep current
};

// Everything that drives the display.
struct LookParams {
    int palette = 0;                 // index into Library::Palettes()
    bool sharp = false, invert = false, smooth = true;
    float level = 0.2f, contrast = 1.0f;
    float relief = 0.12f, lightAz = 40.0f, spec = 0.35f;
    uint32_t color[2] = {0x0F172A, 0x38BDF8};   // custom two-colour ramp, 0xRRGGBB
};

// A named pattern, optionally with its own look (built-in presets have none).
struct Scene {
    std::wstring name;
    PatternParams pattern;
    LookParams look;
    bool hasLook = false;
    bool builtIn = false;
};

struct ViewState {
    float cx = 0.5f, cy = 0.5f, zoom = 1.0f;   // centre in grid uv; zoom 1 = grid covers the view
    bool tile = true;
};

struct Brush {
    int mode = 0;                    // 0 none, 1 paint, 2 erase
    float u = 0.0f, v = 0.0f;        // centre in grid uv
    float radius = 0.02f;            // fraction of grid height
};

// Grid sizes offered: screen resolution divided by these.
constexpr int kGridDivs[] = {1, 2, 3, 4, 6, 8};
constexpr int kGridDivCount = 6;

// Copies a preset's pattern, keeping fields the preset leaves unset.
inline void MergePattern(PatternParams& dst, const PatternParams& src) {
    float steps = dst.steps;
    int seed = dst.seed;
    dst = src;
    if (src.steps <= 0.0f) dst.steps = steps;
    if (src.seed < 0) dst.seed = seed;
}

// Seeds must be comparable to the pattern's feature size or they fade away:
// Size and a strong orientation (slower reaction) both enlarge the features.
inline float SeedScale(const PatternParams& p) {
    float s = p.size;
    if (p.orient != OR_NONE) s /= std::pow(std::max(0.05f, 1.0f - p.strength), 0.25f);
    return std::max(1.0f, s);
}
