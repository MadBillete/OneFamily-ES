// OneFamily ES - software canvas (anti-aliased shapes + FreeType text)
#include "canvas.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <algorithm>
#include <map>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

Col col_mix(Col a, Col b, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    Col c = { (uint8_t)(a.r + (b.r - a.r) * t + 0.5f), (uint8_t)(a.g + (b.g - a.g) * t + 0.5f), (uint8_t)(a.b + (b.b - a.b) * t + 0.5f) };
    return c;
}

Canvas::Canvas() : px(NULL), W(0), H(0) {}

void Canvas::attach(uint32_t* pixels, int w, int h) {
    px = pixels;
    W = w;
    H = h;
    cov.assign(W + 2, 0.0f);
}

void Canvas::clear(Col c) {
    if (!px) return;
    uint32_t v = 0x80000000u | (c.r << 16) | (c.g << 8) | c.b;
    for (int i = 0; i < W * H; i++) px[i] = v;
}

void Canvas::blend(int x, int y, Col c, int a) {
    if (!px || x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
    uint32_t* p = &px[y * W + x];
    if (a >= 255) {
        *p = 0x80000000u | (c.r << 16) | (c.g << 8) | c.b;
        return;
    }
    uint32_t d = *p;
    int dr = (d >> 16) & 0xFF, dg = (d >> 8) & 0xFF, db = d & 0xFF;
    int r = dr + (((int)c.r - dr) * a) / 255;
    int g = dg + (((int)c.g - dg) * a) / 255;
    int b = db + (((int)c.b - db) * a) / 255;
    *p = 0x80000000u | (r << 16) | (g << 8) | b;
}

void Canvas::fill_rect(int x, int y, int w, int h, Col c, int alpha) {
    if (!px) return;
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(W, x + w), y1 = std::min(H, y + h);
    if (alpha >= 255) {
        uint32_t v = 0x80000000u | (c.r << 16) | (c.g << 8) | c.b;
        for (int yy = y0; yy < y1; yy++) {
            uint32_t* row = &px[yy * W];
            for (int xx = x0; xx < x1; xx++) row[xx] = v;
        }
    } else {
        for (int yy = y0; yy < y1; yy++)
            for (int xx = x0; xx < x1; xx++) blend(xx, yy, c, alpha);
    }
}

// ---------------------------------------------------------------------------
// Scanline polygon fill with 4 vertical sub-samples and exact horizontal coverage
// ---------------------------------------------------------------------------
void Canvas::fill_contours(const std::vector<std::vector<PathPt> >& contours, Col c, int alpha) {
    if (!px || alpha <= 0) return;
    float minY = 1e9f, maxY = -1e9f, minX = 1e9f, maxX = -1e9f;
    for (size_t k = 0; k < contours.size(); k++) {
        for (size_t i = 0; i < contours[k].size(); i++) {
            const PathPt& p = contours[k][i];
            minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
            minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
        }
    }
    if (maxY < minY) return;
    int y0 = std::max(0, (int)floorf(minY));
    int y1 = std::min(H - 1, (int)ceilf(maxY));
    int xs = std::max(0, (int)floorf(minX));
    int xe = std::min(W - 1, (int)ceilf(maxX));
    if (xs > xe) return;

    std::vector<float> xsect;
    xsect.reserve(32);
    const int SUB = 4;
    for (int y = y0; y <= y1; y++) {
        bool any = false;
        for (int s = 0; s < SUB; s++) {
            float sy = y + (s + 0.5f) / SUB;
            xsect.clear();
            for (size_t k = 0; k < contours.size(); k++) {
                const std::vector<PathPt>& pts = contours[k];
                size_t n = pts.size();
                for (size_t i = 0; i < n; i++) {
                    const PathPt& a = pts[i];
                    const PathPt& b = pts[(i + 1) % n];
                    if ((a.y <= sy && b.y > sy) || (b.y <= sy && a.y > sy)) {
                        float t = (sy - a.y) / (b.y - a.y);
                        xsect.push_back(a.x + t * (b.x - a.x));
                    }
                }
            }
            if (xsect.size() < 2) continue;
            std::sort(xsect.begin(), xsect.end());
            for (size_t i = 0; i + 1 < xsect.size(); i += 2) {
                float xa = std::max((float)xs, xsect[i]);
                float xb = std::min((float)xe + 1.0f, xsect[i + 1]);
                if (xb <= xa) continue;
                any = true;
                int ia = (int)floorf(xa), ib = (int)floorf(xb);
                if (ia == ib) {
                    cov[ia] += (xb - xa) / SUB;
                } else {
                    cov[ia] += (ia + 1 - xa) / SUB;
                    for (int x = ia + 1; x < ib; x++) cov[x] += 1.0f / SUB;
                    if (ib <= xe) cov[ib] += (xb - ib) / SUB;
                }
            }
        }
        if (!any) continue;
        uint32_t full = 0x80000000u | (c.r << 16) | (c.g << 8) | c.b;
        for (int x = xs; x <= xe; x++) {
            float v = cov[x];
            if (v <= 0.0f) continue;
            cov[x] = 0.0f;
            if (v > 1.0f) v = 1.0f;
            int a = (int)(v * alpha + 0.5f);
            if (a >= 255) px[y * W + x] = full;
            else blend(x, y, c, a);
        }
    }
}

void Canvas::fill_poly(const std::vector<PathPt>& pts, Col c, int alpha) {
    std::vector<std::vector<PathPt> > cs(1, pts);
    fill_contours(cs, c, alpha);
}

void Canvas::rrect_path(std::vector<PathPt>& out, float x, float y, float w, float h, float r) {
    out.clear();
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    const int SEG = r > 12 ? 10 : 6;
    float cxs[4] = { x + w - r, x + w - r, x + r, x + r };
    float cys[4] = { y + r, y + h - r, y + h - r, y + r };
    float start[4] = { -M_PI / 2, 0, M_PI / 2, M_PI };
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i <= SEG; i++) {
            float a = start[k] + (M_PI / 2) * i / SEG;
            PathPt p = { cxs[k] + r * cosf(a), cys[k] + r * sinf(a) };
            out.push_back(p);
        }
    }
}

