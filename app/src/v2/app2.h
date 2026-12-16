#pragma once
// OneFamily ES - v2 interface (screens + logic), platform independent.
#include "canvas.h"
#include "theme.h"
#include "pad_art.h"
#include "remap_ini.h"
#include "../config_manager.h"
#include "../hid_profile.h"

struct PadSlotIn {
    bool connected;
    uint32_t buttons;
    uint8_t lx, ly, rx, ry, l2, r2;
    float motion[6]; // accelerometer + gyro, used to tell real pads from OneFamily's virtual pad
    char user[32];   // PS4 profile name of the user this pad belongs to
    uint8_t touchN;  // fingers on the touchpad (0..2)
    uint16_t tx[2], ty[2]; // finger positions, DS4 touch space (0..1919 x 0..941)
    uint8_t tid[2];  // finger ids (change when a new finger lands)
};

struct AppHooks {
    void (*vibrate)(int slot, int lg, int sm);
    void (*daemon_reload)();
    bool (*reinstall)();
    void (*lightbar)(int slot, int r, int g, int b); // r < 0: give the light bar back to the system
};

struct FontSet {
    FT_Face logo, title, h2, body, bodyB, small, smallB, tiny, num;
    ArtFonts art;
};

enum { T_HOME = 0, T_PANEL, T_TEST, T_MAP, T_SETTINGS, T_COUNT };

class App2 {
public:
    App2(ConfigManager& cfg, const FontSet& fonts, const AppHooks& hooks);
    bool update(const PadSlotIn slots[4]); // false = exit requested
    void render(Canvas& cv);
    // Hash of everything that is visible; the caller can skip render() while it does not change.
    uint64_t visual_key() const;
    uint64_t static_key() const;

    // preview / debug helpers
    bool readStatusFromDisk;
    HidStatus status;
    int tab;
    void debug_press(uint32_t held) { debugHeld = held; }
    void debug_toast(const char* t) { toast = t; toastFrames = 200; }
    void debug_tested(uint32_t bits, bool testMode_) { tested = bits; testMode = testMode_; }
    AppPrefs prefs;
    int homeSel, panelSel, mapSel, setSel;
    int usbSel; // multi-USB: which of the daemon's USB pads Inicio / Mapeo describe
    void apply_usb_selection();
    int mapSec, botRow, tpRow, profSel, activeProf; bool mapIn;
    int rumbleFrames, rumblePhase;
    bool calibActive, calibDone; int calibFrame, calibNoise, calibSuggest;
    // Prueba de botones sub pages: 0 buttons, 1 touchpad, 2 light bar
    int testPage; bool lightIn; int lightCh, lightStep, lightRGB[3];

private:
    ConfigManager& cfgMgr;
    FontSet F;
    AppHooks hooks;
    Palette pal;
    PadFamily fam;
    bool daemonPad, nativePad, hasHid, hasDualSense, hasTouch, hasLight;
    int trailX[2][24], trailY[2][24], trailN[2], trailId[2];
    int lightSlot, lightSent[3];
    std::vector<int> test_pages() const;
    void light_off();
    void light_update();
    void touch_update(const PadSlotIn& p);
    void draw_test_buttons(Canvas& cv);
    void draw_test_touch(Canvas& cv);
    void draw_test_light(Canvas& cv);
    int frame;
    uint32_t prevButtons, debugHeld;
    int activeSlot;
    PadSlotIn slots[4];
    int stickRepeat; uint32_t stickNavPrev;
    bool testMode; uint32_t tested; int optionsHold;
    std::string toast; int toastFrames;
    RemapIni remap; uint16_t remapVid, remapPid; bool remapLoaded;
    HidProfile hidProfile; bool hidLoaded;
    struct Thumb { uint32_t key; std::vector<uint32_t> px; };
    float lastMotion[4][6]; int lastMotionFrame[4]; bool motionLive[4];
    bool dyn; // false: drawing the cached static layer, true: drawing live parts on top
    std::vector<uint32_t> cache; uint64_t cacheKey;
    uint32_t map_highlight() const;
    int profChanges[7]; uint16_t profVid, profPid; bool profLoaded;
    void map_sync();
    void map_apply();
    std::vector<int> bot_rows() const;
    std::string src_label(int src) const;
    std::string dst_label(int dst) const;
    void section_frame(Canvas& cv, int x, int y, int w, int h, int sec);
    Thumb thumbs[PF_COUNT];

    void detect();
    void say(const std::string& t) { toast = t; toastFrames = 180; }
    void save_cfg();
    void stop_rumble();
    void handle_tab(uint32_t jp, const PadSlotIn& pad);
    int settings_rows() const;
    int map_rows() const;
    int map_mode() const; // 0 none, 1 daemon remap, 2 HID

    // drawing helpers
    void card(Canvas& cv, int x, int y, int w, int h, const char* title, const char* sub = NULL);
    int glyph(Canvas& cv, int kind, const char* txt, int x, int cy, bool onAccent = false);
    void hints(Canvas& cv);
    void header(Canvas& cv);
    void chip(Canvas& cv, int x, int y, const std::string& t, Col bg, Col fg, int* outW = NULL);
    void value_pill(Canvas& cv, int rx, int cy, const std::string& v, bool sel);
    PadVisual visual(const PadSlotIn& p) const;

    void draw_tab(Canvas& cv);
    void draw_home(Canvas& cv);
    void draw_panel(Canvas& cv);
    void draw_test(Canvas& cv);
    void draw_map(Canvas& cv);
    void draw_settings(Canvas& cv);
};
