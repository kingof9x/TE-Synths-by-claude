/* spewdraw.h: spew's scene (spewscene.h) drawn from filled boxes, for the OP-1 Field and the original OP-1. Before
 * including it a build says how it paints one:
 *     static void ss_box(void *canvas, int x, int y, int w, int h, int colour);      colour: SS_ORANGE ..
 * Clawd stands side on at the left, its jaw hinged at the back and as wide open as the sound is loud, and everything
 * comes out of its mouth. When all the knobs are near their most the picture tears: it is cut into bands that slip
 * sideways, Clawd's in two more colours.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. In this repository: GPL-3.0-or-later with the OP-1 firmware
 * permission (see LICENSE and NOTICE). Plain C that is also C++, whole numbers only, no division. */
#ifndef SPEWDRAW_H
#define SPEWDRAW_H
#include "spewscene.h"

enum { SS_BLACK, SS_ORANGE, SS_WHITE, SS_STUTTER_1, SS_STUTTER_2, SS_STUTTER_3, SS_RING_1, SS_RING_2, SS_RING_3, SS_DIM, SS_FAINT, SS_SMOKE,
       SS_TONGUE, SS_COLOURS };
enum { SS_BANDS = 28 };
enum { SS_TEAR = 1, SS_WHOLE = 2 };      /* how: band by band, or a box in one piece, by the band it starts in */

/* A screen's own sizes, px. */
typedef struct {
    int wide, top, bottom;          /* the scene's rows: top .. bottom - 1 */
    int clawd, left;                /* the big Clawd's unit, and its body's left edge */
    int block, small, fine;         /* a block's unit, a small Clawd's, and a spark */
    int band;                       /* how tall a torn band is */
    int jet;                        /* bars in the jet at its longest */
    int mouth;                      /* where the mouth is, from the left */
} ss_look;

typedef struct {
    void *canvas;
    const ss_look *look;
    const ss_scene *scene;
    int torn, dx, flat;             /* tear what is drawn; move it; and paint it all in this colour (0: its own) */
    short slip[SS_BANDS];
} ss_pen;

static inline void ss_cut(const ss_pen *p, int x, int y, int w, int h, int colour)
{
    const ss_look *k = p->look;
    if (x < 0) { w += x; x = 0; }
    if (y < k->top) { h -= k->top - y; y = k->top; }
    if (x + w > k->wide) w = k->wide - x;
    if (y + h > k->bottom) h = k->bottom - y;
    if (w > 0 && h > 0) ss_box(p->canvas, x, y, w, h, colour);
}
static inline void ss_put(const ss_pen *p, int x, int y, int w, int h, int colour)
{
    const ss_look *k = p->look;
    int band = 0, edge = k->top;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (p->flat) colour = p->flat;
    x += p->dx;
    if (!p->torn) { ss_cut(p, x, y, w, h, colour); return; }
    while (edge + k->band <= y && band < SS_BANDS - 1) { edge += k->band; band++; }
    if (p->torn == SS_WHOLE) { ss_cut(p, x + p->slip[band], y, w, h, colour); return; }
    while (h > 0 && band < SS_BANDS) {
        const int end = edge + k->band, part = y + h > end ? end - y : h;
        ss_cut(p, x + p->slip[band], y, w, part, colour);
        y += part; h -= part; edge = end; band++;
    }
}
static inline void ss_frame(const ss_pen *p, int x, int y, int w, int h, int n, int colour)
{
    ss_put(p, x, y, w, n, colour);
    ss_put(p, x, y + h - n, w, n, colour);
    ss_put(p, x, y + n, n, h - 2 * n, colour);
    ss_put(p, x + w - n, y + n, n, h - 2 * n, colour);
}

/* the scene's places on the screen: its left part, up to the mouth, is Clawd's */
static inline int ss_across(const ss_look *k, int x) { return k->mouth + ((((x - SS_MOUTH_X) >> 6) * ((k->wide - k->mouth) * 100)) >> 16); }
static inline int ss_down(const ss_look *k, int y) { return k->bottom - 3 - (((y >> 6) * (k->bottom - k->top)) >> 10); }

