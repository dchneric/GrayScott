#include "app/ControlPanel.h"

#include "core/Library.h"
#include "ui/UiKit.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

using ui::S;

namespace {

enum {
    ID_PRESET = 100, ID_ORIENT, ID_VARIATION, ID_BLEND, ID_PALETTE, ID_GRID, ID_SEED,
    ID_RESEED = 120, ID_SHARP, ID_INVERT, ID_SMOOTH, ID_TILE, ID_HIDECURSOR, ID_PAUSE,
    ID_COLOR1 = 140, ID_COLOR2, ID_FULLSCREEN, ID_RESETVIEW, ID_RESET, ID_CLEAR, ID_DROPS,
    ID_SAVEPRESET, ID_DELETEPRESET, ID_SCREENSAVER,
    ID_SLIDER0 = 200,
};

enum {
    SL_F, SL_K, SL_SIZE, SL_DU, SL_DV, SL_DT, SL_STEPS, SL_STRENGTH, SL_DIR, SL_SIZEVAR,
    SL_LEVEL, SL_CONTRAST, SL_RELIEF, SL_LIGHT, SL_SPEC, SL_BRUSH,
};

}  // namespace

bool ControlPanel::Create(HWND parent, AppState* state, PanelListener* listener) {
    st_ = state;
    listener_ = listener;
    static bool registered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = Proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = ui::St().panelBrush;
        wc.lpszClassName = L"GrayScottPanel";
        RegisterClassExW(&wc);
        registered = true;
    }
    hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, L"GrayScottPanel", L"",
                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_CLIPCHILDREN, 0, 0, 10, 10, parent, nullptr,
                            inst, nullptr);
    if (!hwnd_) return false;
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);

    PatternParams& p = st_->scene.pattern;
    LookParams& l = st_->scene.look;
    sliders_ = {
        {L"Feed  F", &p.F, 0.0f, 0.10f, 4, true},
        {L"Kill  k", &p.K, 0.03f, 0.075f, 4, true},
        {L"Size", &p.size, 0.5f, 3.0f, 2, true},
        {L"Diffusion U", &p.Du, 0.10f, 1.0f, 2, true},
        {L"Diffusion V", &p.Dv, 0.05f, 0.60f, 2, true},
        {L"Time step", &p.dt, 0.10f, 1.40f, 2, true},
        {L"Steps / frame", &p.steps, 1.0f, 64.0f, 0, false},
        {L"Strength", &p.strength, 0.0f, 0.95f, 2, true},
        {L"Direction °", &p.dirDeg, 0.0f, 180.0f, 0, true},
        {L"Size variation", &p.sizeVar, -1.5f, 1.5f, 2, true},
        {L"Level", &l.level, 0.02f, 0.45f, 3, false},
        {L"Contrast", &l.contrast, 0.25f, 4.0f, 2, false},
        {L"Relief", &l.relief, 0.0f, 0.60f, 2, false},
        {L"Light angle", &l.lightAz, 0.0f, 360.0f, 0, false},
        {L"Specular", &l.spec, 0.0f, 1.50f, 2, false},
        {L"Brush size", &st_->brush, 0.005f, 0.10f, 3, false},
    };
    Build();
    return true;
}

HWND ControlPanel::Combo(const wchar_t* label, int x, int& y, int w, int id) {
    ui::Ctl(hwnd_, L"STATIC", label, SS_LEFT | SS_CENTERIMAGE, x, y, 96, 24, 0, nullptr, scroll_);
    HWND c = ui::Ctl(hwnd_, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x + 96, y, w - 96, 400, id,
                     nullptr, scroll_);
    SendMessageW(c, CB_SETMINVISIBLE, 18, 0);
    y += 32;
    return c;
}

void ControlPanel::MakeSlider(int i, int x, int& y, int w) {
    Slider& s = sliders_[i];
    ui::Ctl(hwnd_, L"STATIC", s.name, SS_LEFT | SS_CENTERIMAGE, x, y, 96, 26, 0, nullptr, scroll_);
    s.track = ui::Ctl(hwnd_, TRACKBAR_CLASSW, L"", TBS_HORZ | TBS_NOTICKS | WS_TABSTOP, x + 92, y, w - 92 - 56, 26,
                      ID_SLIDER0 + i, nullptr, scroll_);
    SendMessageW(s.track, TBM_SETRANGE, TRUE, MAKELPARAM(0, 1000));
    SendMessageW(s.track, TBM_SETPAGESIZE, 0, 50);
    s.label = ui::Ctl(hwnd_, L"STATIC", L"", SS_RIGHT | SS_CENTERIMAGE, x + w - 56, y, 56, 26, 0, nullptr, scroll_);
    y += 30;
}

