/*
 * s21_video.c -- Winning Run (Namco System 21): the picture. See s21_video.h for the interface.
 *
 * The frame (MAME namcos21 screen_update, read for behaviour):
 *   the GPU's enable bit clear -> black
 *   every pixel = (gpu colour << 8 & 0xF00) | 0xFF (the backdrop); pri = palette-ext word 1 bits 8-10:
 *     5 (the title): the bitmap, then the visible 3D over it;   0 (test mode): the bitmap alone;
 *     else (the race): the 3D, then the bitmap over it.
 * The bitmap layer: 512 x 1024 pixels of 8 bits drawn by the GPU 68000, shown through its x / y scroll; pen 0xFF is clear,
 * 0x00 / 0x01 are shadows (a polygon pixel below moves to bank 0x4000 / 0x6000; over the backdrop they are plain pens), any other
 * pen is 0x1000 | (gpu colour << 8 & 0xF00) | pen. The GPU changes the scroll mid-frame (its raster interrupt): the board hands
 * over the frame's segments, each from a screen line on with the scroll it had there and the colour when it ended.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "s21_video.h"
#include "s21_video_int.h"
__attribute__((weak)) uint32_t s21_frame_no(void) { return 0; }

/* ---- the board's RAM (s21_video_bind) ---- */
static const uint16_t *v_pal, *v_palx;
static const uint8_t *v_vram;
static const int *v_on;
void s21_video_bind(const uint16_t *pal, const uint16_t *palext, const uint8_t *vram, const int *video_on)
{
    v_pal = pal; v_palx = palext; v_vram = vram; v_on = video_on;
}
bool s21_video_init(const char *romdir) { (void)romdir; return true; }

/* ---- the bitmap as the screen saw it: taken at the end of the visible lines (s21_video_bitmap_frame) ---- */
static uint8_t bm_vram[0x80000];
static s21_bmseg bm_seg[S21_H + 1];
static int bm_nseg;
void s21_video_bitmap_frame(const s21_bmseg *seg, int n)
{
    if (v_vram) memcpy(bm_vram, v_vram, sizeof bm_vram);
    if (n > S21_H + 1) n = S21_H + 1;
    memcpy(bm_seg, seg, sizeof *seg * (size_t)n); bm_nseg = n;
}

/* ---- the 3D rasteriser (namcos21_3d: 0x20 palettes, depth REVERSED) ---- */
#define FB (S21_W * S21_H)
#define PENMASK 0x1f00                                     /* 0x20 palettes (MAME namcos21_3d penmask) */
static uint16_t zbuf_a[FB], pens_a[FB], zbuf_b[FB], pens_b[FB];
static uint16_t *w_z = zbuf_a, *w_p = pens_a, *v_z = zbuf_b, *v_p = pens_b;      /* work / visible */
#define QMAX 16384
static s21_quad q_work[QMAX], q_vis[QMAX];   /* the frames' FRONT-FACING quads, for the GL picture (s21_video_gl.c) */
static uint16_t q_work_col[QMAX], q_vis_col[QMAX]; static int q_work_z[QMAX], q_vis_z[QMAX];
static int nq_work, nq_vis, nq_lost;
static bool sw3d = true;                     /* run the software rasteriser (the oracle); off = the GL picture draws the quads */
void s21_video_set_sw3d(bool on)
{
    if (on && !sw3d) for (int i = 0; i < FB; i++) { w_z[i] = v_z[i] = 0x8000; w_p[i] = v_p[i] = 0; }
    sw3d = on;
}

typedef struct { double x, y, z; } vtx;
typedef struct { double x, z; } edg;

