#include "remap_ini.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <orbis/libkernel.h>

// Sources: everything the daemon accepts as a remap source (order = UI order).
static const char* SRC[RM_SRC_COUNT] = {
    "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3",
    "share", "options", "touchpad", "up", "down", "left", "right"
};
static const uint32_t SRC_BIT[RM_SRC_COUNT] = {
    0x4000, 0x2000, 0x8000, 0x1000, 0x0400, 0x0800, 0x0100, 0x0200, 0x0002, 0x0004,
    0x0000, 0x0008, 0x100000, 0x0010, 0x0040, 0x0080, 0x0020
};
// Targets: same list + PS + none (disabled)
static const char* DST[RM_DST_COUNT] = {
    "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3",
    "share", "options", "touchpad", "up", "down", "left", "right", "ps", "none"
};

RemapIni::RemapIni() : dirty(false), vid(0), pid(0), comboMod(-1), backBtn(-1) { clear(); }
const char* RemapIni::source_key(int i) { return (i >= 0 && i < RM_SRC_COUNT) ? SRC[i] : ""; }
const char* RemapIni::target_key(int t) { return (t >= 0 && t < RM_DST_COUNT) ? DST[t] : ""; }
uint32_t RemapIni::source_bit(int i) { return (i >= 0 && i < RM_SRC_COUNT) ? SRC_BIT[i] : 0; }

void RemapIni::clear() {
    for (int i = 0; i < RM_SRC_COUNT; i++) dst[i] = -1;
}

int RemapIni::rule_count() const {
    int n = 0;
    for (int i = 0; i < RM_SRC_COUNT; i++) if (dst[i] >= 0) n++;
    return n;
}

static int find_name(const char* const* list, int n, const char* s) {
    for (int i = 0; i < n; i++) if (strcasecmp(list[i], s) == 0) return i;
    if (!strcasecmp(s, "dpad_up")) return 13;
    if (!strcasecmp(s, "dpad_down")) return 14;
    if (!strcasecmp(s, "dpad_left")) return 15;
    if (!strcasecmp(s, "dpad_right")) return 16;
    if (!strcasecmp(s, "create")) return 10;
    if (!strcasecmp(s, "disabled")) return n == RM_DST_COUNT ? 18 : -1;
    return -1;
}

bool RemapIni::load(uint16_t v, uint16_t p) {
    vid = v; pid = p; dirty = false;
    char path[96];
    snprintf(path, sizeof(path), "/data/onefamily/controllers/%04X_%04X.ini", v, p);
    return load_path(path);
}

std::string RemapIni::profile_path(uint16_t v, uint16_t p, int n) {
    char path[96];
    snprintf(path, sizeof(path), "/data/onefamily/profiles/%04X_%04X_%d.ini", v, p, n);
    return path;
}

bool RemapIni::load_path(const char* path) {
    clear();
    comboMod = -1; backBtn = -1;
    int fd = sceKernelOpen(path, O_RDONLY, 0);
    if (fd < 0) return false;
    char buf[2048];
    int n = (int)sceKernelRead(fd, buf, sizeof(buf) - 1);
    sceKernelClose(fd);
    if (n <= 0) return false;
    buf[n] = 0;
    char* line = buf;
    while (line && *line) {
        char* next = strchr(line, '\n');
        if (next) *next++ = 0;
        while (*line == ' ' || *line == '\t') line++;
        char* eq = strchr(line, '=');
        if (*line && *line != '#' && *line != ';' && *line != '[' && eq) {
            *eq = 0;
            char* k = line; char* val = eq + 1;
            char* ke = k + strlen(k);
            while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) *--ke = 0;
            while (*val == ' ' || *val == '\t') val++;
            char* ve = val + strlen(val);
            while (ve > val && (ve[-1] == ' ' || ve[-1] == '\r' || ve[-1] == '\t')) *--ve = 0;
            if (!strcasecmp(k, "x_combo_modifier")) { comboMod = atoi(val); }
            else if (!strcasecmp(k, "x_back_button")) { backBtn = atoi(val); }
            else {
                if (!strncasecmp(k, "remap_", 6)) k += 6;
                int s2 = find_name(SRC, RM_SRC_COUNT, k);
                int d = find_name(DST, RM_DST_COUNT, val);
                if (s2 >= 0 && d >= 0) dst[s2] = d;
            }
        }
        line = next;
    }
    return true;
}

bool RemapIni::save_path(const char* path) const {
    int fd = sceKernelOpen(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return false;
    std::string s = "# Button profile - OneFamily ES\n";
    char tmp[64];
    if (comboMod >= 0) { snprintf(tmp, sizeof(tmp), "x_combo_modifier = %d\n", comboMod); s += tmp; }
    if (backBtn >= 0) { snprintf(tmp, sizeof(tmp), "x_back_button = %d\n", backBtn); s += tmp; }
    for (int i = 0; i < RM_SRC_COUNT; i++) {
        if (dst[i] < 0) continue;
        s += SRC[i]; s += " = "; s += DST[dst[i]]; s += "\n";
    }
    sceKernelWrite(fd, s.c_str(), s.size());
    sceKernelClose(fd);
    return true;
}

bool RemapIni::save() {
    if (vid == 0 && pid == 0) return false;
    sceKernelMkdir("/data", 0777);
    sceKernelMkdir("/data/onefamily", 0777);
    sceKernelMkdir("/data/onefamily/controllers", 0777);
    char path[96];
    snprintf(path, sizeof(path), "/data/onefamily/controllers/%04X_%04X.ini", vid, pid);
    if (rule_count() == 0) {
        sceKernelUnlink(path);
        dirty = false;
        return true;
    }
    int fd = sceKernelOpen(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return false;
    std::string s = "# Button remap - written by OneFamily ES\n";
    for (int i = 0; i < RM_SRC_COUNT; i++) {
        if (dst[i] < 0) continue;
        s += SRC[i];
        s += " = ";
        s += DST[dst[i]];
        s += "\n";
    }
    sceKernelWrite(fd, s.c_str(), s.size());
    sceKernelClose(fd);
    dirty = false;
    return true;
}
