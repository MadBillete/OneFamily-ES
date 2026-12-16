#pragma once
// Per-pad button remap file used by the OneFamily daemon:
// /data/onefamily/controllers/VVVV_PPPP.ini with "source = target" lines (DS4 names).
#include <stdint.h>
#include <string>

enum { RM_SRC_COUNT = 17, RM_DST_COUNT = 19 };

struct RemapIni {
    // dst[i] = -1 keeps the original button, otherwise index into target_key()
    int dst[RM_SRC_COUNT];
    bool dirty;
    uint16_t vid, pid;

    RemapIni();
    static const char* source_key(int i);   // daemon key names
    static const char* target_key(int t);   // daemon value names
    static uint32_t source_bit(int i);      // Orbis pad bit (0 = not visible to apps)
    void clear();
    int comboMod, backBtn; // touchpad settings stored with a profile (-1 = not stored)

    bool load(uint16_t vid, uint16_t pid);   // the live file the daemon reads
    bool save();
    bool load_path(const char* path);
    bool save_path(const char* path) const;
    static std::string profile_path(uint16_t vid, uint16_t pid, int n);
    int rule_count() const;
};
