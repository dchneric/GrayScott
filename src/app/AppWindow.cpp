#include "app/AppWindow.h"

#include "app/ScreensaverDialog.h"
#include "core/Library.h"
#include "ui/UiKit.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

using ui::S;

static AppWindow* gApp = nullptr;   // one instance per process

int AppWindow::Run(HINSTANCE inst, int show) {
    gApp = this;
    library::LoadUserPresets();

    WNDCLASSEXW wc = {sizeof(wc)};
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"GrayScottMain";
    wc.hbrBackground = ui::St().panelBrush;
    RegisterClassExW(&wc);
    wc.lpfnWndProc = ViewProc;
    wc.lpszClassName = L"GrayScottView";
    wc.style = CS_OWNDC;
    wc.hbrBackground = nullptr;
    wc.hCursor = nullptr;   // set in WM_SETCURSOR (crosshair or hidden)
    RegisterClassExW(&wc);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int ww = std::min(S(1400), (int)((wa.right - wa.left) * 0.92f));
    int wh = std::min(S(920), (int)((wa.bottom - wa.top) * 0.92f));
    main_ = CreateWindowExW(0, L"GrayScottMain", L"Gray-Scott Reaction–Diffusion (OpenGL)",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, wa.left + ((wa.right - wa.left) - ww) / 2,
                            wa.top + ((wa.bottom - wa.top) - wh) / 2, ww, wh, nullptr, nullptr, inst, nullptr);
    view_ = CreateWindowExW(0, L"GrayScottView", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10, main_,
                            nullptr, inst, nullptr);

    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(MonitorFromWindow(main_, MONITOR_DEFAULTTONEAREST), &mi);
    st_.monitorW = mi.rcMonitor.right - mi.rcMonitor.left;
    st_.monitorH = mi.rcMonitor.bottom - mi.rcMonitor.top;

    // Start with the first built-in preset and the default look.
    st_.scene.name = library::BuiltInPresets()[0].name;
    MergePattern(st_.scene.pattern, library::BuiltInPresets()[0].pattern);
    st_.scene.hasLook = true;

    std::string error;
    int d = kGridDivs[st_.gridDiv];
    if (!gl_.Create(view_, error) || !engine_.Init(st_.monitorW / d, st_.monitorH / d, error)) {
        MessageBoxA(main_, error.c_str(), "Gray-Scott", MB_ICONERROR);
        return 1;
    }
    engine_.SetPalette(st_.scene.look);
    Reseed();

    panel_.Create(main_, &st_, this);
    Layout();
    ShowWindow(main_, show);
    UpdateWindow(main_);
    SetFocus(view_);

    MSG msg;
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return (int)msg.wParam;
            // Window-wide shortcuts, whichever control has focus.
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_F11) { SetFullscreen(!fullscreen_); continue; }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && fullscreen_) { SetFullscreen(false); continue; }
            if (!IsDialogMessageW(main_, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (IsIconic(main_)) { Sleep(30); continue; }
        Frame();
    }
}

void AppWindow::ClientSize(int& w, int& h) const {
    RECT rc;
    GetClientRect(view_, &rc);
    w = std::max(1, (int)rc.right);
    h = std::max(1, (int)rc.bottom);
}

void AppWindow::Frame() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!freq_.QuadPart) { QueryPerformanceFrequency(&freq_); statT_ = now; }
    int w, h;
    ClientSize(w, h);

    Brush brush;
    brush.radius = st_.brush;
    if (painting_) {
        float u, v;
        engine_.ScreenToUV(st_.view, w, h, mouseX_, mouseY_, u, v);
        if (st_.view.tile || (u >= 0 && u <= 1 && v >= 0 && v <= 1)) {
            brush.mode = erasing_ ? 2 : 1;
            brush.u = u - std::floor(u);
            brush.v = v - std::floor(v);
        }
    }
    long long before = engine_.StepsDone();
    engine_.Frame(st_.scene, st_.view, w, h, st_.paused, brush);
    gl_.Swap();

    ++frames_;
    statSteps_ += engine_.StepsDone() - before;
    float el = (float)(now.QuadPart - statT_.QuadPart) / (float)freq_.QuadPart;
    if (el >= 0.5f) {
        wchar_t buf[256];
        swprintf(buf, 256, L"%.0f FPS   ·   %d × %d grid\n%.0f steps/s   ·   %s", frames_ / el, engine_.GridWidth(),
                 engine_.GridHeight(), statSteps_ / el, st_.paused ? L"paused" : L"running");
        panel_.SetStatus(buf);
        frames_ = 0;
        statSteps_ = 0;
        statT_ = now;
    }
}

void AppWindow::Layout() {
    RECT rc;
    GetClientRect(main_, &rc);
    int w = rc.right, h = rc.bottom;
    int pw = panelVisible_ ? S(ControlPanel::kWidth) + GetSystemMetrics(SM_CXVSCROLL) : 0;
    if (panel_.Hwnd()) {
        ShowWindow(panel_.Hwnd(), panelVisible_ ? SW_SHOW : SW_HIDE);
        if (panelVisible_) MoveWindow(panel_.Hwnd(), 0, 0, pw, h, TRUE);
    }
    if (view_) MoveWindow(view_, pw, 0, std::max(1, w - pw), std::max(1, h), TRUE);
}

