#include "core/Playlist.h"

#include "core/Library.h"

Playlist Playlist::Default() {
    // Every built-in "Wall" preset, each with a palette that suits it.
    static const struct { const wchar_t* preset; const wchar_t* palette; } kPicks[] = {
        {L"Wall · Fingerprint whorls", L"Mono · Ink & paper"},
        {L"Wall · Tree rings", L"UI · Sunset"},
        {L"Wall · Spiral", L"Light · Lavender"},
        {L"Wall · Zebra stripes", L"Mono · Graphite"},
        {L"Wall · Cheetah spots", L"Light · Peach"},
        {L"Wall · Pattern map (feed × kill)", L"Science · Magma"},
        {L"Wall · Cells to coral (radial)", L"Science · Viridis"},
        {L"Spiral waves", L"UI · Synthwave"},
    };
    Playlist p;
    for (const auto& pick : kPicks)
        for (const Scene& s : library::BuiltInPresets())
            if (s.name == pick.preset) {
                PlaylistEntry e;
                e.scene = s;
                e.scene.pattern = PatternParams();             // defaults for "keep" fields
                MergePattern(e.scene.pattern, s.pattern);
                e.scene.hasLook = true;
                e.scene.look.palette = std::max(0, library::FindPalette(pick.palette));
                e.scene.look.sharp = library::Palettes()[e.scene.look.palette].sharp;
                e.seconds = 60;
                p.entries.push_back(e);
            }
    return p;
}
