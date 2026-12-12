// A screensaver playlist: scenes shown in turn, each for a set time.
#pragma once

#include "core/Params.h"

#include <string>
#include <vector>

struct PlaylistEntry {
    Scene scene;          // always carries its own look
    int seconds = 60;
};

struct Playlist {
    std::vector<PlaylistEntry> entries;
    int gridDiv = 2;          // index into kGridDivs
    bool shuffle = false;
    bool fade = true;         // fade through black between scenes
    std::wstring outputPath;  // where Export writes the .scr

    // Used when no playlist is embedded: every built-in "Wall" preset.
    static Playlist Default();
};
