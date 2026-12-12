// The scrollable side panel of native Win32 widgets. It edits AppState
// directly and tells its listener about changes that need action.
#pragma once

#include "app/AppState.h"
#include "core/Params.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <string>
#include <vector>

enum class PanelCommand {
    Reset, Clear, AddDrops, ToggleFullscreen, ResetView, SavePreset, DeletePreset, Screensaver,
    CursorChanged, PauseChanged,
};

class PanelListener {
public:
    virtual ~PanelListener() = default;
    virtual void OnPresetChosen(const Scene& preset) = 0;
    virtual void OnPaletteChanged() = 0;
    virtual void OnGridChanged() = 0;
    virtual void OnSeedChanged() = 0;
    virtual void OnPanelCommand(PanelCommand cmd) = 0;
};

class ControlPanel {
public:
    static constexpr int kWidth = 340;   // logical px, without the scroll bar

    bool Create(HWND parent, AppState* state, PanelListener* listener);
    HWND Hwnd() const { return hwnd_; }

    void SyncAll();                                  // every widget from the state
    void RefreshPresets(int selectIndex);            // reload the preset list; -1 = "Custom"
    void SelectPreset(int index);                    // -1 = "Custom"
    int SelectedPreset() const;                      // index into Presets(), or -1
    const std::vector<Scene>& Presets() const { return presets_; }
    void SetFullscreenLabel(bool fullscreen);
    void SetStatus(const std::wstring& text);

private:
    struct Slider {
        const wchar_t* name;
        float* value;
        float lo, hi;
        int decimals;
        bool pattern;   // moving it turns the preset combo to "Custom"
        HWND track = nullptr, label = nullptr;
    };

    static LRESULT CALLBACK Proc(HWND hw, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT Handle(UINT msg, WPARAM wp, LPARAM lp);
    void Build();
    HWND Combo(const wchar_t* label, int x, int& y, int w, int id);
    void MakeSlider(int i, int x, int& y, int w);
    void Header(const wchar_t* text, int x, int& y, int w);
    HWND Check(const wchar_t* text, int x, int y, int w, int id, bool on);
    void SyncSlider(int i);
    void SetSliderLabel(int i);
    void SyncBlendCombo();
    void ScrollTo(int pos);
    void MarkCustom() { SelectPreset(-1); }

    HWND hwnd_ = nullptr;
    AppState* st_ = nullptr;
    PanelListener* listener_ = nullptr;
    std::vector<Slider> sliders_;
    std::vector<Scene> presets_;
    std::vector<HWND> headers_;
    int scroll_ = 0, contentH_ = 0;

    HWND preset_ = nullptr, orient_ = nullptr, variation_ = nullptr, blend_ = nullptr, palette_ = nullptr,
         grid_ = nullptr, seed_ = nullptr;
    HWND reseed_ = nullptr, sharp_ = nullptr, invert_ = nullptr, smooth_ = nullptr, tile_ = nullptr,
         cursor_ = nullptr, pause_ = nullptr;
    HWND swatch_[2] = {nullptr, nullptr}, fullscreen_ = nullptr, status_ = nullptr;
    HBRUSH swatchBrush_[2] = {nullptr, nullptr};
};