void Canvas::circle_path(std::vector<PathPt>& out, float cx, float cy, float r) {
    out.clear();
    int seg = (int)(r * 0.9f);
    if (seg < 16) seg = 16;
    if (seg > 96) seg = 96;
    for (int i = 0; i < seg; i++) {
        float a = 2 * M_PI * i / seg;
        PathPt p = { cx + r * cosf(a), cy + r * sinf(a) };
        out.push_back(p);
    }
}

void Canvas::rrect(float x, float y, float w, float h, float r, Col c, int alpha) {
    if (w <= 0 || h <= 0) return;
    std::vector<PathPt> p;
    rrect_path(p, x, y, w, h, r);
    fill_poly(p, c, alpha);
}

void Canvas::rrect_outline(float x, float y, float w, float h, float r, float t, Col c, int alpha) {
    std::vector<std::vector<PathPt> > cs(2);
    rrect_path(cs[0], x, y, w, h, r);
    rrect_path(cs[1], x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0);
    fill_contours(cs, c, alpha);
}

void Canvas::circle(float cx, float cy, float r, Col c, int alpha) {
    if (r <= 0) return;
    std::vector<PathPt> p;
    circle_path(p, cx, cy, r);
    fill_poly(p, c, alpha);
}

void Canvas::ring(float cx, float cy, float r, float t, Col c, int alpha) {
    std::vector<std::vector<PathPt> > cs(2);
    circle_path(cs[0], cx, cy, r);
    circle_path(cs[1], cx, cy, r - t);
    fill_contours(cs, c, alpha);
}

void Canvas::line(float x0, float y0, float x1, float y1, float w, Col c, int alpha) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) return;
    float nx = -dy / len * w / 2, ny = dx / len * w / 2;
    std::vector<PathPt> p(4);
    p[0].x = x0 + nx; p[0].y = y0 + ny;
    p[1].x = x1 + nx; p[1].y = y1 + ny;
    p[2].x = x1 - nx; p[2].y = y1 - ny;
    p[3].x = x0 - nx; p[3].y = y0 - ny;
    fill_poly(p, c, alpha);
}

