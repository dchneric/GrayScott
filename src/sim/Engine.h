// Simulation + renderer + random source: what both the app and the
// screensaver need to show a Scene in a window.
#pragma once

#include "core/Params.h"
#include "render/Renderer.h"
#include "sim/Simulation.h"

#include <random>
#include <string>

class Engine {
public:
    Engine();
    bool Init(int gridW, int gridH, std::string& error);   // needs a current GL context
    void Release();

    void ResizeGrid(int gridW, int gridH) { sim_.Resize(gridW, gridH); }
    int GridWidth() const { return sim_.Width(); }
    int GridHeight() const { return sim_.Height(); }

    // Fresh seeds with new random positions and a new orientation-noise field.
    void Reseed(const PatternParams& p, int mode);
    void AddDrops(const PatternParams& p) { sim_.AddDrops(SeedScale(p), rng_); }
    void SetPalette(const LookParams& look) { renderer_.SetPalette(look); }

    // Advances the simulation and draws one frame into the current viewport.
    void Frame(const Scene& scene, const ViewState& view, int viewW, int viewH, bool paused, const Brush& brush,
               float fade = 1.0f);

    // The grid covers the view (cropping the longer side); zoom 1 = cover.
    float PixelsPerCell(const ViewState& view, int viewW, int viewH) const;
    void ScreenToUV(const ViewState& view, int viewW, int viewH, int x, int y, float& u, float& v) const;

    long long StepsDone() const { return stepsDone_; }
    std::mt19937& Rng() { return rng_; }

private:
    Simulation sim_;
    Renderer renderer_;
    std::mt19937 rng_;
    long long stepsDone_ = 0;
};
