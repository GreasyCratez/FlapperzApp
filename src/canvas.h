// canvas.h - drawing for a 1280 x 800 screen that is mounted on its side in most MPCs.
// Pictures are kept the way the panel wants them: column after column, from the right edge to the left. A canvas remembers which squares
// of 32 x 32 were drawn on, so that only those are put back and sent to the screen.
// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace fz {

constexpr int ScreenW = 1280, ScreenH = 800, TileN = 32, TilesX = ScreenW / TileN, TilesY = ScreenH / TileN;

struct Picture                                               // premultiplied ARGB; column i starts at (w - 1 - i) * h
{
    int w = 0, h = 0; bool solid = false; std::vector<uint32_t> px;
    const uint32_t* column(int x) const { return &px[(size_t)((w - 1 - x) * h)]; }
};

inline uint32_t mul(uint32_t c, uint32_t k)                  // k 0..256
{
    return (((c & 0xff00ff) * k >> 8) & 0xff00ff) | (((c >> 8 & 0xff00ff) * k) & 0xff00ff00);
}
inline uint32_t over(uint32_t s, uint32_t d) { return s + mul(d, 256 - (s >> 24) - (s >> 31)); }
inline uint32_t plus(uint32_t a, uint32_t b)                 // each colour stops at 255
{
    uint32_t rb = (a & 0xff00ff) + (b & 0xff00ff), g = (a & 0xff00) + (b & 0xff00);
    rb |= ((rb >> 8 & 0x10001) * 255); g |= ((g >> 8 & 0x100) * 255) ;
    return (rb & 0xff00ff) | (g & 0xff00);
}
inline uint32_t blend(uint32_t a, uint32_t b, float t) { const uint32_t k = (uint32_t)(t * 256); return mul(b, k) + mul(a, 256 - k); }

struct Font { struct G { int w = 0, h = 0, ox = 0, oy = 0, adv = 0; std::vector<uint8_t> a; }; std::array<G, 95> g; int height = 0; };      // letters are kept row by row

class Canvas
{
public:
    std::vector<uint32_t> px = std::vector<uint32_t>((size_t)(ScreenW * ScreenH));
    std::array<std::array<bool, TilesY>, TilesX> touched{};
    uint32_t* at(int x, int y) { return &px[(size_t)((ScreenW - 1 - x) * ScreenH + y)]; }

    void mark(int x, int y, int w, int h)
    {
        const int x0 = std::max(0, x) / TileN, y0 = std::max(0, y) / TileN, x1 = std::min(ScreenW, x + w) - 1, y1 = std::min(ScreenH, y + h) - 1;
        if (x1 < 0 || y1 < 0) return;
        for (int i = x0; i <= x1 / TileN; ++i) for (int j = y0; j <= y1 / TileN; ++j) touched[(size_t)i][(size_t)j] = true;
    }
    void copyTile(const Canvas& from, int i, int j) { for (int x = i * TileN; x < (i + 1) * TileN; ++x) std::memcpy(at(x, j * TileN), const_cast<Canvas&>(from).at(x, j * TileN), TileN * 4); }

