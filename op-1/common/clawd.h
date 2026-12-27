/* Shared screen kit for the plugins in this repository: Clawd, boxes built from thick lines, a pixel font, halftone
 * dots, the name line and the four knob read-outs. Everything is drawn with the raster line call each frame (GUI thread); the SVG of a plugin
 * stays empty. Coordinates are screen pixels (320 x 160) unless a name says Q10.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#ifndef CLAWD_H
#define CLAWD_H
#include "op1_synth.h"

#define CW_Q(v) ((int32_t)(v) * 1024)

/* the OP-1's four knob colours and grey, then the two colours that are Clawd's own */
static const uint8_t CW_BLUE[4]  = { 0x4D, 0x9E, 0xFF, 0xFF }, CW_GREEN[4] = { 0x00, 0xED, 0x95, 0xFF },
                     CW_WHITE[4] = { 0xFF, 0xFF, 0xFF, 0xFF }, CW_RED[4]   = { 0xFF, 0x3A, 0x5D, 0xFF },
                     CW_GREY[4]  = { 0x6F, 0x71, 0x73, 0xFF }, CW_DIM[4]   = { 0x38, 0x3A, 0x3C, 0xFF },
                     CW_BLACK[4] = { 0x00, 0x00, 0x00, 0xFF }, CW_FAINT[4] = { 0x1C, 0x1F, 0x22, 0xFF },
                     CW_CLAWD[4] = { 0xD9, 0x77, 0x57, 0xFF }, CW_SHADE[4] = { 0xA8, 0x55, 0x3C, 0xFF };
static const uint8_t *const CW_KNOB[4] = { CW_BLUE, CW_GREEN, CW_WHITE, CW_RED };

/* a line, Q10 ends and width; a zero-length line is not drawn by the firmware, so it is skipped */
static inline void cw_lnq(void *r, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w, const uint8_t *c)
{
    if (x0 == x1 && y0 == y1) return;
    op1_pt a = { x0, y0 }, b = { x1, y1 };
    op1_raster_line(r, &a, &b, w, c);
}
static inline void cw_ln(void *r, int x0, int y0, int x1, int y1, int w, const uint8_t *c)
{ cw_lnq(r, CW_Q(x0), CW_Q(y0), CW_Q(x1), CW_Q(y1), CW_Q(w), c); }
/* a filled box, Q10: one thick line along its longer side (line ends are flat) */
static inline void cw_boxq(void *r, int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *c)
{
    if (w <= 0 || h <= 0) return;
    if (w >= h) cw_lnq(r, x, y + h / 2, x + w, y + h / 2, h, c);
    else cw_lnq(r, x + w / 2, y, x + w / 2, y + h, w, c);
}
static inline void cw_box(void *r, int x, int y, int w, int h, const uint8_t *c)
{ cw_boxq(r, CW_Q(x), CW_Q(y), CW_Q(w), CW_Q(h), c); }
/* an ellipse outline of n segments (centre and radii in pixels, width Q10) */
static inline void cw_ring(void *r, int cx, int cy, int rx, int ry, int n, int32_t w, const uint8_t *c)
{
    int32_t px = CW_Q(cx + rx), py = CW_Q(cy);
    for (int i = 1; i <= n; i++) {
        int32_t a = i * 8192 / n;
        int32_t x = CW_Q(cx) + rx * op1_sin(a + 2048) / 32, y = CW_Q(cy) + ry * op1_sin(a) / 32;
        cw_lnq(r, px, py, x, y, w, c);
        px = x; py = y;
    }
}
/* a small pseudo-random number from two integers, 0..255: the same every frame, so scenery stands still */
static inline unsigned cw_hash(unsigned a, unsigned b)
{
    unsigned h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (h ^ (h >> 16)) & 255u;
}

/* ---- Clawd: a 12 x 8 body of unit `s` pixels, an arm each side, four legs, two eyes ---- */
enum { CW_EYES_OPEN, CW_EYES_SHUT, CW_EYES_HAPPY, CW_EYES_BOLT, CW_EYES_SHADES };
typedef struct {
    int8_t eyes;            /* CW_EYES_* */
    int8_t arm_l, arm_r;    /* 0 at the side, 1..3 raised that many units, -1 lowered, -128 not drawn */
    int8_t look;            /* -1 left, 0, 1 right */
    int8_t squash;          /* pixels the body is pressed down (a landing) */
    int8_t no_legs;
    int8_t phones;          /* headphones */
    int8_t step;            /* 0 standing; 1 / 2: one pair of legs lifted (walking) */
    int8_t lean;            /* pixels the body and eyes lean sideways; the feet stay planted */
} cw_pose;
#define CW_NO_ARM (-128)