void ControlPanel::Header(const wchar_t* text, int x, int& y, int w) {
    y += 6;
    headers_.push_back(ui::Ctl(hwnd_, L"STATIC", text, SS_LEFT, x, y, w, 20, 0, ui::St().bold, scroll_));
    ui::Ctl(hwnd_, L"STATIC", L"", SS_ETCHEDHORZ, x, y + 21, w, 2, 0, nullptr, scroll_);
    y += 28;
}

HWND ControlPanel::Check(const wchar_t* text, int x, int y, int w, int id, bool on) {
    HWND c = ui::Ctl(hwnd_, L"BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP, x, y, w, 24, id, nullptr, scroll_);
    ui::SetCheck(c, on);
    return c;
}

void ControlPanel::Build() {
    const int x = 14, w = kWidth - 28, w3 = w / 3, half = (w - 6) / 2;
    int y = 12;
    auto button = [&](const wchar_t* text, int bx, int by, int bw, int id) {
        return ui::Ctl(hwnd_, L"BUTTON", text, BS_PUSHBUTTON | WS_TABSTOP, bx, by, bw, 28, id, nullptr, scroll_);
    };
    ui::Ctl(hwnd_, L"STATIC", L"Gray-Scott Reaction–Diffusion", SS_LEFT, x, y, w, 26, 0, ui::St().title);
    y += 32;

    Header(L"Pattern", x, y, w);
    preset_ = Combo(L"Pattern", x, y, w, ID_PRESET);
    RefreshPresets(0);
    for (int i = SL_F; i <= SL_STEPS; ++i) MakeSlider(i, x, y, w);
    reseed_ = Check(L"Re-seed when the pattern changes", x, y, w, ID_RESEED, st_->reseedOnChange);
    y += 28;
    button(L"Save preset…", x, y, half, ID_SAVEPRESET);
    button(L"Delete preset", x + half + 6, y, half, ID_DELETEPRESET);
    y += 36;

    Header(L"Orientation and variation", x, y, w);
    orient_ = Combo(L"Orientation", x, y, w, ID_ORIENT);
    for (const wchar_t* s : {L"None", L"Linear", L"Concentric", L"Random swirl"})
        SendMessageW(orient_, CB_ADDSTRING, 0, (LPARAM)s);
    MakeSlider(SL_STRENGTH, x, y, w);
    MakeSlider(SL_DIR, x, y, w);
    variation_ = Combo(L"Variation", x, y, w, ID_VARIATION);
    for (const wchar_t* s : {L"None", L"Pattern map (feed × kill)", L"Radial blend", L"Horizontal blend"})
        SendMessageW(variation_, CB_ADDSTRING, 0, (LPARAM)s);
    blend_ = Combo(L"Blend to", x, y, w, ID_BLEND);
    for (const Scene& s : library::BuiltInPresets()) SendMessageW(blend_, CB_ADDSTRING, 0, (LPARAM)s.name.c_str());
    MakeSlider(SL_SIZEVAR, x, y, w);

    Header(L"Colour", x, y, w);
    palette_ = Combo(L"Palette", x, y, w, ID_PALETTE);
    for (const Palette& p : library::Palettes()) SendMessageW(palette_, CB_ADDSTRING, 0, (LPARAM)p.name);
    {
        int bw = (w - 12) / 2 - 30;
        for (int i = 0; i < 2; ++i) {
            int bx = x + i * (bw + 36);
            ui::Ctl(hwnd_, L"BUTTON", i == 0 ? L"Colour 1…" : L"Colour 2…", BS_PUSHBUTTON | WS_TABSTOP, bx, y, bw, 26,
                    ID_COLOR1 + i, nullptr, scroll_);
            swatch_[i] = ui::Ctl(hwnd_, L"STATIC", L"", SS_SUNKEN, bx + bw + 4, y + 1, 24, 24, 0, nullptr, scroll_);
        }
        y += 34;
    }
    MakeSlider(SL_LEVEL, x, y, w);
    MakeSlider(SL_CONTRAST, x, y, w);
    sharp_ = Check(L"Sharp edges", x, y, w3 + 10, ID_SHARP, false);
    invert_ = Check(L"Invert", x + w3 + 10, y, w3 - 10, ID_INVERT, false);
    smooth_ = Check(L"Smooth", x + 2 * w3, y, w3, ID_SMOOTH, true);
    y += 30;

    Header(L"Display", x, y, w);
    for (int i = SL_RELIEF; i <= SL_SPEC; ++i) MakeSlider(i, x, y, w);
    tile_ = Check(L"Tile", x, y, w3 - 20, ID_TILE, st_->view.tile);
    cursor_ = Check(L"Hide cursor", x + w3 - 20, y, w3 + 20, ID_HIDECURSOR, st_->hideCursor);
    pause_ = Check(L"Paused", x + 2 * w3, y, w3, ID_PAUSE, st_->paused);
    y += 30;
    fullscreen_ = button(L"Full screen  (F11)", x, y + 2, half + 40, ID_FULLSCREEN);
    button(L"Reset view  (V)", x + half + 46, y + 2, half - 40, ID_RESETVIEW);
    y += 34;
    button(L"Screensaver…", x, y + 2, w, ID_SCREENSAVER);
    y += 38;

    Header(L"Simulation", x, y, w);
    grid_ = Combo(L"Resolution", x, y, w, ID_GRID);
    for (int i = 0; i < kGridDivCount; ++i) {
        int d = kGridDivs[i];
        wchar_t buf[64];
        int gw = (st_->monitorW + d / 2) / d, gh = (st_->monitorH + d / 2) / d;
        if (d == 1) swprintf(buf, 64, L"Full screen  (%d × %d)", gw, gh);
        else swprintf(buf, 64, L"1/%d screen  (%d × %d)", d, gw, gh);
        SendMessageW(grid_, CB_ADDSTRING, 0, (LPARAM)buf);
    }
    seed_ = Combo(L"Seed", x, y, w, ID_SEED);
    for (const wchar_t* s : {L"Random spots", L"Centre seed", L"Ring", L"Noise", L"Spiral seeds", L"Empty"})
        SendMessageW(seed_, CB_ADDSTRING, 0, (LPARAM)s);
    MakeSlider(SL_BRUSH, x, y, w);
    int bw = (w - 12) / 3;
    button(L"Reset", x, y + 2, bw, ID_RESET);
    button(L"Clear", x + bw + 6, y + 2, bw, ID_CLEAR);
    button(L"Add drops", x + 2 * (bw + 6), y + 2, bw, ID_DROPS);
    y += 40;

    status_ = ui::Ctl(hwnd_, L"STATIC", L"", SS_LEFT, x, y, w, 36, 0, nullptr, scroll_);
    y += 42;
    ui::Ctl(hwnd_, L"STATIC",
            L"Left-drag: pan  ·  Wheel: zoom  ·  V: reset view\n"
            L"Right-drag: paint  (Shift: erase)\n"
            L"Space pause · R reset · D drops · C cursor\n"
            L"N / P pattern · [ ] palette · S sharp · I invert\n"
            L"H panel · F11 full screen · Esc leave",
            SS_LEFT, x, y, w, 90, 0, nullptr, scroll_);
    y += 98;
    contentH_ = S(y);
    SyncAll();
}

void ControlPanel::SetSliderLabel(int i) {
    wchar_t buf[32];
    swprintf(buf, 32, L"%.*f", sliders_[i].decimals, *sliders_[i].value);
    SetWindowTextW(sliders_[i].label, buf);
}

void ControlPanel::SyncSlider(int i) {
    const Slider& s = sliders_[i];
    int pos = (int)std::lround((*s.value - s.lo) / (s.hi - s.lo) * 1000.0f);
    SendMessageW(s.track, TBM_SETPOS, TRUE, std::clamp(pos, 0, 1000));
    SetSliderLabel(i);
}

void ControlPanel::SyncBlendCombo() {
    const auto& b = library::BuiltInPresets();
    int sel = -1;
    for (size_t i = 0; i < b.size(); ++i)
        if (std::fabs(b[i].pattern.F - st_->scene.pattern.blendF) < 1e-5f &&
            std::fabs(b[i].pattern.K - st_->scene.pattern.blendK) < 1e-5f) { sel = (int)i; break; }
    SendMessageW(blend_, CB_SETCURSEL, sel, 0);
}

void ControlPanel::SyncAll() {
    for (int i = 0; i < (int)sliders_.size(); ++i) SyncSlider(i);
    const Scene& sc = st_->scene;
    SendMessageW(orient_, CB_SETCURSEL, sc.pattern.orient, 0);
    SendMessageW(variation_, CB_SETCURSEL, sc.pattern.variation, 0);
    SendMessageW(palette_, CB_SETCURSEL, sc.look.palette, 0);
    SendMessageW(grid_, CB_SETCURSEL, st_->gridDiv, 0);
    SendMessageW(seed_, CB_SETCURSEL, std::max(0, sc.pattern.seed), 0);
    SyncBlendCombo();
    ui::SetCheck(reseed_, st_->reseedOnChange);
    ui::SetCheck(sharp_, sc.look.sharp);
    ui::SetCheck(invert_, sc.look.invert);
    ui::SetCheck(smooth_, sc.look.smooth);
    ui::SetCheck(tile_, st_->view.tile);
    ui::SetCheck(cursor_, st_->hideCursor);
    ui::SetCheck(pause_, st_->paused);
    for (int i = 0; i < 2; ++i) {
        if (swatchBrush_[i]) DeleteObject(swatchBrush_[i]);
        swatchBrush_[i] = CreateSolidBrush(ui::ToColorRef(sc.look.color[i]));
        InvalidateRect(swatch_[i], nullptr, TRUE);
    }
}

void ControlPanel::RefreshPresets(int selectIndex) {
    presets_ = library::AllPresets();
    SendMessageW(preset_, CB_RESETCONTENT, 0, 0);
    for (const Scene& s : presets_) {
        std::wstring label = s.builtIn ? s.name : L"Saved · " + s.name;
        SendMessageW(preset_, CB_ADDSTRING, 0, (LPARAM)label.c_str());
    }
    SendMessageW(preset_, CB_ADDSTRING, 0, (LPARAM)L"Custom");
    SelectPreset(selectIndex);
}

void ControlPanel::SelectPreset(int index) {
    if (index < 0 || index >= (int)presets_.size()) index = (int)presets_.size();   // "Custom"
    SendMessageW(preset_, CB_SETCURSEL, index, 0);
}

int ControlPanel::SelectedPreset() const {
    int sel = (int)SendMessageW(preset_, CB_GETCURSEL, 0, 0);
    return sel >= 0 && sel < (int)presets_.size() ? sel : -1;
}

void ControlPanel::SetFullscreenLabel(bool fullscreen) {
    SetWindowTextW(fullscreen_, fullscreen ? L"Exit full screen  (Esc)" : L"Full screen  (F11)");
}

void ControlPanel::SetStatus(const std::wstring& text) { SetWindowTextW(status_, text.c_str()); }

void ControlPanel::ScrollTo(int pos) {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    pos = std::clamp(pos, 0, std::max(0, contentH_ - (int)rc.bottom));
    int d = scroll_ - pos;
    if (d) {
        ScrollWindowEx(hwnd_, 0, d, nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
        scroll_ = pos;
    }
    SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL, 0,
                     std::max(0, contentH_ - 1), (UINT)rc.bottom, scroll_, 0};
    SetScrollInfo(hwnd_, SB_VERT, &si, TRUE);
}

LRESULT CALLBACK ControlPanel::Proc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = (ControlPanel*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (self) return self->Handle(msg, wp, lp);
    return DefWindowProcW(hw, msg, wp, lp);
}

LRESULT ControlPanel::Handle(UINT msg, WPARAM wp, LPARAM lp) {
    Scene& sc = st_->scene;
    switch (msg) {
    case WM_HSCROLL: {
        for (int i = 0; i < (int)sliders_.size(); ++i) {
            Slider& s = sliders_[i];
            if (s.track != (HWND)lp) continue;
            int pos = (int)SendMessageW(s.track, TBM_GETPOS, 0, 0);
            float v = s.lo + (s.hi - s.lo) * pos / 1000.0f;
            if (s.decimals == 0) v = std::round(v);
            *s.value = v;
            SetSliderLabel(i);
            if (s.pattern) MarkCustom();
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (code == CBN_SELCHANGE) {
            int sel = (int)SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0);
            if (sel < 0) return 0;
            switch (id) {
            case ID_PRESET: if (sel < (int)presets_.size()) listener_->OnPresetChosen(presets_[sel]); break;
            case ID_ORIENT: sc.pattern.orient = sel; MarkCustom(); break;
            case ID_VARIATION: sc.pattern.variation = sel; MarkCustom(); break;
            case ID_BLEND: {
                const Scene& b = library::BuiltInPresets()[sel];
                sc.pattern.blendF = b.pattern.F;
                sc.pattern.blendK = b.pattern.K;
                MarkCustom();
                break;
            }
            case ID_PALETTE:
                sc.look.palette = sel;
                sc.look.sharp = library::Palettes()[sel].sharp;
                ui::SetCheck(sharp_, sc.look.sharp);
                listener_->OnPaletteChanged();
                break;
            case ID_GRID: st_->gridDiv = sel; listener_->OnGridChanged(); break;
            case ID_SEED: sc.pattern.seed = sel; listener_->OnSeedChanged(); break;
            }
        } else if (code == BN_CLICKED) {
            HWND c = (HWND)lp;
            switch (id) {
            case ID_RESEED: st_->reseedOnChange = ui::IsChecked(c); break;
            case ID_SHARP: sc.look.sharp = ui::IsChecked(c); break;
            case ID_INVERT: sc.look.invert = ui::IsChecked(c); break;
            case ID_SMOOTH: sc.look.smooth = ui::IsChecked(c); break;
            case ID_TILE: st_->view.tile = ui::IsChecked(c); break;
            case ID_HIDECURSOR:
                st_->hideCursor = ui::IsChecked(c);
                listener_->OnPanelCommand(PanelCommand::CursorChanged);
                break;
            case ID_PAUSE:
                st_->paused = ui::IsChecked(c);
                listener_->OnPanelCommand(PanelCommand::PauseChanged);
                break;
            case ID_COLOR1:
            case ID_COLOR2: {
                int i = id - ID_COLOR1;
                if (ui::PickColor(GetAncestor(hwnd_, GA_ROOT), sc.look.color[i])) {
                    sc.look.palette = library::CustomPaletteIndex();
                    sc.look.sharp = false;
                    SyncAll();
                    listener_->OnPaletteChanged();
                }
                break;
            }
            case ID_FULLSCREEN: listener_->OnPanelCommand(PanelCommand::ToggleFullscreen); break;
            case ID_RESETVIEW: listener_->OnPanelCommand(PanelCommand::ResetView); break;
            case ID_RESET: listener_->OnPanelCommand(PanelCommand::Reset); break;
            case ID_CLEAR: listener_->OnPanelCommand(PanelCommand::Clear); break;
            case ID_DROPS: listener_->OnPanelCommand(PanelCommand::AddDrops); break;
            case ID_SAVEPRESET: listener_->OnPanelCommand(PanelCommand::SavePreset); break;
            case ID_DELETEPRESET: listener_->OnPanelCommand(PanelCommand::DeletePreset); break;
            case ID_SCREENSAVER: listener_->OnPanelCommand(PanelCommand::Screensaver); break;
            default: return 0;
            }
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        HWND c = (HWND)lp;
        for (int i = 0; i < 2; ++i)
            if (c == swatch_[i]) return (LRESULT)swatchBrush_[i];
        SetBkMode(dc, TRANSPARENT);
        COLORREF col = ui::St().text;
        if (std::find(headers_.begin(), headers_.end(), c) != headers_.end()) col = ui::St().header;
        else if (c == status_) col = ui::St().muted;
        SetTextColor(dc, col);
        return (LRESULT)ui::St().panelBrush;
    }
    case WM_VSCROLL: {
        SCROLLINFO si = {sizeof(si), SIF_ALL};
        GetScrollInfo(hwnd_, SB_VERT, &si);
        int pos = scroll_;
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= S(24); break;
        case SB_LINEDOWN: pos += S(24); break;
        case SB_PAGEUP: pos -= (int)si.nPage; break;
        case SB_PAGEDOWN: pos += (int)si.nPage; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = contentH_; break;
        }
        ScrollTo(pos);
        return 0;
    }
    case WM_MOUSEWHEEL:
        ScrollTo(scroll_ - GET_WHEEL_DELTA_WPARAM(wp) * S(48) / WHEEL_DELTA);
        return 0;
    case WM_SIZE:
        ScrollTo(scroll_);
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}