static inline void ss_eye(const ss_pen *p, int x, int y, int s, int on)
{
    const int h = s >> 1;
    if (!on) { ss_put(p, x - h, y + s, 2 * s, h, SS_BLACK); return; }
    ss_put(p, x + h, y - h, h, h, SS_WHITE);
    ss_put(p, x, y, s, h, SS_WHITE);
    ss_put(p, x - h, y + h, 2 * s, h, SS_WHITE);
    ss_put(p, x, y + s, s, h, SS_WHITE);
    ss_put(p, x - h, y + s + h, s, h, SS_WHITE);
}
/* the big one, side on. With a flat colour only its shape, without legs, eyes and tongue. */
static inline void ss_big(const ss_pen *p, int on)
{
    static const signed char leg[4] = { 1, 3, 8, 10 };
    const ss_look *k = p->look;
    const ss_scene *n = p->scene;
    const int s = k->clawd, base = k->bottom - 3, y = base - 10 * s, e = n->level;
    const int open = on ? ((64 + ((3 * e) >> 2)) * 5 * s) >> 9 : (e * s) >> 8;
    const int x = k->left - (on && n->now - n->shown_at < 60u ? s >> 1 : 0);
    int i;
    if (!p->flat) for (i = 0; i < 4; i++) ss_put(p, k->left + leg[i] * s, base - 2 * s, s, 2 * s, SS_ORANGE);
    ss_put(p, x, y + 4 * s, 12 * s, 4 * s, SS_ORANGE);
    ss_put(p, x - 2 * s, y + (on ? 2 : 5) * s, s, 3 * s, SS_ORANGE);
    ss_put(p, x - s, y + 4 * s, s, 2 * s, SS_ORANGE);
    if (!p->flat) ss_put(p, x + 4 * s, y + 4 * s, 8 * s, (s * 5) >> 3, SS_TONGUE);
    for (i = 0; i < 3; i++) ss_put(p, x + 4 * s * i, y - ((open * i) >> 1), 4 * s, 4 * s + (i == 0), SS_ORANGE);
    if (p->flat) return;
    ss_eye(p, x + ((5 * s) >> 1), y + s, s, on);
    ss_eye(p, x + 9 * s, y + s - open, s, on);
}
static inline void ss_little(const ss_pen *p, int x, int y, int s, int colour, int eyes)
{
    static const signed char leg[4] = { 1, 3, 8, 10 };
    int i;
    for (i = 0; i < 4; i++) ss_put(p, x + leg[i] * s, y + 8 * s, s, 2 * s, colour);
    ss_put(p, x, y, 12 * s, 8 * s, colour);
    ss_put(p, x - 2 * s, y + 3 * s, 16 * s, 2 * s, colour);
    if (!eyes) return;
    ss_put(p, x + 2 * s, y + 2 * s, s, 2 * s, SS_BLACK);
    ss_put(p, x + 9 * s, y + 2 * s, s, 2 * s, SS_BLACK);
}
/* a rough square root of 0 .. 256, scaled the same */
static inline int ss_root(int e) { return e <= 0 ? 0 : e < 16 ? 4 * e : e < 64 ? 64 + ((e - 16) * 4 >> 1) - ((e - 16) >> 1) : 128 + ((e - 64) * 2 / 4) + ((e - 64) >> 3); }

