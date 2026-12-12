// Built-in palettes and patterns, plus the user's saved presets.
#pragma once

#include "core/Params.h"

#include <cstdint>
#include <string>
#include <vector>

// A colour ramp: evenly spaced sRGB stops (0xRRGGBB). An empty list means the
// custom two-colour ramp from LookParams::color. 'sharp' turns on the threshold look.
struct Palette {
    const wchar_t* name;
    bool sharp;
    std::vector<uint32_t> stops;
};

namespace library {

const std::vector<Palette>& Palettes();
int CustomPaletteIndex();
int FindPalette(const std::wstring& name);   // -1 if unknown

const std::vector<Scene>& BuiltInPresets();

// Saved presets live in presets.ini next to the executable.
std::vector<Scene>& UserPresets();
void LoadUserPresets();
bool SaveUserPresets();

// Built-in presets followed by the user's saved presets.
std::vector<Scene> AllPresets();

// The folder holding the running executable (no trailing slash).
std::wstring DataDir();

}  // namespace library
