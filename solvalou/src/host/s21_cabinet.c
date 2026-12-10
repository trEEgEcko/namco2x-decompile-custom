/*
 * s21_cabinet.c -- Solvalou's cabinet on a PC, each part a setting (the menu's "Cabinet" page, saved in sv21_controls.cfg).
 *
 * The game drives a row of 24 LIGHTS through three bytes it writes to the I/O MCU's shared RAM, 0xA000C0 / C2 / C4 (dpram[0x60..0x62],
 * a bit LOW = lit); found with the game's own EFFECT TEST (LED 1..4, DIRECT) and the attract mode's chase, which runs out from the
 * middle: [C0 bit 0..7][C2 bit 0..7][C4 bit 0..7], left to right. No vibration (the effect test has none). On a PC:
 *   Light bar      -> the 24 lights as the real cabinet shows them (arcade footage): a red bar behind a frosted diffuser under the
 *                     screen, the LEDs in six groups of four that glow as six soft blobs -- drawn in the strip under the picture
 *   Overhead panel -> the board's top 93 lines, which the deluxe cabinet projects onto a blue-lit panel above the screen, in the
 *                     strip above the picture (s21_glutil.c draws it)
 *   Mouse pointer  -> hidden over the game
 * and the look of the screen, any mix of:
 *   Screen shape  -> flat, curved out (a tube's bulge: corners in) or concave (the picture set back in a bowl: edges bow in)
 *   Screen filter -> CRT (scanlines + an RGB mask), plastic mirror (soft, a faint ghost), or both
 *   Glass glare   -> a soft reflection of a light on the glass
 * All drawn over the finished picture (ss22_host_game.overlay) with the fixed pipeline, like the rest of the host.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "eng_cfg.h"
#include "eng_ui.h"
#include "s21_board.h"
#include "s21_cabinet.h"
#include "s21_host.h"
#include "ss22_gl.h"

enum { R_POINTER, R_LIGHTS, R_OVERHEAD, R_SHAPE, R_STRENGTH, R_FILTER, R_GLARE, NROWS };
static const char *const keys[NROWS] = { "sv_hide_pointer", "sv_cabinet_lights", "sv_overhead_panel", "sv_screen_shape", "sv_shape_strength",
                                         "sv_screen_filter", "sv_glass_glare" };
static const char *const labels[NROWS] = { "Mouse pointer", "Light bar", "Overhead panel", "Screen shape", "Shape strength",
                                           "Screen filter", "Glass glare" };
static const int lo[NROWS] = { 0, 0, 0, 0, 1, 0, 0 }, hi[NROWS] = { 1, 1, 1, 2, 5, 3, 1 };
static int val[NROWS] = { 1, 1, 1, 0, 3, 0, 0 };   /* defaults: pointer hidden, the light bar and the overhead panel on, a flat clean screen */
static const char *const shapes[] = { "Flat", "Curved (bulges out)", "Concave (depth)" };
static const char *const filters[] = { "None", "CRT", "Plastic mirror", "CRT + mirror" };

void s21_cabinet_init(void)
{
    for (int i = 0; i < NROWS; i++) { int v = eng_cfg_int(keys[i], val[i]); val[i] = v < lo[i] ? lo[i] : v > hi[i] ? hi[i] : v; }
}
bool s21_cabinet_hide_pointer(void) { return val[R_POINTER]; }
bool s21_cabinet_overhead(void) { return val[R_OVERHEAD]; }
/* with the overhead panel or the light bar on, the main picture keeps the strips it has in a 4:3 picture (387 of 480 lines tall)
 * even in a wide window, where it would otherwise fill the height and leave them nowhere to go */
int s21_cabinet_strips(int h) { return (val[R_OVERHEAD] || val[R_LIGHTS]) ? (int)(h * 387.0 / 480.0 + 0.5) : h; }

static int nrows(void) { return NROWS; }
static bool enabled(int row) { return row != R_STRENGTH || val[R_SHAPE]; }
static void text(int row, char *label, size_t ln, char *value, size_t vn)
{
    snprintf(label, ln, "%s", labels[row]);
    switch (row) {
    case R_POINTER:  snprintf(value, vn, "%s", val[row] ? "Hidden" : "Shown"); break;
    case R_SHAPE:    snprintf(value, vn, "%s", shapes[val[row]]); break;
    case R_STRENGTH: snprintf(value, vn, "%d", val[row]); break;
    case R_FILTER:   snprintf(value, vn, "%s", filters[val[row]]); break;
    default:         snprintf(value, vn, "%s", val[row] ? "On" : "Off");
    }
}
static void change(int row, int dir)
{
    int v = val[row] + (dir < 0 ? -1 : 1);                       /* Enter / click steps forward, round */
    if (v > hi[row]) v = dir ? hi[row] : lo[row];
    if (v < lo[row]) v = lo[row];
    val[row] = v; eng_cfg_set_int(keys[row], v);
}
static void notes(void (*line)(const char *fmt, ...))
{
    line("Light bar: the red lights under the screen. Overhead panel: the top display, as the deluxe cabinet shows it.");
    line("Shape, filter and glare mix freely; concave sets the picture back.");
}
static const eng_ui_page page = { "Cabinet", 640, 170, 26, nrows, NULL, enabled, text, change, notes, 60 };
const eng_ui_page *s21_cabinet_page(void) { return &page; }

