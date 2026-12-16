#pragma once
// Procedural controller art (original drawings, not vendor artwork).
#include "canvas.h"
#include "theme.h"

// Orbis pad bits used by the art / tester
enum {
    B_L3 = 0x2, B_R3 = 0x4, B_OPTIONS = 0x8, B_UP = 0x10, B_RIGHT = 0x20, B_DOWN = 0x40, B_LEFT = 0x80,
    B_L2 = 0x100, B_R2 = 0x200, B_L1 = 0x400, B_R1 = 0x800, B_TRIANGLE = 0x1000, B_CIRCLE = 0x2000,
    B_CROSS = 0x4000, B_SQUARE = 0x8000, B_TOUCHPAD = 0x100000,
    // virtual bits (never sent by scePad) for highlighting
    B_SHARE = 0x1, B_PS = 0x10000, B_L4 = 0x1000000, B_R4 = 0x2000000, B_M = 0x4000000
};

struct PadVisual {
    uint32_t pressed;    // Orbis bits currently held
    uint32_t highlight;  // bits to ring with the UI accent
    float lx, ly, rx, ry; // -1..1
    int l2, r2;          // 0..255
    PadVisual() : pressed(0), highlight(0), lx(0), ly(0), rx(0), ry(0), l2(0), r2(0) {}
};

struct ArtFonts {
    FT_Face sizes[5]; // bold label faces, ascending size
    int px[5];
};

// Draws the pad centered at (cx, cy) with the given width (art is 600 x 430 units).
void draw_pad(Canvas& cv, PadFamily fam, float cx, float cy, float width, const PadVisual& v,
              Col uiAccent, const ArtFonts* fonts, int pulse = 0, int layer = 0);
// layer: 0 = everything, 1 = static base (neutral pad, cacheable), 2 = live overlay drawn on top of the base
enum { PAD_FULL = 0, PAD_BASE = 1, PAD_LIVE = 2 };
// Face button label for the given family: 0 bottom, 1 right, 2 left, 3 top
const char* face_label(PadFamily fam, int pos);