static inline void cw_arm(void *r, int x, int y, int s, int side, int v, const uint8_t *c)
{
    if (v == CW_NO_ARM) return;
    int ax = side < 0 ? x - 2 * s : x + 12 * s;
    if (v == 0) { cw_box(r, ax, y + 4 * s, 2 * s, 2 * s, c); return; }
    cw_box(r, side < 0 ? x - s : x + 12 * s, y + 4 * s, s, 2 * s, c);            /* the elbow */
    cw_box(r, side < 0 ? ax : ax + s, y + (4 - v) * s, s, 2 * s + (v > 0 ? v * s / 2 : 0), c);
}
/* x, y: the body's top left corner */
static inline void cw_clawd(void *r, int x, int y, int s, const cw_pose *p)
{
    static const int8_t leg[4] = { 1, 3, 8, 10 };
    const uint8_t *c = CW_CLAWD;
    int sq = p->squash, bh = 8 * s - sq, h = s / 2 > 0 ? s / 2 : 1;
    y += sq;
    if (!p->no_legs)
        for (int i = 0; i < 4; i++) {
            int up = p->step && ((i & 1) == (p->step & 1)) ? s : 0;
            cw_box(r, x + leg[i] * s, y + bh, s, 2 * s - up, c);
        }
    if (p->lean && !p->no_legs)                                        /* the legs stretch to follow the lean */
        for (int i = 0; i < 4; i++) cw_box(r, x + leg[i] * s + p->lean / 2, y + bh, s, s, c);
    x += p->lean;
    cw_box(r, x, y, 12 * s, bh, c);
    cw_arm(r, x, y, s, -1, p->arm_l, c);
    cw_arm(r, x, y, s, 1, p->arm_r, c);
    int ey = y + 2 * s - sq / 2;
    for (int i = 0; i < 2; i++) {
        int ex = x + (i ? 9 : 2) * s + p->look * h + (p->lean > 0) - (p->lean < 0);
        switch (p->eyes) {
        case CW_EYES_SHUT:  cw_box(r, ex - h, ey + s, 2 * s, h, CW_BLACK); break;
        case CW_EYES_HAPPY: cw_box(r, ex - h, ey + s, h, h, CW_BLACK); cw_box(r, ex + s, ey + s, h, h, CW_BLACK);
                            cw_box(r, ex, ey + h, s, h, CW_BLACK); break;
        case CW_EYES_BOLT:  cw_lnq(r, CW_Q(ex + s), CW_Q(ey), CW_Q(ex), CW_Q(ey + s), CW_Q(1), CW_WHITE);
                            cw_lnq(r, CW_Q(ex), CW_Q(ey + s), CW_Q(ex + s), CW_Q(ey + s), CW_Q(1), CW_WHITE);
                            cw_lnq(r, CW_Q(ex + s), CW_Q(ey + s), CW_Q(ex), CW_Q(ey + 2 * s), CW_Q(1), CW_WHITE); break;
        case CW_EYES_SHADES: break;
        default:            cw_box(r, ex, ey, s, 2 * s, CW_BLACK);
        }
    }
    if (p->eyes == CW_EYES_SHADES) {
        cw_box(r, x + h, ey - h, 11 * s, h, CW_BLACK);
        cw_box(r, x + s, ey, 4 * s, s + h, CW_BLACK); cw_box(r, x + 7 * s, ey, 4 * s, s + h, CW_BLACK);
    }
    if (p->phones) {
        cw_box(r, x + s, y - s - h, 10 * s, h, CW_GREY);                           /* the band */
        cw_box(r, x, y - s, s, s + h, CW_GREY); cw_box(r, x + 11 * s, y - s, s, s + h, CW_GREY);
        cw_box(r, x - s, y + h, s, 3 * s, CW_BLUE); cw_box(r, x + 12 * s, y + h, s, 3 * s, CW_BLUE);   /* the cups */
    }
}
/* ---- motion, after the way Clawd is animated: poses are held for about 85 ms (five frames) instead of gliding,
 * a jump squashes first, rises on a sine ease-out, and falls on a cubic ease-in (slow off the top, fast into the
 * ground), then squashes again as it lands. All in Q15 (0..32767). ---- */
