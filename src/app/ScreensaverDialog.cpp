#include "app/ScreensaverDialog.h"

#include "core/Library.h"
#include "saver/SaverPackage.h"
#include "ui/UiKit.h"

#include <commctrl.h>
#include <commdlg.h>

#include <algorithm>
#include <cwchar>

using ui::S;

namespace {

enum {
    ID_AVAILABLE = 300, ID_PLAYLIST, ID_PALETTE, ID_SECONDS, ID_ADD, ID_UP, ID_DOWN, ID_REMOVE, ID_SETLEN, ID_GRID,
    ID_SHUFFLE, ID_FADE, ID_PATH, ID_BROWSE, ID_EXPORT, ID_TEST, ID_CLOSE,
};

const int kClientW = 760, kClientH = 590;

}  // namespace

void ScreensaverDialog::Run(HWND owner, const Scene& current) {
    owner_ = owner;
    current_ = current;
    list_ = saver::LoadSaved();

    static bool registered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = Proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = ui::St().panelBrush;
        wc.lpszClassName = L"GrayScottSaverDialog";
        RegisterClassExW(&wc);
        registered = true;
    }
    RECT want = {0, 0, S(kClientW), S(kClientH)};
    AdjustWindowRectEx(&want, WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int w = want.right - want.left, h = want.bottom - want.top;
    RECT orc;
    GetWindowRect(owner, &orc);
    hwnd_ = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"GrayScottSaverDialog",
                            L"Screensaver playlist and export", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                            std::max(0L, (orc.left + orc.right - w) / 2), std::max(0L, (orc.top + orc.bottom - h) / 2), w,
                            h, owner, nullptr, inst, nullptr);
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);
    Build();
    ShowWindow(hwnd_, SW_SHOW);
    ui::RunModalLoop(owner, hwnd_, &done_);
}

