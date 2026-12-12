// Modal dialog that edits the screensaver playlist (scenes, palettes, lengths,
// resolution, output path) and exports it as a .scr file.
#pragma once

#include "core/Params.h"
#include "core/Playlist.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <vector>

class ScreensaverDialog {
public:
    // current: the app's current pattern and look, offered as "Current settings".
    void Run(HWND owner, const Scene& current);

private:
    static LRESULT CALLBACK Proc(HWND hw, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT Handle(UINT msg, WPARAM wp, LPARAM lp);
    void Build();
    void RefreshPlaylist(int select);
    void ReadOptions();
    void AddSelected();
    void Move(int delta);
    void Remove();
    void SetLength();
    void Browse();
    void Export();
    void Test();
    int Seconds() const;

    HWND hwnd_ = nullptr, owner_ = nullptr;
    bool done_ = false;
    Scene current_;
    std::vector<Scene> sources_;   // "Current settings", built-ins, saved presets
    Playlist list_;

    HWND available_ = nullptr, playlist_ = nullptr, palette_ = nullptr, seconds_ = nullptr, grid_ = nullptr,
         shuffle_ = nullptr, fade_ = nullptr, path_ = nullptr, status_ = nullptr;
};