/* THE MESH: the picture's rectangle as a grid, bent by the shape; every layer (the picture, its ghost, the CRT mask) is drawn on it
 * so they all bend together. Texture coordinates: the picture's (u + du, v + dv, flipped: GL rows go up) or the mask's (u * us, v * vs). */
static int cx, cy, cw, ch;
static void mesh(bool pic, float du, float dv, float us, float vs, float r, float g, float b, float a, bool vignette)
{
    enum { GX = 32, GY = 24 };
    const int shape = val[R_SHAPE]; const float st = (float)val[R_STRENGTH];
    const float as = (float)cw / ch;
    for (int j = 0; j < GY; j++) {
        glBegin(GL_QUAD_STRIP);
        for (int i = 0; i <= GX; i++)
            for (int jj = j + 1; jj >= j; jj--) {
                const float u = (float)i / GX, v = (float)jj / GY, px = 2 * u - 1, py = 2 * v - 1;
                const float r2 = (px * px * as * as + py * py) / (as * as + 1);   /* 0 centre .. 1 corner */
                float s = 1;
                if (shape == 1) { const float k = 0.035f * st; s = (1 + k) / (1 + 2 * k * r2); }   /* bulge: corners pulled in */
                if (shape == 2) { const float k = 0.06f * st; s = 1 - k * (1 - r2); }             /* concave: edges' middles in, corners stay */
                const float sx = cx + cw * (0.5f + 0.5f * px * s), sy = cy + ch * (0.5f + 0.5f * py * s);
                float sh = 1;
                if (vignette && shape == 1) sh = 1.0f - 0.08f * st * r2 * r2;                       /* a tube: its edges darker */
                if (vignette && shape == 2) sh = 0.80f + 0.20f * (1 - 0.6f * r2) - 0.04f * st * (1 - r2);   /* a bowl: the far middle dimmer */
                glColor4f(r * sh, g * sh, b * sh, a);
                if (pic) glTexCoord2f(u + du, 1 - v - dv); else glTexCoord2f(u * us, v * vs);
                glVertex2f(sx, sy);
            }
        glEnd();
    }
}

static void quad(float x, float y, float w, float h) { glBegin(GL_QUADS); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd(); }

static void glare(void)
{
    const float gx = cx + cw * 0.27f, gy = cy + ch * 0.20f, rx = cw * 0.42f, ry = ch * 0.30f;
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(1, 1, 1, 0.10f); glVertex2f(gx, gy);
    glColor4f(1, 1, 1, 0);
    for (int i = 0; i <= 32; i++) { const float t = i * 6.2831853f / 32; glVertex2f(gx + rx * cosf(t), gy + ry * sinf(t)); }
    glEnd();
}

static GLuint pic_tex(int dh)                  /* the finished picture, copied out of the window */
{
    static GLuint tex; static int tw, th;
    if (!tex) glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (tw != cw || th != ch) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, cw, ch, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL); tw = cw; th = ch; }   /* (engine/gl_dyn.c has no glCopyTexImage2D) */
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, cx, dh - (cy + ch), cw, ch);
    return tex;
}

static GLuint mask_tex(void)                   /* the CRT: one RGB triad across, one scanline down (lit middle, dark gap) */
{
    static GLuint tex;
    if (tex) return tex;
    static const float prof[4] = { 0.55f, 0.92f, 1.0f, 0.92f };
    uint8_t px[4][3][4];
    for (int yy = 0; yy < 4; yy++)
        for (int xx = 0; xx < 3; xx++)
            for (int c = 0; c < 3; c++) { px[yy][xx][c] = (uint8_t)(255 * prof[yy] * (c == xx ? 1.0f : 0.72f)); px[yy][xx][3] = 255; }
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 3, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    return tex;
}

/* THE LIGHT BAR (arcade footage): under the screen, red, behind a frosted diffuser; its 24 LEDs sit in six groups of four, so a lit
 * group glows as one soft blob. Each LED fades over a few frames like a bulb. Drawn in the strip under the picture. */
