// Text serialization for scenes and playlists (UTF-8 files, key=value lines).
//
//   [scene]               one scene: name=..., F=..., palette=..., ...
//   [playlist]            playlist options: grid=, shuffle=, fade=, output=
//   [entry]               one playlist entry: seconds=, then the scene keys
#pragma once

#include "core/Params.h"
#include "core/Playlist.h"

#include <string>
#include <vector>

namespace sceneio {

std::wstring SceneToText(const Scene& s);
// Applies one key=value pair; returns false for unknown keys.
bool SetSceneField(Scene& s, const std::wstring& key, const std::wstring& value);
std::vector<Scene> ScenesFromText(const std::wstring& text);

std::wstring PlaylistToText(const Playlist& p);
Playlist PlaylistFromText(const std::wstring& text);

std::string ToUtf8(const std::wstring& s);
std::wstring FromUtf8(const std::string& s);
bool ReadTextFile(const std::wstring& path, std::wstring& text);
bool WriteTextFile(const std::wstring& path, const std::wstring& text);

}  // namespace sceneio
