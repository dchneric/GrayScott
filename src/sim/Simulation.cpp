#include "sim/Simulation.h"

#include "render/Shaders.h"

#include <algorithm>
#include <cmath>

// Seeded cells get U = 0.5, V = 0.5. V = 0.25 decays at high feed (worms,
// negative bubbles), where U*V^2 < (F + k)*V.
static const float kSeedU = 0.5f, kSeedV = 0.5f;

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
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

bool Simulation::Init(std::string& error) {
    return field_.Build(shaders::kFullscreenVS, shaders::kFieldFS, "orientation field", error) &&
           sim_.Build(shaders::kFullscreenVS, shaders::kSimFS, "simulation", error);
}

void Simulation::Release() {
    if (!state_[0]) return;
    glDeleteTextures(2, state_);
    glDeleteFramebuffers(2, stateFbo_);
    glDeleteTextures(1, &fieldTex_);
    glDeleteFramebuffers(1, &fieldFbo_);
    state_[0] = state_[1] = fieldTex_ = 0;
}

void Simulation::Resize(int width, int height) {
    Release();
    GLint maxTex = 4096;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
    w_ = std::clamp(width, 16, (int)maxTex);
    h_ = std::clamp(height, 16, (int)maxTex);
    cur_ = 0;
    // Linear filtering on the state lets the display build its B-spline from bilinear taps.
    for (int i = 0; i < 2; ++i) MakeTarget(state_[i], stateFbo_[i], w_, h_, GL_LINEAR, GL_REPEAT);
    MakeTarget(fieldTex_, fieldFbo_, w_, h_, GL_NEAREST, GL_CLAMP_TO_EDGE);
}

void Simulation::Upload(const std::vector<float>& d) {
    glBindTexture(GL_TEXTURE_2D, state_[cur_]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w_, h_, GL_RG, GL_FLOAT, d.data());
}

void Simulation::SetCell(std::vector<float>& d, int x, int y, float u, float v) const {
    x = (x % w_ + w_) % w_;
    y = (y % h_ + h_) % h_;
    size_t i = ((size_t)y * w_ + x) * 2;
    d[i] = u;
    d[i + 1] = v;
}

void Simulation::SeedDisk(std::vector<float>& d, float cx, float cy, float r, std::mt19937& rng) const {
    std::uniform_real_distribution<float> N(-0.05f, 0.05f);
    int R = (int)std::ceil(r);
    for (int dy = -R; dy <= R; ++dy)
        for (int dx = -R; dx <= R; ++dx)
            if (dx * dx + dy * dy <= r * r)
                SetCell(d, (int)cx + dx, (int)cy + dy, kSeedU + N(rng), kSeedV + N(rng));
}

