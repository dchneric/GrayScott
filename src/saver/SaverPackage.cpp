#include "saver/SaverPackage.h"

#include "core/Library.h"
#include "core/SceneIO.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace {

const wchar_t* const kResourceName = L"GSPLAYLIST";

std::wstring SelfPath() {
    std::wstring path(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, path.data(), (DWORD)path.size());
    path.resize(n);
    return path;
}

std::wstring LastErrorText() {
    wchar_t* buf = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, GetLastError(), 0, (LPWSTR)&buf, 0, nullptr);
    std::wstring s = buf ? buf : L"unknown error";
    LocalFree(buf);
    while (!s.empty() && (s.back() == L'\n' || s.back() == L'\r')) s.pop_back();
    return s;
}

std::wstring SavedPath() { return library::DataDir() + L"\\screensaver.ini"; }

}  // namespace

namespace saver {

bool Export(const Playlist& playlist, const std::wstring& path, std::wstring& error) {
    if (playlist.entries.empty()) { error = L"The playlist is empty."; return false; }
    if (!CopyFileW(SelfPath().c_str(), path.c_str(), FALSE)) {
        error = L"Could not write " + path + L":\n" + LastErrorText();
        return false;
    }
    std::string data = sceneio::ToUtf8(sceneio::PlaylistToText(playlist));
    HANDLE h = BeginUpdateResourceW(path.c_str(), FALSE);
    if (!h) { error = L"Could not open the copy for update:\n" + LastErrorText(); return false; }
    if (!UpdateResourceW(h, RT_RCDATA, kResourceName, MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL), data.data(),
                         (DWORD)data.size())) {
        error = L"Could not embed the playlist:\n" + LastErrorText();
        EndUpdateResourceW(h, TRUE);
        return false;
    }
    if (!EndUpdateResourceW(h, FALSE)) { error = L"Could not finish writing:\n" + LastErrorText(); return false; }
    return true;
}

bool LoadEmbedded(Playlist& out) {
    HRSRC res = FindResourceW(nullptr, kResourceName, RT_RCDATA);
    if (!res) return false;
    HGLOBAL mem = LoadResource(nullptr, res);
    const char* bytes = mem ? (const char*)LockResource(mem) : nullptr;
    if (!bytes) return false;
    out = sceneio::PlaylistFromText(sceneio::FromUtf8(std::string(bytes, SizeofResource(nullptr, res))));
    return !out.entries.empty();
}

Playlist LoadSaved() {
    std::wstring text;
    Playlist p;
    if (sceneio::ReadTextFile(SavedPath(), text)) p = sceneio::PlaylistFromText(text);
    if (p.entries.empty()) {
        std::wstring output = p.outputPath;
        p = Playlist::Default();
        p.outputPath = output;
    }
    if (p.outputPath.empty()) {   // next to the running executable
        std::wstring self = SelfPath();
        p.outputPath = self.substr(0, self.find_last_of(L"\\/") + 1) + L"GrayScott.scr";
    }
    return p;
}

bool Save(const Playlist& playlist) { return sceneio::WriteTextFile(SavedPath(), sceneio::PlaylistToText(playlist)); }

}  // namespace saver
