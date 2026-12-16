#pragma once
// OneFamily ES - pad families, palettes and app preferences
#include "canvas.h"
#include <string>
#include <map>

enum PadFamily {
    PF_NOVA = 0, PF_XBOXONE, PF_XBOXSERIES, PF_XBOX360, PF_DS4, PF_DS4_CLONE,
    PF_DUALSENSE, PF_DS3, PF_SWITCHPRO, PF_STADIA, PF_GENERIC, PF_COUNT
};

enum PaletteId { PAL_NOVA = 0, PAL_XBOX, PAL_PS4, PAL_PS5, PAL_SWITCH, PAL_NEUTRAL, PAL_COUNT };

struct Palette {
    Col bg, surface, surface2, text, muted, accent, onAccent, border, good, warn;
    bool dark;
};

Palette palette_get(PaletteId id, bool dark);
PaletteId palette_for_family(PadFamily f);
const char* family_name(PadFamily f);       // product name (not translated)
const char* palette_name(PaletteId id);     // translated
bool family_is_ps_style(PadFamily f);

// Language helper: picks the Spanish or English literal for the active language.
const char* L(const char* es, const char* en);

// App preferences (/data/onefamily/app.ini)
struct AppPrefs {
    int lang;      // 0 = auto (PS4 language), 1 = Español, 2 = English
    int theme;     // 0 = auto (by pad), 1..PAL_COUNT = fixed palette
    int dark;      // 1 = dark, 0 = light
    std::map<std::string, int> overrides; // "VVVV_PPPP" -> PadFamily
    std::map<std::string, int> profiles;  // "VVVV_PPPP" -> active button profile (1..6)

    AppPrefs() : lang(0), theme(0), dark(1) {}
    void load();
    bool save() const;
    void apply_language() const;
    int get_override(uint16_t vid, uint16_t pid) const;
    void set_override(uint16_t vid, uint16_t pid, int fam);
    int get_profile(uint16_t vid, uint16_t pid) const;
    void set_profile(uint16_t vid, uint16_t pid, int n);
};