void Simulation::Seed(int mode, float sz, std::mt19937& rng) {
    const int W = w_, H = h_;
    std::vector<float> d((size_t)W * H * 2);
    for (size_t i = 0; i < d.size(); i += 2) { d[i] = 1.0f; d[i + 1] = 0.0f; }
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    switch (mode) {
    case SEED_SPOTS: {
        int count = std::max(8, (int)(22.0f * W * H / (65536.0f * sz * sz)));
        for (int k = 0; k < count; ++k) SeedDisk(d, U(rng) * W, U(rng) * H, sz * (2.0f + 4.5f * U(rng)), rng);
        break;
    }
    case SEED_CENTRE: {
        int s = (int)(9 * sz);
        for (int y = -s; y < s; ++y)
            for (int x = -s; x < s; ++x) SetCell(d, W / 2 + x, H / 2 + y, kSeedU, kSeedV);
        break;
    }
    case SEED_RING: {
        float r0 = H * 0.3f, w = 1.5f * sz;
        std::uniform_real_distribution<float> N(-0.05f, 0.05f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                if (std::fabs(std::hypot(x - W * 0.5f, y - H * 0.5f) - r0) < w)
                    SetCell(d, x, y, kSeedU + N(rng), kSeedV + N(rng));
        break;
    }
    case SEED_NOISE: {
        int b = std::max(3, (int)(4 * sz));
        for (int y = 0; y < H; y += b)
            for (int x = 0; x < W; x += b)
                if (U(rng) < 0.15f)
                    for (int yy = y; yy < std::min(H, y + b); ++yy)
                        for (int xx = x; xx < std::min(W, x + b); ++xx) SetCell(d, xx, yy, kSeedU, kSeedV);
        break;
    }
    case SEED_SPIRAL: {
        // Broken wave segments: an excited band with depleted substrate (U low)
        // on one side, so each front travels one way and its free ends curl
        // into spirals. Needed in excitable regimes, where closed fronts annihilate.
        int count = std::max(3, W * H / 150000);
        float len = H * 0.22f, w = 2.0f * sz, back = 14.0f * sz;
        for (int k = 0; k < count; ++k) {
            float cx = U(rng) * W, cy = U(rng) * H, a = U(rng) * 6.2831853f;
            float dx = std::cos(a), dy = std::sin(a);
            int R = (int)(len + back + w) + 1;
            for (int y = -R; y <= R; ++y)
                for (int x = -R; x <= R; ++x) {
                    float s = x * dx + y * dy, t = -x * dy + y * dx;
                    if (s < 0 || s > len) continue;
                    if (std::fabs(t) < w) SetCell(d, (int)cx + x, (int)cy + y, kSeedU, kSeedV);
                    else if (t < -w && t > -w - back) SetCell(d, (int)cx + x, (int)cy + y, 0.15f, 0.0f);
                }
        }
        break;
    }
    default: break;
    }
    Upload(d);
}

void Simulation::AddDrops(float sz, std::mt19937& rng) {
    std::vector<float> d((size_t)w_ * h_ * 2);
    glBindTexture(GL_TEXTURE_2D, state_[cur_]);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RG, GL_FLOAT, d.data());
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    int count = 6 + w_ * h_ / 200000;
    for (int k = 0; k < count; ++k) SeedDisk(d, U(rng) * w_, U(rng) * h_, sz * (3.0f + 4.0f * U(rng)), rng);
    Upload(d);
}

void Simulation::RandomizeOrientationNoise(std::mt19937& rng) {
    noiseSeed_ = std::uniform_real_distribution<float>(0.0f, 1.0f)(rng);
}

void Simulation::Step(const PatternParams& p, int steps, bool frozen, const Brush& brush) {
    if (steps <= 0) return;
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, w_, h_);
    const bool useField = p.orient != OR_NONE && p.strength > 0.0f;
    if (useField) {   // one cheap pass at grid resolution
        glBindFramebuffer(GL_FRAMEBUFFER, fieldFbo_);
        field_.Use();
        field_.SetVec2("grid", (float)w_, (float)h_);
        field_.SetInt("mode", p.orient);
        field_.SetFloat("strength", p.strength);
        field_.SetFloat("angle", p.dirDeg * 3.14159265f / 180.0f);
        field_.SetFloat("seed", noiseSeed_);
        gl::DrawFullscreenTriangle();
    }

    sim_.Use();
    sim_.SetInt("state", 0);
    sim_.SetInt("field", 1);
    sim_.SetFloat("F", p.F);
    sim_.SetFloat("K", p.K);
    sim_.SetFloat("Du", p.Du);
    sim_.SetFloat("Dv", p.Dv);
    sim_.SetFloat("dt", frozen ? 0.0f : p.dt);
    sim_.SetFloat("size", p.size);
    sim_.SetFloat("sizeVar", p.sizeVar);
    sim_.SetVec2("FK2", p.blendF, p.blendK);
    sim_.SetInt("variation", p.variation);
    sim_.SetInt("useField", useField ? 1 : 0);
    sim_.SetVec3("brush", brush.u, brush.v, brush.radius);
    glActiveTexture(GL_TEXTURE0 + 1);
    glBindTexture(GL_TEXTURE_2D, fieldTex_);
    glActiveTexture(GL_TEXTURE0);
    for (int i = 0; i < steps; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, stateFbo_[1 - cur_]);
        glBindTexture(GL_TEXTURE_2D, state_[cur_]);
        sim_.SetInt("brushMode", i == 0 ? brush.mode : 0);
        gl::DrawFullscreenTriangle();
        cur_ = 1 - cur_;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
