// Scenery for the effects' pages (MIT, this repository): halftone dots of one to five pixels in five greys on a
// staggered 6-pixel grid, painted a row at a time, and the greys that go with how loud a repeat still is.
// As clawd.h: the display thread's, whole numbers, nothing divided but by powers of two.
#pragma once
#include "clawd.h"

namespace scene {
typedef unsigned u32;
typedef unsigned short u16;
enum { TOP = 28, BOTTOM = 158, GRID = 6, TINT = 0x1000 };    // the picture's rows; a shade with TINT added is Clawd's colour

inline int size(int v) { return v < 0 ? -v : v; }
// About how far (x, y) is from (0, 0): within 7 hundredths.
inline int far(int x, int y) {
    x = size(x);
    y = size(y);
    return x > y ? x + ((y * 3) >> 3) : y + ((x * 3) >> 3);
}
inline int up_to(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }
// How something `v` strong (0 to 256) is drawn.
inline unsigned grey(int v) {
    return v > 215 ? clawd::WHITE : v > 150 ? clawd::LIGHT : v > 90 ? clawd::GREY : v > 45 ? clawd::MID : clawd::DIM;
}

static union { u32 words[1200]; u16 at[5 * 480]; } tile;      // five rows of the screen; 0 lets what is under show

// shade.row(y) before each row, then shade(x) for its dots: 0 (none) to 256 (a full dot), or that and TINT.
template <typename Shade> inline void dots(void* canvas, int x0, int x1, int y0, int y1, Shade& shade) {
    int odd = 0;
    for (int y = y0; y + 5 <= y1; y += GRID, odd ^= 3) {
        for (u32 i = 0; i < 1200u; ++i) tile.words[i] = 0;
        shade.row(y + 2);
        bool any = false;
        for (int x = x0 + odd; x + 5 <= x1; x += GRID) {
            int v = shade(x + 2);
            const bool tint = (v & (int)TINT) != 0;
            v &= (int)TINT - 1;
            if (v < 16) continue;
            any = true;
            const int z = v > 210 ? 5 : v > 160 ? 4 : v > 100 ? 3 : v > 50 ? 2 : 1, in = (5 - z) >> 1;
            const u16 c = (u16)(tint ? clawd::ORANGE : v > 210 ? clawd::LIGHT : v > 130 ? clawd::GREY : v > 80 ? clawd::MID : clawd::DIM);
            u16* p = tile.at + in * 480 + x + in;
            for (int r = 0; r < z; ++r, p += 480)
                for (int q = 0; q < z; ++q) p[q] = c;
        }
        if (any) op1f_paint_block(canvas, 0, y, 480, 5, tile.at, 480, 0);
    }
}

// A turn that goes on from where it was when its speed changes: radians by the ms, in 65536ths of a turn.
struct Turning {
    u32 at;                                                   // Q8
    int step(u32 dt, u32 ms_a_radian) {
        at += dt * clawd::udiv(2670177u, ms_a_radian);
        return (int)((at >> 8) & 65535u);
    }
};
}
