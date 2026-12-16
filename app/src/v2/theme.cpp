#include "theme.h"
#include "../lang.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <orbis/libkernel.h>
#include <orbis/SystemService.h>

static const uint32_t PAL_HEX[PAL_COUNT][2][7] = {
    { { 0x141016, 0x1F1A21, 0x2A2430, 0xF5F0EE, 0xB3A9A6, 0xFF6A52, 0x1A0F0D },
      { 0xF7F3F1, 0xFFFFFF, 0xEFE8E5, 0x1E1716, 0x6B605D, 0xC2361F, 0xFFFFFF } },
    { { 0x0F1411, 0x18201B, 0x222C26, 0xEEF3EF, 0xA6B2AA, 0x3DD068, 0x07140B },
      { 0xF2F6F3, 0xFFFFFF, 0xE4ECE6, 0x141A16, 0x5B675F, 0x18773A, 0xFFFFFF } },
    { { 0x0E1220, 0x171C2E, 0x212842, 0xEEF1FA, 0xA7AEC4, 0x6B9BFF, 0x0A1022 },
      { 0xF2F4FA, 0xFFFFFF, 0xE3E8F5, 0x121626, 0x5A6178, 0x2456D3, 0xFFFFFF } },
    { { 0x111318, 0x1B1E26, 0x262A35, 0xF2F3F7, 0xAAB0BF, 0x8FB0FF, 0x0B1020 },
      { 0xF5F6F9, 0xFFFFFF, 0xE6E9F0, 0x14161C, 0x5C6272, 0x3352C9, 0xFFFFFF } },
    { { 0x16100F, 0x211918, 0x2C2221, 0xF6EFEE, 0xB5A6A4, 0xFF4D4D, 0x1A0606 },
      { 0xF8F3F2, 0xFFFFFF, 0xF0E6E4, 0x1E1615, 0x6A5B59, 0xD0202A, 0xFFFFFF } },
    { { 0x121212, 0x1C1C1E, 0x27272A, 0xF2F2F3, 0xA9A9AE, 0xFF7A3D, 0x1A0C04 },
      { 0xF5F5F6, 0xFFFFFF, 0xE9E9EC, 0x17171A, 0x5F5F66, 0xC8501A, 0xFFFFFF } },
};

Palette palette_get(PaletteId id, bool dark) {
    if (id < 0 || id >= PAL_COUNT) id = PAL_NOVA;
    const uint32_t* h = PAL_HEX[id][dark ? 0 : 1];
    Palette p;
    p.bg = col_hex(h[0]); p.surface = col_hex(h[1]); p.surface2 = col_hex(h[2]);
    p.text = col_hex(h[3]); p.muted = col_hex(h[4]); p.accent = col_hex(h[5]); p.onAccent = col_hex(h[6]);
    p.border = col_mix(p.surface, p.text, dark ? 0.10f : 0.12f);
    p.good = dark ? col_hex(0x4ADE80) : col_hex(0x15803D);
    p.warn = dark ? col_hex(0xFBBF24) : col_hex(0xB45309);
    p.dark = dark;
    return p;
}

PaletteId palette_for_family(PadFamily f) {
    switch (f) {
        case PF_NOVA: return PAL_NOVA;
        case PF_XBOXONE: case PF_XBOXSERIES: case PF_XBOX360: return PAL_XBOX;
        case PF_DS4: case PF_DS4_CLONE: case PF_DS3: return PAL_PS4;
        case PF_DUALSENSE: return PAL_PS5;
        case PF_SWITCHPRO: return PAL_SWITCH;
        default: return PAL_NEUTRAL;
    }
}

const char* family_name(PadFamily f) {
    switch (f) {
        case PF_NOVA: return "GameSir Nova Lite 2";
        case PF_XBOXONE: return "Xbox One";
        case PF_XBOXSERIES: return "Xbox Series X|S";
        case PF_XBOX360: return "Xbox 360";
        case PF_DS4: return "DualShock 4";
        case PF_DS4_CLONE: return L("DualShock 4 genérico", "Generic DualShock 4");
        case PF_DUALSENSE: return "DualSense";
        case PF_DS3: return "DualShock 3";
        case PF_SWITCHPRO: return "Switch Pro";
        case PF_STADIA: return "Stadia";
        default: return L("Mando HID genérico", "Generic HID pad");
    }
}

