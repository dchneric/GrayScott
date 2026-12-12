#include "ui/UiKit.h"

#include <commctrl.h>
#include <commdlg.h>

namespace ui {

static Style gStyle;

void InitStyle() {
    HDC sdc = GetDC(nullptr);
    gStyle.dpi = GetDeviceCaps(sdc, LOGPIXELSY);
    ReleaseDC(nullptr, sdc);
    NONCLIENTMETRICSW ncm = {sizeof(ncm)};
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    gStyle.font = CreateFontIndirectW(&ncm.lfMessageFont);
    LOGFONTW lf = ncm.lfMessageFont;
    lf.lfWeight = FW_SEMIBOLD;
    gStyle.bold = CreateFontIndirectW(&lf);
    lf.lfHeight = lf.lfHeight * 13 / 10;
    lf.lfWeight = FW_BOLD;
    gStyle.title = CreateFontIndirectW(&lf);
    gStyle.panelBrush = CreateSolidBrush(gStyle.panelColor);
}

const Style& St() { return gStyle; }

HWND Ctl(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
         HFONT font, int scrollY) {
    HWND hw = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y) - scrollY, S(w), S(h), parent,
                              (HMENU)(INT_PTR)id, (HINSTANCE)GetModuleHandleW(nullptr), nullptr);
    SendMessageW(hw, WM_SETFONT, (WPARAM)(font ? font : gStyle.font), TRUE);
    return hw;
}

void SetCheck(HWND c, bool on) { SendMessageW(c, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
bool IsChecked(HWND c) { return SendMessageW(c, BM_GETCHECK, 0, 0) == BST_CHECKED; }

std::wstring GetText(HWND c) {
    int n = GetWindowTextLengthW(c);
    std::wstring s((size_t)n + 1, L'\0');
    GetWindowTextW(c, s.data(), n + 1);
    s.resize((size_t)n);
    return s;
}

bool PickColor(HWND owner, uint32_t& rgb) {
    static COLORREF custom[16] = {RGB(15, 23, 42), RGB(56, 189, 248), RGB(250, 250, 249), RGB(28, 25, 23),
                                  RGB(124, 58, 237), RGB(236, 72, 153), RGB(16, 185, 129), RGB(245, 158, 11)};
    CHOOSECOLORW cc = {sizeof(cc)};
    cc.hwndOwner = owner;
    cc.rgbResult = ToColorRef(rgb);
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return false;
    rgb = FromColorRef(cc.rgbResult);
    return true;
}

void RunModalLoop(HWND owner, HWND dialog, const bool* done) {
    if (owner) EnableWindow(owner, FALSE);
    MSG msg;
    while (!*done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dialog, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (owner) {
        EnableWindow(owner, TRUE);
        SetActiveWindow(owner);
    }
}

// --- InputBox -------------------------------------------------------------

namespace {
struct InputState {
    HWND edit = nullptr;
    std::wstring text;
    bool ok = false, done = false;
};

LRESULT CALLBACK InputProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    auto* st = (InputState*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) { st->text = GetText(st->edit); st->ok = true; DestroyWindow(hw); }
        else if (LOWORD(wp) == IDCANCEL) DestroyWindow(hw);
        return 0;
    case WM_CLOSE: DestroyWindow(hw); return 0;
    case WM_DESTROY: if (st) st->done = true; return 0;
    case WM_CTLCOLORSTATIC: SetBkMode((HDC)wp, TRANSPARENT); return (LRESULT)gStyle.panelBrush;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}
}  // namespace

bool InputBox(HWND owner, const wchar_t* title, const wchar_t* prompt, std::wstring& text) {
    static bool registered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = InputProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = gStyle.panelBrush;
        wc.lpszClassName = L"GrayScottInputBox";
        RegisterClassExW(&wc);
        registered = true;
    }
    RECT want = {0, 0, S(380), S(128)};
    AdjustWindowRectEx(&want, WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    RECT orc;
    GetWindowRect(owner, &orc);
    int w = want.right - want.left, h = want.bottom - want.top;
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"GrayScottInputBox", title,
                               WS_POPUP | WS_CAPTION | WS_SYSMENU, (orc.left + orc.right - w) / 2,
                               (orc.top + orc.bottom - h) / 2, w, h, owner, nullptr, inst, nullptr);
    InputState st;
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&st);
    Ctl(dlg, L"STATIC", prompt, SS_LEFT, 14, 12, 352, 20, 0);
    st.edit = Ctl(dlg, L"EDIT", text.c_str(), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 14, 36, 352, 26, 100);
    Ctl(dlg, L"BUTTON", L"OK", BS_DEFPUSHBUTTON | WS_TABSTOP, 182, 84, 88, 30, IDOK);
    Ctl(dlg, L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_TABSTOP, 278, 84, 88, 30, IDCANCEL);
    ShowWindow(dlg, SW_SHOW);
    SetFocus(st.edit);
    SendMessageW(st.edit, EM_SETSEL, 0, -1);
    RunModalLoop(owner, dlg, &st.done);
    if (st.ok) text = st.text;
    return st.ok;
}

}  // namespace ui