void Canvas::arc_ring(float cx, float cy, float r, float t, float a0, float a1, Col c, int alpha) {
    if (a1 <= a0) return;
    int seg = (int)((a1 - a0) * r / 6.0f) + 4;
    std::vector<PathPt> p;
    for (int i = 0; i <= seg; i++) {
        float a = a0 + (a1 - a0) * i / seg;
        PathPt q = { cx + r * sinf(a), cy - r * cosf(a) };
        p.push_back(q);
    }
    for (int i = seg; i >= 0; i--) {
        float a = a0 + (a1 - a0) * i / seg;
        PathPt q = { cx + (r - t) * sinf(a), cy - (r - t) * cosf(a) };
        p.push_back(q);
    }
    fill_poly(p, c, alpha);
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------
struct Glyph2 {
    bool loaded;
    int w, h, left, top, adv;
    std::vector<uint8_t> bmp;
    Glyph2() : loaded(false), w(0), h(0), left(0), top(0), adv(0) {}
};
static std::map<FT_Face, std::vector<Glyph2> > s_glyphs;

static const Glyph2& glyph_for(FT_Face face, unsigned ch) {
    std::vector<Glyph2>& cache = s_glyphs[face];
    if (cache.empty()) cache.resize(256);
    Glyph2& g = cache[ch & 0xFF];
    if (!g.loaded) {
        g.loaded = true;
        FT_UInt gi = FT_Get_Char_Index(face, ch);
        if (FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) == 0) {
            FT_GlyphSlot slot = face->glyph;
            if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) == 0) {
                g.w = slot->bitmap.width;
                g.h = slot->bitmap.rows;
                g.left = slot->bitmap_left;
                g.top = slot->bitmap_top;
                int pitch = slot->bitmap.pitch;
                if (g.w > 0 && g.h > 0 && slot->bitmap.buffer) {
                    g.bmp.resize(g.w * g.h);
                    for (int r = 0; r < g.h; r++)
                        memcpy(&g.bmp[r * g.w], slot->bitmap.buffer + r * pitch, g.w);
                }
            }
            g.adv = (int)(slot->advance.x >> 6);
        }
    }
    return g;
}

static void utf8_to_latin1(const std::string& in, std::vector<unsigned>& out) {
    out.clear();
    for (size_t i = 0; i < in.size();) {
        unsigned char c = (unsigned char)in[i];
        unsigned cp; size_t n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else { cp = c & 0x07; n = 4; }
        if (i + n > in.size()) break;
        for (size_t k = 1; k < n; k++) cp = (cp << 6) | ((unsigned char)in[i + k] & 0x3F);
        i += n;
        if (cp == 0x2022) cp = 0xB7;
        if (cp == 0x2013 || cp == 0x2014) cp = '-';
        // controller symbols are drawn as vector shapes (codes 0x101..0x108)
        switch (cp) {
            case 0x2715: case 0x2716: case 0xD7: if (cp != 0xD7) { out.push_back(0x101); continue; } break;
            case 0x25CB: case 0x25EF: out.push_back(0x102); continue;
            case 0x25A1: out.push_back(0x103); continue;
            case 0x25B3: out.push_back(0x104); continue;
            case 0x2191: out.push_back(0x105); continue;
            case 0x2193: out.push_back(0x106); continue;
            case 0x2190: out.push_back(0x107); continue;
            case 0x2192: out.push_back(0x108); continue;
        }
        out.push_back(cp < 256 ? cp : '?');
    }
}

static int sym_em(FT_Face face) { return face->size ? face->size->metrics.y_ppem : 20; }
static int sym_adv(FT_Face face) { return (int)(sym_em(face) * 1.0f + 0.5f); }

static void draw_sym(Canvas& cv, unsigned code, float x, float baseline, float em, Col c, int alpha) {
    float r = em * 0.34f, t = std::max(1.6f, em * 0.10f);
    float cx = x + em * 0.5f, cy = baseline - em * 0.36f;
    switch (code) {
        case 0x101: cv.line(cx - r, cy - r, cx + r, cy + r, t, c, alpha); cv.line(cx - r, cy + r, cx + r, cy - r, t, c, alpha); break;
        case 0x102: cv.ring(cx, cy, r * 1.1f, t, c, alpha); break;
        case 0x103: cv.rrect_outline(cx - r, cy - r, 2 * r, 2 * r, 1.5f, t, c, alpha); break;
        case 0x104: {
            float ay = cy - r * 1.1f, by = cy + r * 0.8f;
            cv.line(cx, ay, cx - r * 1.1f, by, t, c, alpha); cv.line(cx - r * 1.1f, by, cx + r * 1.1f, by, t, c, alpha); cv.line(cx + r * 1.1f, by, cx, ay, t, c, alpha);
            break;
        }
        default: {
            float dx = 0, dy = 0;
            if (code == 0x105) dy = -1; else if (code == 0x106) dy = 1; else if (code == 0x107) dx = -1; else dx = 1;
            float L = r * 1.15f, h = r * 0.75f;
            cv.line(cx - dx * L, cy - dy * L, cx + dx * L, cy + dy * L, t, c, alpha);
            cv.line(cx + dx * L, cy + dy * L, cx + dx * (L - h) - dy * h, cy + dy * (L - h) + dx * h, t, c, alpha);
            cv.line(cx + dx * L, cy + dy * L, cx + dx * (L - h) + dy * h, cy + dy * (L - h) - dx * h, t, c, alpha);
        }
    }
}