static float lv[24];
static void disc(float x, float y, float r, float cr, float cg, float cb, float a)
{
    glBegin(GL_TRIANGLE_FAN); glColor4f(cr, cg, cb, a); glVertex2f(x, y); glColor4f(cr, cg * 0.4f, cb * 0.4f, 0);
    for (int t = 0; t <= 24; t++) { const float an = t * 6.2831853f / 24; glVertex2f(x + r * cosf(an), y + r * sinf(an)); }
    glEnd();
}
static void light_bar(float x, float y, float w, float bar)
{
    if (bar < 6) return;                       /* no strip under the picture (a wide window): nowhere to put it */
    const float bw = w * 0.62f, bh = bar * 0.55f, bx = x + (w - bw) / 2, by = y + (bar - bh) / 2;
    glColor4f(0.10f, 0.02f, 0.02f, 1); quad(bx, by, bw, bh);                 /* the unlit diffuser: a dark red strip */
    glColor4f(0.25f, 0.25f, 0.28f, 1); quad(bx, by - 2, bw, 2); quad(bx, by + bh, bw, 2);   /* its bezel edges */
    glEnable(GL_SCISSOR_TEST);                 /* the glow stays inside the diffuser, but a lit bar lights the bezel round it */
    int dw, dh; SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), &dw, &dh);
    glScissor((int)bx, dh - (int)(by + bh), (int)bw, (int)bh);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    const float gw = bw / 6;
    for (int i = 0; i < 24; i++) {
        if (lv[i] < 0.02f) continue;
        const float lx = bx + gw * (i / 4) + gw * (0.2f + 0.2f * (i % 4)), ly = by + bh / 2;
        disc(lx, ly, gw * 0.60f, 1.0f, 0.12f, 0.06f, 0.80f * lv[i]);          /* the diffused glow */
        disc(lx, ly, bh * 0.45f, 1.0f, 0.50f, 0.40f, 0.45f * lv[i]);          /* the hot spot behind the frosting */
    }
    glDisable(GL_SCISSOR_TEST);
    float sum = 0; for (int i = 0; i < 24; i++) sum += lv[i];
    if (sum > 0.1f) { glColor4f(1.0f, 0.08f, 0.04f, 0.05f * (sum / 24)); quad(bx - bh, by - bh, bw + 2 * bh, bh * 3); }   /* a faint red spill */
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
void s21_cabinet_overlay(int x, int y, int w, int h)
{
    const int cy0 = y, ch0 = h;
    for (int i = 0; i < 24; i++) {             /* [C0 bit 0..7][C2 bit 0..7][C4 bit 0..7], a bit low = lit */
        const bool on = val[R_LIGHTS] && !(g_s21.dpram[0x60 + i / 8] >> (i % 8) & 1);
        lv[i] = on ? 1.0f : lv[i] * 0.70f;
    }
    /* the main monitor's picture inside the 4:3 rectangle (s21_glutil.c: 640 x 387, letterboxed; SV_OVERHEAD=1 = the whole board) */
    if (!s21_full_board()) {                   /* as s21_glutil.c places it: as tall as fits, else as wide as fits (a wide window: bars at the sides) */
        int ih = s21_cabinet_strips(h), iw = (int)(ih * 640.0 / 387.0 + 0.5);
        if (iw > w) { iw = w; ih = (int)(w * 387.0 / 640.0 + 0.5); }
        x += (w - iw) / 2; y += (h - ih) / 2; w = iw; h = ih;
    }
    const bool look = val[R_SHAPE] || val[R_FILTER];
    if (!look && !val[R_GLARE] && !val[R_LIGHTS]) return;
    cx = x; cy = y; cw = w; ch = h;
    int dw, dh; SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), &dw, &dh);
    glViewport(0, 0, dw, dh);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, dw, dh, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_TEXTURE_2D); glDisable(GL_DEPTH_TEST); glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    if (look) {
        const GLuint pt = pic_tex(dh);
        const bool crt = val[R_FILTER] & 1, mirror = val[R_FILTER] & 2;
        glColor4f(0, 0, 0, 1); quad((float)x - 2, (float)y - 2, (float)w + 4, (float)h + 4);   /* the flat picture away (a little over: rounding can leave a row) */
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, pt);
        mesh(true, 0, 0, 0, 0, 1, 1, 1, 1, true);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (mirror) {                          /* the plastic mirror: soft (the picture again a pixel or two off), a faint ghost lower right */
            const float px = 1.5f / w, py = 1.5f / h;
            mesh(true, px, py, 0, 0, 1, 1, 1, 0.30f, true);
            mesh(true, -px, -py, 0, 0, 1, 1, 1, 0.25f, true);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            mesh(true, -6.0f / w, -7.0f / h, 0, 0, 0.75f, 0.85f, 1.0f, 0.14f, true);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        if (crt) {                             /* the mask multiplied in, then some of the picture added back: the tube's glow */
            glBindTexture(GL_TEXTURE_2D, mask_tex());
            glBlendFunc(GL_DST_COLOR, GL_ZERO);
            mesh(false, 0, 0, w / 3.0f, 240.0f, 1, 1, 1, 1, false);
            glBindTexture(GL_TEXTURE_2D, pt);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            mesh(true, 0, 0, 0, 0, 1, 1, 1, 0.22f, true);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        glDisable(GL_TEXTURE_2D);
    }
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (val[R_LIGHTS]) light_bar((float)x, (float)(y + h), (float)w, (float)(cy0 + ch0 - (y + h)));
    if (val[R_GLARE]) glare();
    glDisable(GL_BLEND); glColor4f(1, 1, 1, 1);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    { static int n = 0; const char *e = getenv("SV_OVLSHOT");   /* tests: the finished window (lights included) at that many overlay calls */
      if (e && ++n == atoi(e)) { int dw, dh; SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), &dw, &dh); eng_gl_write_ppm("ovlshot.ppm", dw, dh); } }
}