static inline uint32_t cw_hold(uint32_t frame) { return frame / 5u * 5u; }
static inline int32_t cw_ease_out2(int32_t t) { t = 32767 - t; return 32767 - ((t * t) >> 15); }
static inline int32_t cw_sine_out(int32_t t) { return op1_sin((t >> 4) & 2047); }
static inline int32_t cw_pow3_in(int32_t t) { return (((t * t) >> 15) * t) >> 15; }
/* the arc alone: 0 at both ends, 32767 at the top, t 0..32767 */
static inline int32_t cw_arc(int32_t t)
{
    if (t <= 0 || t >= 32767) return 0;
    return t < 9830 ? cw_sine_out(t * 10 / 3) : 32767 - cw_pow3_in((t - 9830) * 10 / 7);   /* a quick rise, a long fall */
}
typedef struct { int16_t up; int8_t squash; int8_t air; } cw_hop;
/* a jump that began `age` frames ago, lasting T frames in the air and reaching `height` pixels */
static inline cw_hop cw_jump(int age, int T, int height)
{
    cw_hop h = { 0, 0, 0 };
    const int A = 4;                                                 /* the squash before the launch */
    if (age < 0 || T < 2) return h;
    if (age < A) { h.squash = 2; return h; }
    age -= A;
    if (age < T) { h.up = (int16_t)(height * cw_arc(age / 2 * 2 * 32767 / T) >> 15); h.air = 1; return h; }
    if (age < T + 6) h.squash = (int8_t)(age < T + 3 ? 3 : 1);       /* the landing */
    return h;
}

/* a blink of about 130 ms every 3.4 s, from a frame counter (about 60 frames a second) */
static inline int cw_blink(uint32_t frame) { return frame % 204u < 8u; }

/* ---- text: a 5 x 7 pixel font (lowercase too), the one the OP-1 Field and OP-XY screens use, drawn as boxes of
 * k pixels per dot. ASCII 32..126; anything else is drawn as '?'. ---- */