int Canvas::text(FT_Face face, const std::string& s, int x, int baseline, Col c, int alpha) {
    if (!face) return 0;
    std::vector<unsigned> cps;
    utf8_to_latin1(s, cps);
    int pen = x;
    for (size_t i = 0; i < cps.size(); i++) {
        if (cps[i] > 0x100) {
            if (px) draw_sym(*this, cps[i], pen, baseline, sym_em(face), c, alpha);
            pen += sym_adv(face);
            continue;
        }
        const Glyph2& g = glyph_for(face, cps[i]);
        if (px && !g.bmp.empty()) {
            for (int r = 0; r < g.h; r++) {
                int yy = baseline - g.top + r;
                if (yy < 0 || yy >= H) continue;
                for (int q = 0; q < g.w; q++) {
                    int v = g.bmp[r * g.w + q];
                    if (v) blend(pen + g.left + q, yy, c, v * alpha / 255);
                }
            }
        }
        pen += g.adv;
    }
    return pen - x;
}

int Canvas::text_width(FT_Face face, const std::string& s) {
    if (!face) return 0;
    std::vector<unsigned> cps;
    utf8_to_latin1(s, cps);
    int w = 0;
    for (size_t i = 0; i < cps.size(); i++) w += cps[i] > 0x100 ? sym_adv(face) : glyph_for(face, cps[i]).adv;
    return w;
}

void Canvas::text_center(FT_Face face, const std::string& s, int cx, int baseline, Col c, int alpha) {
    text(face, s, cx - text_width(face, s) / 2, baseline, c, alpha);
}

void Canvas::text_right(FT_Face face, const std::string& s, int rx, int baseline, Col c, int alpha) {
    text(face, s, rx - text_width(face, s), baseline, c, alpha);
}

int Canvas::text_wrap(FT_Face face, const std::string& s, int x, int baseline, int maxW, int lineH, Col c, int alpha) {
    std::string line, word;
    int lines = 0;
    size_t i = 0;
    while (i <= s.size()) {
        char ch = i < s.size() ? s[i] : ' ';
        if (ch == ' ' || ch == '\n' || i == s.size()) {
            std::string cand = line.empty() ? word : line + " " + word;
            if (!line.empty() && text_width(face, cand) > maxW) {
                text(face, line, x, baseline + lines * lineH, c, alpha);
                lines++;
                line = word;
            } else {
                line = cand;
            }
            word.clear();
            if (ch == '\n') {
                text(face, line, x, baseline + lines * lineH, c, alpha);
                lines++;
                line.clear();
            }
        } else {
            word += ch;
        }
        i++;
    }
    if (!line.empty()) {
        text(face, line, x, baseline + lines * lineH, c, alpha);
        lines++;
    }
    return lines;
}

// ---------------------------------------------------------------------------
// Minimal SVG path reader (absolute M, L, C, Z)
// ---------------------------------------------------------------------------
static bool read_num(const char*& p, float& v) {
    while (*p == ' ' || *p == ',') p++;
    char* end = NULL;
    v = strtof(p, &end);
    if (end == p) return false;
    p = end;
    return true;
}

void svg_path_to_points(const char* d, float s, float ox, float oy, std::vector<PathPt>& out) {
    out.clear();
    const char* p = d;
    float cx = 0, cy = 0;
    char cmd = 0;
    while (*p) {
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) cmd = *p++;
        if (cmd == 'Z' || cmd == 'z') { cmd = 0; continue; }
        if (cmd == 'M' || cmd == 'L') {
            float x, y;
            if (!read_num(p, x) || !read_num(p, y)) break;
            cx = x; cy = y;
            PathPt q = { x * s + ox, y * s + oy };
            out.push_back(q);
            if (cmd == 'M') cmd = 'L';
        } else if (cmd == 'C') {
            float x1, y1, x2, y2, x, y;
            if (!read_num(p, x1) || !read_num(p, y1) || !read_num(p, x2) || !read_num(p, y2) || !read_num(p, x) || !read_num(p, y)) break;
            const int N = 14;
            for (int i = 1; i <= N; i++) {
                float t = (float)i / N, u = 1 - t;
                float bx = u * u * u * cx + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x;
                float by = u * u * u * cy + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y;
                PathPt q = { bx * s + ox, by * s + oy };
                out.push_back(q);
            }
            cx = x; cy = y;
        } else {
            p++;
        }
    }
}