static void scanline(const edg *e1, const edg *e2, int sy, uint16_t color, int zsort)
{
    if (e1->x > e2->x) { const edg *t = e1; e1 = e2; e2 = t; }
    uint16_t *dest = w_p + sy * S21_W, *zb = w_z + sy * S21_W;
    int x0 = (int)e1->x, x1 = (int)e2->x;
    if (x1 - x0) {
        if (x0 < 0) x0 = 0;
        if (x1 > S21_W) x1 = S21_W;
        for (int x = x0; x < x1; x++)
            if (zsort < zb[x]) { dest[x] = color; zb[x] = (uint16_t)zsort; }
    }
}
static void tri(const vtx *v0, const vtx *v1, const vtx *v2, uint16_t color, int zsort)
{
    for (;;) {
        if (v0->y > v1->y) { const vtx *t = v0; v0 = v1; v1 = t; }
        else if (v1->y > v2->y) { const vtx *t = v1; v1 = v2; v2 = t; }
        else break;
    }
    int ystart = (int)v0->y, yend = (int)v2->y, dy = yend - ystart;
    if (!dy) return;
    edg e1, e2;
    double dx2dy = (v2->x - v0->x) / dy, dz2dy = (v2->z - v0->z) / dy, dx1dy, dz1dy;
    e2.x = v0->x; e2.z = v0->z;
    int crop = -ystart;
    if (crop > 0) { e2.x += dx2dy * crop; e2.z += dz2dy * crop; }
    ystart = (int)v0->y; yend = (int)v1->y; dy = yend - ystart;
    if (dy) {
        e1.x = v0->x; e1.z = v0->z;
        dx1dy = (v1->x - v0->x) / dy; dz1dy = (v1->z - v0->z) / dy;
        crop = -ystart;
        if (crop > 0) { e1.x += dx1dy * crop; e1.z += dz1dy * crop; ystart = 0; }
        if (yend > S21_H) yend = S21_H;
        for (int y = ystart; y < yend; y++) {
            scanline(&e1, &e2, y, color, zsort);
            e2.x += dx2dy; e2.z += dz2dy; e1.x += dx1dy; e1.z += dz1dy;
        }
    }
    ystart = (int)v1->y; yend = (int)v2->y; dy = yend - ystart;
    if (dy) {
        e1.x = v1->x; e1.z = v1->z;
        dx1dy = (v2->x - v1->x) / dy; dz1dy = (v2->z - v1->z) / dy;
        crop = -ystart;
        if (crop > 0) { e1.x += dx1dy * crop; e1.z += dz1dy * crop; ystart = 0; }
        if (yend > S21_H) yend = S21_H;
        for (int y = ystart; y < yend; y++) {
            scanline(&e1, &e2, y, color, zsort);
            e2.x += dx2dy; e2.z += dz2dy; e1.x += dx1dy; e1.z += dz1dy;
        }
    }
}
void s21_video_quad(const s21_quad *q)
{
    { static int no3d = -1; if (no3d < 0) no3d = getenv("WR_NO3D") != NULL; if (no3d) return; }   /* tests: the bitmap alone */
    const int64_t c1 = (int64_t)(q->sx[1] - q->sx[0]) * (q->sy[2] - q->sy[0]) - (int64_t)(q->sy[1] - q->sy[0]) * (q->sx[2] - q->sx[0]);
    const int64_t c2 = (int64_t)(q->sx[3] - q->sx[2]) * (q->sy[0] - q->sy[2]) - (int64_t)(q->sy[3] - q->sy[2]) * (q->sx[0] - q->sx[2]);
    if (c1 >= 0 && c2 >= 0) return;                         /* back-facing */
    uint16_t color = (uint16_t)(0x2000 | (q->color & 0xff));             /* polygon palettes from 0x2000 (0x20 palettes: no half bit) */
    int zsort = 0;
    for (int i = 0; i < 4; i++) zsort += q->z[i];
    zsort /= 4;
    if (zsort < 0) zsort = 0;
    color = (uint16_t)(color + (zsort >> 2 & PENMASK));    /* depth cue, reversed: palette set 0 near, higher sets further away */
    vtx v[4];
    for (int i = 0; i < 4; i++) { v[i].x = S21_W / 2 + q->sx[i]; v[i].y = S21_H / 2 + q->sy[i]; v[i].z = q->z[i]; }
    if (sw3d) {
        tri(&v[0], &v[1], &v[2], color, zsort);
        tri(&v[2], &v[3], &v[0], color, zsort);
    }
    if (nq_work < QMAX) { q_work[nq_work] = *q; q_work_col[nq_work] = color; q_work_z[nq_work] = zsort; nq_work++; }
    else nq_lost++;
}
void s21_video_swap(void)
{
    uint16_t *t;
    t = w_z; w_z = v_z; v_z = t;
    t = w_p; w_p = v_p; v_p = t;
    if (sw3d) for (int i = 0; i < FB; i++) { w_z[i] = 0x8000; w_p[i] = 0; }
    memcpy(q_vis, q_work, sizeof q_work[0] * nq_work); memcpy(q_vis_col, q_work_col, sizeof q_work_col[0] * nq_work);
    memcpy(q_vis_z, q_work_z, sizeof q_work_z[0] * nq_work);
    nq_vis = nq_work; nq_work = 0;
}
int s21_video_quads_last(void) { return nq_vis; }
const s21_quad *s21v_vis_quads(int *n, const uint16_t **col, const int **z) { *n = nq_vis; *col = q_vis_col; *z = q_vis_z; return q_vis; }
int s21v_quads_lost(void) { return nq_lost; }