static const uint8_t cw_font[95 * 7] = {
    0, 0, 0, 0, 0, 0, 0, 4, 4, 4, 4, 4, 0, 4, 10, 10, 20, 0, 0, 0, 0, 10, 10, 31, 10, 31, 10, 10, 4, 15, 20, 14, 5, 30, 4,
    24, 25, 2, 4, 8, 19, 3, 12, 18, 20, 8, 21, 18, 13, 4, 4, 4, 0, 0, 0, 0, 2, 4, 8, 8, 8, 4, 2, 8, 4, 2, 2, 2, 4, 8,
    0, 4, 21, 14, 21, 4, 0, 0, 0, 4, 14, 4, 0, 0, 0, 0, 0, 0, 6, 6, 8, 0, 0, 0, 14, 0, 0, 0, 0, 0, 0, 0, 0, 12, 12,
    0, 1, 2, 4, 8, 16, 0, 14, 17, 19, 21, 25, 17, 14, 4, 12, 4, 4, 4, 4, 14, 14, 17, 1, 2, 4, 8, 31, 30, 1, 1, 14, 1, 1, 30,
    2, 6, 10, 18, 31, 2, 2, 31, 16, 30, 1, 1, 17, 14, 6, 8, 16, 30, 17, 17, 14, 31, 1, 2, 4, 8, 8, 8, 14, 17, 17, 14, 17, 17, 14,
    14, 17, 17, 15, 1, 2, 12, 0, 12, 12, 0, 12, 12, 0, 0, 12, 12, 0, 12, 4, 8, 1, 2, 4, 8, 4, 2, 1, 0, 0, 15, 0, 15, 0, 0,
    16, 8, 4, 2, 4, 8, 16, 14, 17, 1, 2, 4, 0, 4, 14, 17, 23, 21, 23, 16, 14, 14, 17, 17, 31, 17, 17, 17, 30, 17, 17, 30, 17, 17, 30,
    15, 16, 16, 16, 16, 16, 15, 28, 18, 17, 17, 17, 18, 28, 31, 16, 16, 30, 16, 16, 31, 31, 16, 16, 30, 16, 16, 16, 14, 17, 16, 23, 17, 17, 15,
    17, 17, 17, 31, 17, 17, 17, 14, 4, 4, 4, 4, 4, 14, 7, 2, 2, 2, 2, 18, 12, 17, 18, 20, 24, 20, 18, 17, 16, 16, 16, 16, 16, 16, 31,
    17, 27, 21, 21, 17, 17, 17, 17, 17, 25, 21, 19, 17, 17, 31, 17, 17, 17, 17, 17, 31, 30, 17, 17, 30, 16, 16, 16, 14, 17, 17, 17, 21, 18, 13,
    30, 17, 17, 30, 20, 18, 17, 15, 16, 16, 14, 1, 1, 30, 31, 4, 4, 4, 4, 4, 4, 17, 17, 17, 17, 17, 17, 14, 17, 17, 17, 17, 17, 10, 4,
    17, 17, 17, 21, 21, 21, 10, 17, 17, 10, 4, 10, 17, 17, 17, 17, 10, 4, 4, 4, 4, 31, 1, 2, 4, 8, 16, 31, 14, 8, 8, 8, 8, 8, 14,
    0, 16, 8, 4, 2, 1, 0, 14, 2, 2, 2, 2, 2, 14, 4, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30, 8, 4, 2, 0, 0, 0, 0,
    0, 0, 14, 1, 15, 17, 15, 16, 16, 22, 25, 17, 17, 30, 0, 0, 14, 16, 16, 17, 14, 1, 1, 13, 19, 17, 17, 15, 0, 0, 14, 17, 31, 16, 14,
    6, 9, 8, 28, 8, 8, 8, 0, 15, 17, 17, 15, 1, 14, 16, 16, 22, 25, 17, 17, 17, 4, 0, 12, 4, 4, 4, 14, 2, 0, 6, 2, 2, 18, 12,
    16, 16, 18, 20, 24, 20, 18, 12, 4, 4, 4, 4, 4, 14, 0, 0, 26, 21, 21, 17, 17, 0, 0, 22, 25, 17, 17, 17, 0, 0, 14, 17, 17, 17, 14,
    0, 0, 30, 17, 30, 16, 16, 0, 0, 13, 19, 15, 1, 1, 0, 0, 22, 25, 16, 16, 16, 0, 0, 14, 16, 14, 1, 30, 8, 8, 28, 8, 8, 9, 6,
    0, 0, 17, 17, 17, 19, 13, 0, 0, 17, 17, 17, 10, 4, 0, 0, 17, 17, 21, 21, 10, 0, 0, 17, 10, 4, 10, 17, 0, 0, 17, 17, 15, 1, 14,
    0, 0, 31, 2, 4, 8, 31, 3, 4, 4, 8, 4, 4, 3, 4, 4, 4, 4, 4, 4, 4, 24, 4, 4, 2, 4, 4, 24, 0, 0, 8, 21, 2, 0, 0,
};
static inline int cw_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static inline int cw_tw(const char *s, int k) { int n = cw_len(s); return n ? (6 * n - 1) * k : 0; }
/* a letter's dots as boxes: `rows` lines of `wide` bits (the leftmost highest), turned on its side when `down`. Answers
 * how many boxes; draws them when there is a colour. */
