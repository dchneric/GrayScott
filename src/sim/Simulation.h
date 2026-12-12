// The Gray-Scott simulation on the GPU: ping-pong RG32F state textures
// (R = U, G = V) plus a per-cell orientation field, stepped by fragment shaders.
#pragma once

#include "core/Params.h"
#include "gl/GLApi.h"
#include "gl/Program.h"

#include <random>
#include <string>
#include <vector>

class Simulation {
public:
    bool Init(std::string& error);   // compiles shaders; needs a current GL context
    void Resize(int width, int height);
    void Release();

    int Width() const { return w_; }
    int Height() const { return h_; }
    GLuint StateTexture() const { return state_[cur_]; }

    // Fills the grid with U = 1, V = 0 plus seeds of the given kind.
    void Seed(int mode, float seedScale, std::mt19937& rng);
    void AddDrops(float seedScale, std::mt19937& rng);
    void RandomizeOrientationNoise(std::mt19937& rng);

    // Runs 'steps' steps; frozen = dt 0 (still lets the brush paint).
    void Step(const PatternParams& p, int steps, bool frozen, const Brush& brush);

private:
    void Upload(const std::vector<float>& d);
    void SetCell(std::vector<float>& d, int x, int y, float u, float v) const;
    void SeedDisk(std::vector<float>& d, float cx, float cy, float r, std::mt19937& rng) const;

    Program field_, sim_;
    GLuint state_[2] = {0, 0}, stateFbo_[2] = {0, 0}, fieldTex_ = 0, fieldFbo_ = 0;
    int w_ = 0, h_ = 0, cur_ = 0;
    float noiseSeed_ = 0.37f;
};