void ScreensaverDialog::Build() {
    HFONT bold = ui::St().bold;
    auto label = [&](const wchar_t* t, int x, int y, int w, HFONT f = nullptr) {
        ui::Ctl(hwnd_, L"STATIC", t, SS_LEFT | SS_CENTERIMAGE, x, y, w, 24, 0, f);
    };
    auto button = [&](const wchar_t* t, int x, int y, int w, int id, DWORD extra = 0) {
        ui::Ctl(hwnd_, L"BUTTON", t, BS_PUSHBUTTON | WS_TABSTOP | extra, x, y, w, 30, id);
    };
    const DWORD lb = LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER | WS_TABSTOP;

    // Left: what can be added.
    label(L"1. Pick scenes (double-click or Add)", 14, 10, 330, bold);
    available_ = ui::Ctl(hwnd_, L"LISTBOX", L"", lb, 14, 38, 330, 320, ID_AVAILABLE);
    sources_.clear();
    Scene cur = current_;
    cur.name = L"Current settings (" + current_.name + L")";
    cur.hasLook = true;
    sources_.push_back(cur);
    for (const Scene& s : library::AllPresets()) sources_.push_back(s);
    for (const Scene& s : sources_) {
        std::wstring t = s.builtIn || &s == &sources_[0] ? s.name : L"Saved · " + s.name;
        SendMessageW(available_, LB_ADDSTRING, 0, (LPARAM)t.c_str());
    }
    SendMessageW(available_, LB_SETCURSEL, 0, 0);
    label(L"Palette", 14, 368, 70);
    palette_ = ui::Ctl(hwnd_, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 84, 368, 260, 400,
                       ID_PALETTE);
    SendMessageW(palette_, CB_ADDSTRING, 0, (LPARAM)L"Scene's own (or current) colours");
    for (const Palette& p : library::Palettes()) SendMessageW(palette_, CB_ADDSTRING, 0, (LPARAM)p.name);
    SendMessageW(palette_, CB_SETMINVISIBLE, 18, 0);
    SendMessageW(palette_, CB_SETCURSEL, 0, 0);
    label(L"Seconds", 14, 404, 70);
    seconds_ = ui::Ctl(hwnd_, L"EDIT", L"60", WS_BORDER | WS_TABSTOP | ES_NUMBER, 84, 404, 70, 26, ID_SECONDS);
    button(L"Add to playlist  →", 164, 402, 180, ID_ADD);

    // Right: the playlist.
    label(L"2. Playlist (loops; new random seeds each time)", 360, 10, 386, bold);
    playlist_ = ui::Ctl(hwnd_, L"LISTBOX", L"", lb, 360, 38, 386, 320, ID_PLAYLIST);
    int bw = (386 - 18) / 4;
    button(L"Up", 360, 366, bw, ID_UP);
    button(L"Down", 360 + (bw + 6), 366, bw, ID_DOWN);
    button(L"Remove", 360 + 2 * (bw + 6), 366, bw, ID_REMOVE);
    button(L"Set length", 360 + 3 * (bw + 6), 366, bw, ID_SETLEN);
    label(L"Resolution", 360, 404, 80);
    grid_ = ui::Ctl(hwnd_, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_TABSTOP, 444, 404, 302, 300, ID_GRID);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    for (int i = 0; i < kGridDivCount; ++i) {
        int d = kGridDivs[i];
        wchar_t buf[80];
        if (d == 1) swprintf(buf, 80, L"Full screen  (%d × %d)", vw, vh);
        else swprintf(buf, 80, L"1/%d screen  (%d × %d)", d, (vw + d / 2) / d, (vh + d / 2) / d);
        SendMessageW(grid_, CB_ADDSTRING, 0, (LPARAM)buf);
    }
    SendMessageW(grid_, CB_SETCURSEL, list_.gridDiv, 0);
    shuffle_ = ui::Ctl(hwnd_, L"BUTTON", L"Shuffle order", BS_AUTOCHECKBOX | WS_TABSTOP, 444, 436, 140, 24, ID_SHUFFLE);
    fade_ = ui::Ctl(hwnd_, L"BUTTON", L"Fade between scenes", BS_AUTOCHECKBOX | WS_TABSTOP, 590, 436, 160, 24, ID_FADE);
    ui::SetCheck(shuffle_, list_.shuffle);
    ui::SetCheck(fade_, list_.fade);

    // Bottom: where to save, and the actions.
    ui::Ctl(hwnd_, L"STATIC", L"", SS_ETCHEDHORZ, 14, 474, kClientW - 28, 2, 0);
    label(L"3. Save the .scr to", 14, 486, 200, bold);
    path_ = ui::Ctl(hwnd_, L"EDIT", list_.outputPath.c_str(), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 14, 514, 620,
                    26, ID_PATH);
    button(L"Browse…", 644, 512, 102, ID_BROWSE);
    status_ = ui::Ctl(hwnd_, L"STATIC", L"Install: right-click the .scr and choose Install, or pick it in Screen Saver Settings.",
                      SS_LEFT, 14, 550, 400, 36, 0);
    button(L"Export .scr", 424, 552, 120, ID_EXPORT, BS_DEFPUSHBUTTON);
    button(L"Test", 550, 552, 90, ID_TEST);
    button(L"Close", 646, 552, 100, ID_CLOSE);
    RefreshPlaylist(0);
}

void ScreensaverDialog::RefreshPlaylist(int select) {
    SendMessageW(playlist_, LB_RESETCONTENT, 0, 0);
    const auto& pals = library::Palettes();
    for (const PlaylistEntry& e : list_.entries) {
        wchar_t buf[512];
        const wchar_t* pal = pals[std::clamp(e.scene.look.palette, 0, (int)pals.size() - 1)].name;
        swprintf(buf, 512, L"%ls   ·   %ls   ·   %d s", e.scene.name.c_str(), pal, e.seconds);
        SendMessageW(playlist_, LB_ADDSTRING, 0, (LPARAM)buf);
    }
    if (!list_.entries.empty())
        SendMessageW(playlist_, LB_SETCURSEL, std::clamp(select, 0, (int)list_.entries.size() - 1), 0);
}

int ScreensaverDialog::Seconds() const {
    int s = _wtoi(ui::GetText(seconds_).c_str());
    return s > 0 ? std::clamp(s, 5, 86400) : 60;
}

void ScreensaverDialog::ReadOptions() {
    list_.gridDiv = std::max(0, (int)SendMessageW(grid_, CB_GETCURSEL, 0, 0));
    list_.shuffle = ui::IsChecked(shuffle_);
    list_.fade = ui::IsChecked(fade_);
    list_.outputPath = ui::GetText(path_);
}

