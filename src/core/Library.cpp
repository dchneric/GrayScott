#include "core/Library.h"

#include "core/SceneIO.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>

namespace {

struct PresetDef {
    const wchar_t* name;
    float F, K;
    float size = 1.0f, Du = 1.0f, Dv = 0.5f, dt = 1.0f, steps = 0.0f;
    int orient = OR_NONE;
    float strength = 0.6f, dirDeg = 0.0f;
    int variation = VAR_NONE, blendTo = -1;
    float sizeVar = 0.0f;
    int seed = -1;
};
const PresetDef kPresetDefs[] = {
    // Classic Gray-Scott regimes: coral/mitosis from Sims' tutorial, most others
    // from P. M. Neila's WebGL demo (see README references).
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


const std::vector<Palette> kPalettes = {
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

std::vector<Scene> BuildBuiltIns() {
    const int n = (int)(sizeof(kPresetDefs) / sizeof(kPresetDefs[0]));
    std::vector<Scene> out;
    for (int i = 0; i < n; ++i) {
        const PresetDef& d = kPresetDefs[i];
        Scene s;
        s.name = d.name;
        s.builtIn = true;
        PatternParams& p = s.pattern;
        p.F = d.F; p.K = d.K; p.size = d.size;
        p.Du = d.Du; p.Dv = d.Dv; p.dt = d.dt; p.steps = d.steps;
        p.orient = d.orient; p.strength = d.strength; p.dirDeg = d.dirDeg;
        p.variation = d.variation; p.sizeVar = d.sizeVar; p.seed = d.seed;
        if (d.blendTo >= 0) { p.blendF = kPresetDefs[d.blendTo].F; p.blendK = kPresetDefs[d.blendTo].K; }
        out.push_back(s);
    }
    return out;
}

std::vector<Scene> gUser;

std::wstring UserPresetsPath() { return library::DataDir() + L"\\presets.ini"; }

}  // namespace

namespace library {

const std::vector<Palette>& Palettes() { return kPalettes; }

int CustomPaletteIndex() { return (int)kPalettes.size() - 1; }

int FindPalette(const std::wstring& name) {
    for (size_t i = 0; i < kPalettes.size(); ++i)
        if (name == kPalettes[i].name) return (int)i;
    return -1;
}

const std::vector<Scene>& BuiltInPresets() {
    static const std::vector<Scene> builtIns = BuildBuiltIns();
    return builtIns;
}

std::vector<Scene>& UserPresets() { return gUser; }

void LoadUserPresets() {
    gUser.clear();
    std::wstring text;
    if (sceneio::ReadTextFile(UserPresetsPath(), text)) gUser = sceneio::ScenesFromText(text);
    for (Scene& s : gUser) { s.builtIn = false; s.hasLook = true; }
}

bool SaveUserPresets() {
    std::wstring text = L"; Gray-Scott saved presets\n";
    for (const Scene& s : gUser) text += L"\n[scene]\n" + sceneio::SceneToText(s);
    return sceneio::WriteTextFile(UserPresetsPath(), text);
}

std::vector<Scene> AllPresets() {
    std::vector<Scene> all = BuiltInPresets();
    all.insert(all.end(), gUser.begin(), gUser.end());
    return all;
}

std::wstring DataDir() {
    wchar_t* base = nullptr;
    std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &base))) dir = base;
    CoTaskMemFree(base);
    dir += L"\\GrayScott";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

}  // namespace library
