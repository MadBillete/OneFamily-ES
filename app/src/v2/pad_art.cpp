#include "pad_art.h"
#include <math.h>
#include <algorithm>
#include <string.h>

static const char* XBOX_BODY = "M150,62 C112,62 84,82 74,120 L34,292 C22,346 52,392 98,392 C132,392 152,368 172,338 L204,300 L396,300 L428,338 C448,368 468,392 502,392 C548,392 578,346 566,292 L526,120 C516,82 488,62 450,62 Z";
static const char* PS_BODY = "M140,70 C104,70 82,90 72,128 L28,310 C18,356 46,396 90,396 C124,396 146,372 166,340 L198,306 L402,306 L434,340 C454,372 476,396 510,396 C554,396 582,356 572,310 L528,128 C518,90 496,70 460,70 Z";
static const char* DS3_BODY = "M150,92 C116,92 96,104 84,136 L36,300 C24,348 50,388 92,388 C122,388 140,366 158,336 L196,290 L404,290 L442,336 C460,366 478,388 508,388 C550,388 576,348 564,300 L516,136 C504,104 484,92 450,92 Z";

struct FamStyle {
    uint32_t body, line, well, btn, accent, symbol;
    uint32_t face[4]; // bottom, right, left, top letter/symbol colours
    bool faceFilled;  // coloured face caps (Xbox 360 style)
};

static FamStyle style_for(PadFamily f) {
    FamStyle s;
    memset(&s, 0, sizeof(s));
    switch (f) {
    case PF_NOVA:
        s = { 0xF4F2F1, 0xC9C2BF, 0xE4DEDB, 0xECE7E5, 0xE8503A, 0x6B605D, { 0xE8503A, 0xE8503A, 0xE8503A, 0xE8503A }, false }; break;
    case PF_XBOXONE:
        s = { 0x2B2F2C, 0x161817, 0x1D201E, 0x4A504C, 0x3DBE5E, 0xB8C0BA, { 0x5DC26A, 0xE5484D, 0x3D8DF5, 0xF2C53D }, false }; break;
    case PF_XBOXSERIES:
        s = { 0xE9EAEA, 0xBFC3C2, 0xD6D9D8, 0xDADDDC, 0x3DBE5E, 0x5B615E, { 0x3E9E4F, 0xD23A40, 0x2F79D8, 0xC99A14 }, false }; break;
    case PF_XBOX360:
        s = { 0xEDEDED, 0xB8B8B8, 0xD4D4D4, 0xDCDCDC, 0x7AC143, 0x6B6B6B, { 0x5DB846, 0xE0453E, 0x3C80E0, 0xF0C02E }, true }; break;
    case PF_DS4:
        s = { 0x25272E, 0x121318, 0x191B21, 0x434754, 0x4D86F7, 0xA7AEC4, { 0x7DA2F5, 0xF2626B, 0xE58BD8, 0x3FD0B6 }, false }; break;
    case PF_DS4_CLONE:
        s = { 0x41444D, 0x24262C, 0x2D3036, 0x50545E, 0x9AA3B5, 0xB7BDCB, { 0xC9CEDA, 0xC9CEDA, 0xC9CEDA, 0xC9CEDA }, false }; break;
    case PF_DUALSENSE:
        s = { 0xF2F3F6, 0xC3C7D0, 0x1C1D22, 0xE4E6EC, 0x3F6FE8, 0x5C6272, { 0x8A91A3, 0x8A91A3, 0x8A91A3, 0x8A91A3 }, false }; break;
    case PF_DS3:
        s = { 0x1D1E21, 0x0D0D0F, 0x141517, 0x3A3D44, 0xD7DBE3, 0x9DA3AF, { 0x7DA2F5, 0xF2626B, 0xE58BD8, 0x3FD0B6 }, false }; break;
    case PF_SWITCHPRO:
        s = { 0x2A2B2E, 0x131315, 0x1B1C1E, 0x4B4E53, 0xE60012, 0xC9CBD0, { 0xF2F2F2, 0xF2F2F2, 0xF2F2F2, 0xF2F2F2 }, false }; break;
    case PF_STADIA:
        s = { 0xEDEBE8, 0xC4C0BA, 0xDAD6D0, 0xE2DED8, 0xFF5A1F, 0x5F5A54, { 0x3A3631, 0x3A3631, 0x3A3631, 0x3A3631 }, false }; break;
    default:
        s = { 0x4A4D55, 0x2A2C31, 0x33363C, 0x5A5E67, 0x9AA3B5, 0xC3C8D2, { 0xE6E8EE, 0xE6E8EE, 0xE6E8EE, 0xE6E8EE }, false }; break;
    }
    return s;
}

