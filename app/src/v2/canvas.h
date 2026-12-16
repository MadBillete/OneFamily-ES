#pragma once
// OneFamily ES - software canvas for the v2 interface.
// Draws straight into a 0x80RRGGBB pixel buffer (the Scene2D RAM back buffer on PS4,
// a plain buffer in the PC preview tool) with anti-aliased shapes and FreeType text.
#include <stdint.h>
#include <string>
#include <vector>
#ifdef OF_HOST
#include <ft2build.h>
#include FT_FREETYPE_H
#else
#include <proto-include.h>
#endif

struct Col {
    uint8_t r, g, b;
};

static inline Col col_hex(uint32_t rgb) {
    Col c = { (uint8_t)((rgb >> 16) & 0xFF), (uint8_t)((rgb >> 8) & 0xFF), (uint8_t)(rgb & 0xFF) };
    return c;
}
Col col_mix(Col a, Col b, float t); // t=0 -> a, t=1 -> b

struct PathPt { float x, y; };

class Canvas {
public:
    Canvas();
    void attach(uint32_t* pixels, int w, int h);

    int width() const { return W; }
    int height() const { return H; }
    uint32_t* data() { return px; }

    void clear(Col c);
    void fill_rect(int x, int y, int w, int h, Col c, int alpha = 255);
    void blend(int x, int y, Col c, int alpha);

    // Anti-aliased polygon fill (even-odd) over one or more closed contours.
    void fill_contours(const std::vector<std::vector<PathPt> >& contours, Col c, int alpha = 255);
    void fill_poly(const std::vector<PathPt>& pts, Col c, int alpha = 255);

    void rrect(float x, float y, float w, float h, float r, Col c, int alpha = 255);
    void rrect_outline(float x, float y, float w, float h, float r, float thick, Col c, int alpha = 255);
    void circle(float cx, float cy, float r, Col c, int alpha = 255);
    void ring(float cx, float cy, float r, float thick, Col c, int alpha = 255);
    void line(float x0, float y0, float x1, float y1, float width, Col c, int alpha = 255);
    // Pie slice / arc ring from angle a0 to a1 (radians, 0 = up, clockwise).
    void arc_ring(float cx, float cy, float r, float thick, float a0, float a1, Col c, int alpha = 255);

    // Text (UTF-8 in, Latin-1 glyphs). Returns advance width.
    int text(FT_Face face, const std::string& utf8, int x, int baseline, Col c, int alpha = 255);
    int text_width(FT_Face face, const std::string& utf8);
    void text_center(FT_Face face, const std::string& utf8, int cx, int baseline, Col c, int alpha = 255);
    void text_right(FT_Face face, const std::string& utf8, int rx, int baseline, Col c, int alpha = 255);
    // Wraps on spaces inside maxW; returns number of lines drawn.
    int text_wrap(FT_Face face, const std::string& utf8, int x, int baseline, int maxW, int lineH, Col c, int alpha = 255);

    static void rrect_path(std::vector<PathPt>& out, float x, float y, float w, float h, float r);
    static void circle_path(std::vector<PathPt>& out, float cx, float cy, float r);

private:
    uint32_t* px;
    int W, H;
    std::vector<float> cov;
};

// Builds a closed contour from an SVG-like path string using absolute M, L, C and Z commands,
// transformed by (x * s + ox, y * s + oy).
void svg_path_to_points(const char* d, float s, float ox, float oy, std::vector<PathPt>& out);
