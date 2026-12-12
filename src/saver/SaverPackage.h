// Packaging a screensaver: a .scr is this same executable with the playlist
// embedded as an RCDATA resource, so exporting needs no compiler.
#pragma once

#include "core/Playlist.h"

#include <string>

namespace saver {

// Copies the running executable to 'path' and embeds the playlist in the copy.
bool Export(const Playlist& playlist, const std::wstring& path, std::wstring& error);

// Reads the playlist embedded in the running executable, if there is one.
bool LoadEmbedded(Playlist& out);

// The playlist the dialog edits: screensaver.ini next to the executable, or the default.
Playlist LoadSaved();
bool Save(const Playlist& playlist);

}  // namespace saver