const char* face_label(PadFamily f, int pos) {
    static const char* XB[4] = { "A", "B", "X", "Y" };
    static const char* NIN[4] = { "B", "A", "Y", "X" };
    static const char* GEN[4] = { "1", "2", "3", "4" };
    if (f == PF_SWITCHPRO) return NIN[pos & 3];
    if (f == PF_GENERIC) return GEN[pos & 3];
    if (f == PF_DS4 || f == PF_DS4_CLONE || f == PF_DUALSENSE || f == PF_DS3) return NULL; // symbols
    return XB[pos & 3];
}

struct Xf {
    float s, ox, oy;
    float X(float x) const { return ox + x * s; }
    float Y(float y) const { return oy + y * s; }
};

static void stroke_closed(Canvas& cv, const std::vector<PathPt>& p, float w, Col c) {
    for (size_t i = 0; i < p.size(); i++) {
        const PathPt& a = p[i];
        const PathPt& b = p[(i + 1) % p.size()];
        cv.line(a.x, a.y, b.x, b.y, w, c);
    }
}

static void ps_symbol(Canvas& cv, int pos, float x, float y, float r, float t, Col c) {
    if (pos == 0) { // cross
        float d = r * 0.62f;
        cv.line(x - d, y - d, x + d, y + d, t, c);
        cv.line(x - d, y + d, x + d, y - d, t, c);
    } else if (pos == 1) { // circle
        cv.ring(x, y, r * 0.78f, t, c);
    } else if (pos == 2) { // square
        float d = r * 0.68f;
        cv.rrect_outline(x - d, y - d, 2 * d, 2 * d, 1.5f, t, c);
    } else { // triangle
        float d = r * 0.86f;
        float ax = x, ay = y - d * 0.92f;
        float bx = x - d * 0.86f, by = y + d * 0.58f;
        float cx2 = x + d * 0.86f, cy2 = by;
        cv.line(ax, ay, bx, by, t, c);
        cv.line(bx, by, cx2, cy2, t, c);
        cv.line(cx2, cy2, ax, ay, t, c);
    }
}

static FT_Face pick_font(const ArtFonts* f, float px, int* chosen) {
    if (!f) return NULL;
    int best = 0;
    for (int i = 0; i < 5; i++) if (fabsf(f->px[i] - px) < fabsf(f->px[best] - px)) best = i;
    if (chosen) *chosen = f->px[best];
    return f->sizes[best];
}

static void hl_ring(Canvas& cv, float x, float y, float r, Col c, int pulse) {
    int a = 150 + (int)(105 * (0.5f + 0.5f * sinf(pulse * 0.12f)));
    cv.ring(x, y, r, 4.5f, c, a);
}
static void hl_rect(Canvas& cv, float x, float y, float w, float h, float rad, Col c, int pulse) {
    int a = 150 + (int)(105 * (0.5f + 0.5f * sinf(pulse * 0.12f)));
    cv.rrect_outline(x, y, w, h, rad, 4.5f, c, a);
}

