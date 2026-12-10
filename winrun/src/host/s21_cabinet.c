/*
 * s21_cabinet.c -- Winning Run's cabinet on a PC: the menu's "Cabinet" page (saved in <set>_controls.cfg) and what it draws over the
 * picture (ss22_host_game.overlay):
 *   3D frame rate -> the DSP run faster than the board's: 2x or 4x
 *   Screen shape  -> flat, or curved like a tube (corners in)
 *   Screen filter -> CRT (scanlines + an RGB mask)
 *   Link lights   -> the link's status lights (engine/link_host.c) shown or hidden, whatever link.cfg says
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "eng_cfg.h"
#include "eng_ui.h"
#include "link_host.h"
#include "s21_cabinet.h"

enum { R_FPS, R_SHAPE, R_STRENGTH, R_FILTER, R_LIGHTS, NROWS };
static const char *const keys[NROWS] = { "wr_frame_rate", "wr_screen_shape", "wr_shape_strength", "wr_screen_filter", "wr_link_lights" };
static const char *const labels[NROWS] = { "3D frame rate", "Screen shape", "Shape strength", "Screen filter", "Link lights" };
static const int lo[NROWS] = { 0, 0, 1, 0, 0 }, hi[NROWS] = { 2, 1, 5, 1, 1 };
static int val[NROWS] = { 2, 0, 3, 0, 1 };           /* defaults: 60 3D pictures a second (the race is the same), a flat clean screen */

void s21_cabinet_init(void)
{
    for (int i = 0; i < NROWS; i++) if (keys[i]) { int v = eng_cfg_int(keys[i], val[i]); val[i] = v < lo[i] ? lo[i] : v > hi[i] ? hi[i] : v; }
    link_lights_hide(!val[R_LIGHTS]);
}
bool s21_cabinet_hide_pointer(void) { return true; }    /* a driving game: no pointer over the picture */
/* the 3D frame rate: the DSP run faster (s21_board.c): 2x or 4x the board's */
double s21_cabinet_dsp_speed(void) { return val[R_FPS] == 2 ? 4.0 : val[R_FPS] == 1 ? 2.0 : 1.0; }

/* the 3D frame rate is the Display page's row now (engine/eng_ui.h: eng_ui_set_rate3d), kept here as before (its key, old values too:
 * 1 = 2x reads as on); this page skips it -- its menu row r is the setting vis(r) */
static int vis(int row) { return row >= R_FPS ? row + 1 : row; }
int  s21_cabinet_rate3d_get(void) { return val[R_FPS] > 0; }
void s21_cabinet_rate3d_set(int on) { val[R_FPS] = on ? 2 : 0; eng_cfg_set_int(keys[R_FPS], val[R_FPS]); }
static int nrows(void) { return (link_host_on() ? NROWS : R_LIGHTS) - 1; }   /* the lights row only when linked */
static bool enabled(int row) { row = vis(row); return row != R_STRENGTH || val[R_SHAPE]; }
static void text(int row, char *label, size_t ln, char *value, size_t vn)
{
    row = vis(row);
    snprintf(label, ln, "%s", labels[row]);
    switch (row) {
    case R_FPS:      snprintf(value, vn, "%s", val[row] == 2 ? "4x (smoothest)" : val[row] == 1 ? "2x" : "Original"); break;
    case R_SHAPE:    snprintf(value, vn, "%s", val[row] ? "Curved (a tube)" : "Flat"); break;
    case R_STRENGTH: snprintf(value, vn, "%d", val[row]); break;
    case R_FILTER:   snprintf(value, vn, "%s", val[row] ? "CRT" : "None"); break;
    case R_LIGHTS:   snprintf(value, vn, "%s", val[row] ? "Shown" : "Hidden"); break;
    }
}
static void change(int row, int dir)
{
    row = vis(row);
    int v = val[row] + (dir < 0 ? -1 : 1);                       /* Enter / click steps forward, round */
    if (v > hi[row]) v = dir ? hi[row] : lo[row];
    if (v < lo[row]) v = lo[row];
    val[row] = v; eng_cfg_set_int(keys[row], v);
    if (row == R_LIGHTS) link_lights_hide(!v);
}
static void notes(void (*line)(const char *fmt, ...))
{
    line("Screen shape and filter: the look of the cabinet's monitor. (The 3D frame rate is on the Display page.)");
}
static const eng_ui_page page = { "Cabinet", 640, 170, 26, nrows, NULL, enabled, text, change, notes, 60 };
const eng_ui_page *s21_cabinet_page(void) { return &page; }

/* THE MESH: the picture's rectangle as a grid, bent by the shape; the picture and the CRT mask are drawn on it so they bend together.
 * Texture coordinates: the picture's (u, v flipped: GL rows go up) or the mask's (u * us, v * vs). */
static int cx, cy, cw, ch;
static void mesh(bool pic, float us, float vs, float a)
{
    enum { GX = 32, GY = 24 };
    const float k = val[R_SHAPE] ? 0.035f * (float)val[R_STRENGTH] : 0, as = (float)cw / ch;
    for (int j = 0; j < GY; j++) {
        glBegin(GL_QUAD_STRIP);
        for (int i = 0; i <= GX; i++)
            for (int jj = j + 1; jj >= j; jj--) {
                const float u = (float)i / GX, v = (float)jj / GY, px = 2 * u - 1, py = 2 * v - 1;
                const float r2 = (px * px * as * as + py * py) / (as * as + 1);   /* 0 centre .. 1 corner */
                const float s = (1 + k) / (1 + 2 * k * r2);                        /* a tube's bulge: corners pulled in */
                const float sh = pic ? 1.0f - 0.08f * (float)val[R_STRENGTH] * (k > 0) * r2 * r2 : 1;   /* its edges darker */
                glColor4f(sh, sh, sh, a);
                if (pic) glTexCoord2f(u, 1 - v); else glTexCoord2f(u * us, v * vs);
                glVertex2f(cx + cw * (0.5f + 0.5f * px * s), cy + ch * (0.5f + 0.5f * py * s));
            }
        glEnd();
    }
}
static void quad(float x, float y, float w, float h) { glBegin(GL_QUADS); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd(); }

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

void s21_cabinet_overlay(int x, int y, int w, int h)
{
    const bool look = val[R_SHAPE] || val[R_FILTER];
    if (!look) return;
    cx = x; cy = y; cw = w; ch = h;
    int dw, dh; SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), &dw, &dh);
    glViewport(0, 0, dw, dh);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, dw, dh, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_TEXTURE_2D); glDisable(GL_DEPTH_TEST); glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    {
        const GLuint pt = pic_tex(dh);
        glColor4f(0, 0, 0, 1); quad((float)x, (float)y, (float)w, (float)h);   /* the flat picture away */
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, pt);
        mesh(true, 0, 0, 1);
        if (val[R_FILTER]) {                   /* the mask multiplied in, then some of the picture added back: the tube's glow */
            glEnable(GL_BLEND);
            glBindTexture(GL_TEXTURE_2D, mask_tex());
            glBlendFunc(GL_DST_COLOR, GL_ZERO);
            mesh(false, w / 3.0f, 240.0f, 1);
            glBindTexture(GL_TEXTURE_2D, pt);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            mesh(true, 0, 0, 0.22f);
            glDisable(GL_BLEND);
        }
        glDisable(GL_TEXTURE_2D);
    }
    glColor4f(1, 1, 1, 1);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}