void ScreensaverDialog::AddSelected() {
    int sel = (int)SendMessageW(available_, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)sources_.size()) return;
    const Scene& src = sources_[sel];
    PlaylistEntry e;
    e.scene.name = sel == 0 ? current_.name : src.name;
    e.scene.pattern = current_.pattern;   // fills fields a built-in preset leaves unset
    MergePattern(e.scene.pattern, src.pattern);
    e.scene.look = src.hasLook ? src.look : current_.look;
    e.scene.hasLook = true;
    int pal = (int)SendMessageW(palette_, CB_GETCURSEL, 0, 0);
    if (pal > 0) {
        e.scene.look.palette = pal - 1;
        e.scene.look.sharp = library::Palettes()[pal - 1].sharp;
    }
    e.seconds = Seconds();
    list_.entries.push_back(e);
    RefreshPlaylist((int)list_.entries.size() - 1);
}

void ScreensaverDialog::Move(int delta) {
    int sel = (int)SendMessageW(playlist_, LB_GETCURSEL, 0, 0);
    int to = sel + delta;
    if (sel < 0 || to < 0 || to >= (int)list_.entries.size()) return;
    std::swap(list_.entries[sel], list_.entries[to]);
    RefreshPlaylist(to);
}

void ScreensaverDialog::Remove() {
    int sel = (int)SendMessageW(playlist_, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)list_.entries.size()) return;
    list_.entries.erase(list_.entries.begin() + sel);
    RefreshPlaylist(sel);
}

void ScreensaverDialog::SetLength() {
    int sel = (int)SendMessageW(playlist_, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)list_.entries.size()) return;
    list_.entries[sel].seconds = Seconds();
    RefreshPlaylist(sel);
}

void ScreensaverDialog::Browse() {
    wchar_t file[MAX_PATH * 4] = {};
    wcsncpy_s(file, ui::GetText(path_).c_str(), _TRUNCATE);
    OPENFILENAMEW ofn = {sizeof(ofn)};
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"Screen savers (*.scr)\0*.scr\0All files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH * 4;
    ofn.lpstrDefExt = L"scr";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) SetWindowTextW(path_, file);
}

void ScreensaverDialog::Export() {
    ReadOptions();
    std::wstring& path = list_.outputPath;
    if (path.empty()) { SetWindowTextW(status_, L"Choose where to save the .scr first."); return; }
    if (path.size() < 4 || _wcsicmp(path.c_str() + path.size() - 4, L".scr") != 0) {
        path += L".scr";
        SetWindowTextW(path_, path.c_str());
    }
    saver::Save(list_);
    std::wstring error;
    if (!saver::Export(list_, path, error)) {
        MessageBoxW(hwnd_, error.c_str(), L"Export screensaver", MB_ICONERROR);
        return;
    }
    std::wstring msg = L"Saved " + std::to_wstring(list_.entries.size()) +
                       L" scenes. Right-click the .scr → Install, or pick it in Screen Saver Settings.";
    SetWindowTextW(status_, msg.c_str());
}

void ScreensaverDialog::Test() {
    ReadOptions();
    if (GetFileAttributesW(list_.outputPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        SetWindowTextW(status_, L"Export the .scr first, then Test runs it full screen (move the mouse to stop).");
        return;
    }
    std::wstring cmd = L"\"" + list_.outputPath + L"\" /s";
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

LRESULT CALLBACK ScreensaverDialog::Proc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = (ScreensaverDialog*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (self) return self->Handle(msg, wp, lp);
    return DefWindowProcW(hw, msg, wp, lp);
}

LRESULT ScreensaverDialog::Handle(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id == ID_AVAILABLE && code == LBN_DBLCLK) { AddSelected(); return 0; }
        if (code != BN_CLICKED) return 0;
        switch (id) {
        case ID_ADD: AddSelected(); break;
        case ID_UP: Move(-1); break;
        case ID_DOWN: Move(+1); break;
        case ID_REMOVE: Remove(); break;
        case ID_SETLEN: SetLength(); break;
        case ID_BROWSE: Browse(); break;
        case IDOK:   // Enter
        case ID_EXPORT: Export(); break;
        case ID_TEST: Test(); break;
        case IDCANCEL:   // Esc
        case ID_CLOSE: SendMessageW(hwnd_, WM_CLOSE, 0, 0); break;
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        SetBkMode((HDC)wp, TRANSPARENT);
        SetTextColor((HDC)wp, (HWND)lp == status_ ? ui::St().muted : ui::St().text);
        return (LRESULT)ui::St().panelBrush;
    }
    case WM_CLOSE:
        ReadOptions();
        saver::Save(list_);
        DestroyWindow(hwnd_);
        return 0;
    case WM_DESTROY:
        done_ = true;
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}