/* ---- the frame ---- */
static uint16_t pens[FB];
static uint8_t bmpen[FB], rgb[FB * 3], layer[FB];   /* bmpen: the bitmap's pen per pixel (0xFF clear); layer: 0 backdrop, 1 bitmap, 8 3D */
static uint16_t bmbase[S21_H];                       /* per line: 0x1000 | colour bank */
static int frame_on, frame_pri;

static void bitmap_pens(void)                        /* bmpen / bmbase from the frame's segments */
{
    int k = 0;
    for (int y = 0; y < S21_H; y++) {
        while (k + 1 < bm_nseg && bm_seg[k + 1].line <= y) k++;
        const s21_bmseg *g = bm_nseg ? &bm_seg[k] : NULL;
        const int ys = g ? g->ys - g->line : 0, xs = g ? g->xs & 0xFF : 0;
        bmbase[y] = (uint16_t)(0x1000 | ((g ? g->color : 0) << 8 & 0xF00));
        const uint8_t *src = &bm_vram[((ys + y) & 0x3FF) * 0x200];
        for (int x = 0; x < S21_W; x++) bmpen[y * S21_W + x] = src[(x + xs) & 0x1FF];
    }
}
static inline void bitmap_mix(uint16_t *d, uint8_t pen, uint16_t base)
{
    switch (pen) {
    case 0xFF: break;
    case 0x00: *d = (*d != (base ^ 0x10FF)) ? (uint16_t)(0x4000 | (*d & 0x1FFF)) : (uint16_t)(base & 0xF00); break;
    case 0x01: *d = (*d != (base ^ 0x10FF)) ? (uint16_t)(0x6000 | (*d & 0x1FFF)) : (uint16_t)((base & 0xF00) | 1); break;
    default: *d = (uint16_t)(base | pen); break;
    }
}

void s21_video_begin_frame(void) {}

