#include "saver/Screensaver.h"

#include "gl/GLContext.h"
#include "sim/Engine.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numeric>
#include <random>
#include <vector>

namespace saver {
namespace {

const float kFadeSeconds = 0.8f;

class ScreensaverWindow {
public:
    ScreensaverWindow(const Playlist& playlist, HWND previewParent) : list_(playlist), parent_(previewParent) {}

    int Run(HINSTANCE inst) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.style = CS_OWNDC;
        wc.lpfnWndProc = Proc;
        wc.hInstance = inst;
        wc.lpszClassName = L"GrayScottSaver";
        RegisterClassExW(&wc);

        int x, y, w, h;
        DWORD style, exStyle = 0;
        if (parent_) {
            RECT rc;
            GetClientRect(parent_, &rc);
            x = y = 0;
            w = rc.right;
            h = rc.bottom;
            style = WS_CHILD | WS_VISIBLE;
        } else {   // the whole virtual desktop (all monitors)
            x = GetSystemMetrics(SM_XVIRTUALSCREEN);
            y = GetSystemMetrics(SM_YVIRTUALSCREEN);
            w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            // One pixel taller than the desktop, as in the app's full screen: an
            // exactly screen-sized GL window is promoted to direct flip, which
            // bypasses the compositor (screen capture shows the desktop and
            // child-window changes can leave stale frames).
            h = GetSystemMetrics(SM_CYVIRTUALSCREEN) + 1;
            style = WS_POPUP | WS_VISIBLE;
            exStyle = WS_EX_TOPMOST;
        }
        hwnd_ = CreateWindowExW(exStyle, L"GrayScottSaver", L"Gray-Scott screensaver", style, x, y, std::max(1, w),
                                std::max(1, h), parent_, nullptr, inst, this);
        if (!hwnd_) return 1;
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);

        std::string error;
        int div = parent_ ? 1 : kGridDivs[std::clamp(list_.gridDiv, 0, kGridDivCount - 1)];
        if (!gl_.Create(hwnd_, error) ||
            !engine_.Init(std::max(16, (w + div / 2) / div), std::max(16, (h + div / 2) / div), error)) {
            if (!parent_) MessageBoxA(nullptr, error.c_str(), "Gray-Scott screensaver", MB_ICONERROR);
            DestroyWindow(hwnd_);
            return 1;
        }
        order_.resize(list_.entries.size());
        std::iota(order_.begin(), order_.end(), 0);
        pos_ = (int)order_.size();   // forces a (shuffled) new round
        QueryPerformanceFrequency(&freq_);
        NextScene();

        MSG msg;
        while (!done_) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) done_ = true;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (done_ || (parent_ && !IsWindow(parent_))) break;
            Frame();
        }
        engine_.Release();
        gl_.Destroy();
        if (IsWindow(hwnd_)) DestroyWindow(hwnd_);
        return 0;
    }

private:
    double Now() const {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return (double)t.QuadPart / (double)freq_.QuadPart;
    }

    void NextScene() {
        if (++pos_ >= (int)order_.size()) {
            pos_ = 0;
            if (list_.shuffle && order_.size() > 1) {
                int last = order_.back();
                std::shuffle(order_.begin(), order_.end(), engine_.Rng());
                if (order_.front() == last) std::swap(order_.front(), order_.back());   // no immediate repeat
            }
        }
        scene_ = list_.entries[order_[pos_]].scene;
        seconds_ = std::max(1, list_.entries[order_[pos_]].seconds);
        if (scene_.pattern.steps <= 0) scene_.pattern.steps = 12;
        engine_.SetPalette(scene_.look);
        engine_.Reseed(scene_.pattern, std::max(0, scene_.pattern.seed));   // random positions every time
        start_ = Now();
    }

    void Frame() {
        double t = Now() - start_;
        if (t >= seconds_) {
            NextScene();
            t = 0;
        }
        float fade = 1.0f;
        if (list_.fade) {
            fade = (float)std::min(t / kFadeSeconds, (seconds_ - t) / kFadeSeconds);
            fade = std::clamp(fade, 0.0f, 1.0f);
        }
        RECT rc;
        GetClientRect(hwnd_, &rc);
        ViewState view;
        engine_.Frame(scene_, view, std::max(1, (int)rc.right), std::max(1, (int)rc.bottom), false, Brush(), fade);
        gl_.Swap();
    }

    void Quit() { done_ = true; }

    static LRESULT CALLBACK Proc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
        auto* self = (ScreensaverWindow*)GetWindowLongPtrW(hw, GWLP_USERDATA);
        if (self && !self->parent_) {   // full screen: any input ends the screensaver
            switch (msg) {
            case WM_SETCURSOR: SetCursor(nullptr); return TRUE;
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
                self->Quit();
                return 0;
            case WM_MOUSEMOVE: {
                POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                if (!self->havePos_) { self->firstPos_ = p; self->havePos_ = true; }
                else if (std::abs(p.x - self->firstPos_.x) > 8 || std::abs(p.y - self->firstPos_.y) > 8) self->Quit();
                return 0;
            }
            case WM_ACTIVATEAPP:
                if (!wp) self->Quit();
                break;
            case WM_SYSCOMMAND:
                if ((wp & 0xFFF0) == SC_SCREENSAVE || (wp & 0xFFF0) == SC_CLOSE) return 0;
                break;
            }
        }
        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hw, &ps);
            EndPaint(hw, &ps);
            return 0;
        }
        case WM_CLOSE:
        case WM_DESTROY:
            if (self) self->Quit();
            break;
        }
        return DefWindowProcW(hw, msg, wp, lp);
    }

    Playlist list_;
    HWND parent_ = nullptr, hwnd_ = nullptr;
    GLContext gl_;
    Engine engine_;
    Scene scene_;
    std::vector<int> order_;
    int pos_ = 0, seconds_ = 60;
    double start_ = 0;
    LARGE_INTEGER freq_{};
    bool done_ = false, havePos_ = false;
    POINT firstPos_{};
};

}  // namespace

int Run(HINSTANCE inst, const Playlist& playlist, HWND previewParent) {
    if (playlist.entries.empty()) return 0;
    ScreensaverWindow window(playlist, previewParent);
    return window.Run(inst);
}

}  // namespace saver