static inline int cw_glyph(void *r, int x, int y, const uint8_t *g, int rows, int wide, int k, int down, const uint8_t *c)
{
    int boxes = 0;
    for (int row = 0; row < rows; row++)
        for (int q = 0; q < wide; q++) {
            if (!(g[row] >> (wide - 1 - q) & 1)) continue;
            const int q0 = q;
            while (q < wide && (g[row] >> (wide - 1 - q) & 1)) q++;
            const int run = ((1 << (q - q0)) - 1) << (wide - q);                      /* these dots .. */
            const int around = run | run << 1 | run >> 1;                             /* .. and the ones beside them */
            if (row && (g[row - 1] & around) == run) continue;                        /* in the box begun above */
            int end = row + 1;
            while (end < rows && (g[end] & around) == run) end++;
            boxes++;
            if (!c) continue;
            if (down) cw_box(r, x + row * k, y + q0 * k, (end - row) * k, (q - q0) * k, c);
            else cw_box(r, x + q0 * k, y + row * k, (q - q0) * k, (end - row) * k, c);
        }
    return boxes;
}
static inline void cw_str(void *r, int x, int y, const char *s, int k, const uint8_t *c)
{
    for (; *s; s++, x += 6 * k) {
        int n = (uint8_t)*s - 32;
        if (n < 0 || n > 94) n = 31;
        if (n == 0 || x < 0 || x + 5 * k > 320 || y < 0 || y + 7 * k > 160) continue;
        const uint8_t *g = &cw_font[n * 7];
        /* one box per run of dots, a run that the rows (or columns) after it repeat in the same box; along the rows or
         * down the columns, whichever takes fewer boxes */
        uint8_t col[5] = { 0 };
        for (int row = 0; row < 7; row++)
            for (int q = 0; q < 5; q++) col[q] |= (uint8_t)((g[row] >> (4 - q) & 1) << (6 - row));
        const int down = cw_glyph(r, x, y, col, 5, 7, k, 1, 0) < cw_glyph(r, x, y, g, 7, 5, k, 0, 0);
        cw_glyph(r, x, y, down ? col : g, down ? 5 : 7, down ? 7 : 5, k, down, c);
    }
}
static inline void cw_str_mid(void *r, int mid, int y, const char *s, int k, const uint8_t *c)
{ cw_str(r, mid - cw_tw(s, k) / 2, y, s, k, c); }
/* halftone scenery: grey dots on a grid of p pixels; f(x, y) gives 0 (none) .. 3 (the size of the dot) */
static inline void cw_halftone(void *r, int x0, int y0, int x1, int y1, int p, int (*f)(int x, int y))
{
    for (int y = y0; y < y1; y += p)
        for (int x = x0; x < x1; x += p) {
            int n = f(x, y);
            if (n > 0) cw_box(r, x, y, n > 2 ? 2 : 1, n > 1 ? 2 : 1, n > 2 ? CW_GREY : CW_DIM);
        }
}
static inline char *cw_put(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static inline char *cw_num(char *p, int32_t x)
{
    char t[12]; int n = 0;
    if (x < 0) { *p++ = '-'; x = -x; }
    do t[n++] = (char)('0' + x % 10); while ((x /= 10));
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
/* v / 10 with one decimal ("1.5") */
static inline char *cw_tenths(char *p, int32_t v) { p = cw_num(p, v / 10); *p++ = '.'; return cw_num(p, v % 10); }
static inline char *cw_pct(char *p, int32_t q15) { return cw_put(cw_num(p, (q15 * 100 + 16383) >> 15), "%"); }

/* ---- the frame every screen shares: name top left, a tag top right, four knob slots along the bottom (label,
 * a bar filled as far as the knob is turned, value). fill: 0..32767 per knob, or negative for a full bar. ---- */
#define CW_SCENE_TOP 20     /* the scene's rows: CW_SCENE_TOP .. CW_SCENE_BOTTOM */
#define CW_SCENE_BOTTOM 106
static inline void cw_frame_draw(void *r, const char *name, const char *tag,
                                 const char *const lab[4], const char val[4][16], const int16_t fill[4])
{
    cw_str(r, 8, 3, name, 2, CW_WHITE);
    if (tag && tag[0]) {
        int x = 312 - cw_tw(tag, 1);
        cw_str(r, x, 7, tag, 1, CW_GREY);
        cw_box(r, x - 7, 6, 2, 6, CW_CLAWD); cw_box(r, x - 10, 10, 3, 3, CW_CLAWD); cw_box(r, x - 5, 6, 2, 2, CW_CLAWD);   /* a note */
    }
    for (int i = 0; i < 4; i++) {
        if (!lab[i] || !lab[i][0]) continue;
        int x = 8 + 78 * i, f = fill[i] < 0 ? 70 : 2 + ((fill[i] * 68) >> 15);
        cw_str(r, x, 111, lab[i], 1, CW_GREY);
        cw_box(r, x, 121, 70, 2, CW_DIM);
        cw_box(r, x, 121, f > 70 ? 70 : f, 2, CW_KNOB[i]);
        if (cw_len(val[i]) > 6) cw_str(r, x, 131, val[i], 1, CW_WHITE);     /* a long value: the small size */
        else cw_str(r, x, 127, val[i], 2, CW_WHITE);
    }
}
/* a knob word 0..32767 (negative counts as 0) */
static inline int32_t cw_k(int16_t v) { return v < 0 ? 0 : v; }
#endif