void draw_pad(Canvas& cv, PadFamily fam, float cx, float cy, float width, const PadVisual& v,
              Col uiAccent, const ArtFonts* fonts, int pulse, int layer) {
    FamStyle st = style_for(fam);
    Col body = col_hex(st.body), line = col_hex(st.line), well = col_hex(st.well), btn = col_hex(st.btn);
    Col acc = col_hex(st.accent), sym = col_hex(st.symbol);
    Col onAcc = col_hex(0xFFFFFF);
    Xf t;
    t.s = width / 600.0f;
    t.ox = cx - 300 * t.s;
    t.oy = cy - 220 * t.s;
    const float s = t.s;
    const bool ps = family_is_ps_style(fam);
    const bool ds3 = (fam == PF_DS3);
    const bool small = width < 320;
    const bool base = (layer != PAD_LIVE);
    PadVisual vv = v;
    if (layer == PAD_BASE) vv = PadVisual();
    uint32_t P = vv.pressed, H = vv.highlight;

    // Layout (art units)
    float lsx, lsy, rsx, rsy, dpx, dpy, fcx, fcy, homeX, homeY, selX, startX, midY;
    if (!ps) {
        lsx = 170; lsy = 165; rsx = 375; rsy = 255; dpx = 230; dpy = 255; fcx = 432; fcy = 165;
        homeX = 300; homeY = 108; selX = 254; startX = 346; midY = 160;
    } else if (ds3 || fam == PF_GENERIC || fam == PF_STADIA) {
        lsx = 228; lsy = 258; rsx = 372; rsy = 258; dpx = 160; dpy = 176; fcx = 440; fcy = 176;
        homeX = 300; homeY = 216; selX = 258; startX = 342; midY = 160;
    } else {
        lsx = 225; lsy = 262; rsx = 375; rsy = 262; dpx = 160; dpy = 182; fcx = 440; fcy = 182;
        homeX = 300; homeY = 214; selX = 206; startX = 394; midY = 102;
    }

    // ---- triggers (behind the body) and bumpers, each with its own label so they can't be confused
    const bool psNames = (fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE || fam == PF_DS3);
    const char* trigNames[2] = { psNames ? "L2" : (fam == PF_SWITCHPRO ? "ZL" : "LT"), psNames ? "R2" : (fam == PF_SWITCHPRO ? "ZR" : "RT") };
    const char* bumpNames[2] = { psNames ? "L1" : (fam == PF_SWITCHPRO ? "L" : "LB"), psNames ? "R1" : (fam == PF_SWITCHPRO ? "R" : "RB") };
    const float by = ps ? 52 : 40, bw = 112, bh = ps ? 18 : 22;
    bool trigAct[2] = { false, false };
    {
        float tw = 92, th = 62;
        float lx = 120, rx = 600 - 120 - tw, ty = by - th + 12;
        int vals[2] = { vv.l2, vv.r2 };
        float xs[2] = { lx, rx };
        uint32_t bits[2] = { B_L2, B_R2 };
        for (int i = 0; i < 2; i++) {
            trigAct[i] = vals[i] > 5 || (P & bits[i]) || (H & bits[i]);
            if (!base && !trigAct[i]) continue;
            cv.rrect(t.X(xs[i]), t.Y(ty), tw * s, th * s, 16 * s, line);
            cv.rrect(t.X(xs[i] + 3), t.Y(ty + 3), (tw - 6) * s, (th - 6) * s, 13 * s, btn);
            float frac = vals[i] / 255.0f;
            if ((P & bits[i]) && frac < 0.15f) frac = 1.0f;
            if (frac > 0.02f) {
                float fh = (th - 6) * frac;
                cv.rrect(t.X(xs[i] + 3), t.Y(ty + 3 + (th - 6) - fh), (tw - 6) * s, fh * s, 13 * s, acc);
            }
            if (!small && fonts) {
                int fpx = 0;
                FT_Face lf = pick_font(fonts, 14 * s, &fpx);
                bool lit = frac > 0.55f;
                if (lf) cv.text_center(lf, trigNames[i], (int)t.X(xs[i] + tw / 2), (int)(t.Y(ty + (by - ty) / 2 + 2) + fpx * 0.36f), lit ? onAcc : sym);
            }
            if (H & bits[i]) hl_rect(cv, t.X(xs[i] - 6), t.Y(ty - 6), (tw + 12) * s, (by - ty + 6) * s, 20 * s, uiAccent, pulse);
        }
    }
    {
        float xs[2] = { 110, 600 - 110 - bw };
        uint32_t bits[2] = { B_L1, B_R1 };
        for (int i = 0; i < 2; i++) {
            bool on = (P & bits[i]) != 0;
            if (!base && !on && !trigAct[i] && !(H & bits[i])) continue;
            cv.rrect(t.X(xs[i]), t.Y(by), bw * s, bh * s, 14 * s, line);
            cv.rrect(t.X(xs[i] + 3), t.Y(by + 3), (bw - 6) * s, (bh - 6) * s, 11 * s, on ? acc : btn);
            if (!small && fonts) {
                int fpx = 0;
                FT_Face lf = pick_font(fonts, 14 * s, &fpx);
                if (lf) cv.text_center(lf, bumpNames[i], (int)t.X(xs[i] + bw / 2), (int)(t.Y(by + bh / 2) + fpx * 0.36f), on ? onAcc : sym);
            }
            if (H & bits[i]) hl_rect(cv, t.X(xs[i] - 6), t.Y(by - 6), (bw + 12) * s, (bh + 12) * s, 18 * s, uiAccent, pulse);
        }
    }
    if (base) {
    // ---- body
    std::vector<PathPt> bodyPts;
    svg_path_to_points(ps ? (ds3 ? DS3_BODY : PS_BODY) : XBOX_BODY, s, t.ox, t.oy, bodyPts);
    cv.fill_poly(bodyPts, body);
    stroke_closed(cv, bodyPts, small ? 2.0f : 3.5f * s + 1.0f, line);
    if (fam == PF_DUALSENSE) {
        // dark centre panel
        std::vector<PathPt> mid;
        svg_path_to_points("M206,176 L394,176 C404,176 410,184 412,196 L420,300 L180,300 L188,196 C190,184 196,176 206,176 Z", s, t.ox, t.oy, mid);
        cv.fill_poly(mid, col_hex(0x1C1D22));
    }
    }
    // ---- touchpad (PS4 / PS5)
    if ((fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE) && (base || (P & B_TOUCHPAD) || (H & B_TOUCHPAD))) {
        bool on = (P & B_TOUCHPAD) != 0;
        float tx = 236, ty = 84, tw = 128, th = 84;
        Col tpc = fam == PF_DUALSENSE ? col_hex(0xF2F3F6) : col_mix(body, line, 0.45f);
        cv.rrect(t.X(tx), t.Y(ty), tw * s, th * s, 12 * s, on ? acc : tpc);
        if (fam == PF_DS4) cv.rrect(t.X(tx + 30), t.Y(ty - 8), 68 * s, 5 * s, 2 * s, acc); // light bar slit
        if (H & B_TOUCHPAD) hl_rect(cv, t.X(tx - 7), t.Y(ty - 7), (tw + 14) * s, (th + 14) * s, 18 * s, uiAccent, pulse);
    }

    // ---- sticks
    {
        float xs[2] = { lsx, rsx }, ys[2] = { lsy, rsy };
        float dx[2] = { vv.lx, vv.rx }, dy[2] = { vv.ly, vv.ry };
        uint32_t bits[2] = { B_L3, B_R3 };
        Col wellc = (fam == PF_DUALSENSE) ? col_hex(0x0F1013) : well;
        for (int i = 0; i < 2; i++) {
            bool on = (P & bits[i]) != 0;
            cv.circle(t.X(xs[i]), t.Y(ys[i]), 39 * s, line);
            cv.circle(t.X(xs[i]), t.Y(ys[i]), 36 * s, wellc);
            float kx = xs[i] + dx[i] * 11, ky = ys[i] + dy[i] * 11;
            Col cap = (fam == PF_DUALSENSE || fam == PF_DS4 || fam == PF_DS3 || fam == PF_DS4_CLONE || fam == PF_XBOXONE || fam == PF_SWITCHPRO)
                          ? col_hex(0x2E3138) : btn;
            if (fam == PF_DUALSENSE) cap = col_hex(0x24262C);
            cv.circle(t.X(kx), t.Y(ky), 27 * s, on ? acc : cap);
            cv.ring(t.X(kx), t.Y(ky), 27 * s, (fam == PF_NOVA ? 5.0f : 2.5f) * s, on ? onAcc : (fam == PF_NOVA ? acc : col_mix(cap, line, 0.6f)));
            cv.circle(t.X(kx), t.Y(ky), 15 * s, on ? col_mix(acc, onAcc, 0.25f) : col_mix(cap, body, 0.12f));
            if (H & bits[i]) hl_ring(cv, t.X(xs[i]), t.Y(ys[i]), 48 * s, uiAccent, pulse);
        }
    }

    // ---- d-pad
    {
        bool lightBody = (st.body >> 16) > 0xB0;
        Col dbase = lightBody ? col_mix(btn, line, 0.55f) : btn;
        if (fam == PF_DUALSENSE) dbase = col_hex(0xC9CDD6);
        float a = 15, l = 34; // half width, arm length
        if (base) cv.circle(t.X(dpx), t.Y(dpy), 50 * s, col_mix(body, line, lightBody ? 0.18f : 0.25f));
        struct Arm { uint32_t bit; float x, y, w, h; } arms[4] = {
            { B_UP, dpx - a, dpy - a - l, 2 * a, l + 2 }, { B_DOWN, dpx - a, dpy + a - 2, 2 * a, l + 2 },
            { B_LEFT, dpx - a - l, dpy - a, l + 2, 2 * a }, { B_RIGHT, dpx + a - 2, dpy - a, l + 2, 2 * a } };
        if (base) cv.rrect(t.X(dpx - a), t.Y(dpy - a), 2 * a * s, 2 * a * s, 2 * s, dbase);
        for (int i = 0; i < 4; i++) {
            bool on = (P & arms[i].bit) != 0;
            if (!base && !on) continue;
            cv.rrect(t.X(arms[i].x), t.Y(arms[i].y), arms[i].w * s, arms[i].h * s, 6 * s, on ? acc : dbase);
        }
        for (int i = 0; i < 4; i++)
            if (H & arms[i].bit) hl_rect(cv, t.X(arms[i].x - 6), t.Y(arms[i].y - 6), (arms[i].w + 12) * s, (arms[i].h + 12) * s, 10 * s, uiAccent, pulse);
    }

    // ---- face buttons: 0 bottom, 1 right, 2 left, 3 top
    {
        const float off = 37, r = 18;
        float fx[4] = { fcx, fcx + off, fcx - off, fcx };
        float fy[4] = { fcy + off, fcy, fcy, fcy - off };
        uint32_t bits[4] = { B_CROSS, B_CIRCLE, B_SQUARE, B_TRIANGLE };
        if (base) cv.circle(t.X(fcx), t.Y(fcy), 64 * s, col_mix(body, line, 0.18f));
        int fpx = 0;
        FT_Face lf = small ? NULL : pick_font(fonts, r * s * 1.15f, &fpx);
        for (int i = 0; i < 4; i++) {
            bool on = (P & bits[i]) != 0;
            if (!base && !on) continue;
            Col capc = st.faceFilled ? col_hex(st.face[i]) : (fam == PF_DUALSENSE ? col_hex(0xE4E6EC) : btn);
            Col labc = st.faceFilled ? col_hex(0xFFFFFF) : col_hex(st.face[i]);
            if (on) { capc = acc; labc = onAcc; }
            cv.circle(t.X(fx[i]), t.Y(fy[i]), (r + 1.5f) * s, line);
            cv.circle(t.X(fx[i]), t.Y(fy[i]), r * s, capc);
            const char* lab = face_label(fam, i);
            if (lab) {
                if (lf) {
                    int w = cv.text_width(lf, lab);
                    cv.text(lf, lab, (int)(t.X(fx[i]) - w / 2.0f), (int)(t.Y(fy[i]) + fpx * 0.36f), labc);
                } else {
                    cv.circle(t.X(fx[i]), t.Y(fy[i]), r * 0.35f * s, labc);
                }
            } else {
                ps_symbol(cv, i, t.X(fx[i]), t.Y(fy[i]), r * 0.62f * s, std::max(1.4f, 2.6f * s), labc);
            }
        }
        for (int i = 0; i < 4; i++)
            if (H & bits[i]) hl_ring(cv, t.X(fx[i]), t.Y(fy[i]), (r + 9) * s, uiAccent, pulse);
    }

    // ---- centre buttons (share/view, options/menu, home)
    if (base || (P & B_OPTIONS) || (H & (B_SHARE | B_OPTIONS | B_PS))) {
        Col cb = (fam == PF_DUALSENSE) ? col_hex(0x3A3C44) : col_mix(btn, line, 0.35f);
        bool onO = (P & B_OPTIONS) != 0;
        if (fam == PF_DS4 || fam == PF_DS4_CLONE || fam == PF_DUALSENSE) {
            cv.rrect(t.X(selX - 8), t.Y(midY - 14), 16 * s, 28 * s, 7 * s, cb);
            cv.rrect(t.X(startX - 8), t.Y(midY - 14), 16 * s, 28 * s, 7 * s, onO ? acc : cb);
            if (H & B_SHARE) hl_rect(cv, t.X(selX - 15), t.Y(midY - 21), 30 * s, 42 * s, 12 * s, uiAccent, pulse);
            if (H & B_OPTIONS) hl_rect(cv, t.X(startX - 15), t.Y(midY - 21), 30 * s, 42 * s, 12 * s, uiAccent, pulse);
        } else if (fam == PF_SWITCHPRO) {
            cv.rrect(t.X(selX - 11), t.Y(midY - 3), 22 * s, 6 * s, 3 * s, cb);
            cv.rrect(t.X(startX - 11), t.Y(midY - 3), 22 * s, 6 * s, 3 * s, onO ? acc : cb);
            cv.rrect(t.X(startX - 3), t.Y(midY - 11), 6 * s, 22 * s, 3 * s, onO ? acc : cb);
            cv.rrect(t.X(278), t.Y(204), 16 * s, 16 * s, 3 * s, cb);  // capture
            cv.circle(t.X(326), t.Y(212), 10 * s, cb);                  // home
            cv.ring(t.X(326), t.Y(212), 10 * s, 2.5f * s, acc);
            if (H & B_SHARE) hl_ring(cv, t.X(selX), t.Y(midY), 20 * s, uiAccent, pulse);
            if (H & B_OPTIONS) hl_ring(cv, t.X(startX), t.Y(midY), 20 * s, uiAccent, pulse);
        } else {
            cv.circle(t.X(selX), t.Y(midY), 11 * s, cb);
            cv.circle(t.X(startX), t.Y(midY), 11 * s, onO ? acc : cb);
            if (H & B_SHARE) hl_ring(cv, t.X(selX), t.Y(midY), 19 * s, uiAccent, pulse);
            if (H & B_OPTIONS) hl_ring(cv, t.X(startX), t.Y(midY), 19 * s, uiAccent, pulse);
        }
        if (fam != PF_SWITCHPRO) {
            float hr = ps ? 13 : 19;
            if (fam == PF_XBOXSERIES) cv.rrect(t.X(292), t.Y(midY - 6), 16 * s, 12 * s, 4 * s, cb); // share
            cv.circle(t.X(homeX), t.Y(homeY), (hr + 2) * s, line);
            cv.circle(t.X(homeX), t.Y(homeY), hr * s, ps ? col_hex(0x16171B) : col_mix(body, line, 0.5f));
            cv.ring(t.X(homeX), t.Y(homeY), hr * s, 3.0f * s, acc);
            if (H & B_PS) hl_ring(cv, t.X(homeX), t.Y(homeY), (hr + 9) * s, uiAccent, pulse);
        }
    }

    // ---- GameSir extras: M button and L4/R4 back buttons
    if (fam == PF_NOVA && (base || (H & (B_M | B_L4 | B_R4)))) {
        cv.circle(t.X(300), t.Y(212), 11 * s, col_mix(btn, line, 0.35f));
        if (!small && fonts) {
            int fpx = 0;
            FT_Face mf = pick_font(fonts, 11 * s, &fpx);
            if (mf) cv.text_center(mf, "M", (int)t.X(300), (int)(t.Y(212) + fpx * 0.36f), col_hex(0x6B605D));
        }
        if (H & B_M) hl_ring(cv, t.X(300), t.Y(212), 19 * s, uiAccent, pulse);
        float bx[2] = { 186, 356 };
        uint32_t bits[2] = { B_L4, B_R4 };
        for (int i = 0; i < 2; i++) {
            bool on = (P & bits[i]) != 0;
            cv.rrect(t.X(bx[i]), t.Y(330), 58 * s, 30 * s, 12 * s, line);
            cv.rrect(t.X(bx[i] + 3), t.Y(333), 52 * s, 24 * s, 10 * s, on ? acc : btn);
            if (!small && fonts) {
                int fpx = 0;
                FT_Face mf = pick_font(fonts, 12 * s, &fpx);
                if (mf) cv.text_center(mf, i == 0 ? "L4" : "R4", (int)t.X(bx[i] + 29), (int)(t.Y(345) + fpx * 0.36f), on ? onAcc : sym);
            }
            if (H & bits[i]) hl_rect(cv, t.X(bx[i] - 7), t.Y(323), 72 * s, 44 * s, 18 * s, uiAccent, pulse);
        }
    }
    (void)sym;
}
