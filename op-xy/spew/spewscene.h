/* spewscene.h: what happens on spew's screen, shared by its OP-1 Field, original OP-1 and OP-XY builds: what Clawd
 * throws up on each step of the effect, how it flies, which of it teleports, and the tunnel a landing Clawd opens.
 * spewdraw.h draws it from boxes on the two OP-1s; the OP-XY's display.cpp moves its artwork by it.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. In this repository: GPL-3.0-or-later with the OP-1 firmware
 * permission (see LICENSE and NOTICE).
 *
 * Plain C that is also C++. Whole numbers only: no floating point, no 64-bit products, and nothing divided but by
 * a power of two, so it needs no runtime library.
 *
 * The scene is 65536 wide and 65536 tall, y up from the floor; the mouth is at (SS_MOUTH_X, SS_MOUTH_Y). Speeds are
 * 1024ths of the scene a second, knobs 0 .. 1024, levels 0 .. 256, times ms.
 * This copy is written by op-xy/tools/fx_files.py from common/spewscene.h: edit that one. */
#pragma once

enum { SS_MOUTH_X = 23593, SS_MOUTH_Y = 32768, SS_GHOSTS = 6 };
enum { SS_NONE, SS_BLOCK, SS_SPARK, SS_CLAWD };                /* what a place holds */
enum { SS_GHOST_MS = 450, SS_FLASH_MS = 50, SS_TICK = 10 };

typedef struct {
    int x, y, vx, vy;
    unsigned born, next, flash, id;
    int life;
    short size;                     /* a block's side, 256ths of the drawing's own unit: 1.1 .. 2.6 */
    unsigned char kind, colour, hollow, hops;
} ss_part;
typedef struct { int x0, y0, x1, y1; unsigned at; short size; unsigned char kind, live; } ss_ghost;
typedef struct { int x, y, length, deep; unsigned at, phase; int live; } ss_tunnel;

typedef struct {
    unsigned now, draws, steps;     /* the scene's clock, random draws made, the effect's step last seen */
    unsigned shown, shown_at;       /* the steps that threw something, and when the last did */
    int level;                      /* how loud it is, 0 .. 256: up at once, down over 0.1 s */
    int ring;                       /* the last step was a ring, not a stutter */
    int started;
    int left, shot, apart;          /* what the last step still has to throw */
    unsigned throw_at;
    ss_tunnel tunnel;
    ss_ghost ghosts[SS_GHOSTS];
} ss_scene;

/* The knobs and the sound, as a screen hands them in. */
typedef struct {
    int chaos, feedback;            /* 0 .. 1024 */
    int on;                         /* punched in */
    unsigned steps;                 /* the effect's count of steps */
    int delay_ms, step_ms;          /* the delay the last step landed on, and how long a step is */
    int ring;                       /* and whether that was a ring */
    int level;                      /* the loudest sample lately, 0 .. 32767 */
} ss_sound;