    // Part of a picture. k = how strongly, 0..256
    void draw(const Picture& p, int sx, int sy, int w, int h, int x, int y, uint32_t k = 256)
    {
        int a = std::max(0, -x), b = std::min(w, ScreenW - x), c = std::max(0, -y), d = std::min(h, ScreenH - y);
        if (a >= b || c >= d || !k) return;
        mark(x + a, y + c, b - a, d - c);
        for (int i = a; i < b; ++i)
        {
            const uint32_t* s = p.column(sx + i) + sy + c; uint32_t* o = at(x + i, y + c); const int n = d - c;
            if (p.solid && k >= 256) std::memcpy(o, s, (size_t)n * 4);
            else if (k >= 256) for (int j = 0; j < n; ++j) o[j] = over(s[j], o[j]);
            else for (int j = 0; j < n; ++j) o[j] = over(mul(s[j], k), o[j]);
        }
    }
    void draw(const Picture& p, int x, int y, uint32_t k = 256) { draw(p, 0, 0, p.w, p.h, x, y, k); }
    // Light: a grey picture in a colour, added to what is there
    void light(const Picture& p, int x, int y, uint32_t colour, float k = 1)
    {
        const int a = std::max(0, -x), b = std::min(p.w, ScreenW - x), c = std::max(0, -y), d = std::min(p.h, ScreenH - y);
        if (a >= b || c >= d || k <= 0) return;
        mark(x + a, y + c, b - a, d - c); const uint32_t tint = mul(colour, (uint32_t)(std::min(1.f, k) * 256)) & 0xffffff;
        for (int i = a; i < b; ++i) { const uint32_t* s = p.column(i) + c; uint32_t* o = at(x + i, y + c); for (int j = 0; j < d - c; ++j) { const uint32_t v = s[j] >> 24; if (v) o[j] = plus(o[j], mul(tint, v + (v >> 7))); } }
    }
    // A mask in one colour (icons, the logo)
    void stamp(const Picture& p, int sx, int w, int x, int y, uint32_t colour, uint32_t k = 256)
    {
        const int a = std::max(0, -x), b = std::min(w, ScreenW - x), c = std::max(0, -y), d = std::min(p.h, ScreenH - y);
        if (a >= b || c >= d) return;
        mark(x + a, y + c, b - a, d - c); const uint32_t s0 = colour | 0xff000000;
        for (int i = a; i < b; ++i) { const uint32_t* s = p.column(sx + i) + c; uint32_t* o = at(x + i, y + c); for (int j = 0; j < d - c; ++j) { const uint32_t v = (s[j] >> 24) * k >> 8; if (v) o[j] = over(mul(s0, v + (v >> 7)), o[j]); } }
    }
    void box(int x, int y, int w, int h, uint32_t colour, float k = 1)
    {
        const int x1 = std::min(ScreenW, x + w), y1 = std::min(ScreenH, y + h); x = std::max(0, x); y = std::max(0, y);
        if (x >= x1 || y >= y1) return;
        mark(x, y, x1 - x, y1 - y); const uint32_t s = mul(colour | 0xff000000, (uint32_t)(k * 256));
        for (int i = x; i < x1; ++i) { uint32_t* o = at(i, y); for (int j = 0; j < y1 - y; ++j) o[j] = over(s, o[j]); }
    }
    void shine(int x, int y, int w, int h, uint32_t colour, float k)      // adds light to a rectangle
    {
        const int x1 = std::min(ScreenW, x + w), y1 = std::min(ScreenH, y + h); x = std::max(0, x); y = std::max(0, y);
        if (x >= x1 || y >= y1 || k <= 0) return;
        mark(x, y, x1 - x, y1 - y); const uint32_t s = mul(colour, (uint32_t)(std::min(1.f, k) * 256)) & 0xffffff;
        for (int i = x; i < x1; ++i) { uint32_t* o = at(i, y); for (int j = 0; j < y1 - y; ++j) o[j] = plus(o[j], s); }
    }
    // A round-cornered plate (fill 0..1) with a line round it and light spilling out of the line
    void plate(int x, int y, int w, int h, float r, uint32_t fill, float fillK, uint32_t line, float lineK, float thick = 2, float glow = 0)
    {
        const int g = glow > 0 ? 18 : 1; mark(x - g, y - g, w + 2 * g, h + 2 * g);
        const float cx = (float)w / 2, cy = (float)h / 2; const uint32_t f = mul(fill | 0xff000000, (uint32_t)(fillK * 256));
        const int band = (int)std::max(r, thick + 2) + 1;
        for (int i = std::max(-g, -x); i < std::min(w + g, ScreenW - x); ++i)
        {
            const bool mid = i >= band && i < w - band; uint32_t* o = at(x + i, 0) + y;
            for (int j = std::max(-g, -y); j < std::min(h + g, ScreenH - y); ++j)
            {
                if (mid && j == band && h > 2 * band) { if (fillK > 0) for (; j < h - band; ++j) o[j] = over(f, o[j]); else j = h - band; }
                const float qx = std::fabs((float)i + .5f - cx) - cx + r, qy = std::fabs((float)j + .5f - cy) - cy + r;
                const float d = (qx > 0 && qy > 0 ? std::sqrt(qx * qx + qy * qy) : std::max(qx, qy)) - r;      // below 0 is inside
                if (fillK > 0 && d < .5f) o[j] = over(d < -.5f ? f : mul(f, (uint32_t)((.5f - d) * 256)), o[j]);
                const float e = std::fabs(d + thick / 2) - thick / 2;
                if (lineK > 0 && e < .5f) o[j] = over(mul(line | 0xff000000, (uint32_t)(std::min(1.f, .5f - e) * lineK * 256)), o[j]);
                if (glow > 0) { const float t = 1 - std::fabs(d) / 18; if (t > 0) o[j] = plus(o[j], mul(line, (uint32_t)(t * t * glow * 256)) & 0xffffff); }
            }
        }
    }
    static int wide(const Font& f, const std::string& t) { int n = 0; for (char c : t) n += glyph(f, c).adv; return n; }
    void text(const Font& f, int x, int y, uint32_t colour, const std::string& t, float k = 1)
    {
        for (char ch : t)
        {
            const auto& g = glyph(f, ch); const int X = x + g.ox, Y = y + g.oy; x += g.adv;
            if (!g.w || X < 0 || Y < 0 || X + g.w > ScreenW || Y + g.h > ScreenH) continue;
            mark(X, Y, g.w, g.h); const uint32_t s = mul(colour | 0xff000000, (uint32_t)(k * 256));
            for (int i = 0; i < g.w; ++i) { uint32_t* o = at(X + i, Y); const uint8_t* a = &g.a[(size_t)i]; for (int j = 0; j < g.h; ++j, a += g.w) if (*a) o[j] = over(mul(s, *a + (*a >> 7)), o[j]); }
        }
    }
    void middle(const Font& f, int cx, int y, uint32_t colour, const std::string& t, float k = 1) { text(f, cx - wide(f, t) / 2, y, colour, t, k); }
    void right(const Font& f, int x, int y, uint32_t colour, const std::string& t, float k = 1) { text(f, x - wide(f, t), y, colour, t, k); }
    void dim(float k) { mark(0, 0, ScreenW, ScreenH); const uint32_t q = (uint32_t)(k * 256); for (auto& p : px) p = mul(p, q); }

private:
    static const Font::G& glyph(const Font& f, char c) { return f.g[(size_t)(c >= 32 && c < 127 ? c - 32 : '?' - 32)]; }
};

} // namespace fz
