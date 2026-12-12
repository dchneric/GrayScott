#include "core/SceneIO.h"

#include "core/Library.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <cwctype>

namespace {

const wchar_t* const kOrientNames[] = {L"none", L"linear", L"concentric", L"random"};
const wchar_t* const kVariationNames[] = {L"none", L"map", L"radial", L"horizontal"};
const wchar_t* const kSeedNames[] = {L"spots", L"centre", L"ring", L"noise", L"spiral", L"empty"};

std::wstring Num(float v) {
    wchar_t b[32];
    swprintf(b, 32, L"%.6g", v);
    return b;
}

std::wstring Hex(uint32_t c) {
    wchar_t b[16];
    swprintf(b, 16, L"%06X", c & 0xFFFFFFu);
    return b;
}

std::wstring Trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) ++a;
    while (b > a && iswspace(s[b - 1])) --b;
    return s.substr(a, b - a);
}

float ToFloat(const std::wstring& v) { return (float)wcstod(v.c_str(), nullptr); }
bool ToBool(const std::wstring& v) { return v == L"1" || v == L"true" || v == L"yes"; }

template <size_t N>
int ToEnum(const wchar_t* const (&names)[N], const std::wstring& v) {
    for (size_t i = 0; i < N; ++i)
        if (v == names[i]) return (int)i;
    int n = _wtoi(v.c_str());
    return n >= 0 && n < (int)N ? n : 0;
}

// Calls fn(section, key, value) for every key=value line; section is the
// name inside the most recent [brackets], and fn(section, L"", L"") marks
// the start of each section.
template <typename Fn>
void ParseIni(const std::wstring& text, Fn fn) {
    std::wstring section;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t end = text.find(L'\n', pos);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = Trim(text.substr(pos, end - pos));
        pos = end + 1;
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        if (line.front() == L'[' && line.back() == L']') {
            section = Trim(line.substr(1, line.size() - 2));
            fn(section, std::wstring(), std::wstring());
            continue;
        }
        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        fn(section, Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)));
    }
}

}  // namespace