/* a scattered number from two, 0 .. 255: the same pair always gives the same */
static inline int ss_hash(unsigned a, unsigned b)
{
    unsigned h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (int)((h ^ (h >> 16)) & 255u);
}
static inline int ss_random(ss_scene *s) { s->draws++; return ss_hash(s->draws, 77u); }
static inline int ss_held(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

/* How near everything is to its most, 0 .. 256: nothing up to three quarters of a knob, all of it from 95 %. */
static inline int ss_heat(int knob) { return ss_held(((knob - 768) * 320) >> 8, 0, 256); }
static inline int ss_least(int a, int b) { return a < b ? a : b; }

/* a place for something new: a free one, else the oldest spark's, else the oldest's */
static inline ss_part *ss_place(ss_scene *s, ss_part *p, int places)
{
    int i, best = 0;
    unsigned most = 0;
    for (i = 0; i < places; i++) {
        unsigned age;
        if (p[i].kind == SS_NONE) return &p[i];
        age = (s->now - p[i].born) + (p[i].kind == SS_SPARK ? 100000u : 0u);
        if (age >= most) { most = age; best = i; }
    }
    return &p[best];
}

static inline void ss_throw(ss_scene *s, ss_part *parts, int places, int kind, const ss_sound *n)
{
    ss_part *p = ss_place(s, parts, places);
    p->kind = (unsigned char)kind;
    p->x = SS_MOUTH_X; p->y = SS_MOUTH_Y;
    p->born = s->now; p->flash = s->now - 1000u; p->next = 0;
    p->id = s->draws;
    p->hops = 0; p->hollow = 0; p->colour = 0; p->size = 256;
    if (kind == SS_SPARK) {
        p->vx = 512 + ((ss_random(s) * 1331) >> 8);
        p->vy = ((ss_random(s) - 90) * (1229 + 2 * n->chaos)) >> 8;
        p->life = 350 + ((ss_random(s) * 350) >> 8);
        return;
    }
    p->vx = 287 + ((ss_random(s) * (410 + ((n->chaos * 3) >> 2))) >> 8);
    p->vy = 256 + ((ss_random(s) * (973 + ((n->chaos * 11) >> 4))) >> 8);
    p->size = (short)(282 + ((ss_random(s) * 384) >> 8));
    p->colour = (unsigned char)((ss_random(s) * 3) >> 8);
    p->hollow = (unsigned char)(ss_random(s) < 115);
    p->life = 1000 + 2 * ss_random(s);
    if (kind == SS_CLAWD) {
        p->hops = (unsigned char)(1 + (n->feedback >= 307) + (n->feedback >= 922));
        p->next = s->now + 200u + (unsigned)ss_random(s);
        p->life += 500;
    } else if (ss_random(s) < 26 + ((n->chaos * 90) >> 10)) {
        p->hops = 1;
        p->next = s->now + 150u + (unsigned)((ss_random(s) * 350) >> 8);
    }
}

/* gone from here, there at once: an outline stays behind, a trail points the way, and Clawd opens the tunnel */
static inline void ss_hop(ss_scene *s, ss_part *p, const ss_sound *n)
{
    int i, best = 0;
    ss_ghost *g;
    for (i = 0; i < SS_GHOSTS; i++) {
        if (!s->ghosts[i].live) { best = i; break; }
        if (s->now - s->ghosts[i].at > s->now - s->ghosts[best].at) best = i;
    }
    g = &s->ghosts[best];
    p->hops--;
    p->next = s->now + 220u + (unsigned)ss_random(s);
    g->kind = p->kind; g->size = p->size; g->at = s->now; g->live = 1;
    g->x0 = p->x; g->y0 = p->y;
    p->x = 28836 + ss_random(s) * 123;
    p->y = 16384 + ss_random(s) * 154;
    g->x1 = p->x; g->y1 = p->y;
    p->vy = 205 + ((ss_random(s) * 717) >> 8);
    p->vx = ((ss_random(s) - 102) * 717) >> 8;
    p->flash = s->now;
    if (p->kind == SS_CLAWD) {
        ss_tunnel *u = &s->tunnel;
        /* the rest between two tunnels: 1.7 s with no feedback, 0.1 s at the most */
        if (u->live && s->now - u->at <= (unsigned)(u->length + 120 + ((1024 - n->feedback) * 25 >> 4))) return;
        u->live = 1;
        u->at = s->now;
        u->phase = 0;
        u->length = 400 + ((((n->feedback * n->feedback) >> 10) * 900) >> 10);
        u->x = ss_held(p->x, 44564, 55050);
        u->y = ss_held(p->y, 24904, 40632);
        u->deep = 2 + ((3 * n->feedback + 512) >> 10);
    }
}

static inline void ss_move(ss_scene *s, ss_part *parts, int places, const ss_sound *n, int ms)
{
    int i;
    for (i = 0; i < SS_GHOSTS; i++) if (s->now - s->ghosts[i].at >= (unsigned)SS_GHOST_MS) s->ghosts[i].live = 0;
    if (s->tunnel.live && s->now - s->tunnel.at < (unsigned)s->tunnel.length) s->tunnel.phase += (unsigned)(ms * (s->ring ? 410 : 273));
    for (i = 0; i < places; i++) {
        ss_part *p = &parts[i];
        if (p->kind == SS_NONE) continue;
        if (p->hops && s->now - p->next < 0x80000000u) ss_hop(s, p, n);
        p->vy -= 3 * ms;                                   /* 3 scenes a second a second */
        p->x += (p->vx * ms * 67) >> 10;                   /* 1024ths a second to 65536ths */
        p->y += (p->vy * ms * 67) >> 10;
        if (p->y < 0) {
            p->y = 0;
            if (p->vy < -358 && p->kind != SS_SPARK) { p->vy = (-p->vy * 115) >> 8; p->vx = (p->vx * 179) >> 8; }
            else { p->vy = 0; p->vx = (p->vx * 205) >> 8; }
        }
        if (s->now - p->born >= (unsigned)p->life || p->x > 69468 || p->x < 22282) p->kind = SS_NONE;
    }
}

/* A step of the effect: a ring sprays sparks, a stutter throws blocks once a repeat, as long as the step lasts and
 * as often as the feedback lets it sound. Faster than ten a second the steps run together. */
static inline void ss_step(ss_scene *s, const ss_sound *n)
{
    int most, repeats = 1, at = n->delay_ms;
    s->ring = n->ring;
    if (!n->on || s->now - s->shown_at < 100u) return;
    s->shown++;
    s->shown_at = s->now;
    s->shot = 0;
    s->throw_at = s->now;
    if (n->ring) { s->left = 13; s->apart = 7; return; }
    most = 2 + ((6 * n->feedback + 512) >> 10);
    while (repeats < most && at + (n->delay_ms >> 3) < n->step_ms) { repeats++; at += n->delay_ms; }
    s->left = repeats;
    s->apart = n->delay_ms > 10 ? n->delay_ms : 10;
}

static inline void ss_fire(ss_scene *s, ss_part *parts, int places, const ss_sound *n)
{
    if (!n->on) s->left = 0;
    while (s->left > 0 && s->now - s->throw_at < 0x80000000u) {
        const int chance = ss_random(s);
        if (s->ring) {
            if (s->shot == 2 && chance < 31 + ((n->chaos * 77) >> 10)) ss_throw(s, parts, places, SS_CLAWD, n);
            ss_throw(s, parts, places, SS_SPARK, n);
        } else {
            int i = s->shot == 0 ? 6 : s->shot < 3 ? 5 - s->shot : 2;
            while (i--) ss_throw(s, parts, places, SS_BLOCK, n);
            if (chance < 90 + ((n->chaos * 90) >> 10)) ss_throw(s, parts, places, SS_CLAWD, n);
        }
        s->shot++;
        s->left--;
        s->throw_at += (unsigned)s->apart;
    }
}

/* The scene, `ms` later. parts: the caller's `places` places, all zero at the start, as the scene is. */
static inline void ss_run(ss_scene *s, ss_part *parts, int places, const ss_sound *n, int ms)
{
    const int loud = ss_held((n->level * 147) >> 14, 0, 256);
    if (!s->started) {
        s->started = 1;
        s->now = 1000u;
        s->steps = n->steps;
        s->shown_at = 0;
    }
    if (n->steps != s->steps) { s->steps = n->steps; ss_step(s, n); }
    ms = ss_held(ms, 0, 100);
    while (ms > 0) {
        const int part = ms < SS_TICK ? ms : SS_TICK;
        s->now += (unsigned)part;
        s->level -= (s->level * part * 7 + 255) >> 8;
        ss_fire(s, parts, places, n);
        ss_move(s, parts, places, n, part);
        ms -= part;
    }
    if (loud > s->level) s->level = loud;
}

/* How far open the tunnel is, 0 (shut) .. 256. */
static inline int ss_tunnel_open(const ss_scene *s)
{
    const ss_tunnel *u = &s->tunnel;
    const int age = (int)(s->now - u->at), left = u->length - age;
    int open;
    if (!u->live || age < 0 || left <= 0) return 0;
    open = age < 120 ? (age * 546) >> 8 : 256;
    return left < 140 ? ss_least(open, (left * 468) >> 8) : open;
}
/* Frame n (0 the outermost) of an open tunnel: how large it is against the whole picture, 4096 = as large. The
 * frames shrink by 0.62 each and rush outwards, about the tunnel's own spot. */
static inline int ss_tunnel_size(const ss_scene *s, int open, int n)
{
    const int f = (int)((s->tunnel.phase >> 8) & 255u);
    int size = open * 20;                                  /* 1.25 of the picture */
    size = (size * (256 + ((f * 122) >> 8) + ((f * f * 35) >> 16))) >> 8;     /* 0.62 ^ -f */
    while (n-- > 0) size = (size * 159) >> 8;
    return size;
}
/* Which of three colours frame n has: each keeps its own as it grows. */
static inline int ss_tunnel_colour(const ss_scene *s, int n)
{
    int c = n - (int)((s->tunnel.phase >> 16) & 255u) + 258;
    while (c >= 3) c -= 3;
    return c;
}
