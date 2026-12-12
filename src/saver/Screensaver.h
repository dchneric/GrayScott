// Screensaver runtime: plays a playlist full screen (/s) or inside the
// Screen Saver Settings preview (/p <hwnd>), with fresh random seeds per scene.
#pragma once

#include "core/Playlist.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace saver {

// previewParent = nullptr: full screen over all monitors, exits on input.
int Run(HINSTANCE inst, const Playlist& playlist, HWND previewParent);

}  // namespace saver