static inline void ss_jet(const ss_pen *p)
{
    const ss_look *k = p->look;
    const ss_scene *n = p->scene;
    const int H = k->bottom - k->top, e = ss_root(n->level), long_ = ((64 + e) * k->jet) >> 8;
    const int y = k->bottom - 3 - (H >> 1) - (k->clawd >> 1), beat = (int)(n->now >> 5);
    int i, wide = 0;
    if (n->level < 10) return;
    for (i = 0; i < long_ && i < k->jet; i++, wide += k->jet > 20 ? 3 : 5) {
        const int h = (((e * H) >> 8) * (26 + wide) >> 8) * (141 + ((ss_hash((unsigned)beat, (unsigned)i) * 115) >> 8)) >> 8;
        if (n->ring && (i & 1)) continue;
        ss_put(p, k->mouth - 2 + i * k->fine, y - (h >> 1), n->ring ? k->fine >> 1 : k->fine - 1, h,
               i < 2 ? SS_WHITE : n->ring ? SS_RING_2 + ((i >> 1) & 1) : SS_STUTTER_1 + (i & 1));
    }
}
static inline void ss_smoke(const ss_pen *p)
{
    const ss_look *k = p->look;
    int i;
    for (i = 0; i < 5; i++) {
        const int a = (int)(((p->scene->now * 47u >> 8) + (unsigned)i * 51u) & 255u);             /* 1.4 s from the mouth up */
        const int sway = (a & 64 ? 64 - (a & 63) : a & 63) - 32, size = (k->block * (128 + a + (a >> 2))) >> 8;
        ss_put(p, k->mouth + ((a * k->wide) >> 11) + ((a * k->wide) >> 13) + ((sway * k->block) >> 5), k->bottom - 3 - ((k->bottom - k->top) >> 1) - ((a * 107 >> 8) * (k->bottom - k->top) >> 8),
               size, size, a < 128 ? SS_SMOKE : SS_DIM);
    }
}
static inline void ss_ghosts(const ss_pen *p)
{
    const ss_look *k = p->look;
    int i, j;
    for (i = 0; i < SS_GHOSTS; i++) {
        const ss_ghost *g = &p->scene->ghosts[i];
        const int age = (int)(p->scene->now - g->at), s = k->small, clawd = g->kind == SS_CLAWD;
        const int w = clawd ? 16 * s : (g->size * k->block) >> 8, h = clawd ? 10 * s : w;
        const int x0 = ss_across(k, g->x0), y0 = ss_down(k, g->y0), x1 = ss_across(k, g->x1), y1 = ss_down(k, g->y1);
        if (!g->live) continue;
        for (j = 1; j < 4; j++) {                                  /* the trail: three steps of the way, one after the other */
            const int x = x0 + (((x1 - x0) * j) >> 2), y = y0 + (((y1 - y0) * j) >> 2);
            if (age >= 50 + 50 * j || age <= 20 * j) continue;
            if (clawd) ss_little(p, x - 6 * s, y - 10 * s, s, j & 1 ? SS_STUTTER_2 : SS_STUTTER_1, 0);
            else ss_put(p, x - (w >> 1), y - h, w, h, j & 1 ? SS_STUTTER_2 : SS_STUTTER_1);
        }
        ss_frame(p, x0 - (w >> 1), y0 - h, w, h, 1, age < 150 ? SS_STUTTER_3 : SS_DIM);
        if (age < 240) for (j = 1; j < 4; j++) {                   /* where it lands: three outlines, growing */
            const int o = ((3 * j * k->fine) >> 1) + ((age * k->fine * 9) >> 10);
            ss_frame(p, x1 - (w >> 1) - o, y1 - h - o, w + 2 * o, h + 2 * o, 1, j == 3 ? SS_RING_1 : SS_RING_1 + j);
        }
    }
}
static inline void ss_parts(const ss_pen *pen, const ss_part *parts, int places, int heat)
{
    ss_pen whole = *pen;                                           /* a small Clawd tears where its own boxes meet */
    const ss_pen *p = pen;
    const ss_look *k = p->look;
    const ss_scene *n = p->scene;
    int i, r;
    if (whole.torn) whole.torn = SS_WHOLE;
    for (i = 0; i < places; i++) {
        const ss_part *q = &parts[i];
        const int age = (int)(n->now - q->born), left = q->life - age, x = ss_across(k, q->x), y = ss_down(k, q->y);
        /* near the most a thing smears out to the right, by up to four times its width */
        const int smear = 256 + ((heat * (256 + 3 * ss_hash(q->id, n->shown))) >> 8);
        if (q->kind == SS_NONE) continue;
        p = q->kind == SS_CLAWD ? &whole : pen;
        if (q->kind == SS_SPARK) {
            const int z = age < 200 ? k->fine : (k->fine * 3) >> 2;
            ss_put(p, x, y - z, ((age < 150 ? 2 * z : z) * smear) >> 8, z, age < 100 ? SS_RING_1 : age < 300 ? SS_RING_2 : SS_RING_3);
            continue;
        }
        if (left < 200 && ((n->now >> 5) & 1u)) continue;                                   /* it flickers before it goes */
        if (q->kind == SS_CLAWD) {
            const int s = k->small;
            if (n->now - q->flash < (unsigned)SS_FLASH_MS) {
                for (r = 0; r < 5; r++)
                    ss_put(p, x - 6 * s + (((ss_hash(q->id, (unsigned)r) - 128) * 14 * s) >> 8), y - (10 - 2 * r) * s, 12 * s, 2 * s - 1, r & 1 ? SS_ORANGE : SS_WHITE);
                continue;
            }
            ss_little(p, x - 6 * s, y - 10 * s, s, SS_ORANGE, 1);
            if (heat > 50) ss_put(p, x + 6 * s, y - 4 * s - ((ss_hash(q->id, n->shown) * 4 * s) >> 8), (12 * s * smear) >> 8, 2 * s, SS_STUTTER_2);
            continue;
        }
        {
            const int z = (q->size * k->block) >> 8, w = (z * smear) >> 8;
            const int c = age < 60 ? SS_WHITE : left < 350 ? SS_STUTTER_3 : q->colour == 0 ? SS_ORANGE : SS_STUTTER_1 + q->colour - 1;
            if (q->hollow) ss_frame(p, x - (z >> 1), y - z, w, z, z > 11 ? 2 : 1, c);
            else ss_put(p, x - (z >> 1), y - z, w, z, c);
        }
    }
}
/* Plain frames rushing out from where a small Clawd landed to the edges of the picture, behind everything. */
static inline void ss_draw_tunnel(const ss_pen *p)
{
    static const unsigned char stutter[3] = { SS_ORANGE, SS_STUTTER_1, SS_STUTTER_2 };
    const ss_look *k = p->look;
    const ss_scene *s = p->scene;
    const int open = ss_tunnel_open(s), H = k->bottom - k->top;
    const int fx = ss_across(k, s->tunnel.x), fy = ss_down(k, s->tunnel.y);
    int i;
    if (!open) return;
    for (i = 0; i < s->tunnel.deep + 3; i++) {
        const int a = ss_tunnel_size(s, open, i), c = ss_tunnel_colour(s, i);
        const int w = (k->wide * a) >> 12, h = (H * a) >> 12, n = (k->fine * 3 * ss_least(a, 4096)) >> 14;
        if (h < 4) break;
        ss_frame(p, fx - ((fx * a) >> 12), fy - (((fy - k->top) * a) >> 12), w, h, n < 1 ? 1 : n,
                 i == 0 ? SS_DIM : s->ring ? SS_RING_1 + c : stutter[c]);
    }
}
/* heat: how near the knobs are to their most, 0 .. 256 */
static inline void ss_draw(void *canvas, const ss_look *k, const ss_scene *s, const ss_part *parts, int places, int on, int heat)
{
    const unsigned since = s->now - s->shown_at;
    const int H = k->bottom - k->top, calm = since < 136u ? 256 - (((int)since * 410) >> 8) : 38;
    ss_pen p;
    int i, x;
    if (!on) heat = 0;
    p.canvas = canvas; p.look = k; p.scene = s; p.torn = 0; p.dx = 0; p.flat = 0;
    for (i = 0; i < SS_BANDS; i++) {                               /* a jump on each step that settles, and a shiver with the sound */
        const int wave = (int)((s->now * 7u >> 2) + (unsigned)i * 77u) & 255, shiver = (wave < 128 ? wave : 256 - wave) - 64;
        const int jump = (((ss_hash(s->shown, (unsigned)i >> 1) - 128) * k->wide) >> 10) * calm;
        p.slip[i] = (short)(((jump >> 8) * heat >> 8) + (((shiver * s->level) >> 6) * ((k->block * heat) >> 6) >> 10));
    }
    for (x = 4; x < k->wide - 4; x += 8) ss_put(&p, x, k->bottom - 2, 2, 1, SS_DIM);
    ss_draw_tunnel(&p);
    if (!on) ss_smoke(&p);
    p.torn = heat > 0 ? SS_WHOLE : 0;
    ss_ghosts(&p);
    p.torn = heat > 0 ? SS_TEAR : 0;
    ss_parts(&p, parts, places, heat);
    p.torn = heat > 0 ? SS_WHOLE : 0;
    if (on) ss_jet(&p);
    p.torn = heat > 0 ? SS_TEAR : 0;
    if (heat) {
        const int off = 1 + ((((k->block * (102 + s->level)) >> 8) * heat) >> 8);
        p.dx = -off; p.flat = SS_RING_3; ss_big(&p, on);
        p.dx = off; p.flat = SS_STUTTER_2; ss_big(&p, on);
        p.dx = 0; p.flat = 0;
    }
    ss_big(&p, on);
    p.torn = 0;
    for (i = 0; i < (heat * 12) >> 8; i++) {                       /* blocks of the picture gone wrong */
        static const unsigned char bad[4] = { SS_ORANGE, SS_STUTTER_1, SS_RING_2, SS_BLACK };
        const unsigned at = (unsigned)i;
        ss_put(&p, (ss_hash(s->shown, at + 20u) * k->wide) >> 8, k->top + ((ss_hash(s->shown, at + 40u) * H) >> 8),
               k->block * (1 + (ss_hash(s->shown, at + 60u) >> 6)), k->band, bad[i & 3]);
    }
}
#endif
