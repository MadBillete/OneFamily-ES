#include "app2.h"
#include "../lang.h"
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <algorithm>

#define APP_VERSION "2.4-multiusb3"
#define BASE_VERSION "1.2.4-beta2"

enum { G_CROSS = 0, G_CIRCLE, G_SQUARE, G_TRIANGLE, G_PILL, G_DPAD, G_DPAD_UD, G_DPAD_LR };

static const int HEADER_H = 96;
static const int FOOTER_H = 72;
static const int OPTIONS_HOLD_FRAMES = 60;

// ---------------------------------------------------------------------------
App2::App2(ConfigManager& cfg, const FontSet& fonts, const AppHooks& h)
    : readStatusFromDisk(true), tab(T_HOME), homeSel(0), panelSel(0), mapSel(0), setSel(0), usbSel(0),
      rumbleFrames(0), rumblePhase(0), calibActive(false), calibDone(false), calibFrame(0), calibNoise(0), calibSuggest(0),
      cfgMgr(cfg), F(fonts), hooks(h), fam(PF_NOVA), daemonPad(false), nativePad(false), hasHid(false), hasDualSense(false),
      frame(0), prevButtons(0), debugHeld(0), activeSlot(0), stickRepeat(0), stickNavPrev(0),
      testMode(false), tested(0), optionsHold(0), toastFrames(0), remapVid(0), remapPid(0), remapLoaded(false), hidLoaded(false),
      dyn(false), cacheKey(0) {
    mapSec = 1; botRow = 0; tpRow = 0; profSel = 1; activeProf = 1; mapIn = false;
    for (int i = 0; i < 7; i++) profChanges[i] = -1;
    profVid = profPid = 0; profLoaded = false;
    hasTouch = hasLight = false;
    testPage = 0; lightIn = false; lightCh = 0; lightStep = 16;
    lightRGB[0] = 0; lightRGB[1] = 112; lightRGB[2] = 209;
    lightSlot = -1; lightSent[0] = lightSent[1] = lightSent[2] = -1;
    memset(trailX, 0, sizeof(trailX)); memset(trailY, 0, sizeof(trailY));
    trailN[0] = trailN[1] = 0; trailId[0] = trailId[1] = -1;
    memset(slots, 0, sizeof(slots));
    memset(lastMotion, 0, sizeof(lastMotion));
    for (int i = 0; i < 4; i++) { lastMotionFrame[i] = -100000; motionLive[i] = false; }
    prefs.load();
    prefs.apply_language();
    pal = palette_get(PAL_NOVA, true);
}

void App2::save_cfg() {
    cfgMgr.save();
    if (hooks.daemon_reload) hooks.daemon_reload();
}

void App2::stop_rumble() {
    if (rumblePhase != 0 || rumbleFrames > 0) {
        rumbleFrames = 0;
        rumblePhase = 0;
        if (hooks.vibrate) hooks.vibrate(-1, 0, 0);
    }
}

// Multi-USB: onefamily.status describes the first USB pad; when several are claimed, show the
// one picked with Triangle on Inicio instead.
void App2::apply_usb_selection() {
    if (status.usb.size() < 2) { usbSel = 0; return; }
    if (usbSel >= (int)status.usb.size()) usbSel = 0;
    const UsbPadInfo& u = status.usb[usbSel];
    status.type = u.type;
    status.vid = u.vid;
    status.pid = u.pid;
    status.name = u.name;
    status.player_slot = u.player_slot;
}

void App2::detect() {
    // A real controller (Sony DS4 / DualSense on the console's own driver) always reports noisy
    // motion-sensor data. OneFamily's virtual pad reports perfectly constant values. So when the pad
    // in use has live sensors it is NOT the pad described in onefamily.status (e.g. the 2.4G receiver
    // can stay plugged in and "connected" while an original DS4 is being used).
    bool activeIsReal = slots[activeSlot].connected && motionLive[activeSlot];
    daemonPad = status.connected && !activeIsReal;
    nativePad = false;
    PadFamily f = PF_DS4;
    if (daemonPad) {
        const std::string& t = status.type;
        if (status.vid == 0x3537) f = PF_NOVA;
        else if (t == "xbox360") f = PF_XBOX360;
        else if (t == "xboxone") f = (status.vid == 0x045E && (status.pid == 0x0B12 || status.pid == 0x0B13)) ? PF_XBOXSERIES : PF_XBOXONE;
        else if (t == "switch" || t == "switch_pro") f = PF_SWITCHPRO;
        else if (t == "ds3") f = PF_DS3;
        else if (t.find("dualsense") != std::string::npos) f = PF_DUALSENSE;
        else if (t == "stadia") f = PF_STADIA;
        else if (t == "ds4") f = PF_DS4_CLONE;
        else f = PF_GENERIC;
        int ov = prefs.get_override(status.vid, status.pid);
        if (ov >= 0) f = (PadFamily)ov;
    } else {
        nativePad = slots[activeSlot].connected;
        f = PF_DS4;
    }
    fam = f;
    hasHid = daemonPad && (status.type.find("hid") != std::string::npos || status.type.find("HID") != std::string::npos);
    hasDualSense = daemonPad && (status.type.find("dualsense") != std::string::npos ||
                   (status.vid == 0x054C && (status.pid == 0x0CE6 || status.pid == 0x0DF2)));
    // Touchpad: DualShock 4 (original or generic) and DualSense.
    hasTouch = (fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE);
    // Light bar: pads on the console's own driver take scePadSetLightBar directly. Through OneFamily only a
    // DualSense on Bluetooth (extended mode) gets the game's colour forwarded; USB pads never do.
    hasLight = nativePad ||
               (daemonPad && fam == PF_DUALSENSE && status.type.find("_bt") != std::string::npos &&
                const_cast<ConfigManager&>(cfgMgr).getConfig().ds_bt_mode == 1);
    PaletteId pid = prefs.theme == 0 ? palette_for_family(fam) : (PaletteId)(prefs.theme - 1);
    pal = palette_get(pid, prefs.dark != 0);
}

int App2::map_mode() const {
    if (hasHid) return 2;
    if (daemonPad) return 1;
    return 0;
}
int App2::map_rows() const {
    int m = map_mode();
    return (m == 2 ? ACT_COUNT : (m == 1 ? RM_SRC_COUNT : 0)) + 2;
}
int App2::settings_rows() const { return 8 + (hasDualSense ? 9 : 0); }

