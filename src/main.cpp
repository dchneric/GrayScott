// Gray-Scott reaction-diffusion, 2D, drawn directly by fragment shaders.
// Win32 + OpenGL 3.3 core, no third-party dependencies.
//
// One executable, three roles:
//   GrayScott.exe              the interactive app
//   <name>.scr /s              screensaver, full screen (a .scr is this exe with
//                              a playlist embedded as a resource; see saver/)
//   <name>.scr /p <hwnd>       screensaver preview inside Screen Saver Settings
//   <name>.scr /c, or no args  "settings": explains how to change the playlist
//
// Source layout:
//   gl/      OpenGL loader, context and shader programs
//   render/  GLSL sources and the display renderer
//   sim/     GPU simulation and the Engine that combines it with the renderer
//   core/    parameters, presets, palettes, playlists and their text format
//   ui/      Win32 helpers (fonts, DPI, input box, colour picker)
//   app/     the interactive window, control panel and screensaver dialog
//   saver/   screensaver runtime and .scr packaging

#include "app/AppWindow.h"
#include "core/Library.h"
#include "saver/SaverPackage.h"
#include "saver/Screensaver.h"
#include "ui/UiKit.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <cwchar>
#include <cwctype>
#include <string>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {

struct Args {
    wchar_t mode = 0;     // 's', 'p', 'c' or 0
    HWND window = nullptr;
};

// Screensaver arguments: "/s", "/p 1234", "/p:1234", "/c", "/c:1234" (any case, '/' or '-').
Args ParseArgs() {
    Args a;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 2 && (argv[1][0] == L'/' || argv[1][0] == L'-')) {
        a.mode = (wchar_t)towlower(argv[1][1]);
        const wchar_t* value = argv[1][2] == L':' ? argv[1] + 3 : (argc >= 3 ? argv[2] : nullptr);
        if (value && *value) a.window = (HWND)(INT_PTR)_wcstoui64(value, nullptr, 10);
    }
    LocalFree(argv);
    return a;
}

void ShowSettingsNote(const Playlist& playlist) {
    std::wstring msg = L"This Gray-Scott screensaver plays " + std::to_wstring(playlist.entries.size()) +
                       L" scenes:\n\n";
    for (size_t i = 0; i < playlist.entries.size() && i < 20; ++i)
        msg += L"  •  " + playlist.entries[i].scene.name + L"  (" + std::to_wstring(playlist.entries[i].seconds) +
               L" s)\n";
    msg += L"\nTo change it, open GrayScott.exe, click \"Screensaver…\", edit the playlist and export again.";
    MessageBoxW(nullptr, msg.c_str(), L"Gray-Scott screensaver", MB_ICONINFORMATION);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    ui::InitStyle();
    library::LoadUserPresets();

    Args args = ParseArgs();
    Playlist embedded;
    bool isSaver = saver::LoadEmbedded(embedded);

    if (args.mode == L's' || args.mode == L'p') {
        // A plain GrayScott.exe /s plays the playlist last edited in the app.
        Playlist playlist = isSaver ? embedded : saver::LoadSaved();
        if (args.mode == L'p' && !args.window) return 0;
        return saver::Run(inst, playlist, args.mode == L'p' ? args.window : nullptr);
    }
    if (isSaver && (args.mode == L'c' || args.mode == 0)) {
        ShowSettingsNote(embedded);
        return 0;
    }
    AppWindow app;
    return app.Run(inst, show);
}
