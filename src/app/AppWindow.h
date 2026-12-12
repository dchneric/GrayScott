// The interactive application: main window, GL view, side panel, input,
// full screen, saved presets and the screensaver dialog.
#pragma once

#include "app/AppState.h"
#include "app/ControlPanel.h"
#include "gl/GLContext.h"
#include "sim/Engine.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>

class AppWindow : public PanelListener {
public:
    int Run(HINSTANCE inst, int show);

    // PanelListener
    void OnPresetChosen(const Scene& preset) override;
    void OnPaletteChanged() override;
    void OnGridChanged() override;
    void OnSeedChanged() override;
    void OnPanelCommand(PanelCommand cmd) override;

private:
    static LRESULT CALLBACK MainProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK ViewProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleView(HWND hw, UINT msg, WPARAM wp, LPARAM lp);

    void Frame();
    void Layout();
    void SetFullscreen(bool on);
    void SetPanelVisible(bool visible);
    void ApplyCursor();
    void Reseed() { engine_.Reseed(st_.scene.pattern, std::max(0, st_.scene.pattern.seed)); }
    void StepPreset(int delta);
    void StepPalette(int delta);
    void ResizeGrid();
    void SavePreset();
    void DeletePreset();
    void ClientSize(int& w, int& h) const;

    HWND main_ = nullptr, view_ = nullptr;
    GLContext gl_;
    Engine engine_;
    ControlPanel panel_;
    AppState st_;

    bool fullscreen_ = false, panelVisible_ = true;
    LONG savedStyle_ = 0;
    WINDOWPLACEMENT savedPlacement_ = {sizeof(WINDOWPLACEMENT)};

    bool panning_ = false, painting_ = false, erasing_ = false;
    int lastX_ = 0, lastY_ = 0, mouseX_ = 0, mouseY_ = 0;

    LARGE_INTEGER freq_{}, statT_{};
    int frames_ = 0;
    long long statSteps_ = 0;
};