PadVisual App2::visual(const PadSlotIn& p) const {
    PadVisual v;
    v.pressed = p.buttons | debugHeld;
    v.lx = (p.lx - 128) / 128.0f; v.ly = (p.ly - 128) / 128.0f;
    v.rx = (p.rx - 128) / 128.0f; v.ry = (p.ry - 128) / 128.0f;
    v.l2 = p.l2; v.r2 = p.r2;
    return v;
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
bool App2::update(const PadSlotIn in[4]) {
    frame++;
    memcpy(slots, in, sizeof(slots));
    if (readStatusFromDisk && frame % 20 == 1) { HidProfile::read_status(status); apply_usb_selection(); }
    for (int i = 0; i < 4; i++) {
        if (!slots[i].connected) { motionLive[i] = false; continue; }
        bool changed = false;
        for (int k = 0; k < 6; k++) {
            float d = slots[i].motion[k] - lastMotion[i][k];
            if (d > 1e-5f || d < -1e-5f) changed = true;
            lastMotion[i][k] = slots[i].motion[k];
        }
        if (changed && frame > 2) lastMotionFrame[i] = frame;
        motionLive[i] = (frame - lastMotionFrame[i]) < 180;
    }

    // active slot = the one sending input
    if (!testMode) {
        for (int i = 0; i < 4; i++) {
            const PadSlotIn& d = slots[i];
            if (!d.connected) continue;
            if (d.buttons || abs(d.lx - 128) > 20 || abs(d.ly - 128) > 20 || abs(d.rx - 128) > 20 || abs(d.ry - 128) > 20 || d.l2 > 30 || d.r2 > 30) {
                activeSlot = i;
                break;
            }
        }
    }
    if (!slots[activeSlot].connected)
        for (int i = 0; i < 4; i++) if (slots[i].connected) { activeSlot = i; break; }
    const PadSlotIn& pad = slots[activeSlot];
    detect();

    uint32_t cur = 0;
    for (int i = 0; i < 4; i++) if (slots[i].connected) cur |= slots[i].buttons;
    uint32_t jp = cur & ~prevButtons;
    prevButtons = cur;

    // left stick acts as a d-pad with auto-repeat (not while testing)
    uint32_t nav = 0;
    if (pad.ly < 64) nav |= B_UP; else if (pad.ly > 192) nav |= B_DOWN;
    if (pad.lx < 64) nav |= B_LEFT; else if (pad.lx > 192) nav |= B_RIGHT;
    // On Panel and Prueba the left stick is being tested, so it never navigates there (only the D-pad does)
    if (testMode || tab == T_PANEL || tab == T_TEST) { stickNavPrev = 0; stickRepeat = 0; }
    else if (nav) {
        if (nav != stickNavPrev) { jp |= nav; stickNavPrev = nav; stickRepeat = 20; }
        else if (stickRepeat > 0) stickRepeat--;
        else { jp |= nav; stickRepeat = 8; }
    } else { stickNavPrev = 0; stickRepeat = 0; }
    // d-pad auto repeat
    static int dpadHold = 0;
    uint32_t dp = cur & (B_UP | B_DOWN | B_LEFT | B_RIGHT);
    if (dp && !testMode) { dpadHold++; if (dpadHold > 24 && (dpadHold % 6) == 0) jp |= dp; } else dpadHold = 0;

    if (testMode) {
        tested |= pad.buttons;
        if (pad.l2 > 200) tested |= B_L2;
        if (pad.r2 > 200) tested |= B_R2;
        if (pad.buttons & B_OPTIONS) {
            if (++optionsHold >= OPTIONS_HOLD_FRAMES) { testMode = false; optionsHold = 0; say(L("Prueba terminada", "Test finished")); }
        } else optionsHold = 0;
    } else {
        bool inSection = (tab == T_MAP && mapIn) || (tab == T_TEST && lightIn);
        if (!inSection && (jp & (B_CIRCLE | B_OPTIONS))) { stop_rumble(); light_off(); return false; }
        if (jp & B_L1) { stop_rumble(); mapIn = false; lightIn = false; tab = (tab + T_COUNT - 1) % T_COUNT; }
        if (jp & B_R1) { stop_rumble(); mapIn = false; lightIn = false; tab = (tab + 1) % T_COUNT; }
        if (!(jp & (B_L1 | B_R1))) handle_tab(jp, pad);
    }
    {   // keep the chosen sub page valid for the pad in use
        std::vector<int> pg = test_pages();
        if (std::find(pg.begin(), pg.end(), testPage) == pg.end()) { testPage = 0; lightIn = false; }
    }
    touch_update(pad);
    light_update();

    // rumble test: heavy motor, light motor, both
    if (rumbleFrames > 0) {
        rumbleFrames--;
        int lg = 0, sm = 0;
        if (rumbleFrames > 120) { rumblePhase = 1; lg = 255; }
        else if (rumbleFrames > 60) { rumblePhase = 2; sm = 255; }
        else { rumblePhase = 3; lg = 255; sm = 255; }
        if (hooks.vibrate) hooks.vibrate(activeSlot, lg, sm);
    } else if (rumblePhase) stop_rumble();

    // stick drift calibration
    if (calibActive) {
        int devs[4] = { abs(pad.lx - 128), abs(pad.ly - 128), abs(pad.rx - 128), abs(pad.ry - 128) };
        for (int i = 0; i < 4; i++) if (devs[i] > calibNoise) calibNoise = devs[i];
        if (++calibFrame >= 180) {
            calibActive = false;
            calibDone = true;
            int needed = calibNoise + 2;
            calibSuggest = (int)ConfigManager::DEADZONE_VALUES.size() - 1;
            for (size_t i = 0; i < ConfigManager::DEADZONE_VALUES.size(); i++)
                if (ConfigManager::DEADZONE_VALUES[i] >= needed) { calibSuggest = (int)i; break; }
        }
    }
    if (toastFrames > 0) toastFrames--;
    return true;
}

static void cycle(int& v, int dir, int n) { v = (v + dir + n) % n; }
static bool step(int& v, int dir, int n) {
    int nv = v + dir;
    if (nv < 0 || nv >= n) return false;
    v = nv;
    return true;
}

void App2::handle_tab(uint32_t jp, const PadSlotIn& pad) {
    (void)pad;
    AppConfig& c = cfgMgr.getConfig();
    int dir = (jp & B_RIGHT) ? 1 : ((jp & B_LEFT) ? -1 : 0);

    if (tab == T_HOME) {
        const int COLS = 3;
        if (jp & B_RIGHT) homeSel = (homeSel + 1) % PF_COUNT;
        if (jp & B_LEFT) homeSel = (homeSel + PF_COUNT - 1) % PF_COUNT;
        if (jp & B_DOWN) homeSel = (homeSel + COLS < PF_COUNT) ? homeSel + COLS : homeSel % COLS;
        if (jp & B_UP) {
            if (homeSel - COLS >= 0) homeSel -= COLS;
            else { int last = homeSel + ((PF_COUNT - 1 - homeSel) / COLS) * COLS; homeSel = last; }
        }
        if (jp & B_CROSS) {
            if (daemonPad) {
                prefs.set_override(status.vid, status.pid, homeSel);
                prefs.save();
                say(std::string(L("Mando identificado como ", "Pad identified as ")) + family_name((PadFamily)homeSel));
            } else {
                say(L("Solo se pueden identificar mandos conectados por USB o receptor", "Only USB / dongle pads can be identified"));
            }
        }
        if ((jp & B_TRIANGLE) && status.usb.size() >= 2) {
            usbSel = (usbSel + 1) % (int)status.usb.size();
            HidProfile::read_status(status);
            apply_usb_selection();
            detect();
            char b[96];
            snprintf(b, sizeof(b), L("Mostrando mando USB %d de %d", "Showing USB pad %d of %d"), usbSel + 1, (int)status.usb.size());
            say(b);
        }
        if ((jp & B_SQUARE) && daemonPad) {
            prefs.set_override(status.vid, status.pid, -1);
            prefs.save();
            say(L("Detección automática restaurada", "Automatic detection restored"));
        }
    } else if (tab == T_PANEL) {
        if (jp & B_UP) cycle(panelSel, -1, 3);
        if (jp & B_DOWN) cycle(panelSel, 1, 3);
        if (dir) {
            bool ch = false;
            if (panelSel == 0) ch = step(c.deadzone_index, dir, (int)ConfigManager::DEADZONE_OPTIONS.size());
            else if (panelSel == 1) ch = step(c.trigger_index, dir, (int)ConfigManager::TRIGGER_OPTIONS.size());
            else { c.rumble_index ^= 1; ch = true; }
            if (ch) save_cfg();
        }
        if (jp & B_SQUARE) rumbleFrames = 180;
        if (jp & B_TRIANGLE) { calibActive = true; calibDone = false; calibFrame = 0; calibNoise = 0; }
        if ((jp & B_CROSS) && calibDone) {
            c.deadzone_index = calibSuggest;
            save_cfg();
            calibDone = false;
            say(L("Zona muerta calibrada y guardada", "Deadzone calibrated and saved"));
        }
    } else if (tab == T_TEST) {
        static const int PRESETS[8][3] = { { 255, 0, 0 }, { 255, 110, 0 }, { 255, 220, 0 }, { 0, 255, 0 },
                                           { 0, 255, 255 }, { 0, 112, 209 }, { 160, 0, 255 }, { 255, 255, 255 } };
        if (lightIn) {
            if (jp & B_CIRCLE) lightIn = false;
            if (jp & B_UP) lightCh = (lightCh + 2) % 3;
            if (jp & B_DOWN) lightCh = (lightCh + 1) % 3;
            if (dir) {
                int v = lightRGB[lightCh] + dir * lightStep;
                lightRGB[lightCh] = v < 0 ? 0 : (v > 255 ? 255 : v);
            }
            if (jp & B_CROSS) lightStep = lightStep == 16 ? 1 : 16;
            if (jp & B_SQUARE) {
                int cur = -1;
                for (int i = 0; i < 8; i++)
                    if (PRESETS[i][0] == lightRGB[0] && PRESETS[i][1] == lightRGB[1] && PRESETS[i][2] == lightRGB[2]) cur = i;
                int nx = (cur + 1) % 8;
                for (int k = 0; k < 3; k++) lightRGB[k] = PRESETS[nx][k];
            }
            if (jp & B_TRIANGLE) { lightRGB[0] = 0; lightRGB[1] = 112; lightRGB[2] = 209; }
        } else {
            std::vector<int> pg = test_pages();
            int at = 0;
            for (size_t i = 0; i < pg.size(); i++) if (pg[i] == testPage) at = (int)i;
            if (dir && step(at, dir, (int)pg.size())) testPage = pg[at];
            if (jp & B_CROSS) {
                if (testPage == 0) { testMode = true; tested = 0; optionsHold = 0; }
                else if (testPage == 2) lightIn = true;
            }
        }
    } else if (tab == T_MAP) {
        map_sync();
        int mode = map_mode();
        if (!mapIn) {
            if (jp & B_UP) mapSec = 0;
            if ((jp & B_DOWN) && mapSec == 0) mapSec = 1;
            if ((jp & B_LEFT) && mapSec > 1) mapSec--;
            if ((jp & B_RIGHT) && mapSec >= 1 && mapSec < 3) mapSec++;
            if (jp & B_CROSS) {
                if (mapSec == 0 && mode != 1) say(L("Los perfiles necesitan un mando conectado por USB o receptor", "Profiles need a USB / dongle pad"));
                else if (mapSec == 1 && mode == 0) say(L("Conecta un mando por USB o receptor para remapear", "Connect a USB / dongle pad to remap"));
                else if (mapSec == 3) say(L("Esta sección es solo una guía", "This section is a guide only"));
                else { mapIn = true; if (mapSec == 0) profSel = activeProf; }
            }
        } else if (jp & B_CIRCLE) {
            mapIn = false;
        } else if (mapSec == 0) {
            if (jp & B_LEFT) profSel = profSel > 1 ? profSel - 1 : 6;
            if (jp & B_RIGHT) profSel = profSel < 6 ? profSel + 1 : 1;
            if (jp & B_CROSS) {
                activeProf = profSel;
                prefs.set_profile(status.vid, status.pid, activeProf);
                prefs.save();
                std::string path = RemapIni::profile_path(status.vid, status.pid, activeProf);
                if (!remap.load_path(path.c_str())) remap.clear();
                remap.vid = status.vid; remap.pid = status.pid;
                if (remap.comboMod >= 0 && remap.comboMod < (int)ConfigManager::COMBO_MODIFIER_OPTIONS.size()) c.combo_modifier_index = remap.comboMod;
                if (remap.backBtn >= 0 && remap.backBtn < 2) c.back_button_index = remap.backBtn;
                cfgMgr.save();
                map_apply();
                char t[64]; snprintf(t, sizeof(t), L("Perfil %d activado", "Profile %d active"), activeProf);
                say(t);
            }
            if (jp & B_SQUARE) {
                if (profSel == activeProf) { remap.clear(); map_apply(); }
                else { sceKernelUnlink(RemapIni::profile_path(status.vid, status.pid, profSel).c_str()); profChanges[profSel] = -1; }
                char t[64]; snprintf(t, sizeof(t), L("Perfil %d vaciado", "Profile %d cleared"), profSel);
                say(t);
            }
        } else if (mapSec == 1) {
            int n = mode == 2 ? ACT_COUNT : (int)bot_rows().size();
            if (jp & B_UP) cycle(botRow, -1, n);
            if (jp & B_DOWN) cycle(botRow, 1, n);
            if (botRow >= n) botRow = 0;
            if (dir) {
                if (mode == 1) {
                    int src = bot_rows()[botRow];
                    int& d = remap.dst[src];
                    d += dir;
                    if (d < -1) d = RM_DST_COUNT - 1;
                    if (d >= RM_DST_COUNT) d = -1;
                    map_apply();
                } else if (mode == 2) {
                    hidProfile.cycle_button(botRow, dir);
                    hidProfile.save(status.vid, status.pid, status.name);
                }
            }
            if (jp & B_SQUARE) {
                if (mode == 1) { remap.clear(); map_apply(); }
                else if (mode == 2) { hidProfile.reset_defaults(status.nbuttons); hidProfile.save(status.vid, status.pid, status.name); }
                say(L("Botones originales restaurados", "Original buttons restored"));
            }
        } else if (mapSec == 2) {
            if (jp & (B_UP | B_DOWN)) tpRow ^= 1;
            if (dir) {
                if (tpRow == 0) cycle(c.combo_modifier_index, dir, (int)ConfigManager::COMBO_MODIFIER_OPTIONS.size());
                else c.back_button_index ^= 1;
                save_cfg();
                if (mode == 1) map_apply();
            }
        }
    } else if (tab == T_SETTINGS) {
        int n = settings_rows();
        if (jp & B_UP) cycle(setSel, -1, n);
        if (jp & B_DOWN) cycle(setSel, 1, n);
        if (setSel >= n) setSel = 0;
        if (dir) {
            bool cfgCh = false, prefCh = false;
            switch (setSel) {
                case 0: cycle(prefs.lang, dir, 3); prefs.apply_language(); prefCh = true; break;
                case 1: cycle(prefs.theme, dir, PAL_COUNT + 1); prefCh = true; break;
                case 2: prefs.dark ^= 1; prefCh = true; break;
                case 3: c.swap_index ^= 1; cfgCh = true; break;
                case 4: c.switch_index ^= 1; cfgCh = true; break;
                case 5: c.notifications_index ^= 1; cfgCh = true; break;
                case 6: c.multi_usb ^= 1; cfgCh = true; break;
                case 7: break;
                case 8: cfgCh = step(c.ds_lightbar_mode, dir, (int)ConfigManager::DS_LIGHTBAR_OPTIONS.size()); break;
                case 9: cfgCh = step(c.ds_lightbar_color, dir, (int)ConfigManager::DS_COLOR_OPTIONS.size()); break;
                case 10: cfgCh = step(c.ds_brightness, dir, (int)ConfigManager::DS_BRIGHTNESS_OPTIONS.size()); break;
                case 11: cfgCh = step(c.ds_trigger_mode, dir, (int)ConfigManager::DS_TRIGGER_OPTIONS.size()); break;
                case 12: cfgCh = step(c.ds_trigger_target, dir, (int)ConfigManager::DS_TRIGGER_TARGET_OPTIONS.size()); break;
                case 13: cfgCh = step(c.ds_player_leds, dir, (int)ConfigManager::DS_PLAYER_LEDS_OPTIONS.size()); break;
                case 14: c.ds_speaker_volume = std::max(0, std::min(100, c.ds_speaker_volume + dir * 5)); cfgCh = true; break;
                case 15: c.ds_mute_action ^= 1; cfgCh = true; break;
                case 16: c.ds_bt_mode ^= 1; cfgCh = true; break;
            }
            if (cfgCh) save_cfg();
            if (prefCh) { prefs.save(); detect(); }
        }
        if ((jp & B_CROSS) && setSel == 7) {
            bool ok = hooks.reinstall ? hooks.reinstall() : false;
            say(ok ? L("OneFamily reinstalado en /data/payloads", "OneFamily reinstalled to /data/payloads")
                   : L("No se pudo reinstalar", "Reinstall failed"));
        }
    }
}

// ---------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------
void App2::card(Canvas& cv, int x, int y, int w, int h, const char* title, const char* sub) {
    cv.rrect(x, y, w, h, 24, pal.border);
    cv.rrect(x + 1.5f, y + 1.5f, w - 3, h - 3, 22.5f, pal.surface);
    if (title) cv.text(F.h2, title, x + 28, y + 50, pal.text);
    if (sub) cv.text(F.small, sub, x + 28, y + 80, pal.muted);
}

void App2::chip(Canvas& cv, int x, int y, const std::string& t, Col bg, Col fg, int* outW) {
    int w = cv.text_width(F.smallB, t) + 32;
    cv.rrect(x, y, w, 38, 19, bg);
    cv.text(F.smallB, t, x + 16, y + 26, fg);
    if (outW) *outW = w;
}

// Draws a controller button glyph with its left edge at x, vertically centred on cy. Returns width.
int App2::glyph(Canvas& cv, int kind, const char* txt, int x, int cy, bool onAcc) {
    Col bg = onAcc ? pal.onAccent : pal.surface2;
    Col fg = onAcc ? pal.accent : pal.text;
    if (kind <= G_TRIANGLE) {
        float r = 17;
        cv.circle(x + r, cy, r, bg);
        Col sc = fg;
        float cx = x + r, d;
        switch (kind) {
            case G_CROSS: d = 6.5f; cv.line(cx - d, cy - d, cx + d, cy + d, 2.6f, sc); cv.line(cx - d, cy + d, cx + d, cy - d, 2.6f, sc); break;
            case G_CIRCLE: cv.ring(cx, cy, 8, 2.6f, sc); break;
            case G_SQUARE: cv.rrect_outline(cx - 7, cy - 7, 14, 14, 1.5f, 2.6f, sc); break;
            default: {
                float ax = cx, ay = cy - 8, bx = cx - 8, by = cy + 6, qx = cx + 8;
                cv.line(ax, ay, bx, by, 2.6f, sc); cv.line(bx, by, qx, by, 2.6f, sc); cv.line(qx, by, ax, ay, 2.6f, sc);
            }
        }
        return 34;
    }
    if (kind == G_PILL) {
        int w = cv.text_width(F.tiny, txt) + 22;
        cv.rrect(x, cy - 15, w, 30, 10, bg);
        cv.text(F.tiny, txt, x + 11, cy + 6, fg);
        return w;
    }
    // d-pad glyph
    float c = x + 17;
    cv.circle(c, cy, 17, bg);
    Col dim = col_mix(bg, fg, 0.35f);
    bool ud = kind == G_DPAD || kind == G_DPAD_UD, lr = kind == G_DPAD || kind == G_DPAD_LR;
    cv.rrect(c - 3.5f, cy - 11, 7, 22, 2, ud ? fg : dim);
    cv.rrect(c - 11, cy - 3.5f, 22, 7, 2, lr ? fg : dim);
    return 34;
}

struct Hint { int kind; const char* pill; std::string text; };

void App2::hints(Canvas& cv) {
    int y = cv.height() - FOOTER_H;
    cv.fill_rect(0, y, cv.width(), 1, pal.border);
    std::vector<Hint> h;
    if (testMode) {
        Hint a = { G_PILL, "OPTIONS", L("Mantén pulsado para terminar la prueba", "Hold to finish the test") };
        h.push_back(a);
    } else {
        switch (tab) {
        case T_HOME:
            h.push_back(Hint{ G_DPAD, NULL, L("Elegir mando", "Choose pad") });
            if (daemonPad) {
                h.push_back(Hint{ G_CROSS, NULL, L("Es mi mando", "This is my pad") });
                h.push_back(Hint{ G_SQUARE, NULL, L("Automático", "Automatic") });
            }
            if (status.usb.size() >= 2) h.push_back(Hint{ G_TRIANGLE, NULL, L("Otro mando USB", "Next USB pad") });
            break;
        case T_PANEL:
            h.push_back(Hint{ G_DPAD, NULL, L("Ajustar", "Adjust") });
            h.push_back(Hint{ G_SQUARE, NULL, L("Probar vibración", "Test rumble") });
            h.push_back(Hint{ G_TRIANGLE, NULL, L("Calibrar", "Calibrate") });
            if (calibDone) h.push_back(Hint{ G_CROSS, NULL, L("Aplicar", "Apply") });
            break;
        case T_TEST:
            if (lightIn) {
                h.push_back(Hint{ G_DPAD_UD, NULL, L("Canal", "Channel") });
                h.push_back(Hint{ G_DPAD_LR, NULL, L("Ajustar", "Adjust") });
                h.push_back(Hint{ G_CROSS, NULL, lightStep == 16 ? L("Ajuste fino", "Fine step") : L("Ajuste rápido", "Fast step") });
                h.push_back(Hint{ G_SQUARE, NULL, L("Colores", "Presets") });
                h.push_back(Hint{ G_TRIANGLE, NULL, L("Azul PS", "PS blue") });
                h.push_back(Hint{ G_CIRCLE, NULL, L("Volver", "Back") });
                break;
            }
            if (test_pages().size() > 1) h.push_back(Hint{ G_DPAD_LR, NULL, L("Elegir prueba", "Choose test") });
            if (testPage == 0) h.push_back(Hint{ G_CROSS, NULL, L("Iniciar prueba", "Start test") });
            else if (testPage == 2) h.push_back(Hint{ G_CROSS, NULL, L("Cambiar color", "Edit colour") });
            break;
        case T_MAP:
            if (!mapIn) {
                h.push_back(Hint{ G_DPAD, NULL, L("Elegir sección", "Choose section") });
                if (mapSec != 3) h.push_back(Hint{ G_CROSS, NULL, L("Entrar", "Enter") });
            } else if (mapSec == 0) {
                h.push_back(Hint{ G_DPAD_LR, NULL, L("Elegir perfil", "Choose profile") });
                h.push_back(Hint{ G_CROSS, NULL, L("Activar", "Activate") });
                h.push_back(Hint{ G_SQUARE, NULL, L("Vaciar", "Clear") });
                h.push_back(Hint{ G_CIRCLE, NULL, L("Volver", "Back") });
            } else {
                h.push_back(Hint{ G_DPAD_UD, NULL, L("Elegir", "Select") });
                h.push_back(Hint{ G_DPAD_LR, NULL, L("Cambiar", "Change") });
                if (mapSec == 1) h.push_back(Hint{ G_SQUARE, NULL, L("Restaurar todo", "Reset all") });
                h.push_back(Hint{ G_CIRCLE, NULL, L("Volver", "Back") });
            }
            break;
        default:
            h.push_back(Hint{ G_DPAD, NULL, L("Elegir y cambiar", "Select and change") });
            if (setSel == 7) h.push_back(Hint{ G_CROSS, NULL, L("Reinstalar", "Reinstall") });
            break;
        }
        if (!(tab == T_MAP && mapIn) && !(tab == T_TEST && lightIn)) {
            h.push_back(Hint{ G_PILL, "L1", "" });
            h.push_back(Hint{ G_PILL, "R1", L("Pestañas", "Tabs") });
            h.push_back(Hint{ G_CIRCLE, NULL, L("Salir", "Exit") });
        }
    }
    // measure, then right-align
    int total = 0;
    std::vector<int> ws;
    for (size_t i = 0; i < h.size(); i++) {
        int gw = h[i].kind == G_PILL ? cv.text_width(F.tiny, h[i].pill) + 22 : 34;
        int tw = h[i].text.empty() ? 0 : cv.text_width(F.small, h[i].text) + 12;
        ws.push_back(gw + tw);
        total += gw + tw + (h[i].text.empty() ? 8 : 36);
    }
    int x = cv.width() - 48 - total + 36;
    int cy = y + FOOTER_H / 2;
    for (size_t i = 0; i < h.size(); i++) {
        int gw = glyph(cv, h[i].kind, h[i].pill, x, cy);
        if (!h[i].text.empty()) cv.text(F.small, h[i].text, x + gw + 12, cy + 7, pal.muted);
        x += ws[i] + (h[i].text.empty() ? 8 : 36);
    }
    // left side: version
    cv.text(F.tiny, std::string("OneFamily ES · v") + APP_VERSION + L(" · mod de MadBillete", " · mod by MadBillete"), 48, cy + 6, pal.muted);
}

void App2::header(Canvas& cv) {
    cv.fill_rect(0, HEADER_H - 1, cv.width(), 1, pal.border);
    // logo mark: rounded square with a mini pad silhouette
    cv.rrect(48, 24, 48, 48, 14, pal.accent);
    cv.rrect(58, 40, 28, 16, 8, pal.onAccent);
    cv.circle(65, 48, 3, pal.accent);
    cv.circle(79, 48, 3, pal.accent);
    cv.text(F.logo, "OneFamily", 112, 58, pal.text);
    int lw = cv.text_width(F.logo, "OneFamily");
    cv.rrect(112 + lw + 12, 32, 44, 30, 8, pal.accent);
    cv.text(F.smallB, "ES", 112 + lw + 12 + (44 - cv.text_width(F.smallB, "ES")) / 2, 55, pal.onAccent);

    const char* names[T_COUNT] = { L("Inicio", "Home"), L("Panel", "Dashboard"), L("Prueba de botones", "Button test"),
                                   L("Mapeo", "Mapping"), L("Ajustes", "Settings") };
    int widths[T_COUNT], total = 0;
    for (int i = 0; i < T_COUNT; i++) { widths[i] = cv.text_width(F.bodyB, names[i]) + 44; total += widths[i] + 8; }
    int x = 960 - total / 2 + 40;
    glyph(cv, G_PILL, "L1", x - 58, 48);
    for (int i = 0; i < T_COUNT; i++) {
        bool on = (i == tab);
        if (on) cv.rrect(x, 26, widths[i], 44, 22, pal.accent);
        cv.text(F.bodyB, names[i], x + 22, 56, on ? pal.onAccent : pal.muted);
        x += widths[i] + 8;
    }
    glyph(cv, G_PILL, "R1", x + 6, 48);

    // right: connection chip
    std::string nm = (daemonPad || nativePad) ? family_name(fam) : L("Sin mando", "No pad");
    int w = cv.text_width(F.smallB, nm) + 56;
    int cx = cv.width() - 48 - w;
    cv.rrect(cx, 28, w, 40, 20, pal.surface2);
    cv.circle(cx + 22, 48, 6, (daemonPad || nativePad) ? pal.good : pal.warn);
    cv.text(F.smallB, nm, cx + 38, 55, pal.text);
}

void App2::value_pill(Canvas& cv, int rx, int cy, const std::string& v, bool sel) {
    int tw = cv.text_width(F.bodyB, v);
    int w = tw + (sel ? 76 : 36);
    int x = rx - w;
    cv.rrect(x, cy - 20, w, 40, 20, sel ? pal.accent : pal.surface2);
    Col fg = sel ? pal.onAccent : pal.text;
    if (sel) {
        cv.line(x + 22, cy - 6, x + 15, cy, 2.6f, fg); cv.line(x + 15, cy, x + 22, cy + 6, 2.6f, fg);
        cv.line(rx - 22, cy - 6, rx - 15, cy, 2.6f, fg); cv.line(rx - 15, cy, rx - 22, cy + 6, 2.6f, fg);
    }
    cv.text(F.bodyB, v, x + (w - tw) / 2, cy + 8, fg);
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------
void App2::draw_tab(Canvas& cv) {
    switch (tab) {
        case T_HOME: draw_home(cv); break;
        case T_PANEL: draw_panel(cv); break;
        case T_TEST: draw_test(cv); break;
        case T_MAP: draw_map(cv); break;
        default: draw_settings(cv); break;
    }
}

// Two layers: everything that only changes on navigation is drawn once into a cache;
// each frame the cache is copied and only the live parts (sticks, pressed buttons, bars) are drawn on top.
void App2::render(Canvas& cv) {
    const size_t N = (size_t)cv.width() * cv.height();
    uint64_t sk = static_key();
    if (cache.size() != N || sk != cacheKey) {
        cache.resize(N);
        Canvas sc;
        sc.attach(cache.data(), cv.width(), cv.height());
        dyn = false;
        sc.clear(pal.bg);
        header(sc);
        draw_tab(sc);
        hints(sc);
        cacheKey = sk;
    }
    memcpy(cv.data(), cache.data(), N * 4);
    dyn = true;
    draw_tab(cv);
    if (toastFrames > 0 && !toast.empty()) {
        int a = toastFrames > 20 ? 255 : toastFrames * 12;
        int w = cv.text_width(F.bodyB, toast) + 64;
        int x = (cv.width() - w) / 2, y = cv.height() - FOOTER_H - 84;
        cv.rrect(x, y, w, 56, 28, pal.text, a);
        cv.circle(x + 30, y + 28, 7, pal.accent, a);
        cv.text(F.bodyB, toast, x + 46, y + 36, pal.bg, a);
    }
}

static std::string hex4(uint16_t v) { char b[8]; snprintf(b, sizeof(b), "%04X", v); return b; }

void App2::draw_home(Canvas& cv) {
    const PadSlotIn& pad = slots[activeSlot];
    int x = 48, y = 124, w = 1110, h = 860;
    if (dyn) {
        draw_pad(cv, fam, x + w / 2, y + 335, 700, visual(pad), pal.accent, &F.art, frame, PAD_LIVE);
        return;
    }
    card(cv, x, y, w, h, NULL);
    cv.text(F.smallB, L("MANDO DETECTADO", "DETECTED PAD"), x + 40, y + 56, pal.accent);
    // player slots
    for (int i = 0; i < 4; i++) {
        int sx = x + w - 40 - (4 - i) * 52;
        bool on = slots[i].connected;
        cv.circle(sx + 20, y + 48, 20, on ? (i == activeSlot ? pal.accent : pal.surface2) : pal.surface);
        if (!on) cv.ring(sx + 20, y + 48, 20, 2, pal.border);
        char t[4]; snprintf(t, sizeof(t), "%d", i + 1);
        cv.text_center(F.smallB, t, sx + 20, y + 55, on ? (i == activeSlot ? pal.onAccent : pal.text) : pal.muted);
    }
    cv.text_right(F.tiny, L("JUGADORES", "PLAYERS"), x + w - 40 - 4 * 52 - 12, y + 54, pal.muted);

    bool any = daemonPad || nativePad;
    PadVisual v = visual(pad);
    // soft halo behind the pad
    cv.circle(x + w / 2, y + 330, 300, col_mix(pal.surface, pal.accent, pal.dark ? 0.07f : 0.06f));
    draw_pad(cv, fam, x + w / 2, y + 335, 700, v, pal.accent, &F.art, frame, PAD_BASE);
    if (!any) {
        cv.text_center(F.title, L("Conecta un mando", "Connect a pad"), x + w / 2, y + 680, pal.text);
        cv.text_center(F.body, L("Por USB, receptor 2.4G o Bluetooth", "Via USB, 2.4G dongle or Bluetooth"), x + w / 2, y + 720, pal.muted);
        return;
    }
    cv.text(F.title, family_name(fam), x + 40, y + 680, pal.text);
    int cxp = x + 40, cyp = y + 704, cw = 0;
    chip(cv, cxp, cyp, L("Conectado", "Connected"), col_mix(pal.surface, pal.good, 0.18f), pal.good, &cw);
    cxp += cw + 10;
    std::string conn = daemonPad ? (status.type.find("_bt") != std::string::npos ? "Bluetooth" : L("USB / receptor 2.4G", "USB / 2.4G dongle"))
                                 : L("Nativo de la PS4", "Native PS4 pad");
    chip(cv, cxp, cyp, conn, pal.surface2, pal.text, &cw);
    cxp += cw + 10;
    if (fam == PF_DS4 || fam == PF_DS4_CLONE) {
        bool orig = !daemonPad;
        chip(cv, cxp, cyp, orig ? L("Original Sony", "Genuine Sony") : L("Genérico / clon", "Generic / clone"),
             orig ? col_mix(pal.surface, pal.accent, 0.2f) : col_mix(pal.surface, pal.warn, 0.2f), orig ? pal.accent : pal.warn, &cw);
        cxp += cw + 10;
    }
    if (daemonPad && status.usb.size() >= 2) {
        char b[48];
        snprintf(b, sizeof(b), L("Mando USB %d de %d", "USB pad %d of %d"), usbSel + 1, (int)status.usb.size());
        chip(cv, cxp, cyp, b, col_mix(pal.surface, pal.accent, 0.2f), pal.accent, &cw);
        cxp += cw + 10;
    }
    if (daemonPad && prefs.get_override(status.vid, status.pid) >= 0)
        chip(cv, cxp, cyp, L("Elegido por ti", "Chosen by you"), col_mix(pal.surface, pal.accent, 0.2f), pal.accent, &cw);

    // info row
    struct KV { const char* k; std::string v; } kv[4];
    kv[0].k = "VID:PID"; kv[0].v = daemonPad ? hex4(status.vid) + ":" + hex4(status.pid) : std::string("Sony");
    kv[1].k = L("CONTROLADOR", "DRIVER"); kv[1].v = daemonPad ? std::string("OneFamily (") + status.type + ")" : L("Sistema PS4", "PS4 system");
    kv[2].k = L("JUGADOR", "PLAYER"); { char b[8]; snprintf(b, sizeof(b), "%d", daemonPad ? status.player_slot : activeSlot + 1); kv[2].v = b; }
    kv[3].k = L("PERFIL DE PS4", "PS4 PROFILE");
    kv[3].v = slots[activeSlot].user[0] ? std::string(slots[activeSlot].user)
                                        : ((daemonPad && status.user_name != "None") ? status.user_name : std::string("-"));
    int colw = (w - 80) / 4;
    for (int i = 0; i < 4; i++) {
        int ix = x + 40 + i * colw;
        cv.fill_rect(ix, y + 768, colw - 20, 1, pal.border);
        cv.text(F.tiny, kv[i].k, ix, y + 800, pal.muted);
        cv.text(F.bodyB, kv[i].v, ix, y + 832, pal.text);
    }
    if (!daemonPad && fam == PF_DS4)
        cv.text_right(F.tiny, L("Sensores de movimiento activos: mando Sony original", "Live motion sensors: genuine Sony pad"), x + w - 40, y + 680, pal.muted);
    if (daemonPad && status.connected)
        cv.text_right(F.tiny, L("Conectado a través de OneFamily", "Connected through OneFamily"), x + w - 40, y + 680, pal.muted);

    // supported pads grid
    int gx = 1182, gy = 124, gw = 690, gh = 860;
    card(cv, gx, gy, gw, gh, L("Mandos compatibles", "Supported pads"),
         daemonPad ? L("¿No es el tuyo? Elige el correcto y pulsa ✕", "Not yours? Pick the right one and press ✕")
                   : L("Todos estos mandos funcionan con One Family", "All of these pads work with One Family"));
    const int COLS = 3, cellW = 202, cellH = 176, gap = 12;
    int ox = gx + 28, oy = gy + 108;
    for (int i = 0; i < PF_COUNT; i++) {
        int c = i % COLS, r = i / COLS;
        int cx = ox + c * (cellW + gap), cy = oy + r * (cellH + gap);
        bool sel = (i == homeSel), cur = any && (i == (int)fam);
        cv.rrect(cx, cy, cellW, cellH, 18, cur ? col_mix(pal.surface2, pal.accent, 0.16f) : pal.surface2);
        if (sel) cv.rrect_outline(cx - 3, cy - 3, cellW + 6, cellH + 6, 21, 3.5f, pal.accent);
        // thumbnails are cached: drawing 11 pads every frame is too slow on the PS4 CPU
        {
            const int TW = 170, TH = 136;
            Col cellBg = cur ? col_mix(pal.surface2, pal.accent, 0.16f) : pal.surface2;
            uint32_t key = 0x80000000u | (cellBg.r << 16) | (cellBg.g << 8) | cellBg.b;
            Thumb& th = thumbs[i];
            if (th.px.size() != (size_t)(TW * TH) || th.key != key) {
                th.px.assign(TW * TH, 0);
                Canvas tc;
                tc.attach(th.px.data(), TW, TH);
                tc.clear(cellBg);
                PadVisual nv;
                draw_pad(tc, (PadFamily)i, TW / 2, 70, 166, nv, pal.accent, NULL);
                th.key = key;
            }
            uint32_t* dst = cv.data();
            int bx = cx + (cellW - TW) / 2, byy = cy + 6;
            for (int r = 0; r < TH; r++) {
                int yy = byy + r;
                if (yy < 0 || yy >= cv.height()) continue;
                memcpy(&dst[yy * cv.width() + bx], &th.px[r * TW], TW * 4);
            }
        }
        std::string nm = family_name((PadFamily)i);
        if (cv.text_width(F.tiny, nm) > cellW - 16) {
            size_t sp = nm.rfind(' ');
            cv.text_center(F.tiny, nm.substr(0, sp), cx + cellW / 2, cy + 146, pal.text);
            cv.text_center(F.tiny, nm.substr(sp + 1), cx + cellW / 2, cy + 166, pal.text);
        } else cv.text_center(F.tiny, nm, cx + cellW / 2, cy + 156, pal.text);
        if (cur) {
            cv.rrect(cx + 10, cy + 10, 26, 26, 13, pal.accent);
            cv.line(cx + 16, cy + 23, cx + 21, cy + 28, 3, pal.onAccent);
            cv.line(cx + 21, cy + 28, cx + 30, cy + 17, 3, pal.onAccent);
        }
    }
}

void App2::draw_panel(Canvas& cv) {
    const PadSlotIn& pad = slots[activeSlot];
    AppConfig& c = cfgMgr.getConfig();
    const bool S = !dyn;
    // --- triggers card
    int x = 48, y = 124, w = 520;
    if (S) card(cv, x, y, w, 330, L("Gatillos", "Triggers"), L("Presión en tiempo real", "Live pressure"));
    int thr = ConfigManager::TRIGGER_VALUES[c.trigger_index];
    bool xn = !(fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE || fam == PF_DS3);
    const char* tn[2] = { xn ? "LT (L2)" : "L2", xn ? "RT (R2)" : "R2" };
    int tv[2] = { pad.l2, pad.r2 };
    for (int i = 0; i < 2; i++) {
        int by = y + 140 + i * 92;
        int bx = x + 28, bw = w - 56, bh = 18, bty = by + 30;
        int tx = bx + bw * thr / 255;
        if (S) {
            cv.text(F.bodyB, tn[i], x + 28, by + 8, pal.text);
            cv.rrect(bx, bty, bw, bh, 9, pal.surface2);
            cv.rrect(tx - 2, bty - 6, 4, bh + 12, 2, pal.text);
        } else {
            char pct[16]; snprintf(pct, sizeof(pct), "%d%%", tv[i] * 100 / 255);
            cv.text_right(F.num, pct, x + w - 28, by + 12, tv[i] > thr ? pal.accent : pal.text);
            if (tv[i] > 0) {
                cv.rrect(bx, bty, std::max(bh, bw * tv[i] / 255), bh, 9, pal.accent);
                cv.rrect(tx - 2, bty - 6, 4, bh + 12, 2, pal.text);
            }
        }
    }
    if (S) cv.text(F.tiny, (std::string(L("Umbral de activación: ", "Activation threshold: ")) + ConfigManager::TRIGGER_OPTIONS[c.trigger_index]).c_str(),
                   x + 28, y + 310, pal.muted);

    // --- sticks card
    int sy = y + 354;
    if (S) card(cv, x, sy, w, 506, "Sticks", L("Posición y zona muerta", "Position and deadzone"));
    int dz = ConfigManager::DEADZONE_VALUES[c.deadzone_index];
    float sx[2] = { (float)x + 134, (float)x + w - 134 };
    float sv[2][2] = { { (pad.lx - 128) / 128.f, (pad.ly - 128) / 128.f }, { (pad.rx - 128) / 128.f, (pad.ry - 128) / 128.f } };
    for (int i = 0; i < 2; i++) {
        float cx = sx[i], cy = sy + 236, R = 104;
        if (S) {
            cv.circle(cx, cy, R, pal.surface2);
            cv.circle(cx, cy, R * dz / 127.f + 1, col_mix(pal.surface2, pal.accent, 0.22f));
            cv.fill_rect((int)(cx - R), (int)cy, (int)(2 * R), 1, pal.border);
            cv.fill_rect((int)cx, (int)(cy - R), 1, (int)(2 * R), pal.border);
            cv.ring(cx, cy, R, 2, pal.border);
            cv.text_center(F.bodyB, i == 0 ? L("Izquierdo", "Left") : L("Derecho", "Right"), (int)cx, (int)(cy + R + 44), pal.text);
        } else {
            cv.circle(cx + sv[i][0] * (R - 12), cy + sv[i][1] * (R - 12), 12, pal.accent);
            char b[32]; snprintf(b, sizeof(b), "X %+.2f  Y %+.2f", sv[i][0], sv[i][1]);
            cv.text_center(F.tiny, b, (int)cx, (int)(cy + R + 72), pal.muted);
        }
    }

    // --- centre pad
    draw_pad(cv, fam, 960, 440, 700, visual(pad), pal.accent, &F.art, frame, S ? PAD_BASE : PAD_LIVE);
    if (S) {
        cv.text_center(F.title, family_name(fam), 960, 812, pal.text);
        cv.text_center(F.small, L("Mueve los sticks y pulsa botones para verlos aquí", "Move the sticks and press buttons to see them here"),
                       960, 852, pal.muted);
    }

    // --- right column
    int rx = 1352, rw = 520;
    if (S) {
        card(cv, rx, y, rw, 290, L("Ajustes rápidos", "Quick settings"));
        const char* rn[3] = { L("Zona muerta", "Deadzone"), L("Umbral de gatillos", "Trigger threshold"), L("Vibración", "Rumble") };
        std::string rv[3] = { ConfigManager::DEADZONE_OPTIONS[c.deadzone_index], ConfigManager::TRIGGER_OPTIONS[c.trigger_index],
                              c.rumble_index == 0 ? L("Activada", "On") : L("Desactivada", "Off") };
        for (int i = 0; i < 3; i++) {
            int ry = y + 96 + i * 62;
            bool sel = (i == panelSel);
            if (sel) cv.rrect(rx + 14, ry - 4, rw - 28, 56, 16, pal.surface2);
            cv.text(F.body, rn[i], rx + 30, ry + 32, sel ? pal.text : pal.muted);
            value_pill(cv, rx + rw - 26, ry + 24, rv[i], sel);
        }
    }

    int vy = y + 314;
    if (S) {
        card(cv, rx, vy, rw, 250, L("Vibración", "Rumble"), L("Prueba los dos motores", "Test both motors"));
        glyph(cv, G_SQUARE, NULL, rx + 28, vy + 224);
    } else {
        const char* ph[3] = { L("Izquierdo", "Left"), L("Derecho", "Right"), L("Ambos", "Both") };
        for (int i = 0; i < 3; i++) {
            int bx = rx + 28 + i * 158, bw = 146;
            bool on = rumblePhase == i + 1;
            cv.rrect(bx, vy + 104, bw, 90, 16, on ? pal.accent : pal.surface2);
            Col wc = on ? pal.onAccent : pal.muted;
            float wcx = bx + bw / 2.f;
            int amp = on ? (int)(4 + 3 * sinf(frame * 0.6f)) : 3;
            cv.arc_ring(wcx, vy + 150, 10 + amp, 2.5f, -0.9f, 0.9f, wc);
            cv.arc_ring(wcx, vy + 150, 18 + amp, 2.5f, -0.8f, 0.8f, wc, 160);
            cv.text_center(F.tiny, ph[i], (int)wcx, vy + 180, on ? pal.onAccent : pal.text);
        }
        cv.text(F.small, rumbleFrames > 0 ? L("Vibrando...", "Rumbling...") : L("Probar vibración (3 s)", "Test rumble (3 s)"), rx + 72, vy + 231, pal.muted);
    }

    int cy = vy + 274;
    if (S) { card(cv, rx, cy, rw, 272, L("Calibración", "Calibration"), L("Detecta el drift de los sticks", "Detects stick drift")); return; }
    int bx = rx + 28, bw = rw - 56;
    if (calibActive) {
        cv.text(F.body, L("Suelta los sticks...", "Leave the sticks alone..."), bx, cy + 130, pal.text);
        cv.rrect(bx, cy + 150, bw, 14, 7, pal.surface2);
        cv.rrect(bx, cy + 150, std::max(14, bw * calibFrame / 180), 14, 7, pal.accent);
    } else if (calibDone) {
        cv.text(F.body, (std::string(L("Zona muerta sugerida: ", "Suggested deadzone: ")) + ConfigManager::DEADZONE_OPTIONS[calibSuggest]).c_str(), bx, cy + 130, pal.text);
        int g = glyph(cv, G_CROSS, NULL, bx, cy + 170);
        cv.text(F.small, L("Aplicar y guardar", "Apply and save"), bx + g + 10, cy + 177, pal.muted);
    } else {
        int g = glyph(cv, G_TRIANGLE, NULL, bx, cy + 124);
        cv.text(F.small, L("Iniciar (3 s, sin tocar los sticks)", "Start (3 s, hands off the sticks)"), bx + g + 10, cy + 131, pal.muted);
        cv.text(F.tiny, (std::string(L("Actual: ", "Current: ")) + ConfigManager::DEADZONE_OPTIONS[c.deadzone_index]).c_str(), bx, cy + 180, pal.muted);
    }
}

struct TestBtn { uint32_t bit; const char* es; const char* en; int glyph; };
static const TestBtn TEST_BTNS[] = {
    { B_CROSS, "", "", G_CROSS }, { B_CIRCLE, "", "", G_CIRCLE }, { B_SQUARE, "", "", G_SQUARE }, { B_TRIANGLE, "", "", G_TRIANGLE },
    { B_L1, "L1", "L1", G_PILL }, { B_R1, "R1", "R1", G_PILL }, { B_L2, "L2", "L2", G_PILL }, { B_R2, "R2", "R2", G_PILL },
    { B_L3, "L3", "L3", G_PILL }, { B_R3, "R3", "R3", G_PILL }, { B_UP, "↑", "↑", G_DPAD_UD }, { B_DOWN, "↓", "↓", G_DPAD_UD },
    { B_LEFT, "←", "←", G_DPAD_LR }, { B_RIGHT, "→", "→", G_DPAD_LR }, { B_OPTIONS, "Options", "Options", G_PILL },
    { B_TOUCHPAD, "Touchpad", "Touchpad", G_PILL },
};

void App2::draw_test(Canvas& cv) {
    const bool S = !dyn;
    std::vector<int> pg = test_pages();
    int by = 120;
    std::string msg;
    if (testPage == 1) msg = L("Toca el touchpad con uno o dos dedos", "Touch the pad with one or two fingers");
    else if (testPage == 2) msg = lightIn ? L("Editando la luz · ○ para volver", "Editing the light · ○ to go back")
                                          : L("Pulsa ✕ para cambiar el color de la luz", "Press ✕ to change the light colour");
    else msg = testMode ? L("Prueba en curso: la navegación está bloqueada", "Test running: navigation is locked")
                        : L("Pulsa ✕ para bloquear la navegación y probar todos los botones", "Press ✕ to lock navigation and test every button");
    bool hot = testMode || lightIn;
    int mw = cv.text_width(F.bodyB, msg) + 72;
    int mx = pg.size() > 1 ? 1824 - mw : 960 - mw / 2;
    if (S) {
        if (pg.size() > 1) {
            // sub page selector (left/right)
            const char* names[3] = { L("Botones", "Buttons"), "Touchpad", L("Luz", "Light") };
            int x = 96;
            int tw = 0;
            for (size_t i = 0; i < pg.size(); i++) tw += cv.text_width(F.bodyB, names[pg[i]]) + 48;
            cv.rrect(x, by, tw + 12, 52, 26, pal.surface2);
            x += 6;
            for (size_t i = 0; i < pg.size(); i++) {
                int w = cv.text_width(F.bodyB, names[pg[i]]) + 48;
                bool on = pg[i] == testPage;
                if (on) cv.rrect(x, by + 6, w, 40, 20, (testMode || lightIn) ? col_mix(pal.accent, pal.surface2, 0.5f) : pal.accent);
                cv.text(F.bodyB, names[pg[i]], x + 24, by + 34, on ? pal.onAccent : pal.muted);
                x += w;
            }
        }
        cv.rrect(mx, by, mw, 52, 26, hot ? pal.accent : pal.surface2);
        cv.circle(mx + 30, by + 26, 7, hot ? pal.onAccent : pal.accent);
        cv.text(F.bodyB, msg, mx + 48, by + 34, hot ? pal.onAccent : pal.text);
    } else if (testPage == 0 && testMode && optionsHold > 0) {
        cv.rrect(mx + 26, by + 44, std::max(6, (mw - 52) * optionsHold / OPTIONS_HOLD_FRAMES), 5, 2.5f, pal.onAccent);
    }
    if (testPage == 1) draw_test_touch(cv);
    else if (testPage == 2) draw_test_light(cv);
    else draw_test_buttons(cv);
}

void App2::draw_test_buttons(Canvas& cv) {
    const PadSlotIn& pad = slots[activeSlot];
    const bool S = !dyn;

    // trigger gauges
    int tv[2] = { pad.l2, pad.r2 };
    const char* tn[2] = { "L2", "R2" };
    for (int i = 0; i < 2; i++) {
        int gx = i == 0 ? 96 : 1920 - 96 - 150, gy = 220, gh = 560;
        int bx = gx + 47, bw = 56, bt = gy + 80, bh = gh - 170;
        if (S) {
            card(cv, gx, gy, 150, gh, NULL);
            bool xn = !(fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE || fam == PF_DS3);
            cv.text_center(F.h2, xn ? (i == 0 ? "LT (L2)" : "RT (R2)") : tn[i], gx + 75, gy + 50, pal.text);
            cv.rrect(bx, bt, bw, bh, 18, pal.surface2);
            continue;
        }
        int fh = bh * tv[i] / 255;
        if (fh > 0) cv.rrect(bx, bt + bh - fh, bw, std::max(fh, 36), 18, pal.accent);
        char p[8]; snprintf(p, sizeof(p), "%d%%", tv[i] * 100 / 255);
        cv.text_center(F.num, p, gx + 75, gy + gh - 40, pal.text);
    }

    draw_pad(cv, fam, 960, 520, 820, visual(pad), pal.accent, &F.art, frame, S ? PAD_BASE : PAD_LIVE);

    // tested checklist
    int n = sizeof(TEST_BTNS) / sizeof(TEST_BTNS[0]);
    int done = 0;
    for (int i = 0; i < n; i++) if (tested & TEST_BTNS[i].bit) done++;
    char cnt[64];
    snprintf(cnt, sizeof(cnt), testMode || tested ? L("Probados: %d de %d", "Tested: %d of %d") : L("Botones: %d", "Buttons: %d"), done, n);
    if (!(testMode || tested)) snprintf(cnt, sizeof(cnt), L("%d botones para probar", "%d buttons to test"), n);
    if (S) {
        cv.text(F.bodyB, cnt, 96, 862, pal.text);
        cv.text_right(F.tiny, L("Share y PS los usa la consola y no llegan a las apps", "Share and PS are reserved by the console"), 1824, 860, pal.muted);
        return;
    }
    int gap = 8, x0 = 96, cw = (1728 - 15 * gap) / 16;
    for (int i = 0; i < n; i++) {
        int cx = x0 + i * (cw + gap), cy = 884;
        bool ok = (tested & TEST_BTNS[i].bit) != 0;
        bool held = (pad.buttons & TEST_BTNS[i].bit) != 0;
        cv.rrect(cx, cy, cw, 52, 14, held ? pal.accent : (ok ? col_mix(pal.surface, pal.good, 0.22f) : pal.surface));
        if (!held && !ok) cv.rrect_outline(cx, cy, cw, 52, 14, 1.5f, pal.border);
        int k = TEST_BTNS[i].glyph;
        if (k <= G_TRIANGLE || k == G_DPAD_UD || k == G_DPAD_LR) {
            int gx = cx + cw / 2 - 17;
            if (k == G_DPAD_UD || k == G_DPAD_LR) {
                // arrow
                Col ac = held ? pal.onAccent : pal.text;
                float ax = cx + cw / 2.f, ay = cy + 26;
                float dx = 0, dy = 0;
                if (TEST_BTNS[i].bit == B_UP) dy = -1; else if (TEST_BTNS[i].bit == B_DOWN) dy = 1;
                else if (TEST_BTNS[i].bit == B_LEFT) dx = -1; else dx = 1;
                cv.line(ax - dx * 10, ay - dy * 10, ax + dx * 10, ay + dy * 10, 3, ac);
                cv.line(ax + dx * 10, ay + dy * 10, ax + dx * 2 - dy * 7, ay + dy * 2 + dx * 7, 3, ac);
                cv.line(ax + dx * 10, ay + dy * 10, ax + dx * 2 + dy * 7, ay + dy * 2 - dx * 7, 3, ac);
            } else glyph(cv, k, NULL, gx, cy + 26, held);
        } else {
            std::string lab = TEST_BTNS[i].en;
            bool xboxNames = !(fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE || fam == PF_DS3);
            if (xboxNames) {
                uint32_t b = TEST_BTNS[i].bit;
                if (b == B_L1) lab = "LB (L1)"; else if (b == B_R1) lab = "RB (R1)";
                else if (b == B_L2) lab = "LT (L2)"; else if (b == B_R2) lab = "RT (R2)";
            }
            cv.text_center(F.smallB, lab, cx + cw / 2, cy + 33, held ? pal.onAccent : pal.text);
        }
        if (ok && !held) {
            cv.circle(cx + cw - 12, cy + 12, 8, pal.good);
        }
    }
}

// ---------------------------------------------------------------------------
// Prueba de botones: touchpad and light bar sub pages
// ---------------------------------------------------------------------------
std::vector<int> App2::test_pages() const {
    std::vector<int> r(1, 0);
    if (hasTouch) r.push_back(1);
    if (hasLight) r.push_back(2);
    return r;
}

void App2::light_off() {
    if (lightSlot >= 0 && hooks.lightbar) hooks.lightbar(lightSlot, -1, 0, 0);
    lightSlot = -1;
    lightSent[0] = lightSent[1] = lightSent[2] = -1;
}

// The colour is only shown while the Luz page is open; leaving it gives the light bar back to the PS4.
void App2::light_update() {
    bool want = (tab == T_TEST && testPage == 2 && hasLight && slots[activeSlot].connected);
    if (!want) { if (lightSlot >= 0) light_off(); return; }
    if (lightSlot >= 0 && lightSlot != activeSlot) light_off();
    if (lightSlot == activeSlot && lightSent[0] == lightRGB[0] && lightSent[1] == lightRGB[1] && lightSent[2] == lightRGB[2]) return;
    if (hooks.lightbar) hooks.lightbar(activeSlot, lightRGB[0], lightRGB[1], lightRGB[2]);
    lightSlot = activeSlot;
    for (int k = 0; k < 3; k++) lightSent[k] = lightRGB[k];
}

void App2::touch_update(const PadSlotIn& p) {
    const int TL = 24;
    for (int k = 0; k < 2; k++) {
        if (tab != T_TEST || testPage != 1 || k >= p.touchN) { trailN[k] = 0; trailId[k] = -1; continue; }
        if (trailId[k] != p.tid[k]) { trailN[k] = 0; trailId[k] = p.tid[k]; }
        int x = p.tx[k], y = p.ty[k];
        if (trailN[k] > 0 && trailX[k][trailN[k] - 1] == x && trailY[k][trailN[k] - 1] == y) continue;
        if (trailN[k] == TL) {
            memmove(trailX[k], trailX[k] + 1, (TL - 1) * sizeof(int));
            memmove(trailY[k], trailY[k] + 1, (TL - 1) * sizeof(int));
            trailN[k]--;
        }
        trailX[k][trailN[k]] = x; trailY[k][trailN[k]] = y; trailN[k]++;
    }
}

void App2::draw_test_touch(Canvas& cv) {
    const bool S = !dyn;
    const PadSlotIn& pad = slots[activeSlot];
    const int TX = 96, TY = 214, TW = 1120, TH = TW * 942 / 1920;
    const int IX = 1260, IW = 1824 - IX;
    const Col fcol[2] = { pal.accent, pal.good };
    if (S) {
        cv.rrect(TX - 2, TY - 2, TW + 4, TH + 4, 38, pal.border);
        cv.rrect(TX, TY, TW, TH, 36, pal.surface);
        for (int i = 1; i < 8; i++) cv.fill_rect(TX + TW * i / 8, TY + 18, 1, TH - 36, pal.border, i == 4 ? 255 : 90);
        for (int i = 1; i < 4; i++) cv.fill_rect(TX + 18, TY + TH * i / 4, TW - 36, 1, pal.border, 90);
        cv.text(F.tiny, L("LADO IZQUIERDO", "LEFT SIDE"), TX + 28, TY + TH - 24, pal.muted);
        cv.text_right(F.tiny, L("LADO DERECHO", "RIGHT SIDE"), TX + TW - 28, TY + TH - 24, pal.muted);

        card(cv, IX, TY, IW, TH, L("Lectura en vivo", "Live reading"));
        const char* rows[4] = { L("Dedos", "Fingers"), L("Dedo 1", "Finger 1"), L("Dedo 2", "Finger 2"), L("Clic del touchpad", "Touchpad click") };
        for (int i = 0; i < 4; i++) {
            int ry = TY + 120 + i * 92;
            if (i == 1 || i == 2) cv.circle(IX + 40, ry - 8, 9, fcol[i - 1]);
            cv.text(F.body, rows[i], IX + (i == 1 || i == 2 ? 60 : 28), ry, pal.muted);
            if (i < 3) cv.fill_rect(IX + 28, ry + 40, IW - 56, 1, pal.border);
        }
        cv.text_wrap(F.small, L("Hasta dos dedos a la vez. El rastro muestra el recorrido de cada dedo.",
                                "Up to two fingers at once. The trail shows each finger's path."),
                     TX, TY + TH + 56, TW, 30, pal.muted);
        return;
    }
    bool click = (pad.buttons & B_TOUCHPAD) != 0;
    if (click) cv.rrect(TX, TY, TW, TH, 36, pal.accent, 46);
    for (int k = 0; k < 2; k++) {
        int n = trailN[k];
        for (int i = 1; i < n; i++) {
            float x0 = TX + trailX[k][i - 1] * (float)TW / 1920, y0 = TY + trailY[k][i - 1] * (float)TH / 942;
            float x1 = TX + trailX[k][i] * (float)TW / 1920, y1 = TY + trailY[k][i] * (float)TH / 942;
            cv.line(x0, y0, x1, y1, 3 + 9.0f * i / n, fcol[k], 40 + 180 * i / n);
        }
    }
    for (int k = 0; k < pad.touchN && k < 2; k++) {
        int px = std::min<int>(pad.tx[k], 1919), py = std::min<int>(pad.ty[k], 941);
        float cx = TX + px * (float)TW / 1920, cy = TY + py * (float)TH / 942;
        cv.circle(cx, cy, 52, fcol[k], 50);
        cv.circle(cx, cy, 30, fcol[k]);
        cv.text_center(F.bodyB, k == 0 ? "1" : "2", (int)cx, (int)cy + 9, pal.onAccent);
    }
    char b[48];
    snprintf(b, sizeof(b), "%d", (int)std::min<int>(pad.touchN, 2));
    cv.text_right(F.num, b, IX + IW - 28, TY + 124, pal.text);
    for (int k = 0; k < 2; k++) {
        if (k < pad.touchN) snprintf(b, sizeof(b), "x %d · y %d", (int)pad.tx[k], (int)pad.ty[k]);
        else snprintf(b, sizeof(b), "-");
        cv.text_right(F.bodyB, b, IX + IW - 28, TY + 120 + (k + 1) * 92, k < pad.touchN ? pal.text : pal.muted);
    }
    cv.text_right(F.bodyB, click ? L("Pulsado", "Pressed") : L("Suelto", "Released"), IX + IW - 28, TY + 120 + 3 * 92,
                  click ? pal.accent : pal.muted);
}

void App2::draw_test_light(Canvas& cv) {
    const bool S = !dyn;
    static const int PRESETS[8][3] = { { 255, 0, 0 }, { 255, 110, 0 }, { 255, 220, 0 }, { 0, 255, 0 },
                                       { 0, 255, 255 }, { 0, 112, 209 }, { 160, 0, 255 }, { 255, 255, 255 } };
    const char* chn[3] = { L("Rojo", "Red"), L("Verde", "Green"), L("Azul", "Blue") };
    const Col chc[3] = { col_hex(0xFF5A6A), col_hex(0x3DDC84), col_hex(0x4D9BFF) };
    const int CX = 96, CW = 1060, CH = 140, PX = 1196, PW = 1824 - PX, Y0 = 214;
    const int BX = CX + 40, BW = 820;
    Col cur = { (uint8_t)lightRGB[0], (uint8_t)lightRGB[1], (uint8_t)lightRGB[2] };
    if (S) {
        for (int i = 0; i < 3; i++) {
            int y = Y0 + i * 156;
            bool sel = lightIn && i == lightCh;
            cv.rrect(CX, y, CW, CH, 24, sel ? pal.accent : pal.border);
            float t = sel ? 3.0f : 1.5f;
            cv.rrect(CX + t, y + t, CW - 2 * t, CH - 2 * t, 24 - t, sel ? col_mix(pal.surface, pal.accent, 0.07f) : pal.surface);
            cv.text(F.h2, chn[i], CX + 40, y + 52, chc[i]);
        }
        card(cv, PX, Y0, PW, 3 * 156 - 16, NULL);
        cv.text(F.tiny, L("VISTA PREVIA", "PREVIEW"), PX + 40, Y0 + 44, pal.muted);
        cv.text(F.smallB, L("Colores rápidos", "Quick colours"), CX, Y0 + 3 * 156 + 34, pal.text);
        glyph(cv, G_SQUARE, NULL, CX + cv.text_width(F.smallB, L("Colores rápidos", "Quick colours")) + 14, Y0 + 3 * 156 + 27);
        for (int i = 0; i < 8; i++) {
            Col pc = { (uint8_t)PRESETS[i][0], (uint8_t)PRESETS[i][1], (uint8_t)PRESETS[i][2] };
            cv.circle(CX + 34 + i * 84, Y0 + 3 * 156 + 96, 26, pc);
        }
        std::string note = L("La luz vuelve a su color normal al salir de esta prueba.", "The light bar returns to its normal colour when you leave this test.");
        if (fam == PF_DUALSENSE && daemonPad)
            note += L(" En DualSense por Bluetooth el color se aproxima.", " On a Bluetooth DualSense the colour is approximated.");
        cv.text(F.small, note, CX, Y0 + 3 * 156 + 180, pal.muted);
        return;
    }
    for (int i = 0; i < 3; i++) {
        int y = Y0 + i * 156, by = y + 88;
        for (int x = 0; x < BW; x++) {
            int v = x * 255 / (BW - 1);
            Col c = cur;
            if (i == 0) c.r = (uint8_t)v; else if (i == 1) c.g = (uint8_t)v; else c.b = (uint8_t)v;
            cv.fill_rect(BX + x, by, 1, 18, c);
        }
        float kx = BX + lightRGB[i] * (BW - 1) / 255.0f;
        cv.circle(kx, by + 9, 17, pal.text);
        cv.circle(kx, by + 9, 12, chc[i]);
        char b[8]; snprintf(b, sizeof(b), "%d", lightRGB[i]);
        cv.text_right(F.num, b, CX + CW - 40, y + 98, lightIn && i == lightCh ? pal.accent : pal.text);
    }
    // preview: swatch with a soft glow, like the light bar
    int sx = PX + 40, sy = Y0 + 70, sw = PW - 80, sh = 200;
    cv.rrect(sx - 10, sy - 10, sw + 20, sh + 20, 30, cur, 60);
    cv.rrect(sx, sy, sw, sh, 22, cur);
    char hx[16]; snprintf(hx, sizeof(hx), "#%02X%02X%02X", lightRGB[0], lightRGB[1], lightRGB[2]);
    cv.text(F.h2, hx, PX + 40, sy + sh + 60, pal.text);
    char st[48]; snprintf(st, sizeof(st), L("Paso: %d", "Step: %d"), lightStep);
    cv.text(F.bodyB, st, PX + 40, sy + sh + 106, pal.text);
    cv.text(F.small, lightStep == 16 ? L("✕ cambia a ajuste fino", "✕ switches to fine steps") : L("✕ cambia a ajuste rápido", "✕ switches to fast steps"),
            PX + 40, sy + sh + 140, pal.muted);
    for (int i = 0; i < 8; i++)
        if (PRESETS[i][0] == lightRGB[0] && PRESETS[i][1] == lightRGB[1] && PRESETS[i][2] == lightRGB[2])
            cv.ring(CX + 34 + i * 84, Y0 + 3 * 156 + 96, 34, 4, pal.accent);
}

std::vector<int> App2::bot_rows() const {
    static const int ORDER[] = { 0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 8, 9, 13, 14, 15, 16 };
    std::vector<int> r(ORDER, ORDER + sizeof(ORDER) / sizeof(ORDER[0]));
    if (fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE) r.push_back(12);
    return r;
}

// Name of a source button as printed on the connected pad
std::string App2::src_label(int src) const {
    bool psn = (fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE || fam == PF_DS3);
    bool nin = (fam == PF_SWITCHPRO);
    if (src <= 3) {
        if (psn) { static const char* sy[4] = { "✕", "○", "□", "△" }; return sy[src]; }
        return face_label(fam, src) ? face_label(fam, src) : "?";
    }
    switch (src) {
        case 4: return psn ? "L1" : (nin ? "L" : "LB");
        case 5: return psn ? "R1" : (nin ? "R" : "RB");
        case 6: return psn ? "L2" : (nin ? "ZL" : "LT");
        case 7: return psn ? "R2" : (nin ? "ZR" : "RT");
        case 8: return psn ? "L3" : "LS";
        case 9: return psn ? "R3" : "RS";
        case 10: return psn ? (fam == PF_DUALSENSE ? "Create" : "Share") : (nin ? "−" : "View");
        case 11: return psn ? "Options" : (nin ? "+" : "Menu");
        case 12: return "Touchpad";
        case 13: return "↑";
        case 14: return "↓";
        case 15: return "←";
        default: return "→";
    }
}

// PS4 function a button produces
std::string App2::dst_label(int d) const {
    static const char* es[RM_DST_COUNT] = { "✕ Cruz", "○ Círculo", "□ Cuadrado", "△ Triángulo", "L1", "R1", "L2", "R2", "L3", "R3",
        "Share", "Options", "Clic touchpad", "↑ Arriba", "↓ Abajo", "← Izquierda", "→ Derecha", "Botón PS", "Desactivado" };
    static const char* en[RM_DST_COUNT] = { "✕ Cross", "○ Circle", "□ Square", "△ Triangle", "L1", "R1", "L2", "R2", "L3", "R3",
        "Share", "Options", "Touchpad click", "↑ Up", "↓ Down", "← Left", "→ Right", "PS button", "Disabled" };
    if (d < 0 || d >= RM_DST_COUNT) return "";
    return L(es[d], en[d]);
}

void App2::map_sync() {
    if (map_mode() != 1) { profLoaded = false; return; }
    if (profLoaded && profVid == status.vid && profPid == status.pid) return;
    profVid = status.vid; profPid = status.pid; profLoaded = true;
    sceKernelMkdir("/data/onefamily/profiles", 0777);
    activeProf = prefs.get_profile(status.vid, status.pid);
    profSel = activeProf;
    for (int i = 1; i <= 6; i++) {
        RemapIni t;
        profChanges[i] = t.load_path(RemapIni::profile_path(status.vid, status.pid, i).c_str()) ? t.rule_count() : -1;
    }
    std::string path = RemapIni::profile_path(status.vid, status.pid, activeProf);
    if (!remap.load_path(path.c_str())) {
        remap.load(status.vid, status.pid); // first run: start from the live file
        profChanges[activeProf] = remap.rule_count();
    }
    remap.vid = status.vid; remap.pid = status.pid;
    remapVid = status.vid; remapPid = status.pid; remapLoaded = true;
}

void App2::map_apply() {
    AppConfig& c = cfgMgr.getConfig();
    remap.vid = status.vid; remap.pid = status.pid;
    remap.comboMod = c.combo_modifier_index;
    remap.backBtn = c.back_button_index;
    remap.save();
    sceKernelMkdir("/data/onefamily/profiles", 0777);
    remap.save_path(RemapIni::profile_path(status.vid, status.pid, activeProf).c_str());
    profChanges[activeProf] = remap.rule_count();
    if (hooks.daemon_reload) hooks.daemon_reload();
}

// Card for a Mapeo section: highlighted when selected, tinted while editing
void App2::section_frame(Canvas& cv, int x, int y, int w, int h, int sec) {
    bool sel = (mapSec == sec), in = sel && mapIn;
    cv.rrect(x, y, w, h, 24, sel ? pal.accent : pal.border);
    float t = sel ? 3.0f : 1.5f;
    cv.rrect(x + t, y + t, w - 2 * t, h - 2 * t, 24 - t, in ? col_mix(pal.surface, pal.accent, 0.07f) : pal.surface);
}

void App2::draw_map(Canvas& cv) {
    if (dyn) return;
    map_sync();
    AppConfig& c = cfgMgr.getConfig();
    int mode = map_mode();
    bool psn = (fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE || fam == PF_DS3);
    bool hasTouch = (fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE);

    // --- profiles strip
    int x = 48, y = 124, w = 1824, h = 128;
    section_frame(cv, x, y, w, h, 0);
    cv.text(F.h2, L("Perfiles", "Profiles"), x + 28, y + 54, mapSec == 0 ? pal.accent : pal.text);
    cv.text(F.small, mode == 1 ? L("Guarda tus botones para cada juego", "Save your buttons for each game")
                               : L("Disponibles con mandos por USB o receptor", "Available for USB / dongle pads"), x + 28, y + 86, pal.muted);
    for (int i = 1; i <= 6; i++) {
        int cw = 206, cx = 540 + (i - 1) * (cw + 14), cy = y + 26;
        bool act = (mode == 1 && i == activeProf);
        bool cur = (mapIn && mapSec == 0 && i == profSel);
        cv.rrect(cx, cy, cw, 76, 18, act ? pal.accent : pal.surface2);
        if (cur) cv.rrect_outline(cx - 5, cy - 5, cw + 10, 86, 22, 3, pal.text);
        char nm[32]; snprintf(nm, sizeof(nm), L("Perfil %d", "Profile %d"), i);
        cv.text(F.bodyB, nm, cx + 20, cy + 34, act ? pal.onAccent : pal.text);
        char sub[48];
        if (mode != 1) snprintf(sub, sizeof(sub), "-");
        else if (profChanges[i] < 0) snprintf(sub, sizeof(sub), "%s", L("Vacío", "Empty"));
        else if (profChanges[i] == 0) snprintf(sub, sizeof(sub), "%s", L("Sin cambios", "No changes"));
        else snprintf(sub, sizeof(sub), profChanges[i] == 1 ? L("%d cambio", "%d change") : L("%d cambios", "%d changes"), profChanges[i]);
        cv.text(F.tiny, sub, cx + 20, cy + 60, act ? pal.onAccent : pal.muted);
        if (act) { cv.circle(cx + cw - 24, cy + 24, 9, pal.onAccent); }
    }

    // --- three columns
    int top = 276, colH = 984 - top, gap = 24, cwid = (1824 - 2 * gap) / 3;
    int bx = 48, tx = bx + cwid + gap, ex = tx + cwid + gap;

    // Botones
    section_frame(cv, bx, top, cwid, colH, 1);
    cv.text(F.h2, L("Botones", "Buttons"), bx + 28, top + 50, mapSec == 1 ? pal.accent : pal.text);
    cv.text(F.small, L("Botón del mando → función en la PS4", "Pad button → PS4 function"), bx + 28, top + 80, pal.muted);
    if (mode == 1) {
        std::vector<int> rows = bot_rows();
        int rh = (colH - 112) / (int)rows.size();
        if (rh > 40) rh = 40;
        for (size_t i = 0; i < rows.size(); i++) {
            int src = rows[i];
            int ry = top + 100 + (int)i * rh;
            bool sel = mapIn && mapSec == 1 && (int)i == botRow;
            int d = remap.dst[src];
            if (sel) cv.rrect(bx + 14, ry, cwid - 28, rh - 2, 12, pal.surface2);
            cv.text(F.bodyB, src_label(src), bx + 34, ry + rh / 2 + 7, pal.text);
            cv.text(F.small, "→", bx + 140, ry + rh / 2 + 6, pal.muted);
            std::string to = dst_label(d < 0 ? src : d);
            if (sel) value_pill(cv, bx + cwid - 22, ry + rh / 2 - 1, to, true);
            else cv.text_right(d >= 0 ? F.bodyB : F.body, to, bx + cwid - 34, ry + rh / 2 + 7, d >= 0 ? pal.accent : pal.muted);
            if (d >= 0 && !sel) cv.circle(bx + 22, ry + rh / 2 - 1, 4, pal.accent);
        }
    } else if (mode == 2) {
        int rh = 44;
        for (int i = 0; i < ACT_COUNT; i++) {
            int ry = top + 100 + i * rh;
            bool sel = mapIn && mapSec == 1 && i == botRow;
            if (sel) cv.rrect(bx + 14, ry, cwid - 28, rh - 2, 12, pal.surface2);
            cv.text(F.body, tr(HidProfile::ACTIONS[i].display_name), bx + 34, ry + 29, pal.text);
            int b = hidProfile.get_assigned_button(i);
            char t[32];
            if (b <= 0) snprintf(t, sizeof(t), "%s", L("Ninguno", "None"));
            else snprintf(t, sizeof(t), L("Botón %d", "Button %d"), b);
            if (sel) value_pill(cv, bx + cwid - 22, ry + 20, t, true);
            else cv.text_right(F.body, t, bx + cwid - 34, ry + 29, pal.muted);
        }
    } else {
        cv.text_wrap(F.body, L("El remapeo se aplica a los mandos que maneja OneFamily (USB o receptor 2.4G). "
                               "Los mandos Sony originales los maneja la consola directamente.",
                               "Remapping applies to pads handled by OneFamily (USB or 2.4G dongle). "
                               "Genuine Sony pads are handled by the console itself."), bx + 28, top + 140, cwid - 56, 34, pal.muted);
    }

    // Touchpad
    section_frame(cv, tx, top, cwid, colH, 2);
    cv.text(F.h2, "Touchpad", tx + 28, top + 50, mapSec == 2 ? pal.accent : pal.text);
    cv.text(F.small, L("Elige qué combinación hace cada acción", "Choose the combo for each action"), tx + 28, top + 80, pal.muted);
    const char* rn[2] = { L("Botón modificador", "Modifier button"), psn ? L("Botón Share", "Share button") : L("Botón View", "View button") };
    std::string modName = c.combo_modifier_index == 1 ? (psn ? "L3" : "LS") : (psn ? "Share" : "View");
    std::string rv[2] = { c.combo_modifier_index == 2 ? std::string(L("Desactivado", "Disabled")) : modName,
                          c.back_button_index == 1 ? std::string(L("Clic touchpad", "Touchpad click")) : std::string(psn ? "Share" : "Share (View)") };
    for (int i = 0; i < 2; i++) {
        int ry = top + 104 + i * 62;
        bool sel = mapIn && mapSec == 2 && i == tpRow;
        cv.rrect(tx + 14, ry, cwid - 28, 54, 14, sel ? pal.surface2 : pal.surface);
        cv.text(F.small, rn[i], tx + 30, ry + 34, sel ? pal.text : pal.muted);
        value_pill(cv, tx + cwid - 26, ry + 27, rv[i], sel);
    }
    struct Cmb { const char* es; const char* en; const char* k; } cmb[3] = {
        { "Clic en el centro", "Centre click", " + ↑" },
        { "Clic izquierdo / derecho", "Left / right click", " + ← / →" },
        { "Deslizar", "Swipe", " + stick derecho" } };
    int ly = top + 250;
    for (int i = 0; i < 3; i++) {
        int by2 = ly + i * 82;
        cv.rrect(tx + 28, by2, cwid - 56, 72, 14, pal.surface2);
        cv.text(F.tiny, L(cmb[i].es, cmb[i].en), tx + 48, by2 + 28, pal.muted);
        std::string combo = c.combo_modifier_index == 2 ? std::string(L("Desactivado", "Disabled"))
                                                        : modName + (i == 2 && lang_get() == LANG_EN ? std::string(" + right stick") : std::string(cmb[i].k));
        cv.text(F.bodyB, combo, tx + 48, by2 + 56, pal.text);
    }
    if (!hasTouch) {
        int ny = ly + 3 * 82 + 10;
        cv.rrect_outline(tx + 28, ny, cwid - 56, 120, 14, 2, pal.accent);
        cv.text_wrap(F.small, L("Tu mando no tiene touchpad. Con estas combinaciones puedes hacer clic y deslizar como en un DualShock 4.",
                                "Your pad has no touchpad. Use these combos to click and swipe like on a DualShock 4."),
                     tx + 48, ny + 36, cwid - 96, 28, pal.text);
    }

    // Botones extra
    section_frame(cv, ex, top, cwid, colH, 3);
    cv.text(F.h2, L("Botones extra", "Extra buttons"), ex + 28, top + 50, mapSec == 3 ? pal.accent : pal.text);
    int cwB = 0;
    std::string badge = L("Solo Nova Lite 2", "Nova Lite 2 only");
    int bw2 = cv.text_width(F.smallB, badge) + 32;
    chip(cv, ex + cwid - 28 - bw2, top + 22, badge, pal.surface2, pal.text, &cwB);
    PadVisual pv;
    pv.highlight = B_L4 | B_R4;
    draw_pad(cv, PF_NOVA, ex + cwid / 2, top + 200, 330, pv, pal.accent, &F.art, 0);
    const char* steps_es[3] = { "Mantén M y pulsa L4 (o R4) hasta que la luz parpadee en blanco.",
                                "Pulsa el botón que quieres copiar, por ejemplo A.",
                                "Pulsa L4 (o R4) otra vez para guardar." };
    const char* steps_en[3] = { "Hold M and press L4 (or R4) until the light flashes white.",
                                "Press the button to copy, for example A.",
                                "Press L4 (or R4) again to save." };
    int sy = top + 380;
    cv.text(F.smallB, L("PROGRAMARLOS EN EL MANDO", "PROGRAM THEM ON THE PAD"), ex + 28, sy, pal.accent);
    sy += 40;
    for (int i = 0; i < 3; i++) {
        cv.circle(ex + 44, sy - 6, 14, pal.accent);
        char nb[4]; snprintf(nb, sizeof(nb), "%d", i + 1);
        cv.text_center(F.tiny, nb, ex + 44, sy, pal.onAccent);
        int lines = cv.text_wrap(F.small, L(steps_es[i], steps_en[i]), ex + 70, sy, cwid - 100, 26, pal.text);
        sy += 26 * lines + 16;
    }
    cv.text_wrap(F.tiny, fam == PF_NOVA
                     ? L("Para borrar: mantén M + L4 y pulsa L4 otra vez. Funcionan en cualquier consola.",
                         "To clear: hold M + L4 and press L4 again. They work on any console.")
                     : L("Tu mando actual no tiene botones traseros.", "Your current pad has no back buttons."),
                 ex + 28, sy + 8, cwid - 56, 22, pal.muted);
}

void App2::draw_settings(Canvas& cv) {
    if (dyn) return;
    AppConfig& c = cfgMgr.getConfig();
    int x = 48, y = 124, w = 1100, h = 860;
    card(cv, x, y, w, h, L("Ajustes", "Settings"));
    int n = settings_rows();
    struct Row { const char* group; const char* name; std::string val; bool action; };
    std::vector<Row> rows;
    std::string autoLang = std::string(L("Automático", "Automatic")) + " (" + (lang_get() == LANG_ES ? "Español" : "English") + ")";
    std::string langV = prefs.lang == 0 ? autoLang : (prefs.lang == 1 ? "Español" : "English");
    std::string themeV = prefs.theme == 0 ? std::string(L("Según el mando", "Match the pad")) : palette_name((PaletteId)(prefs.theme - 1));
    rows.push_back(Row{ L("APARIENCIA", "APPEARANCE"), L("Idioma", "Language"), langV, false });
    rows.push_back(Row{ NULL, L("Colores", "Colours"), themeV, false });
    rows.push_back(Row{ NULL, L("Modo", "Mode"), prefs.dark ? L("Oscuro", "Dark") : L("Claro", "Light"), false });
    rows.push_back(Row{ L("MANDOS", "PADS"), L("Intercambiar gatillos y bumpers", "Swap triggers and bumpers"), tr(ConfigManager::SWAP_OPTIONS[c.swap_index]), false });
    rows.push_back(Row{ NULL, L("Botones de Nintendo", "Nintendo buttons"), tr(ConfigManager::SWITCH_OPTIONS[c.switch_index]), false });
    rows.push_back(Row{ NULL, L("Notificaciones", "Notifications"), tr(ConfigManager::NOTIFICATIONS_OPTIONS[c.notifications_index]), false });
    rows.push_back(Row{ NULL, L("Varios mandos USB a la vez", "Several USB pads at once"), c.multi_usb ? L("Activado", "On") : L("Desactivado", "Off"), false });
    rows.push_back(Row{ NULL, L("Reinstalar OneFamily", "Reinstall OneFamily"), L("Pulsa ✕", "Press ✕"), true });
    if (hasDualSense) {
        char vol[24]; snprintf(vol, sizeof(vol), "%d%%", c.ds_speaker_volume);
        rows.push_back(Row{ "DUALSENSE", L("Barra de luz", "Light bar"), tr(ConfigManager::DS_LIGHTBAR_OPTIONS[c.ds_lightbar_mode]), false });
        rows.push_back(Row{ NULL, L("Color", "Colour"), tr(ConfigManager::DS_COLOR_OPTIONS[c.ds_lightbar_color]), false });
        rows.push_back(Row{ NULL, L("Brillo", "Brightness"), tr(ConfigManager::DS_BRIGHTNESS_OPTIONS[c.ds_brightness]), false });
        rows.push_back(Row{ NULL, L("Gatillos adaptativos", "Adaptive triggers"), tr(ConfigManager::DS_TRIGGER_OPTIONS[c.ds_trigger_mode]), false });
        rows.push_back(Row{ NULL, L("Aplicar a", "Apply to"), tr(ConfigManager::DS_TRIGGER_TARGET_OPTIONS[c.ds_trigger_target]), false });
        rows.push_back(Row{ NULL, L("LED de jugador", "Player LEDs"), tr(ConfigManager::DS_PLAYER_LEDS_OPTIONS[c.ds_player_leds]), false });
        rows.push_back(Row{ NULL, L("Volumen del altavoz", "Speaker volume"), vol, false });
        rows.push_back(Row{ NULL, L("Botón de silencio", "Mute button"), tr(ConfigManager::DS_MUTE_OPTIONS[c.ds_mute_action]), false });
        rows.push_back(Row{ NULL, L("Modo Bluetooth", "Bluetooth mode"), tr(ConfigManager::DS_BT_MODE_OPTIONS[c.ds_bt_mode]), false });
    }
    (void)n;
    // layout with group headers, scrolled so the selection stays visible
    std::vector<int> ys;
    int cy = 0;
    for (size_t i = 0; i < rows.size(); i++) {
        if (rows[i].group) cy += (i ? 22 : 0) + 40;
        ys.push_back(cy);
        cy += 62;
    }
    int top = y + 84, avail = h - 110;
    int scroll = 0;
    if (ys[setSel] + 62 > avail) scroll = ys[setSel] + 62 - avail;
    for (size_t i = 0; i < rows.size(); i++) {
        int ry = top + ys[i] - scroll;
        if (rows[i].group && ry - 40 >= top - 4) cv.text(F.tiny, rows[i].group, x + 30, ry - 12, pal.accent);
        if (ry < top || ry + 56 > y + h - 10) continue;
        bool sel = (int)i == setSel;
        if (sel) cv.rrect(x + 14, ry, w - 28, 56, 16, pal.surface2);
        cv.text(F.body, rows[i].name, x + 30, ry + 36, sel ? pal.text : pal.muted);
        if (rows[i].action) {
            int gx = x + w - 30 - 34 - cv.text_width(F.small, sel ? L("Reinstalar", "Reinstall") : "") - (sel ? 10 : 0);
            if (sel) {
                glyph(cv, G_CROSS, NULL, gx, ry + 28, false);
                cv.text(F.small, L("Reinstalar", "Reinstall"), gx + 44, ry + 35, pal.text);
            } else cv.text_right(F.small, L("Repara el arranque automático", "Repairs auto-start"), x + w - 44, ry + 35, pal.muted);
        } else if (sel) value_pill(cv, x + w - 28, ry + 28, rows[i].val, true);
        else cv.text_right(F.bodyB, rows[i].val, x + w - 44, ry + 36, pal.text);
    }

    // credits
    int cx = 1172, cw = 700;
    card(cv, cx, y, cw, 560, L("Créditos", "Credits"));
    int ty = y + 100;
    cv.text(F.smallB, L("CREADOR ORIGINAL", "ORIGINAL AUTHOR"), cx + 28, ty, pal.accent);
    cv.text(F.title, "ChiricoG", cx + 28, ty + 48, pal.text);
    cv.text(F.bodyB, "github.com/ChiricoG/OneFamily", cx + 28, ty + 86, pal.accent);
    int l = cv.text_wrap(F.small, L("OneFamily es obra de ChiricoG: el controlador que hace funcionar los mandos en la PS4, "
                                    "la detección de cada modelo y la app original. Todo el mérito es suyo.",
                                    "OneFamily is the work of ChiricoG: the driver that makes the pads work on PS4, "
                                    "per-model detection and the original app. All credit goes to them."),
                        cx + 28, ty + 126, cw - 56, 28, pal.text);
    cv.text(F.tiny, "Copyright (c) ChiricoG · Licencia MIT / MIT License", cx + 28, ty + 136 + l * 28, pal.muted);
    int my = ty + 196 + l * 28;
    cv.fill_rect(cx + 28, my - 30, cw - 56, 1, pal.border);
    cv.text(F.smallB, L("MODIFICACIÓN", "MODIFICATION"), cx + 28, my, pal.accent);
    cv.text(F.title, "MadBillete", cx + 28, my + 48, pal.text);
    cv.text_wrap(F.small, L("OneFamily ES es una versión modificada por MadBillete: nueva interfaz, idioma español, colores según el mando, "
                            "prueba de botones y mapeo con touchpad y L4/R4.",
                            "OneFamily ES is modified by MadBillete: new interface, Spanish language, colours per pad, "
                            "button test and mapping with touchpad and L4/R4."),
                 cx + 28, my + 88, cw - 56, 28, pal.text);

    int iy = y + 584;
    card(cv, cx, iy, cw, h - 584, L("Acerca de", "About"));
    struct KV { const char* k; std::string v; } kv[3] = {
        { L("Versión", "Version"), std::string(APP_VERSION) + " (OneFamily " + BASE_VERSION + ")" },
        { L("Controlador", "Driver"), daemonPad ? std::string(L("Activo · ", "Running · ")) + status.type : std::string(L("Activo, sin mando USB", "Running, no USB pad")) },
        { L("Fuentes", "Fonts"), "Inter, Space Grotesk (SIL OFL 1.1)" } };
    for (int i = 0; i < 3; i++) {
        cv.text(F.small, kv[i].k, cx + 28, iy + 100 + i * 46, pal.muted);
        cv.text_right(F.smallB, kv[i].v, cx + cw - 28, iy + 100 + i * 46, pal.text);
    }
}

// ---------------------------------------------------------------------------
static inline void fnv(uint64_t& h, const void* p, size_t n) {
    const unsigned char* b = (const unsigned char*)p;
    for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ULL; }
}
static inline void fnvi(uint64_t& h, int v) { fnv(h, &v, sizeof(v)); }
static inline void fnvs(uint64_t& h, const std::string& s) { fnv(h, s.data(), s.size()); fnvi(h, (int)s.size()); }

uint64_t App2::visual_key() const {
    uint64_t h = static_key();
    int v[] = { tab, homeSel, usbSel, (int)status.usb.size(), panelSel, mapSel, setSel, prefs.lang, prefs.theme, prefs.dark, (int)fam, daemonPad, nativePad,
                hasDualSense, hasHid, (int)status.vid, (int)status.pid, status.player_slot, activeSlot, (int)debugHeld,
                testMode, (int)tested, optionsHold / 6, rumblePhase, rumbleFrames > 0 ? frame / 3 : -1,
                calibActive, calibFrame / 6, calibDone, calibSuggest, (int)lang_get(),
                toastFrames > 0, toastFrames > 0 && toastFrames <= 21 ? toastFrames / 3 : -1,
                tab == T_MAP ? frame / 4 : -1, remap.dirty, (int)remapVid, (int)remapPid,
                lightRGB[0], lightRGB[1], lightRGB[2], lightCh, lightStep };
    fnv(h, v, sizeof(v));
    if (tab == T_TEST && testPage == 1) {
        const PadSlotIn& tp = slots[activeSlot];
        int t[] = { tp.touchN, tp.tx[0] / 4, tp.ty[0] / 4, tp.tx[1] / 4, tp.ty[1] / 4, tp.tid[0], tp.tid[1], trailN[0], trailN[1] };
        fnv(h, t, sizeof(t));
    }
    fnvs(h, status.type); fnvs(h, status.user_name); fnvs(h, status.name);
    if (toastFrames > 0) fnvs(h, toast);
    for (int i = 0; i < 4; i++) {
        const PadSlotIn& p = slots[i];
        int q[] = { p.connected, (int)p.buttons, p.lx / 3, p.ly / 3, p.rx / 3, p.ry / 3, p.l2 / 3, p.r2 / 3 };
        fnv(h, q, sizeof(q));
    }
    AppConfig& c = const_cast<ConfigManager&>(cfgMgr).getConfig();
    fnv(h, &c, sizeof(c));
    fnv(h, remap.dst, sizeof(remap.dst));
    for (int i = 0; i < ACT_COUNT; i++) fnvi(h, hidProfile.get_assigned_button(i));
    for (std::map<std::string, int>::const_iterator it = prefs.overrides.begin(); it != prefs.overrides.end(); ++it) { fnvs(h, it->first); fnvi(h, it->second); }
    return h;
}

uint32_t App2::map_highlight() const {
    const AppConfig& c = const_cast<ConfigManager&>(cfgMgr).getConfig();
    int mode = map_mode(), nr = map_rows() - 2;
    if (mapSel < nr) {
        if (mode == 1) return RemapIni::source_bit(mapSel) | (mapSel == 10 ? B_SHARE : 0);
        if (mode == 2) return HidProfile::ACTIONS[mapSel].ds4_bit;
        return 0;
    }
    if (mapSel == nr) return c.combo_modifier_index == 1 ? B_L3 : (c.combo_modifier_index == 0 ? B_SHARE : 0);
    return B_SHARE;
}

uint64_t App2::static_key() const {
    uint64_t h = 1469598103934665603ULL;
    int v[] = { tab, homeSel, usbSel, (int)status.usb.size(), panelSel, mapSel, setSel, prefs.lang, prefs.theme, prefs.dark, (int)fam, daemonPad, nativePad,
                hasDualSense, hasHid, (int)status.vid, (int)status.pid, status.player_slot, activeSlot,
                testMode, (int)tested, calibDone, (int)lang_get(), remap.dirty, (int)remapVid, (int)remapPid,
                slots[0].connected, slots[1].connected, slots[2].connected, slots[3].connected, motionLive[0], motionLive[1], motionLive[2], motionLive[3],
                mapSec, mapIn, botRow, tpRow, profSel, activeProf, testPage, lightIn, hasTouch, hasLight };
    fnv(h, v, sizeof(v));
    fnv(h, profChanges, sizeof(profChanges));
    fnv(h, slots[activeSlot].user, sizeof(slots[activeSlot].user));
    fnvs(h, status.type); fnvs(h, status.user_name); fnvs(h, status.name);
    AppConfig& c = const_cast<ConfigManager&>(cfgMgr).getConfig();
    fnv(h, &c, sizeof(c));
    fnv(h, remap.dst, sizeof(remap.dst));
    for (int i = 0; i < ACT_COUNT; i++) fnvi(h, hidProfile.get_assigned_button(i));
    for (std::map<std::string, int>::const_iterator it = prefs.overrides.begin(); it != prefs.overrides.end(); ++it) { fnvs(h, it->first); fnvi(h, it->second); }
    return h;
}
