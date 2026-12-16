#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/SystemService.h>

#include "common/graphics.h"
#include "common/log.h"
#include "config_manager.h"
#include "installer.h"
#include "ui.h"
#include "lang.h"
#include "hid_profile.h"
#include "pkg_updater.h"
#include "v2/app2.h"

static void notify_daemon_reload() {
    int rfd1 = sceKernelOpen("/data/onefamily/onefamily.reload", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (rfd1 >= 0) {
        sceKernelWrite(rfd1, "1\n", 2);
        sceKernelClose(rfd1);
    }
    int rfd2 = sceKernelOpen("/user/data/onefamily/onefamily.reload", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (rfd2 >= 0) {
        sceKernelWrite(rfd2, "1\n", 2);
        sceKernelClose(rfd2);
    }
}

static void send_vibe_to_daemon(uint8_t lgMotor, uint8_t smMotor) {
    static uint8_t s_last_sent_lg = 0;
    static uint8_t s_last_sent_sm = 0;
    static bool s_has_sent = false;

    if (s_has_sent && lgMotor == s_last_sent_lg && smMotor == s_last_sent_sm) {
        return; // State unchanged, avoid spamming filesystem I/O on 60fps render loop
    }
    s_last_sent_lg = lgMotor;
    s_last_sent_sm = smMotor;
    s_has_sent = true;

    if (lgMotor == 0 && smMotor == 0) {
        sceKernelUnlink("/data/onefamily/onefamily.vibe");
        sceKernelUnlink("/user/data/onefamily/onefamily.vibe");
        sceKernelUnlink("/data/GoldHEN/onefamily.vibe");
        s_has_sent = false;
    } else {
        mkdir("/data", 0777);
        mkdir("/data/onefamily", 0777);
        mkdir("/user", 0777);
        mkdir("/user/data", 0777);
        mkdir("/user/data/onefamily", 0777);
        int fd = sceKernelOpen("/data/onefamily/onefamily.vibe", O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd < 0) {
            fd = sceKernelOpen("/user/data/onefamily/onefamily.vibe", O_WRONLY | O_CREAT | O_TRUNC, 0666);
        }
        if (fd >= 0) {
            uint8_t data[2] = { lgMotor, smMotor };
            sceKernelWrite(fd, data, sizeof(data));
            sceKernelClose(fd);
        }
    }
}

static void refresh_pad_handles(int padHandles[4], int initialUserId) {
    OrbisUserServiceLoginUserIdList userList;
    memset(&userList, 0, sizeof(userList));
    bool hasUserList = (sceUserServiceGetLoginUserIdList(&userList) == 0);

    for (int i = 0; i < 4; i++) {
        // If handle is already valid and active, verify if it is alive
        if (padHandles[i] >= 0) {
            OrbisPadData testData;
            memset(&testData, 0, sizeof(testData));
            if (scePadReadState(padHandles[i], &testData) == 0 && testData.connected) {
                continue;
            }
            scePadClose(padHandles[i]);
            padHandles[i] = -1;
        }

        // Open controller for user slot i if that user is logged in
        if (hasUserList && userList.userId[i] != ORBIS_USER_SERVICE_USER_ID_INVALID) {
            padHandles[i] = scePadOpen(userList.userId[i], 0, 0, NULL);
        } else if (!hasUserList && i == 0 && initialUserId >= 0) {
            // Fallback strictly for Player 1 only if user listing failed
            padHandles[0] = scePadOpen(initialUserId, 0, 0, NULL);
        }
    }
}

static int* s_padHandles = NULL;

static void hook_vibrate(int slot, int lg, int sm) {
    OrbisPadVibeParam vibe;
    vibe.lgMotor = (uint8_t)lg;
    vibe.smMotor = (uint8_t)sm;
    if (s_padHandles) {
        for (int i = 0; i < 4; i++) {
            if (s_padHandles[i] < 0) continue;
            if (slot < 0 || slot == i || (lg == 0 && sm == 0)) scePadSetVibration(s_padHandles[i], &vibe);
        }
    }
    send_vibe_to_daemon((uint8_t)lg, (uint8_t)sm);
}

static void hook_lightbar(int slot, int r, int g, int b) {
    if (!s_padHandles || slot < 0 || slot > 3 || s_padHandles[slot] < 0) return;
    if (r < 0) { scePadResetLightBar(s_padHandles[slot]); return; }
    OrbisPadColor c;
    memset(&c, 0, sizeof(c));
    c.r = (uint8_t)r; c.g = (uint8_t)g; c.b = (uint8_t)b;
    scePadSetLightBar(s_padHandles[slot], &c);
}

static bool hook_reinstall() {
    InstallResult r = Installer::runInstallation();
    return r.isSuccess();
}

int main() {
    lang_init();
    { AppPrefs startPrefs; startPrefs.load(); startPrefs.apply_language(); }
    setvbuf(stdout, NULL, _IONBF, 0);

    // Initialize 2D Graphics (1920x1080 @ 60 Hz)
    Scene2D* scene = new Scene2D(1920, 1080, 4);
    if (!scene->Init(0xC000000, 2)) {
        return -1;
    }

    // Initialize Config Manager
    // NOTE: If /data/onefamily/onefamily.ini does not exist,
    // configMgr.load() automatically creates it with all default settings!
    ConfigManager configMgr;
    configMgr.load();

    // Initialize UI
    UI* ui = new UI();
    if (!ui->init(scene)) {
        return -1;
    }

    // Initialize Controller via OpenOrbis scePad
    scePadInit();
    int userId = -1;
    OrbisUserServiceInitializeParams uParam;
    uParam.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&uParam);
    sceUserServiceGetInitialUser(&userId);

    // Standard handles for up to 4 player controller slots
    int padHandles[4];
    for (int i = 0; i < 4; i++) padHandles[i] = -1;
    refresh_pad_handles(padHandles, userId);

    // Check if First-Launch Setup Wizard or Payload Update is required
    bool isInstalled = Installer::isInstalled();
    bool isUpToDate = Installer::isPayloadUpToDate();

    if (!isInstalled || !isUpToDate) {
        bool isUpdate = isInstalled && !isUpToDate;
        InstallResult res = Installer::runInstallation(isUpdate);

        int wizardFrames = 0;
        uint32_t wizardPrevButtons = 0;

        for (;;) {
            uint32_t anyWizardButtons = 0;
            for (int i = 0; i < 4; i++) {
                if (padHandles[i] >= 0) {
                    OrbisPadData samples[16];
                    memset(samples, 0, sizeof(samples));
                    int n = scePadRead(padHandles[i], samples, 16);
                    if (n > 0) {
                        for (int s = 0; s < n; s++) {
                            if (samples[s].connected) anyWizardButtons |= samples[s].buttons;
                        }
                    } else {
                        OrbisPadData d;
                        memset(&d, 0, sizeof(d));
                        if (scePadReadState(padHandles[i], &d) == 0 && d.connected) {
                            anyWizardButtons |= d.buttons;
                        }
                    }
                }
            }

            uint32_t curButtons = anyWizardButtons;
            uint32_t justPressed = curButtons & ~wizardPrevButtons;
            wizardPrevButtons = curButtons;

            // Exit on CROSS, CIRCLE, or OPTIONS
            if (justPressed & (ORBIS_PAD_BUTTON_CROSS | ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_OPTIONS)) {
                break;
            }

            ui->render_wizard(scene, res, wizardFrames);

            scene->SubmitFlip(wizardFrames);
            scene->FrameWait(wizardFrames);
            scene->FrameBufferSwap();
            wizardFrames++;
        }

        for (int i = 0; i < 4; i++) {
            if (padHandles[i] >= 0) {
                scePadClose(padHandles[i]);
            }
        }
        sceSystemServiceLoadExec("exit", NULL);
        exit(0);
        return 0;
    }

    // ---------------------------------------------------------------------
    // OneFamily ES - v2 interface
    // ---------------------------------------------------------------------
    FontSet fonts;
    memset(&fonts, 0, sizeof(fonts));
    struct FontReq { FT_Face* f; const char* file; int px; } reqs[] = {
        { &fonts.logo, "SpaceGrotesk-Bold.ttf", 34 }, { &fonts.title, "SpaceGrotesk-Bold.ttf", 40 },
        { &fonts.h2, "Inter-SemiBold.ttf", 26 }, { &fonts.body, "Inter-Regular.ttf", 22 },
        { &fonts.bodyB, "Inter-SemiBold.ttf", 22 }, { &fonts.small, "Inter-Regular.ttf", 19 },
        { &fonts.smallB, "Inter-SemiBold.ttf", 19 }, { &fonts.tiny, "Inter-SemiBold.ttf", 16 },
        { &fonts.num, "SpaceGrotesk-Bold.ttf", 30 },
        { &fonts.art.sizes[0], "Inter-Bold.ttf", 11 }, { &fonts.art.sizes[1], "Inter-Bold.ttf", 15 },
        { &fonts.art.sizes[2], "Inter-Bold.ttf", 20 }, { &fonts.art.sizes[3], "Inter-Bold.ttf", 26 },
        { &fonts.art.sizes[4], "Inter-Bold.ttf", 34 },
    };
    for (size_t i = 0; i < sizeof(reqs) / sizeof(reqs[0]); i++) {
        char path[128];
        snprintf(path, sizeof(path), "/app0/assets/fonts/%s", reqs[i].file);
        if (!scene->InitFont(reqs[i].f, path, reqs[i].px)) {
            // fall back to the original font so the app still starts
            scene->InitFont(reqs[i].f, "/app0/assets/fonts/font.ttf", reqs[i].px);
        }
    }
    int artPx[5] = { 11, 15, 20, 26, 34 };
    for (int i = 0; i < 5; i++) fonts.art.px[i] = artPx[i];

    s_padHandles = padHandles;
    AppHooks hooks = { hook_vibrate, notify_daemon_reload, hook_reinstall, hook_lightbar };
    App2* app = new App2(configMgr, fonts, hooks);
    Canvas canvas;
    int frameID = 0;
    uint64_t lastKey = 0;
    int forceFrames = 2;

    for (;;) {
        static char userNames[4][32];
        if (frameID % 30 == 0) {
            refresh_pad_handles(padHandles, userId);
            OrbisUserServiceLoginUserIdList ul;
            memset(&ul, 0, sizeof(ul));
            memset(userNames, 0, sizeof(userNames));
            if (sceUserServiceGetLoginUserIdList(&ul) == 0) {
                for (int i = 0; i < 4; i++) {
                    if (ul.userId[i] != ORBIS_USER_SERVICE_USER_ID_INVALID)
                        sceUserServiceGetUserName(ul.userId[i], userNames[i], sizeof(userNames[i]) - 1);
                }
            }
        }
        PadSlotIn in[4];
        memset(in, 0, sizeof(in));
        for (int i = 0; i < 4; i++) {
            in[i].lx = in[i].ly = in[i].rx = in[i].ry = 128;
            memcpy(in[i].user, userNames[i], sizeof(in[i].user));
            if (padHandles[i] < 0) continue;
            OrbisPadData samples[16];
            memset(samples, 0, sizeof(samples));
            OrbisPadData d;
            memset(&d, 0, sizeof(d));
            uint32_t btns = 0;
            bool ok = false;
            int n = scePadRead(padHandles[i], samples, 16);
            if (n > 0) {
                for (int k = 0; k < n; k++) if (samples[k].connected) btns |= samples[k].buttons;
                d = samples[n - 1];
                ok = d.connected;
            } else if (scePadReadState(padHandles[i], &d) == 0 && d.connected) {
                btns = d.buttons;
                ok = true;
            }
            if (!ok) continue;
            in[i].connected = true;
            in[i].buttons = btns;
            in[i].lx = d.leftStick.x; in[i].ly = d.leftStick.y;
            in[i].rx = d.rightStick.x; in[i].ry = d.rightStick.y;
            in[i].l2 = d.analogButtons.l2; in[i].r2 = d.analogButtons.r2;
            in[i].motion[0] = d.vel.x; in[i].motion[1] = d.vel.y; in[i].motion[2] = d.vel.z;
            in[i].motion[3] = d.acell.x; in[i].motion[4] = d.acell.y; in[i].motion[5] = d.acell.z;
            in[i].touchN = d.touch.fingers > 2 ? 2 : d.touch.fingers;
            for (int k = 0; k < 2; k++) {
                in[i].tx[k] = d.touch.touch[k].x; in[i].ty[k] = d.touch.touch[k].y; in[i].tid[k] = d.touch.touch[k].finger;
            }
        }

        if (!app->update(in)) break;

        // Only redraw when something visible changed; the RAM back buffer keeps the last frame.
        uint64_t key = app->visual_key();
        if (key != lastKey || forceFrames > 0) {
            canvas.attach(scene->GetActiveFrameBuffer(), 1920, 1080);
            app->render(canvas);
            lastKey = key;
            if (forceFrames > 0) forceFrames--;
        }

        scene->SubmitFlip(frameID);
        scene->FrameWait(frameID);
        scene->FrameBufferSwap();
        frameID++;
    }

    for (int i = 0; i < 4; i++) {
        if (padHandles[i] >= 0) {
            OrbisPadVibeParam vibe = { 0, 0 };
            scePadSetVibration(padHandles[i], &vibe);
            scePadClose(padHandles[i]);
        }
    }
    send_vibe_to_daemon(0, 0);

    // Gracefully exit back to PS4 shell without CE-34878-0
    sceSystemServiceLoadExec("exit", NULL);
    exit(0);

    return 0;
}