namespace sceneio {

std::wstring SceneToText(const Scene& s) {
    const PatternParams& p = s.pattern;
    std::wstring t;
    auto kv = [&](const wchar_t* k, const std::wstring& v) { t += k; t += L'='; t += v; t += L'\n'; };
    kv(L"name", s.name);
    kv(L"F", Num(p.F));
    kv(L"K", Num(p.K));
    kv(L"size", Num(p.size));
    kv(L"Du", Num(p.Du));
    kv(L"Dv", Num(p.Dv));
    kv(L"dt", Num(p.dt));
    if (p.steps > 0) kv(L"steps", Num(p.steps));
    kv(L"orientation", kOrientNames[std::clamp(p.orient, 0, (int)OR_COUNT - 1)]);
    kv(L"strength", Num(p.strength));
    kv(L"direction", Num(p.dirDeg));
    kv(L"variation", kVariationNames[std::clamp(p.variation, 0, (int)VAR_COUNT - 1)]);
    kv(L"blendF", Num(p.blendF));
    kv(L"blendK", Num(p.blendK));
    kv(L"sizeVariation", Num(p.sizeVar));
    if (p.seed >= 0) kv(L"seed", kSeedNames[std::clamp(p.seed, 0, (int)SEED_COUNT - 1)]);
    if (s.hasLook) {
        const LookParams& l = s.look;
        const auto& pals = library::Palettes();
        kv(L"palette", pals[std::clamp(l.palette, 0, (int)pals.size() - 1)].name);
        kv(L"sharp", l.sharp ? L"1" : L"0");
        kv(L"invert", l.invert ? L"1" : L"0");
        kv(L"smooth", l.smooth ? L"1" : L"0");
        kv(L"level", Num(l.level));
        kv(L"contrast", Num(l.contrast));
        kv(L"relief", Num(l.relief));
        kv(L"light", Num(l.lightAz));
        kv(L"specular", Num(l.spec));
        kv(L"color1", Hex(l.color[0]));
        kv(L"color2", Hex(l.color[1]));
    }
    return t;
}

bool SetSceneField(Scene& s, const std::wstring& k, const std::wstring& v) {
    PatternParams& p = s.pattern;
    LookParams& l = s.look;
    if (k == L"name") s.name = v;
    else if (k == L"F") p.F = ToFloat(v);
    else if (k == L"K") p.K = ToFloat(v);
    else if (k == L"size") p.size = ToFloat(v);
    else if (k == L"Du") p.Du = ToFloat(v);
    else if (k == L"Dv") p.Dv = ToFloat(v);
    else if (k == L"dt") p.dt = ToFloat(v);
    else if (k == L"steps") p.steps = ToFloat(v);
    else if (k == L"orientation") p.orient = ToEnum(kOrientNames, v);
    else if (k == L"strength") p.strength = ToFloat(v);
    else if (k == L"direction") p.dirDeg = ToFloat(v);
    else if (k == L"variation") p.variation = ToEnum(kVariationNames, v);
    else if (k == L"blendF") p.blendF = ToFloat(v);
    else if (k == L"blendK") p.blendK = ToFloat(v);
    else if (k == L"sizeVariation") p.sizeVar = ToFloat(v);
    else if (k == L"seed") p.seed = ToEnum(kSeedNames, v);
    else {
        s.hasLook = true;
        if (k == L"palette") { int i = library::FindPalette(v); l.palette = i >= 0 ? i : 0; }
        else if (k == L"sharp") l.sharp = ToBool(v);
        else if (k == L"invert") l.invert = ToBool(v);
        else if (k == L"smooth") l.smooth = ToBool(v);
        else if (k == L"level") l.level = ToFloat(v);
        else if (k == L"contrast") l.contrast = ToFloat(v);
        else if (k == L"relief") l.relief = ToFloat(v);
        else if (k == L"light") l.lightAz = ToFloat(v);
        else if (k == L"specular") l.spec = ToFloat(v);
        else if (k == L"color1") l.color[0] = wcstoul(v.c_str(), nullptr, 16) & 0xFFFFFFu;
        else if (k == L"color2") l.color[1] = wcstoul(v.c_str(), nullptr, 16) & 0xFFFFFFu;
        else return false;
    }
    return true;
}

std::vector<Scene> ScenesFromText(const std::wstring& text) {
    std::vector<Scene> out;
    ParseIni(text, [&](const std::wstring& section, const std::wstring& k, const std::wstring& v) {
        if (section != L"scene") return;
        if (k.empty()) { out.emplace_back(); return; }
        SetSceneField(out.back(), k, v);
    });
    return out;
}

std::wstring PlaylistToText(const Playlist& p) {
    std::wstring t = L"; Gray-Scott screensaver playlist\n[playlist]\n";
    t += L"grid=" + std::to_wstring(p.gridDiv) + L"\n";
    t += L"shuffle=" + std::wstring(p.shuffle ? L"1" : L"0") + L"\n";
    t += L"fade=" + std::wstring(p.fade ? L"1" : L"0") + L"\n";
    t += L"output=" + p.outputPath + L"\n";
    for (const PlaylistEntry& e : p.entries) {
        t += L"\n[entry]\nseconds=" + std::to_wstring(e.seconds) + L"\n";
        t += SceneToText(e.scene);
    }
    return t;
}

Playlist PlaylistFromText(const std::wstring& text) {
    Playlist p;
    ParseIni(text, [&](const std::wstring& section, const std::wstring& k, const std::wstring& v) {
        if (section == L"playlist") {
            if (k == L"grid") p.gridDiv = std::clamp(_wtoi(v.c_str()), 0, kGridDivCount - 1);
            else if (k == L"shuffle") p.shuffle = ToBool(v);
            else if (k == L"fade") p.fade = ToBool(v);
            else if (k == L"output") p.outputPath = v;
        } else if (section == L"entry") {
            if (k.empty()) { p.entries.emplace_back(); p.entries.back().scene.hasLook = true; return; }
            if (k == L"seconds") p.entries.back().seconds = std::max(1, _wtoi(v.c_str()));
            else SetSceneField(p.entries.back().scene, k, v);
        }
    });
    return p;
}

std::string ToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring FromUtf8(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

bool ReadTextFile(const std::wstring& path, std::wstring& text) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return false;
    std::string bytes;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) bytes.append(buf, n);
    fclose(f);
    if (bytes.size() >= 3 && (unsigned char)bytes[0] == 0xEF && (unsigned char)bytes[1] == 0xBB &&
        (unsigned char)bytes[2] == 0xBF)
        bytes.erase(0, 3);
    text = FromUtf8(bytes);
    return true;
}

bool WriteTextFile(const std::wstring& path, const std::wstring& text) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") != 0 || !f) return false;
    std::string bytes = ToUtf8(text);
    bool ok = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return fclose(f) == 0 && ok;
}

}  // namespace sceneio
