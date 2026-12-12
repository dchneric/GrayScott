// Small Win32 helpers shared by the control panel and dialogs.
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <string>

namespace ui {

struct Style {
    int dpi = 96;
    HFONT font = nullptr, bold = nullptr, title = nullptr;
    HBRUSH panelBrush = nullptr;
    COLORREF panelColor = RGB(248, 249, 251);
    COLORREF text = RGB(32, 34, 40), header = RGB(30, 96, 170), muted = RGB(96, 100, 110);
};

void InitStyle();
const Style& St();
inline int S(int v) { return MulDiv(v, St().dpi, 96); }   // logical px -> device px

// Creates a visible child control; x/y/w/h are logical px (DPI-scaled here),
// scrollY is the parent's current scroll offset in device px.
HWND Ctl(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
         HFONT font = nullptr, int scrollY = 0);

void SetCheck(HWND c, bool on);
bool IsChecked(HWND c);
std::wstring GetText(HWND c);

// Colour chooser; rgb is 0xRRGGBB in and out. Returns false if cancelled.
bool PickColor(HWND owner, uint32_t& rgb);

// Modal one-line text prompt. Returns false if cancelled.
bool InputBox(HWND owner, const wchar_t* title, const wchar_t* prompt, std::wstring& text);

// Runs a modal message loop until *done is set; the owner is disabled meanwhile.
void RunModalLoop(HWND owner, HWND dialog, const bool* done);

inline COLORREF ToColorRef(uint32_t rgb) { return RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }
inline uint32_t FromColorRef(COLORREF c) {
    return ((uint32_t)GetRValue(c) << 16) | ((uint32_t)GetGValue(c) << 8) | GetBValue(c);
}

}  // namespace ui