const char* palette_name(PaletteId id) {
    switch (id) {
        case PAL_NOVA: return "GameSir";
        case PAL_XBOX: return "Xbox";
        case PAL_PS4: return "PlayStation 4";
        case PAL_PS5: return "PlayStation 5";
        case PAL_SWITCH: return "Nintendo";
        default: return L("Neutro", "Neutral");
    }
}

bool family_is_ps_style(PadFamily f) {
    return f == PF_DS4 || f == PF_DS4_CLONE || f == PF_DUALSENSE || f == PF_DS3 || f == PF_STADIA || f == PF_GENERIC;
}

const char* L(const char* es, const char* en) { return lang_get() == LANG_ES ? es : en; }

// ---------------------------------------------------------------------------
#define PREFS_PATH "/data/onefamily/app.ini"

void AppPrefs::load() {
    int fd = sceKernelOpen(PREFS_PATH, O_RDONLY, 0);
    if (fd < 0) return;
    char buf[4096];
    int n = (int)sceKernelRead(fd, buf, sizeof(buf) - 1);
    sceKernelClose(fd);
    if (n <= 0) return;
    buf[n] = 0;
    char* line = buf;
    while (line && *line) {
        char* next = strchr(line, '\n');
        if (next) *next++ = 0;
        char* eq = strchr(line, '=');
        if (eq) {
            *eq = 0;
            char* k = line; char* v = eq + 1;
            while (*k == ' ') k++;
            char* ke = k + strlen(k);
            while (ke > k && (ke[-1] == ' ' || ke[-1] == '\r')) *--ke = 0;
            while (*v == ' ') v++;
            int iv = atoi(v);
            if (!strcmp(k, "lang")) lang = iv;
            else if (!strcmp(k, "theme")) theme = iv;
            else if (!strcmp(k, "dark")) dark = iv;
            else if (!strncmp(k, "pad_", 4) && strlen(k) == 13) overrides[std::string(k + 4)] = iv;
            else if (!strncmp(k, "prof_", 5) && strlen(k) == 14) profiles[std::string(k + 5)] = iv;
        }
        line = next;
    }
    if (lang < 0 || lang > 2) lang = 0;
    if (theme < 0 || theme > PAL_COUNT) theme = 0;
    dark = dark ? 1 : 0;
}

bool AppPrefs::save() const {
    sceKernelMkdir("/data", 0777);
    sceKernelMkdir("/data/onefamily", 0777);
    int fd = sceKernelOpen(PREFS_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return false;
    std::string s = "# OneFamily ES - app preferences\n";
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "lang = %d\ntheme = %d\ndark = %d\n", lang, theme, dark);
    s += tmp;
    for (std::map<std::string, int>::const_iterator it = overrides.begin(); it != overrides.end(); ++it) {
        snprintf(tmp, sizeof(tmp), "pad_%s = %d\n", it->first.c_str(), it->second);
        s += tmp;
    }
    for (std::map<std::string, int>::const_iterator it = profiles.begin(); it != profiles.end(); ++it) {
        snprintf(tmp, sizeof(tmp), "prof_%s = %d\n", it->first.c_str(), it->second);
        s += tmp;
    }
    sceKernelWrite(fd, s.c_str(), s.size());
    sceKernelClose(fd);
    return true;
}

void AppPrefs::apply_language() const {
    if (lang == 1) { lang_set(LANG_ES); return; }
    if (lang == 2) { lang_set(LANG_EN); return; }
    lang_init(); // automatic: follows the PS4 system language
}

static std::string vp_key(uint16_t vid, uint16_t pid) {
    char k[16];
    snprintf(k, sizeof(k), "%04X_%04X", vid, pid);
    return k;
}

int AppPrefs::get_override(uint16_t vid, uint16_t pid) const {
    std::map<std::string, int>::const_iterator it = overrides.find(vp_key(vid, pid));
    if (it == overrides.end()) return -1;
    return (it->second >= 0 && it->second < PF_COUNT) ? it->second : -1;
}

void AppPrefs::set_override(uint16_t vid, uint16_t pid, int fam) {
    if (fam < 0) overrides.erase(vp_key(vid, pid));
    else overrides[vp_key(vid, pid)] = fam;
}

int AppPrefs::get_profile(uint16_t vid, uint16_t pid) const {
    std::map<std::string, int>::const_iterator it = profiles.find(vp_key(vid, pid));
    if (it == profiles.end() || it->second < 1 || it->second > 6) return 1;
    return it->second;
}

void AppPrefs::set_profile(uint16_t vid, uint16_t pid, int n) { profiles[vp_key(vid, pid)] = n; }