static void compose(void)
{
    memset(layer, 0, sizeof layer);
    frame_on = v_on && *v_on;
    if (!frame_on) { for (int i = 0; i < FB; i++) pens[i] = 0xFFFF; return; }   /* (0xFFFF: black) */
    bitmap_pens();
    frame_pri = v_palx ? (v_palx[1] >> 8) & 7 : 2;
    for (int y = 0; y < S21_H; y++) for (int x = 0; x < S21_W; x++) pens[y * S21_W + x] = (uint16_t)((bmbase[y] ^ 0x1000) | 0xFF);
    const bool d3 = frame_pri != 0, under = frame_pri != 5;       /* the 3D shown; under the bitmap */
    if (d3 && under) for (int i = 0; i < FB; i++) if (v_p[i]) { pens[i] = v_p[i]; layer[i] = 8; }
    for (int i = 0; i < FB; i++) { const uint16_t was = pens[i]; bitmap_mix(&pens[i], bmpen[i], bmbase[i / S21_W]); if (pens[i] != was) layer[i] = 1; }
    if (d3 && !under) for (int i = 0; i < FB; i++) if (v_p[i]) { pens[i] = v_p[i]; layer[i] = 8; }
}
static void to_rgb(void)
{
    for (int i = 0; i < FB; i++) {
        uint8_t *o = rgb + i * 3;
        if (pens[i] == 0xFFFF) { o[0] = o[1] = o[2] = 0; continue; }
        const int p = pens[i] & 0x7FFF;
        const uint16_t m = v_pal[p], x = v_palx[p];
        o[0] = (uint8_t)(m >> 8); o[1] = (uint8_t)m; o[2] = (uint8_t)x;    /* xBRG_888: R = main high, G = main low, B = ext low */
    }
}

/* ---- the GL picture's CPU half (see s21_video_gl.c): per board pixel the pen with no polygon there (R,G) and what a polygon
 * pixel becomes (B,A): 0xFFFF the polygon's pen, 0xFFFE / 0xFFFD its shadow bank 0x4000 / 0x6000, else that pen. */
static uint8_t gl2d[FB * 4] __attribute__((aligned(16))), palrgb[0x8000 * 3];
static uint16_t gl_pritab[16];
static void prepare_gl(bool composed)
{
    if (!composed) { frame_on = v_on && *v_on; if (frame_on) { bitmap_pens(); frame_pri = v_palx ? (v_palx[1] >> 8) & 7 : 2; } }
    if (!frame_on) return;
    uint32_t *o = (uint32_t *)gl2d;
    for (int i = 0; i < FB; i++) {
        const uint16_t base = bmbase[i / S21_W], bg = (uint16_t)((base ^ 0x1000) | 0xFF); const uint8_t p = bmpen[i];
        uint16_t nod = bg, op;
        bitmap_mix(&nod, p, base);
        if (frame_pri == 0) op = nod;                                          /* no 3D */
        else if (frame_pri == 5) op = 0xFFFF;                                  /* the 3D over the bitmap */
        else op = p == 0xFF ? 0xFFFF : p == 0x00 ? 0xFFFE : p == 0x01 ? 0xFFFD : (uint16_t)(base | p);
        o[i] = (uint32_t)nod | (uint32_t)op << 16;
    }
    for (int p = 0; p < 0x8000; p++) {
        const uint16_t m = v_pal[p], x = v_palx[p];
        palrgb[p * 3 + 0] = (uint8_t)(m >> 8); palrgb[p * 3 + 1] = (uint8_t)m; palrgb[p * 3 + 2] = (uint8_t)x;
    }
}
const uint8_t *s21v_gl2d(void) { return gl2d; }
int s21v_gl2d_w(void) { return S21_W; }
const uint8_t *s21v_palrgb(void) { return palrgb; }
const uint16_t *s21v_pritab(void) { return gl_pritab; }
int s21v_video_on(void) { return frame_on; }
int s21v_zmix(void) { return 0; }
void s21_video_set_wide_extra(int e) { (void)e; }               /* (the 2D stays the board's 496: no widescreen 2D on this board) */

void s21_video_end_frame(int mode)
{
    if (mode & S21_OUT_SW) { compose(); to_rgb(); }
    if (mode & S21_OUT_GL) prepare_gl(mode & S21_OUT_SW);
}

const uint8_t *s21_video_rgb(void) { return rgb; }
const uint16_t *s21_video_pens(void) { return pens; }
const uint8_t *s21_video_layers(void) { return layer; }
bool s21_video_write_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    fprintf(f, "P6\n%d %d\n255\n", S21_W, S21_H);
    fwrite(rgb, 1, sizeof rgb, f);
    fclose(f);
    return true;
}