void AppWindow::SetPanelVisible(bool visible) {
    panelVisible_ = visible;
    Layout();
    if (!visible || GetFocus() == nullptr) SetFocus(view_);
}

// Borderless window covering the whole monitor; the panel is hidden by default
// (H brings it back). Leaving restores the previous style and placement.
void AppWindow::SetFullscreen(bool on) {
    if (on == fullscreen_) return;
    if (on) {
        savedStyle_ = GetWindowLongW(main_, GWL_STYLE);
        savedPlacement_.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(main_, &savedPlacement_);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(main_, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongW(main_, GWL_STYLE, (savedStyle_ & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        fullscreen_ = true;
        panelVisible_ = false;
        // One pixel taller than the monitor: an exact monitor-sized GL window gets
        // promoted to a direct-flip "fullscreen optimisation" surface, which leaves
        // stale/partial frames when the child view resizes. The extra row is off-screen.
        SetWindowPos(main_, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top + 1, SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongW(main_, GWL_STYLE, savedStyle_);
        fullscreen_ = false;
        panelVisible_ = true;
        SetWindowPlacement(main_, &savedPlacement_);
        SetWindowPos(main_, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    panel_.SetFullscreenLabel(fullscreen_);
    Layout();
    SetFocus(view_);
}

void AppWindow::ApplyCursor() {
    POINT pt;
    GetCursorPos(&pt);
    if (WindowFromPoint(pt) == view_) SetCursor(st_.hideCursor ? nullptr : LoadCursorW(nullptr, IDC_CROSS));
}

void AppWindow::ResizeGrid() {
    int d = kGridDivs[st_.gridDiv];
    engine_.ResizeGrid((st_.monitorW + d / 2) / d, (st_.monitorH + d / 2) / d);
    Reseed();
}

// --- Presets ----------------------------------------------------------------

void AppWindow::OnPresetChosen(const Scene& preset) {
    MergePattern(st_.scene.pattern, preset.pattern);
    st_.scene.name = preset.name;
    if (preset.hasLook) {   // saved presets carry their own colours and display settings
        st_.scene.look = preset.look;
        engine_.SetPalette(st_.scene.look);
    }
    panel_.SyncAll();
    if (st_.reseedOnChange) Reseed();
}

void AppWindow::StepPreset(int delta) {
    int n = (int)panel_.Presets().size();
    int cur = panel_.SelectedPreset();
    int next = cur < 0 ? (delta > 0 ? 0 : n - 1) : ((cur + delta) % n + n) % n;
    panel_.SelectPreset(next);
    OnPresetChosen(panel_.Presets()[next]);
}

void AppWindow::StepPalette(int delta) {
    int n = (int)library::Palettes().size();
    st_.scene.look.palette = ((st_.scene.look.palette + delta) % n + n) % n;
    st_.scene.look.sharp = library::Palettes()[st_.scene.look.palette].sharp;
    panel_.SyncAll();
    OnPaletteChanged();
}

void AppWindow::SavePreset() {
    std::wstring name = panel_.SelectedPreset() >= 0 ? st_.scene.name : L"My preset";
    if (!ui::InputBox(main_, L"Save preset", L"Name for the current pattern and colours:", name) || name.empty())
        return;
    Scene s = st_.scene;
    s.name = name;
    s.hasLook = true;
    s.builtIn = false;
    auto& user = library::UserPresets();
    auto it = std::find_if(user.begin(), user.end(), [&](const Scene& u) { return u.name == name; });
    int index;
    if (it != user.end()) { *it = s; index = (int)(it - user.begin()); }   // same name: overwrite
    else { user.push_back(s); index = (int)user.size() - 1; }
    if (!library::SaveUserPresets())
        MessageBoxW(main_, (L"Could not write " + library::DataDir() + L"\\presets.ini.\nThe folder may be read-only.").c_str(), L"Save preset", MB_ICONERROR);
    st_.scene.name = name;
    panel_.RefreshPresets((int)library::BuiltInPresets().size() + index);
}

void AppWindow::DeletePreset() {
    int sel = panel_.SelectedPreset();
    int first = (int)library::BuiltInPresets().size();
    if (sel < first) {
        MessageBoxW(main_, L"Select one of your saved presets (\"Saved · …\") to delete it.\nBuilt-in presets cannot be deleted.",
                    L"Delete preset", MB_ICONINFORMATION);
        return;
    }
    auto& user = library::UserPresets();
    std::wstring msg = L"Delete the saved preset \"" + user[sel - first].name + L"\"?";
    if (MessageBoxW(main_, msg.c_str(), L"Delete preset", MB_ICONQUESTION | MB_OKCANCEL) != IDOK) return;
    user.erase(user.begin() + (sel - first));
    library::SaveUserPresets();
    panel_.RefreshPresets(-1);
}

// --- PanelListener ---------------------------------------------------------

void AppWindow::OnPaletteChanged() { engine_.SetPalette(st_.scene.look); }
void AppWindow::OnGridChanged() { ResizeGrid(); }
void AppWindow::OnSeedChanged() { Reseed(); }

void AppWindow::OnPanelCommand(PanelCommand cmd) {
    switch (cmd) {
    case PanelCommand::Reset: Reseed(); break;
    case PanelCommand::Clear: engine_.Reseed(st_.scene.pattern, SEED_EMPTY); break;
    case PanelCommand::AddDrops: engine_.AddDrops(st_.scene.pattern); break;
    case PanelCommand::ToggleFullscreen: SetFullscreen(!fullscreen_); break;
    case PanelCommand::ResetView: st_.view.cx = st_.view.cy = 0.5f; st_.view.zoom = 1.0f; break;
    case PanelCommand::SavePreset: SavePreset(); break;
    case PanelCommand::DeletePreset: DeletePreset(); break;
    case PanelCommand::Screensaver: {
        ScreensaverDialog dlg;
        dlg.Run(main_, st_.scene);
        break;
    }
    case PanelCommand::CursorChanged: ApplyCursor(); break;
    case PanelCommand::PauseChanged: break;
    }
    SetFocus(view_);   // keep keyboard shortcuts working after a click
}

// --- Window procedures -----------------------------------------------------

LRESULT CALLBACK AppWindow::MainProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (gApp && gApp->main_) gApp->Layout();
        return 0;
    case WM_GETMINMAXINFO: {
        auto mmi = (MINMAXINFO*)lp;
        mmi->ptMinTrackSize.x = S(ControlPanel::kWidth + 360);
        mmi->ptMinTrackSize.y = S(360);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

LRESULT CALLBACK AppWindow::ViewProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    return gApp ? gApp->HandleView(hw, msg, wp, lp) : DefWindowProcW(hw, msg, wp, lp);
}

LRESULT AppWindow::HandleView(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(st_.hideCursor ? nullptr : LoadCursorW(nullptr, IDC_CROSS));
            return TRUE;
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hw, &ps);
        EndPaint(hw, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetFocus(hw);
        SetCapture(hw);
        if (wp & MK_CONTROL) { painting_ = true; erasing_ = (wp & MK_SHIFT) != 0; }
        else panning_ = true;
        lastX_ = mouseX_ = GET_X_LPARAM(lp);
        lastY_ = mouseY_ = GET_Y_LPARAM(lp);
        return 0;
    case WM_RBUTTONDOWN:
        SetFocus(hw);
        SetCapture(hw);
        painting_ = true;
        erasing_ = (wp & MK_SHIFT) != 0;
        mouseX_ = GET_X_LPARAM(lp);
        mouseY_ = GET_Y_LPARAM(lp);
        return 0;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        mouseX_ = x;
        mouseY_ = y;
        if (panning_) {
            int w, h;
            ClientSize(w, h);
            float s = engine_.PixelsPerCell(st_.view, w, h);
            st_.view.cx -= (x - lastX_) / (s * engine_.GridWidth());
            st_.view.cy += (y - lastY_) / (s * engine_.GridHeight());
            if (st_.view.tile) {   // keep the centre near the origin; the image repeats anyway
                st_.view.cx -= std::floor(st_.view.cx);
                st_.view.cy -= std::floor(st_.view.cy);
            }
        }
        if (painting_) erasing_ = (wp & MK_SHIFT) != 0;
        lastX_ = x;
        lastY_ = y;
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        panning_ = painting_ = false;
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        panning_ = painting_ = false;
        return 0;
    case WM_MOUSEWHEEL: {   // zoom about the cursor
        float steps = GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        int w, h;
        ClientSize(w, h);
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};   // wheel coordinates are screen-relative
        ScreenToClient(hw, &pt);
        float u0, v0, u1, v1;
        engine_.ScreenToUV(st_.view, w, h, pt.x, pt.y, u0, v0);
        st_.view.zoom = std::clamp(st_.view.zoom * std::pow(1.15f, steps), 0.25f, 32.0f);
        engine_.ScreenToUV(st_.view, w, h, pt.x, pt.y, u1, v1);
        st_.view.cx += u0 - u1;
        st_.view.cy += v0 - v1;
        return 0;
    }
    case WM_KEYDOWN:
        switch (wp) {
        case 'H': SetPanelVisible(!panelVisible_); break;
        case 'C': st_.hideCursor = !st_.hideCursor; panel_.SyncAll(); ApplyCursor(); break;
        case 'V': OnPanelCommand(PanelCommand::ResetView); break;
        case 'S': st_.scene.look.sharp = !st_.scene.look.sharp; panel_.SyncAll(); break;
        case 'I': st_.scene.look.invert = !st_.scene.look.invert; panel_.SyncAll(); break;
        case 'N': StepPreset(+1); break;
        case 'P': StepPreset(-1); break;
        case VK_OEM_4: StepPalette(-1); break;   // [
        case VK_OEM_6: StepPalette(+1); break;   // ]
        case VK_SPACE: st_.paused = !st_.paused; panel_.SyncAll(); break;
        case 'R': Reseed(); break;
        case 'D': engine_.AddDrops(st_.scene.pattern); break;
        }
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}
