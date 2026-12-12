#include "sim/Engine.h"

#include <algorithm>

Engine::Engine() : rng_(std::random_device{}()) {}

bool Engine::Init(int gridW, int gridH, std::string& error) {
    if (!sim_.Init(error) || !renderer_.Init(error)) return false;
    sim_.Resize(gridW, gridH);
    return true;
}

void Engine::Release() {
    sim_.Release();
    renderer_.Release();
}

void Engine::Reseed(const PatternParams& p, int mode) {
    sim_.RandomizeOrientationNoise(rng_);
    sim_.Seed(mode, SeedScale(p), rng_);
}

void Engine::Frame(const Scene& scene, const ViewState& view, int viewW, int viewH, bool paused, const Brush& brush,
                   float fade) {
    int steps = paused ? (brush.mode ? 1 : 0) : (int)scene.pattern.steps;
    sim_.Step(scene.pattern, steps, paused, brush);
    if (!paused) stepsDone_ += steps;
    renderer_.Draw(sim_.StateTexture(), scene.look, scene.pattern.size, view, viewW, viewH,
                   PixelsPerCell(view, viewW, viewH), fade);
}

float Engine::PixelsPerCell(const ViewState& view, int viewW, int viewH) const {
    return std::max(viewW / (float)sim_.Width(), viewH / (float)sim_.Height()) * view.zoom;
}

void Engine::ScreenToUV(const ViewState& view, int viewW, int viewH, int x, int y, float& u, float& v) const {
    float s = PixelsPerCell(view, viewW, viewH);
    u = view.cx + (x + 0.5f - 0.5f * viewW) / (s * sim_.Width());
    v = view.cy + (0.5f * viewH - (y + 0.5f)) / (s * sim_.Height());
}
