/* TIME CRISIS 2'S OWN COPY of namco-2x-systems engine/eng_ui.c (copied 2026-10-05). TC2 is independent of the System 22 project: change it here. */
/*
 * eng_ui.c -- see eng_ui.h. The panel is Rave Racer's (raverace/src/rr_ui.c), made game-independent: the pages are
 * tables of callbacks, and the File / Display / Audio pages every game shares live here.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <SDL.h>
#include "eng_gl.h"

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_IMPLEMENTATION
#define NK_SDL_GL2_IMPLEMENTATION
#include "../../third_party/nuklear.h"
#include "../../third_party/nuklear_sdl_gl2.h"
#include "eng_nk_style.h"                      /* our fork: the amber selected row, the volume boxes on the keys */
#include "eng_nk_click.h"                      /* our fork: quick clicks / touchpad taps */

#include "eng_ui.h"
#include "eng_crosshair.h"
#include "ss22_input.h"
#include "eng_cfg.h"
#include "eng_vsync.h"
#include "eng_display.h"

#define MAXPAGES 8
static struct nk_context *ctx;
static SDL_Window *uwin;
static bool open_, quit_req, restart_req;
static struct nk_font *big_font[3];            /* larger copies of the default font (20 / 28 / 40): the subtitles */
const struct nk_user_font *eng_ui_font_big(float h)   /* the largest of them no taller than h window units (else the smallest) */
{ struct nk_font *f = big_font[0]; for (int i = 1; i < 3; i++) if (big_font[i] && big_font[i]->handle.height <= h) f = big_font[i]; return f ? &f->handle : NULL; }
static float ui_scale = 1.0f;                 /* drawable pixels per window unit (HiDPI) */
static const eng_ui_page *pages[MAXPAGES];
static int npages;
static int tab, row;                          /* the page (category) and its selected row */
static bool kb_moved;                         /* keep the selected row in view after a key */
static void (*cap_cb)(SDL_Scancode, void *);
static bool (*input_cap_cb)(const SDL_Event *, void *);
static void *cap_u;

static int cyc(int v, int d, int n) { return ((v + d) % n + n) % n; }

/* ---- File ------------------------------------------------------------------ */
static int file_n(void) { return 3; }
static bool file_val(int r) { (void)r; return false; }
static void file_text(int r, char *l, size_t ln, char *v, size_t vn)
{
    (void)vn; *v = 0;
    snprintf(l, ln, "%s", r == 0 ? "Resume" : r == 1 ? "Restart" : "Exit");
}
static int confirm;                           /* (experimental menu) 1 = "Restart?", 2 = "Exit?" asked over the menu */
static void file_change(int r, int dir)
{
    if (dir != 0) return;
    if (r == 0) open_ = false;
    else confirm = r;                         /* asked first (a pad's A is easy to press twice): confirm_yes() does it */
}
static void confirm_yes(void)
{
    if (confirm == 1) { restart_req = true; quit_req = true; }    /* power-cycle: the host re-launches the program */
    else if (confirm == 2) quit_req = true;
    confirm = 0;
}
static void file_notes(void (*line)(const char *fmt, ...))
{
    line("Resume: back to the game.  Restart: switch the machine off and on again.");
    line("Exit: close the program. Settings are saved as soon as they are changed.");
}
static const eng_ui_page page_file = { "Game", 220, 0, 0, file_n, file_val, NULL, file_text, file_change, file_notes };

int s23_depth_on(void); void s23_depth_set(int on);     /* src/s23_render.c: exact depth */
int s23_smooth_on(void); void s23_smooth_set(int on);   /* src/s23_render.c: motion smoothing */
extern int s23_out_net, s23_out_rumble, s23_out_lamps;                  /* src/s23_out.c: the recoil outputs */
void s23_out_set_net(int on), s23_out_set_rumble(int on), s23_out_set_lamps(int on);
extern int s23_pic_c404, s23_pic_gamma, s23_pic_bright;   /* src/s23_render.c: the picture adjustments */
extern int s23_first_person; int s23_game_has_view(void); int s23_game_mounted_gun(void); int s23_game_no_smooth(void); int s23_game_no_depth(void); int s23_game_has_fx(void);   /* src/s23_render.c: Gunmen Wars' fighter view */
static void bar(char *v, size_t vn, int val, int lo, int hi, const char *txt)   /* "[######----] txt": where val sits in lo..hi */
{
    char b[11]; const int k = (val - lo) * 10 / (hi - lo);
    for (int i = 0; i < 10; i++) b[i] = i < k ? '#' : '-';
    b[10] = 0; snprintf(v, vn, "[%s] %s", b, txt);
}
/* ---- Display: the choices of engine/eng_display.h ------------------------------ */
enum { D_WIDE, D_MODE, D_SIZE, D_RES, D_ASPECT, D_SCALING, D_HUD, D_FPS, D_TEXF, D_ANISO, D_FX, D_SMOOTH, D_DEPTH, D_C404, D_GAMMA, D_BRIGHT, D_VIEW, D_CROSS, D_XIMG, D_FLASH, D_OUTNET, D_LAMPS, D_RUMBLE, D_N };   /* D_CROSS.. last: only light-gun games show them */
/* the rows THIS game shows (each game its own: Fighter view only where the game has it, the crosshair for an aimed gun, the shot flash and
 * the recoil / lamp outputs only for a light gun) -- the page's row r is vis[r] */
static int vis[D_N], nvis;
static int disp_n(void)
{
    nvis = 0;
    for (int d = 0; d < D_N; d++) {
        if (d == D_VIEW && !s23_game_has_view()) continue;
        if (d == D_SMOOTH && s23_game_no_smooth()) continue;
        if (d == D_DEPTH && s23_game_no_depth()) continue;
        if (d == D_FX && !s23_game_has_fx()) continue;                 /* (only a game that names its effect sprites: Rapid River) */          /* (off for good in this game) */
        if (d >= D_CROSS && !g_eng_disp_light_gun) continue;
        if (d >= D_FLASH && s23_game_mounted_gun()) continue;
        if (d == D_OUTNET || d == D_LAMPS || d == D_RUMBLE) continue;   /* (on the Controls page now, with the gun) */
        vis[nvis++] = d;
    }
    return nvis;
}
static int vrow(int r) { if (!nvis) disp_n(); return r >= 0 && r < nvis ? vis[r] : D_N; }
static bool disp_enabled(int r)
{
    r = vrow(r);
    if (r == D_SIZE) return g_eng_disp.winmode == 0;
    if (r == D_ASPECT) return !g_eng_disp.wide;
    if (r == D_HUD) return g_eng_disp.wide;
    if (r == D_ANISO) return g_eng_disp.tex_filter == 2 || g_eng_disp.tex_filter == 4;     /* anisotropy rides on the trilinear modes */
    if (r == D_XIMG) return g_eng_disp.crosshair;
    if (r == D_VIEW) return s23_game_has_view();
    return true;
}
static void disp_text(int r, char *l, size_t ln, char *v, size_t vn)
{
    *v = 0; *l = 0; r = vrow(r);
    switch (r) {
    case D_WIDE:    snprintf(l, ln, "Widescreen"); snprintf(v, vn, "%s", g_eng_disp.wide ? "ON (fill the window)" : "OFF (4:3)"); break;
    case D_MODE:    snprintf(l, ln, "Window mode"); snprintf(v, vn, "%s", eng_disp_winmode_name(g_eng_disp.winmode)); break;
    case D_SIZE:    snprintf(l, ln, "Window size");
                    snprintf(v, vn, "%dx  (%d x %d)", g_eng_disp.scale, eng_disp_win_w(g_eng_disp.scale), eng_disp_win_h(g_eng_disp.scale)); break;
    case D_RES:     snprintf(l, ln, "Resolution"); eng_disp_res_label(g_eng_disp.res_w, g_eng_disp.res_h, v, vn); break;
    case D_ASPECT:  snprintf(l, ln, "Aspect ratio"); snprintf(v, vn, "%s", eng_disp_aspect_name(g_eng_disp.aspect)); break;
    case D_SCALING: snprintf(l, ln, "Scaling"); snprintf(v, vn, "%s", eng_disp_scaling_name(g_eng_disp.scaling)); break;
    case D_HUD:     snprintf(l, ln, "Widescreen HUD"); snprintf(v, vn, "%s", g_eng_disp.hud_edges ? "at the screen edges" : "original (4:3 centre)"); break;
    case D_TEXF:    snprintf(l, ln, "3D texture filter"); snprintf(v, vn, "%s", g_eng_disp.tex_filter == 4 ? "Sharp trilinear (3D only)" : g_eng_disp.tex_filter == 3 ? "Sharp bilinear (3D only)" : g_eng_disp.tex_filter == 2 ? "Trilinear (3D only)" : g_eng_disp.tex_filter ? "Bilinear (3D only)" : "Off (arcade)"); break;
    case D_ANISO:   snprintf(l, ln, "Anisotropic filter"); if (g_eng_disp.tex_aniso) snprintf(v, vn, "%dx", g_eng_disp.tex_aniso); else snprintf(v, vn, "Off"); break;
    case D_FX:      snprintf(l, ln, "Effects (water spray, foam)"); snprintf(v, vn, "%s", g_eng_disp.fx_filter ? "Smooth (2D effects only)" : "Off (arcade)"); break;
    case D_FPS:     snprintf(l, ln, "Screen refresh"); snprintf(v, vn, "%s", eng_vsync_rate_name(g_eng_disp.fps)); break;
    case D_SMOOTH:  snprintf(l, ln, "Motion smoothing (100+ fps)"); snprintf(v, vn, "%s", s23_smooth_on() ? "ON (in-between pictures, +8 ms lag)" : "OFF (as the arcade)"); break;
    case D_DEPTH:   snprintf(l, ln, "Depth"); snprintf(v, vn, "%s", s23_depth_on() ? "exact (no z-fighting)" : "arcade sorting"); break;
    case D_C404:    { char t[48]; snprintf(t, sizeof t, s23_pic_c404 == 100 ? "100%% (the board's table)" : s23_pic_c404 ? "%d%%" : "0%% (as MAME)", s23_pic_c404);
                      snprintf(l, ln, "Arcade gamma"); bar(v, vn, s23_pic_c404, 0, 100, t); break; }
    case D_GAMMA:   { char t[32]; snprintf(t, sizeof t, "%.2f%s", s23_pic_gamma / 100.0, s23_pic_gamma == 100 ? " (neutral)" : s23_pic_gamma > 100 ? " (brighter mids)" : " (darker mids)");
                      snprintf(l, ln, "Gamma"); bar(v, vn, s23_pic_gamma, 50, 200, t); break; }
    case D_BRIGHT:  { char t[32]; snprintf(t, sizeof t, "%d%%%s", s23_pic_bright, s23_pic_bright == 100 ? " (neutral)" : "");
                      snprintf(l, ln, "Brightness"); bar(v, vn, s23_pic_bright, 50, 150, t); break; }
    case D_VIEW:    snprintf(l, ln, "Fighter view"); snprintf(v, vn, "%s", !s23_game_has_view() ? "(not in this game)" : s23_first_person ? "first person (your fighter hidden)" : "behind your fighter"); break;
    case D_CROSS:   snprintf(l, ln, "Crosshair"); snprintf(v, vn, "%s", g_eng_disp.crosshair ? "ON" : "OFF"); break;
    case D_XIMG:    snprintf(l, ln, "Crosshair image"); snprintf(v, vn, eng_xhair_count() ? "%s" : "%s (no PNG in crosshairs/)", eng_xhair_name()); break;
    case D_FLASH:   snprintf(l, ln, "Gun shot flash"); if (ss22_input_gun_flash() == 100) snprintf(v, vn, "100%% (as the arcade)"); else if (ss22_input_gun_flash()) snprintf(v, vn, "%d%%", ss22_input_gun_flash()); else snprintf(v, vn, "OFF (no white flash)"); break;
    case D_OUTNET:  snprintf(l, ln, "Recoil outputs (Hook of the Reaper)"); snprintf(v, vn, "%s", s23_out_net ? "ON (tcp port 8000)" : "OFF"); break;
    case D_LAMPS:   snprintf(l, ln, "Lamp outputs (lamp0-7)"); snprintf(v, vn, "%s", s23_out_lamps ? "ON" : "OFF (recoil only)"); break;
    case D_RUMBLE:  snprintf(l, ln, "Pad rumble on recoil"); snprintf(v, vn, "%s", s23_out_rumble ? "ON" : "OFF"); break;
    }
}
static void disp_change(int r, int dir)
{
    if (!disp_enabled(r)) return;
    r = vrow(r);
    const int d = dir ? dir : 1;
    switch (r) {
    case D_WIDE:    eng_disp_set_wide(!g_eng_disp.wide); break;
    case D_MODE:    eng_disp_set_winmode(cyc(g_eng_disp.winmode, d, 3)); break;
    case D_SIZE:    eng_disp_set_scale(cyc(g_eng_disp.scale - 1, d, 4) + 1); break;
    case D_RES: {
        int i = 0, n = eng_disp_res_count(), w, h;
        for (int k = 0; k < n; k++) { eng_disp_res_get(k, &w, &h); if (w == g_eng_disp.res_w && h == g_eng_disp.res_h) i = k; }
        eng_disp_res_get(cyc(i, d, n), &w, &h);
        eng_disp_set_res(w, h);
        break; }
    case D_ASPECT:  eng_disp_set_aspect(cyc(g_eng_disp.aspect, d, 4)); break;
    case D_SCALING: eng_disp_set_scaling(cyc(g_eng_disp.scaling, d, 3)); break;
    case D_HUD:     eng_disp_set_hud_edges(!g_eng_disp.hud_edges); break;
    case D_FPS:     eng_disp_set_fps(eng_vsync_rate_step(g_eng_disp.fps, d)); break;
    case D_TEXF:    { static const int ord[5] = { 0, 1, 3, 2, 4 }; int i = 0; for (int k = 0; k < 5; k++) if (ord[k] == g_eng_disp.tex_filter) i = k;   /* Off, Bilinear, Sharp bilinear, Trilinear, Sharp trilinear */
                      eng_disp_set_texfilter(ord[cyc(i, d, 5)]); break; }
    case D_ANISO:   { static const int lv[5] = { 0, 2, 4, 8, 16 }; int i = 0; for (int k = 0; k < 5; k++) if (lv[k] == g_eng_disp.tex_aniso) i = k;
                      eng_disp_set_texaniso(lv[cyc(i, d, 5)]); break; }
    case D_FX:      eng_disp_set_fx(!g_eng_disp.fx_filter); break;
    case D_SMOOTH:  s23_smooth_set(!s23_smooth_on()); eng_cfg_set_int("motion_smooth", s23_smooth_on()); break;
    case D_DEPTH:   s23_depth_set(!s23_depth_on()); eng_cfg_set_int("depth", s23_depth_on()); break;
    case D_C404:    s23_pic_c404 = dir ? s23_pic_c404 + 10 * dir : (s23_pic_c404 >= 100 ? 0 : s23_pic_c404 + 10);     /* Left/Right 10% steps, Enter cycles */
                    if (s23_pic_c404 < 0) s23_pic_c404 = 0; if (s23_pic_c404 > 100) s23_pic_c404 = 100; eng_cfg_set_int("pic_c404", s23_pic_c404); break;
    case D_GAMMA:   s23_pic_gamma = dir ? s23_pic_gamma + 5 * dir : (s23_pic_gamma >= 200 ? 50 : s23_pic_gamma + 5);    /* 0.05 steps */
                    if (s23_pic_gamma < 50) s23_pic_gamma = 50; if (s23_pic_gamma > 200) s23_pic_gamma = 200; eng_cfg_set_int("pic_gamma", s23_pic_gamma); break;
    case D_BRIGHT:  s23_pic_bright = dir ? s23_pic_bright + 5 * dir : (s23_pic_bright >= 150 ? 50 : s23_pic_bright + 5); /* 5% steps */
                    if (s23_pic_bright < 50) s23_pic_bright = 50; if (s23_pic_bright > 150) s23_pic_bright = 150; eng_cfg_set_int("pic_bright", s23_pic_bright); break;
    case D_VIEW:    s23_first_person = !s23_first_person; eng_cfg_set_int("first_person", s23_first_person); break;
    case D_CROSS:   eng_disp_set_crosshair(!g_eng_disp.crosshair); break;
    case D_XIMG:    eng_xhair_step(d); break;
    case D_FLASH:   ss22_input_flash_step(dir); break;
    case D_OUTNET:  s23_out_set_net(!s23_out_net); break;
    case D_LAMPS:   s23_out_set_lamps(!s23_out_lamps); break;
    case D_RUMBLE:  s23_out_set_rumble(!s23_out_rumble); break;
    }
}
static void labelf(nk_flags align, const char *fmt, ...)
{
    char b[160];
    va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    nk_label(ctx, b, align);
}
static void disp_notes(void (*line)(const char *fmt, ...))
{
    int rw, rh, ow, oh;
    eng_disp_render_size(&rw, &rh);
    SDL_GL_GetDrawableSize(uwin, &ow, &oh);
    line("Rendering %d x %d  ->  window %d x %d.", rw, rh, ow, oh);
    line("Resolution is the render size: the window keeps its own size.");
    if (g_eng_disp.wide) line("Widescreen: more of the scene at the sides.");
    line("Screen refresh: how often the picture goes to the monitor. The game always makes 60 frames a second: above 60 each one is shown again (none are made up), below 60 some are skipped.");
}
static const eng_ui_page page_display = { "Display", 580, 220, 26, disp_n, NULL, disp_enabled, disp_text, disp_change, disp_notes };

/* ---- Audio ------------------------------------------------------------------- */
extern int g_c352_gain_music, g_c352_gain_fx, g_c352_gain_voice;   /* c352.c: the music, effects and speech gains (percent) */
static int aud_n(void) { return 4; }                  /* Volume, Music, Effects, Voice (the experimental menu draws each as a bar) */
static int *aud_ptr(int r) { return r == 1 ? &g_c352_gain_music : r == 3 ? &g_c352_gain_voice : &g_c352_gain_fx; }
static void aud_set(int r, int v)
{
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    if (r == 0) { eng_disp_set_volume(v); return; }
    *aud_ptr(r) = v; eng_cfg_set_int(r == 1 ? "music_volume" : r == 3 ? "voice_volume" : "effects_volume", v);
}
static int aud_get(int r) { return r == 0 ? g_eng_disp.volume : *aud_ptr(r); }
static void aud_text(int r, char *l, size_t ln, char *v, size_t vn)
{
    snprintf(l, ln, "%s", r == 0 ? "Volume" : r == 1 ? "Music volume" : r == 2 ? "Effects volume" : "Voice volume"); snprintf(v, vn, "%d%%", aud_get(r));
}
static void aud_change(int r, int dir)
{
    int v = aud_get(r) + (dir ? dir * 5 : 10);
    if (v > 100) v = dir ? 100 : 0;                          /* Enter wraps 100 -> mute */
    aud_set(r, v);
}
static void aud_notes(void (*line)(const char *fmt, ...))
{
    line("Left / Right: 5%% steps (hold to slide).  Select: +10%%, from 100%% back to mute.");
}
static const eng_ui_page page_audio = { "Audio", 300, 120, 26, aud_n, NULL, NULL, aud_text, aud_change, aud_notes };

/* ---- the panel ------------------------------------------------------------------- */
/* THE EXPERIMENTAL MENU (namco2x-experimental): a console-style screen over the paused game instead of the menu bar -- the pages
 * down the left (the categories), the chosen page's rows on the right, its notes under them, the buttons at the bottom. Sized
 * to the window (laid out for 1280 x 720 and scaled: a 4K screen gets three times the size), with its own font (Poppins). The
 * pages are the same tables of callbacks (eng_ui_page): the game's own pages appear here as they are.
 *   pad   D-pad / left stick move (held: repeat), A select, B back (on the categories: close), LB / RB category, Start / R3 close
 *   keys  arrows, Enter / Space select, Backspace back, Esc close, Tab / PgUp / PgDn category
 *   mouse click a category or a row (the arrows step the value), the wheel scrolls */
static int focus;                             /* 0 = the categories, 1 = the rows */
static float scroll_y, scroll_to;             /* the rows' scroll (window units) and where it is going */
static int pad_mode = -1;                     /* the button hints: 1 = a pad's, 0 = the keyboard's (the last one used) */
static int rep_k = -1; static Uint32 rep_t;   /* a held D-pad direction / stick: the step repeats */
static char ui_title[64];
static int nrows(int t) { return pages[t]->nrows(); }
static bool has_value(int t, int r) { return pages[t]->has_value ? pages[t]->has_value(r) : true; }
static bool row_enabled(int t, int r) { return pages[t]->enabled ? pages[t]->enabled(r) : true; }
static bool is_audio(int t) { return pages[t] == &page_audio; }

void eng_ui_add_page(const eng_ui_page *p) { if (npages < MAXPAGES) pages[npages++] = p; }

/* ENG_UI_DUMP=1 (tests: menu audits): every page's rows as text to the log, once, the first time the menu is drawn */
static void ui_dump(void)
{
    static int done; if (done || !getenv("ENG_UI_DUMP")) return; done = 1;
    for (int t = 0; t < npages; t++) {
        const int n = pages[t]->nrows ? pages[t]->nrows() : 0;
        fprintf(stderr, "[UIDUMP] == %s (%d rows)\n", pages[t]->name, n);
        for (int r = 0; r < n; r++) { char l[160] = "", v[200] = ""; if (pages[t]->text) pages[t]->text(r, l, sizeof l, v, sizeof v); fprintf(stderr, "[UIDUMP] %s | %s | %s\n", pages[t]->name, l, v); }
    }
}

/* ---- the fonts: the classic one (the link lights, the online windows, the subtitles' big ones -- as before) and Poppins at the
 * menu's scale, baked again when the window's size changes the scale ------------------------------------------------------- */
#include "eng_pad.h"
static struct nk_font *f_classic, *f_head, *f_title, *f_body, *f_small, *f_key;
static float S = 1.0f, baked_s = -1.0f, baked_dpi = -1.0f;   /* S: window units per 1280 x 720 unit (the fonts' scale: the layout follows it) */
static float ui_px(float h) { return h * ui_scale; }
/* POPPINS from fonts/ beside the program (SDL_GetBasePath), else from fonts/ in the current folder: kept in memory for the next
 * bakes. Not built into the program: a large block of font data inside a new, unsigned .exe added to Windows Defender's suspicion
 * (Behavior:Win32/DefenseEvasion.A!ml on a resolution change, the user's test). Missing: the classic font everywhere */
static void *ttf_data[3]; static size_t ttf_size[3]; static int ttf_tried;
static void ttf_load(void)
{
    if (ttf_tried) return; ttf_tried = 1;
    static const char *const names[3] = { "Poppins-Regular.ttf", "Poppins-Medium.ttf", "Poppins-Bold.ttf" };
    char *base = SDL_GetBasePath();
    for (int k = 0; k < 3; k++) {
        const char *dirs[2] = { base ? base : "", "" };
        for (int d = 0; d < 2 && !ttf_data[k]; d++) {
            char path[1024]; snprintf(path, sizeof path, "%sfonts/%s", dirs[d], names[k]);
            FILE *f = fopen(path, "rb"); if (!f) continue;
            fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET);
            if (n > 0 && n < (8 << 20)) { ttf_data[k] = malloc((size_t)n); if (ttf_data[k] && fread(ttf_data[k], 1, (size_t)n, f) == (size_t)n) ttf_size[k] = (size_t)n; else { free(ttf_data[k]); ttf_data[k] = NULL; } }
            fclose(f);
        }
        if (!ttf_data[k]) fprintf(stderr, "[UI] fonts/%s not found beside the program: the menu uses the classic font\n", names[k]);
    }
    if (base) SDL_free(base);
}
static void bake_fonts(float s)
{
    if (baked_s > 0) { glDeleteTextures(1, &sdl.ogl.font_tex); nk_font_atlas_clear(&sdl.atlas); }
    struct nk_font_atlas *atlas;
    struct nk_font_config cfg = nk_font_config(0);
    nk_sdl_font_stash_begin(&atlas);
    f_classic = nk_font_atlas_add_default(atlas, ui_px(15), &cfg);
    { static const float bs[3] = { 20, 28, 40 }; for (int i = 0; i < 3; i++) big_font[i] = nk_font_atlas_add_default(atlas, ui_px(bs[i]), &cfg); }   /* the subtitles' (src/s23_subs.c) */
    static const nk_rune ranges[] = { 0x0020, 0x00FF, 0x2013, 0x2014, 0x2022, 0x2022, 0x2026, 0x2026, 0 };
    struct nk_font_config pc = nk_font_config(0);
    pc.range = ranges; pc.oversample_h = 2; pc.oversample_v = 1;
    ttf_load();
    #define PFONT(k, h) (ttf_data[k] ? nk_font_atlas_add_from_memory(atlas, ttf_data[k], ttf_size[k], ui_px((h) * s < 12.f ? 12.f : (h) * s), &pc) \
                                     : nk_font_atlas_add_default(atlas, ui_px((h) * s < 13.f ? 13.f : (h) * s), &cfg))
    f_head  = PFONT(2, 38);
    f_title = PFONT(2, 27);
    f_body  = PFONT(1, 23);
    f_small = PFONT(0, 18);
    f_key   = PFONT(2, 15);
    #undef PFONT
    nk_sdl_font_stash_end();
    struct nk_font *all[] = { f_classic, big_font[0], big_font[1], big_font[2], f_head, f_title, f_body, f_small, f_key };
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) all[i]->handle.height /= ui_scale;
    nk_style_set_font(ctx, &f_classic->handle);
    baked_s = s; baked_dpi = ui_scale; S = s;
}
/* the scale for this window: 1280 x 720 = 1 (the smaller of the two ratios), not below 0.6 (a 640 x 480 window), in 5% steps.
 * The fonts are baked again only with the menu OPEN and the window's size settled for half a second -- never in the same moment
 * as a display-mode change (an exclusive fullscreen's resolution): the layout keeps the fonts' scale until then */
static float pend_s = -1.0f, pend_dpi = -1.0f; static Uint32 pend_t;
static void ui_rescale(bool force)
{
    int ww, wh, ow, oh;
    SDL_GetWindowSize(uwin, &ww, &wh); SDL_GL_GetDrawableSize(uwin, &ow, &oh);
    float d = ww > 0 ? (float)ow / ww : 1.0f; if (d < 1.0f) d = 1.0f;
    float s = (float)ww / 1280.f < (float)wh / 720.f ? (float)ww / 1280.f : (float)wh / 720.f;
    if (s < 0.6f) s = 0.6f;
    { const char *e = getenv("ENG_UI_SCALE"); if (e && atof(e) > 0) s = (float)atof(e); }   /* tests */
    s = (float)(int)(s * 20.f + 0.5f) / 20.f;
    if (s == baked_s && d == baked_dpi) { pend_s = -1.0f; return; }
    const Uint32 now = SDL_GetTicks();
    if (s != pend_s || d != pend_dpi) { pend_s = s; pend_dpi = d; pend_t = now; }   /* (still changing: wait from now) */
    if (force || (open_ && SDL_TICKS_PASSED(now, pend_t + 500))) { ui_scale = d; bake_fonts(s); S = s; pend_s = -1.0f; }
}

bool eng_ui_init(SDL_Window *win, const char *title)
{
    snprintf(ui_title, sizeof ui_title, "%s", title ? title : "");
    uwin = win;
    ctx = nk_sdl_init(win);
    if (!ctx) return false;
    /* HiDPI: draw at the drawable's density, lay out in window units (the backend's mouse coordinates are window units) */
    int ww, wh, ow, oh;
    SDL_GetWindowSize(win, &ww, &wh);
    SDL_GL_GetDrawableSize(win, &ow, &oh);
    ui_scale = ww > 0 ? (float)ow / ww : 1.0f;
    if (ui_scale < 1.0f) ui_scale = 1.0f;
    ui_rescale(true);
    eng_nk_style_highlight(ctx);
    /* the three every game shares come first; the game's pages are added after */
    if (npages == 0) { pages[npages++] = &page_file; pages[npages++] = &page_display; pages[npages++] = &page_audio; }
    else {                                     /* pages were added before init: put the standard ones in front */
        const eng_ui_page *g[MAXPAGES]; int n = npages;
        memcpy(g, pages, sizeof g);
        npages = 0;
        pages[npages++] = &page_file; pages[npages++] = &page_display; pages[npages++] = &page_audio;
        for (int i = 0; i < n && npages < MAXPAGES; i++) pages[npages++] = g[i];
    }
    tab = 0; row = 0; focus = 1;
    if (getenv("ENG_UI_OPEN")) {               /* tests: open on a page at startup, "<page>[:<row>[:<focus>]]" */
        int p = 1, r = 0, f = 1; sscanf(getenv("ENG_UI_OPEN"), "%d:%d:%d", &p, &r, &f);
        eng_ui_goto(p, r); focus = f != 0; open_ = true;
    }
    return true;
}
void eng_ui_shutdown(void) { if (ctx) nk_sdl_shutdown(); ctx = NULL; }
bool eng_ui_is_open(void) { return open_; }
bool eng_ui_quit_requested(void) { return quit_req; }
bool eng_ui_restart_requested(void) { return restart_req; }
void eng_ui_set_open(bool on) {
    if (on && !open_) { tab = 0; row = 0; focus = 1; scroll_y = scroll_to = 0; }   /* opens on Game > Resume */
    open_ = on; cap_cb = NULL; confirm = 0; rep_k = -1;
    if (input_cap_cb) { input_cap_cb(NULL, cap_u); input_cap_cb = NULL; }
    if (on && row >= nrows(tab)) row = 0;
}
void eng_ui_input_begin(void) { if (ctx) { nk_input_begin(ctx); nkc_begin(); } }
void eng_ui_input_end(void)   { if (ctx) nk_input_end(ctx); }
void eng_ui_capture_key(void (*cb)(SDL_Scancode, void *), void *u) { input_cap_cb = NULL; cap_cb = cb; cap_u = u; }
void eng_ui_capture_input(bool (*cb)(const SDL_Event *, void *), void *u) { cap_cb = NULL; input_cap_cb = cb; cap_u = u; }
bool eng_ui_capturing(void) { return cap_cb != NULL || input_cap_cb != NULL; }
#define MAXLAYERS 4
static const eng_ui_layer *layers[MAXLAYERS]; static int nlayers;
void eng_ui_add_layer(const eng_ui_layer *l) { if (nlayers < MAXLAYERS) layers[nlayers++] = l; }
static bool layer_modal(void) { for (int i = 0; i < nlayers; i++) if (layers[i]->modal && layers[i]->modal()) return true; return false; }
void eng_ui_goto(int p, int r) { if (p >= 0 && p < npages) { tab = p; row = r; } }

/* one navigation step from the keyboard, a pad or a hat */
enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_TABPREV, K_TABNEXT, K_CLOSE };
static void nav(int k)
{
    if (confirm) {                                   /* "Restart?" / "Exit?": select = yes, back = no */
        if (k == K_OK) confirm_yes(); else if (k == K_BACK || k == K_CLOSE) confirm = 0;
        return;
    }
    const int n = nrows(tab);
    switch (k) {
    case K_UP:    if (focus) row = row <= 0 ? n - 1 : row - 1; else { tab = cyc(tab, -1, npages); row = 0; scroll_y = scroll_to = 0; } break;
    case K_DOWN:  if (focus) row = row >= n - 1 ? 0 : row + 1; else { tab = cyc(tab, +1, npages); row = 0; scroll_y = scroll_to = 0; } break;
    case K_LEFT:  if (!focus) break;
                  if (n > 0 && has_value(tab, row) && row_enabled(tab, row)) pages[tab]->change(row, -1); else focus = 0; break;
    case K_RIGHT: if (!focus) { if (n > 0) focus = 1; break; }
                  if (n > 0 && has_value(tab, row) && row_enabled(tab, row)) pages[tab]->change(row, +1); break;
    case K_OK:    if (!focus) { if (n > 0) focus = 1; break; }
                  if (n > 0 && row_enabled(tab, row)) pages[tab]->change(row, 0); break;
    case K_BACK:  if (focus) focus = 0; else open_ = false; break;
    case K_CLOSE: open_ = false; break;
    case K_TABPREV: tab = cyc(tab, -1, npages); row = 0; scroll_y = scroll_to = 0; break;
    case K_TABNEXT: tab = cyc(tab, +1, npages); row = 0; scroll_y = scroll_to = 0; break;
    }
    if (row >= nrows(tab)) row = nrows(tab) > 0 ? nrows(tab) - 1 : 0;
    if (row < 0) row = 0;
    kb_moved = true;
}
void eng_ui_nav(char c)
{
    static const char keys[] = "udlrobpnx";
    static const int code[] = { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_TABPREV, K_TABNEXT, K_CLOSE };
    const char *p = strchr(keys, c);
    if (p && *p) nav(code[p - keys]);
}

bool eng_ui_event(SDL_Event *e)
{
    if (!ctx) return false;
    for (int i = 0; i < nlayers; i++)                    /* a layer first (the chat box, the lobby window's keys) */
        if (layers[i]->event && layers[i]->event(e, open_)) return true;
    if (!open_) return false;
    if (input_cap_cb) {
        if (input_cap_cb(e, cap_u)) input_cap_cb = NULL;
        return true;
    }
    if (cap_cb) {                                        /* the next key is the new binding */
        if (e->type == SDL_KEYDOWN && !e->key.repeat) {
            void (*cb)(SDL_Scancode, void *) = cap_cb; cap_cb = NULL;
            cb(e->key.keysym.scancode == SDL_SCANCODE_ESCAPE ? SDL_SCANCODE_UNKNOWN : e->key.keysym.scancode, cap_u);
        } else if (e->type == SDL_CONTROLLERBUTTONDOWN && e->cbutton.button == SDL_CONTROLLER_BUTTON_B) {
            void (*cb)(SDL_Scancode, void *) = cap_cb; cap_cb = NULL;
            cb(SDL_SCANCODE_UNKNOWN, cap_u);
        }
        return true;
    }
    if (layer_modal()) {                                 /* a layer's window has the keyboard: only the mouse goes on to Nuklear */
        if (e->type != SDL_KEYDOWN && e->type != SDL_KEYUP && e->type != SDL_TEXTINPUT && e->type != SDL_CONTROLLERBUTTONDOWN) nk_sdl_handle_event(e);
        return true;
    }
    int k = -1;
    if (e->type == SDL_KEYDOWN) {
        pad_mode = 0;
        const bool rep = e->key.repeat;                  /* held arrows repeat; the rest do not */
        switch (e->key.keysym.scancode) {
        case SDL_SCANCODE_UP: k = K_UP; break;
        case SDL_SCANCODE_DOWN: k = K_DOWN; break;
        case SDL_SCANCODE_LEFT: k = K_LEFT; break;
        case SDL_SCANCODE_RIGHT: k = K_RIGHT; break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!rep) k = K_OK; break;
        case SDL_SCANCODE_BACKSPACE: if (!rep) k = K_BACK; break;
        case SDL_SCANCODE_ESCAPE: if (!rep) k = confirm ? K_BACK : K_CLOSE; break;
        case SDL_SCANCODE_TAB: if (!rep) k = (e->key.keysym.mod & KMOD_SHIFT) ? K_TABPREV : K_TABNEXT; break;
        case SDL_SCANCODE_PAGEUP: if (!rep) k = K_TABPREV; break;
        case SDL_SCANCODE_PAGEDOWN: if (!rep) k = K_TABNEXT; break;
        default: break;
        }
    } else if (e->type == SDL_CONTROLLERBUTTONDOWN) {
        pad_mode = 1;
        switch (e->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: k = K_UP; break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: k = K_DOWN; break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: k = K_LEFT; break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: k = K_RIGHT; break;
        case SDL_CONTROLLER_BUTTON_A: k = K_OK; break;
        case SDL_CONTROLLER_BUTTON_B: k = K_BACK; break;
        case SDL_CONTROLLER_BUTTON_START: case SDL_CONTROLLER_BUTTON_RIGHTSTICK: k = confirm ? K_BACK : K_CLOSE; break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: k = K_TABPREV; break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: k = K_TABNEXT; break;
        default: break;
        }
        if (k >= K_UP && k <= K_RIGHT) { rep_k = k; rep_t = SDL_GetTicks() + 380; }   /* held: repeats (eng_ui_draw) */
    } else if (e->type == SDL_CONTROLLERBUTTONUP) {
        const int b = e->cbutton.button;
        if (b == SDL_CONTROLLER_BUTTON_DPAD_UP || b == SDL_CONTROLLER_BUTTON_DPAD_DOWN || b == SDL_CONTROLLER_BUTTON_DPAD_LEFT || b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) rep_k = -1;
        return true;
    } else if (e->type == SDL_JOYHATMOTION && !SDL_GameControllerFromInstanceID(e->jhat.which)) {   /* raw sticks: the hat navigates
                                                         * (a game controller's D-pad is also its joystick's hat: one press, one step -- as engine/eng_ui.c) */
        pad_mode = 1;
        if (e->jhat.value & SDL_HAT_UP) k = K_UP; else if (e->jhat.value & SDL_HAT_DOWN) k = K_DOWN;
        else if (e->jhat.value & SDL_HAT_LEFT) k = K_LEFT; else if (e->jhat.value & SDL_HAT_RIGHT) k = K_RIGHT;
        if (k >= 0) { rep_k = k; rep_t = SDL_GetTicks() + 380; } else rep_k = -1;
    }
    else if (e->type == SDL_CONTROLLERAXISMOTION && (e->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX || e->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY)) {
        /* the LEFT STICK navigates as the d-pad does -- one step per push, repeating while held */
        static int held[2]; const int ax = e->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY, v = e->caxis.value;
        const int dir = v > 20000 ? 1 : v < -20000 ? -1 : 0;
        if (dir && dir != held[ax]) { k = ax ? (dir > 0 ? K_DOWN : K_UP) : (dir > 0 ? K_RIGHT : K_LEFT); pad_mode = 1; rep_k = k; rep_t = SDL_GetTicks() + 380; }
        if (v > -12000 && v < 12000) { if (held[ax]) rep_k = -1; held[ax] = 0; } else if (dir) held[ax] = dir;
    }
    if (k >= 0) { nav(k); return true; }
    if (e->type == SDL_CONTROLLERAXISMOTION) return true;   /* (the sticks do not move the game while the menu is open) */
    if (e->type == SDL_KEYDOWN || e->type == SDL_KEYUP) return true;   /* the game does not see keys while open */
    if (e->type == SDL_MOUSEMOTION || e->type == SDL_MOUSEBUTTONDOWN) pad_mode = 0;
    nkc_event(e);                                        /* mouse (a quick click held a frame: eng_nk_click.h) */
    return true;
}

/* ---- drawing ---------------------------------------------------------------- */
static char notes_buf[16][192]; static int notes_n;
static void note_collect(const char *fmt, ...)       /* what a page's notes() calls: the lines, kept for the panel under the rows */
{
    if (notes_n >= 16) return;
    va_list ap; va_start(ap, fmt); vsnprintf(notes_buf[notes_n], sizeof notes_buf[0], fmt, ap); va_end(ap);
    notes_n++;
}

static char hint_text[96]; static int hint_left;
void eng_ui_set_hint(const char *text, int frames) { snprintf(hint_text, sizeof hint_text, "%s", text ? text : ""); hint_left = frames; }

/* a few centred lines in a box over the picture (the twin-cabinet link's power-on wait, src/s23_c422.c; our fork) */
void eng_ui_draw_message(const char *const *lines, int n)
{
    if (!ctx || n <= 0) return;
    int ww, wh; SDL_GetWindowSize(uwin, &ww, &wh);
    const float w = 600 < ww - 16 ? 600.0f : (float)ww - 16, h = 24.0f + (float)n * 22;
    if (nk_begin(ctx, "linkwait", nk_rect(((float)ww - w) / 2, ((float)wh - h) / 2, w, h), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BORDER | NK_WINDOW_NO_INPUT)) {
        nk_layout_row_dynamic(ctx, 18, 1);
        for (int i = 0; i < n; i++) nk_label(ctx, lines[i], NK_TEXT_CENTERED);
    }
    nk_end(ctx);
    nk_sdl_render(NK_ANTI_ALIASING_ON);
}

/* THE LINK LIGHTS (our fork; src/s23_c422.c s23_c422_lights, drawn as Tokyo Wars' and Rave Racer's engine/link_lights_nk.h): "LINK" and one
 * light per cabinet, 1 = left (red player), 2 = right (blue player), while the menu is closed. true = drawn */
/* a game with more cabinets (Gunmen Wars, gunwars/src/gw_link.c) sets this: n lights, cabinet k's kind / lit, *self = this one (0-based) */
int (*eng_link_lights_n)(int kind[8], int lit[8], int *self, int *n);
static bool draw_link_lights(void)
{
    int s23_c422_lights(int kind[2], int lit[2]), s23_c422_link_right(void);
    int kind[8], lit[8], self = -1, n = 2;
    const int pos = eng_link_lights_n ? eng_link_lights_n(kind, lit, &self, &n) : s23_c422_lights(kind, lit);
    if (!pos || n < 1) return false;
    if (n > 8) n = 8;
    int ww, wh; SDL_GetWindowSize(uwin, &ww, &wh);
    const float bw = 24, bh = 20, lw = 36, w = lw + (float)n * (bw + 4) + 20, h = bh + 14;
    const float x = pos == 1 || pos == 4 ? 6.0f : pos == 3 || pos == 6 ? (float)ww - w - 6 : ((float)ww - w) / 2;
    const float y = pos >= 4 ? 6.0f : (float)wh - h - 6;
    if (nk_begin(ctx, "linklights", nk_rect(x, y, w, h), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_NO_INPUT)) {
        static const struct nk_color col[] = { { 60, 130, 255, 255 }, { 40, 200, 70, 255 }, { 255, 165, 0, 255 }, { 215, 35, 35, 255 }, { 85, 85, 85, 255 } };
        struct nk_command_buffer *cv = nk_window_get_canvas(ctx);
        const struct nk_user_font *f = ctx->style.font;
        const int right = s23_c422_link_right();
        nk_layout_row_begin(ctx, NK_STATIC, bh, n + 1);
        nk_layout_row_push(ctx, lw);
        nk_label(ctx, "LINK", NK_TEXT_LEFT);
        for (int cab = 0; cab < n; cab++) {                      /* cabinet 1 (left) first */
            const int i = self >= 0 ? cab : (cab == 1) == (right != 0) ? 0 : 1;   /* (two-light games: 0 = this one) */
            nk_layout_row_push(ctx, bw);
            struct nk_rect r;
            if (!nk_widget(&r, ctx)) continue;
            struct nk_color c = col[kind[i]];
            if (!lit[i]) c = nk_rgba(c.r / 3, c.g / 3, c.b / 3, 255);
            nk_fill_rect(cv, r, 3, c);
            if (self >= 0 ? cab == self : i == 0) nk_stroke_rect(cv, r, 3, 2, nk_rgb(255, 255, 255));
            char t[4]; const int len = snprintf(t, sizeof t, "%d", cab + 1);
            const float tw = f->width(f->userdata, f->height, t, len);
            nk_draw_text(cv, nk_rect(r.x + (r.w - tw) / 2, r.y + (r.h - f->height) / 2, tw + 2, f->height), t, len, f, c, nk_rgb(255, 255, 255));
        }
        nk_layout_row_end(ctx);
    }
    nk_end(ctx);
    return true;
}

/* the colours */
#define C_DIM      nk_rgba(4, 6, 12, 205)
#define C_PANEL    nk_rgba(20, 25, 36, 236)
#define C_SIDE     nk_rgba(12, 15, 23, 210)
#define C_LINE     nk_rgba(255, 255, 255, 22)
#define C_ACCENT   nk_rgb(245, 170, 35)
#define C_ACCENT_H nk_rgb(255, 200, 90)
#define C_TEXT     nk_rgb(238, 240, 245)
#define C_SUB      nk_rgb(150, 158, 175)
#define C_OFF      nk_rgb(88, 94, 108)
#define C_DARK     nk_rgb(14, 14, 18)
static struct nk_command_buffer *cv;
static const struct nk_user_font *FH(const struct nk_font *f) { return &f->handle; }
static float tw(const struct nk_font *f, const char *t, int n) { return f->handle.width(f->handle.userdata, f->handle.height, t, n); }
/* text in a box: align 0 left, 1 centre, 2 right; cut with an ellipsis when it does not fit; returns the width drawn */
static float text_in(const struct nk_font *f, float x, float y, float w, float h, const char *t, struct nk_color c, int align)
{
    char b[256]; int n = (int)strlen(t); if (n > 250) n = 250;
    memcpy(b, t, (size_t)n); b[n] = 0;
    float W = tw(f, b, n);
    if (W > w && w > 0) {
        const char *ell = ttf_data[0] ? "\xE2\x80\xA6" : "...";   /* (the classic font has no ellipsis character) */ const float ew = tw(f, ell, 3);
        while (n > 0 && tw(f, b, n) + ew > w) { n--; while (n > 0 && (b[n] & 0xC0) == 0x80) n--; }   /* (whole UTF-8 characters) */
        while (n > 0 && b[n - 1] == ' ') n--;
        memcpy(b + n, ell, 3); n += 3; b[n] = 0; W = tw(f, b, n);
    }
    const float xx = align == 1 ? x + (w - W) / 2 : align == 2 ? x + w - W : x;
    nk_draw_text(cv, nk_rect(xx, y + (h - f->handle.height) / 2, W + 2, f->handle.height), b, n, FH(f), nk_rgba(0, 0, 0, 0), c);
    return W;
}
/* (the rounding at most 40% of the short side, as engine/eng_console.h ecm_box: at half of it -- the scroll bar's thumb, 4 wide with a
 * radius of 2 -- the two arcs meet with no straight edge between them and the anti-aliased fill left thin light seams inside the box) */
static void box(float x, float y, float w, float h, float r, struct nk_color c)
{
    const float m = (w < h ? w : h) * 0.4f; if (r > m) r = m; if (r < 0) r = 0;
    nk_fill_rect(cv, nk_rect(x, y, w, h), r, c);
}
static void tri(float cx, float cy, float s, int dir, struct nk_color c)   /* dir -1 = pointing left, +1 right */
{
    nk_fill_triangle(cv, cx + dir * s * 0.6f, cy, cx - dir * s * 0.45f, cy - s * 0.7f, cx - dir * s * 0.45f, cy + s * 0.7f, c);
}
static bool clicked(struct nk_rect r) { return nk_input_is_mouse_click_in_rect(&ctx->input, NK_BUTTON_LEFT, r); }
static bool hovered(struct nk_rect r) { return nk_input_is_mouse_hovering_rect(&ctx->input, r); }

/* a button hint at the bottom: a pad's round button (A green, B red, X blue, Y yellow), a shoulder (LB / RB), a key cap or the
 * arrows; then its label. Returns the width used */
static float hint_glyph(float x, float cy, const char *g, const char *label)
{
    const float u = S, gh = 30 * u;
    float w = 0;
    struct nk_color fill = nk_rgb(225, 228, 235), ink = C_DARK;
    if (!strcmp(g, "A")) fill = nk_rgb(96, 184, 72); else if (!strcmp(g, "B")) fill = nk_rgb(214, 66, 58);
    else if (!strcmp(g, "X")) fill = nk_rgb(64, 132, 220); else if (!strcmp(g, "Y")) fill = nk_rgb(232, 190, 50);
    if (strlen(g) == 1 && strchr("ABXY", g[0])) {
        nk_fill_circle(cv, nk_rect(x, cy - gh / 2, gh, gh), fill);
        text_in(f_key, x, cy - gh / 2, gh, gh, g, nk_rgb(255, 255, 255), 1); w = gh;
    } else if (!strcmp(g, "<>")) {                       /* the left / right arrows (a D-pad's or the keys') */
        for (int d = -1; d <= 1; d += 2) { box(x + (d > 0 ? gh + 4 * u : 0), cy - gh / 2, gh, gh, 6 * u, fill); tri(x + (d > 0 ? gh + 4 * u : 0) + gh / 2, cy, 9 * u, d, ink); }
        w = 2 * gh + 4 * u;
    } else {
        const float kw = tw(f_key, g, (int)strlen(g)) + 18 * u;
        box(x, cy - gh / 2, kw < gh ? gh : kw, gh, 7 * u, fill);
        text_in(f_key, x, cy - gh / 2, kw < gh ? gh : kw, gh, g, ink, 1); w = kw < gh ? gh : kw;
    }
    w += 10 * u;
    w += text_in(f_small, x + w, cy - gh / 2, 400 * u, gh, label, C_SUB, 0);
    return w + 30 * u;
}
static float hint_width(const char *g, const char *label)   /* (the same as drawn, to right-align the row) */
{
    const float u = S, gh = 30 * u;
    float w = strlen(g) == 1 && strchr("ABXY", g[0]) ? gh : !strcmp(g, "<>") ? 2 * gh + 4 * u : (tw(f_key, g, (int)strlen(g)) + 18 * u < gh ? gh : tw(f_key, g, (int)strlen(g)) + 18 * u);
    return w + 10 * u + tw(f_small, label, (int)strlen(label)) + 30 * u;
}

/* a value drawn as a bar: the Audio volumes, and the Display page's "[######----] text" values */
static bool bar_value(const char *v, float *frac, const char **rest)
{
    if (v[0] != '[') return false;
    const char *e = strchr(v, ']'); if (!e || e - v != 11) return false;
    int k = 0; for (const char *p = v + 1; p < e; p++) { if (*p == '#') k++; else if (*p != '-') return false; }
    *frac = k / 10.0f; *rest = e[1] == ' ' ? e + 2 : e + 1; return true;
}

/* the menu's body: categories, rows, notes, hints */
static void draw_menu(int ww, int wh)
{
    const float u = S;
    const float M = 36 * u, headH = 70 * u, footH = 46 * u;
    const float sideW = (ww > wh * 1.5f ? 300 : 250) * u;
    const float bodyY = M + headH + 14 * u, bodyH = (float)wh - bodyY - M - footH - 10 * u;
    const struct nk_rect full = nk_rect(0, 0, (float)ww, (float)wh);
    const bool mouse_ok = !confirm && !layer_modal();

    box(0, 0, (float)ww, (float)wh, 0, C_DIM);                              /* the paused game, dimmed */

    /* the header: the game's name, an amber stroke under it, PAUSED on the right */
    text_in(f_head, M, M, (float)ww - 2 * M - 200 * u, headH - 12 * u, ui_title[0] ? ui_title : "Menu", C_TEXT, 0);
    box(M, M + headH - 8 * u, 90 * u, 4 * u, 2 * u, C_ACCENT);
    box(M + 96 * u, M + headH - 7 * u, (float)ww - 2 * M - 96 * u, 2 * u, 1 * u, C_LINE);
    text_in(f_small, (float)ww - M - 220 * u, M, 220 * u, headH - 12 * u, "PAUSED", C_SUB, 2);

    /* THE CATEGORIES (the pages) */
    box(M, bodyY, sideW, bodyH, 12 * u, C_SIDE);
    const float itH = 56 * u, itGap = 6 * u;
    for (int t = 0; t < npages; t++) {
        const float y = bodyY + 12 * u + t * (itH + itGap);
        if (y + itH > bodyY + bodyH) break;
        const struct nk_rect r = nk_rect(M + 10 * u, y, sideW - 20 * u, itH);
        const bool sel = t == tab, hov = mouse_ok && hovered(r);
        if (sel && !focus) box(r.x, r.y, r.w, r.h, 9 * u, C_ACCENT);
        else if (sel) { box(r.x, r.y, r.w, r.h, 9 * u, nk_rgba(255, 255, 255, 18)); box(r.x, r.y + 10 * u, 5 * u, r.h - 20 * u, 2 * u, C_ACCENT); }
        else if (hov) box(r.x, r.y, r.w, r.h, 9 * u, nk_rgba(255, 255, 255, 10));
        text_in(sel ? f_title : f_body, r.x + 22 * u, r.y, r.w - 34 * u, r.h, pages[t]->name, sel && !focus ? C_DARK : sel ? C_TEXT : C_SUB, 0);
        if (mouse_ok && clicked(r)) { if (tab != t) { tab = t; row = 0; scroll_y = scroll_to = 0; } focus = 0; }
    }

    /* THE PAGE: its name, the rows (scrolling), its notes under them */
    const float px = M + sideW + 22 * u, pw = (float)ww - px - M;
    box(px, bodyY, pw, bodyH, 12 * u, C_PANEL);
    const eng_ui_page *pg = pages[tab];
    const int n = nrows(tab);
    text_in(f_title, px + 28 * u, bodyY + 14 * u, pw - 56 * u, 44 * u, pg->name, C_TEXT, 0);
    notes_n = 0; if (pg->notes) pg->notes(note_collect);
    /* the notes, wrapped to the panel: each line in as many lines as it needs */
    static char wrapped[40][256]; int nw = 0;
    const float noteW = pw - 56 * u;
    /* the pages break their notes for the old narrow dropdown: a line that does not end a sentence goes on in the next one */
    static char para[16][768]; int np = 0;
    for (int i = 0; i < notes_n; i++) {
        const size_t L = strlen(notes_buf[i]), pl = np ? strlen(para[np - 1]) : 0;
        if (np && L && pl && !strchr(".!?:)", para[np - 1][pl - 1]) && notes_buf[i][0] >= 'a' && notes_buf[i][0] <= 'z' && pl + 1 + L < sizeof para[0]) {
            para[np - 1][pl] = ' '; memcpy(para[np - 1] + pl + 1, notes_buf[i], L + 1);
        } else if (np < 16) { memcpy(para[np], notes_buf[i], L + 1); np++; }
    }
    for (int i = 0; i < np && nw < 40; i++) {
        const char *p = para[i];
        if (!*p) { wrapped[nw++][0] = 0; continue; }
        while (*p && nw < 40) {
            int len = (int)strlen(p), cut = len;
            if (tw(f_small, p, len) > noteW) {
                cut = 0; for (int k = 1; k <= len; k++) { if (p[k] == ' ' || p[k] == 0) { if (tw(f_small, p, k) <= noteW) cut = k; else break; } }
                if (cut == 0) { cut = len; while (cut > 1 && tw(f_small, p, cut) > noteW) cut--; }
            }
            snprintf(wrapped[nw], sizeof wrapped[0], "%.*s", cut, p); nw++;
            p += cut; while (*p == ' ') p++;
        }
    }
    const float lineH = 25 * u;
    int shown = nw; const float maxNotesH = bodyH * 0.38f;
    while (shown > 0 && shown * lineH + 30 * u > maxNotesH) shown--;
    const float notesH = shown ? shown * lineH + 30 * u : 0;
    const float rowsY = bodyY + 66 * u, rowsH = bodyH - 66 * u - notesH - 12 * u;
    const float rowH = 52 * u, rowGap = 4 * u, rx = px + 16 * u, rw = pw - 32 * u;
    /* the scroll: the selected row kept in view, the wheel over the rows */
    const float total = n * (rowH + rowGap);
    if (kb_moved) {
        const float top = row * (rowH + rowGap), bot = top + rowH;
        if (top < scroll_to) scroll_to = top - 6 * u;
        if (bot > scroll_to + rowsH) scroll_to = bot - rowsH + 6 * u;
        kb_moved = false;
    }
    if (mouse_ok && hovered(nk_rect(px, rowsY, pw, rowsH)) && ctx->input.mouse.scroll_delta.y != 0) scroll_to -= ctx->input.mouse.scroll_delta.y * 3 * (rowH + rowGap);
    if (scroll_to > total - rowsH) scroll_to = total - rowsH;
    if (scroll_to < 0) scroll_to = 0;
    scroll_y += (scroll_to - scroll_y) * 0.35f; if (scroll_y - scroll_to < 0.5f && scroll_to - scroll_y < 0.5f) scroll_y = scroll_to;
    nk_push_scissor(cv, nk_rect(px, rowsY, pw, rowsH));
    for (int i = 0; i < n; i++) {
        const float y = rowsY + i * (rowH + rowGap) - scroll_y;
        if (y + rowH < rowsY || y > rowsY + rowsH) continue;
        char label[96] = "", value[160] = "";
        pg->text(i, label, sizeof label, value, sizeof value);
        const bool en = row_enabled(tab, i), val = has_value(tab, i) && en, sel = i == row;
        const struct nk_rect r = nk_rect(rx, y, rw, rowH);
        const bool hov = mouse_ok && hovered(r) && hovered(nk_rect(px, rowsY, pw, rowsH));
        if (sel && focus) { box(r.x, r.y, r.w, r.h, 9 * u, nk_rgba(245, 170, 35, 46)); box(r.x, r.y + 9 * u, 5 * u, r.h - 18 * u, 2 * u, C_ACCENT); }
        else if (sel) box(r.x, r.y, r.w, r.h, 9 * u, nk_rgba(255, 255, 255, 12));
        else if (hov) box(r.x, r.y, r.w, r.h, 9 * u, nk_rgba(255, 255, 255, 8));
        const struct nk_color lc = !en ? C_OFF : sel && focus ? nk_rgb(255, 255, 255) : C_TEXT;
        const bool action = !value[0];                    /* a row that is only a name (Resume, Reset to defaults...) */
        float vw = 0;                                     /* the value's part: what the label leaves, 40-62% of the row */
        if (!action) { vw = rw - tw(f_body, label, (int)strlen(label)) - 110 * u; if (vw < rw * 0.40f) vw = rw * 0.40f; if (vw > rw * 0.62f) vw = rw * 0.62f; }
        const float vx = rx + rw - vw - 14 * u;
        text_in(f_body, rx + 24 * u, y, rw - vw - 50 * u, rowH, label, lc, 0);
        if (!action) {
            const struct nk_color vc = !en ? C_OFF : sel && focus ? C_ACCENT_H : C_SUB;
            const float aw = 30 * u;                      /* the arrows' boxes */
            const struct nk_rect la = nk_rect(vx, y, aw, rowH), ra = nk_rect(vx + vw - aw, y, aw, rowH), mid = nk_rect(vx + aw, y, vw - 2 * aw, rowH);
            if (val) { tri(la.x + aw / 2, y + rowH / 2, 9 * u, -1, sel && focus ? C_ACCENT : C_SUB); tri(ra.x + aw / 2, y + rowH / 2, 9 * u, +1, sel && focus ? C_ACCENT : C_SUB); }
            float frac; const char *rest;
            if (is_audio(tab) || bar_value(value, &frac, &rest)) {   /* a bar: the track, the fill, the figure */
                if (is_audio(tab)) { frac = (float)aud_get(i) / 100.f; rest = value; }
                const float bw = mid.w * 0.52f, bh = 8 * u, by = y + (rowH - bh) / 2;
                box(mid.x + 8 * u, by, bw, bh, bh / 2, nk_rgba(255, 255, 255, 30));
                if (frac > 0) box(mid.x + 8 * u, by, bw * frac, bh, bh / 2, en ? (sel && focus ? C_ACCENT : nk_rgb(200, 150, 50)) : C_OFF);
                text_in(f_small, mid.x + bw + 18 * u, y, mid.w - bw - 22 * u, rowH, rest, vc, 0);
                if (mouse_ok && is_audio(tab) && nk_input_is_mouse_down(&ctx->input, NK_BUTTON_LEFT) && hovered(nk_rect(mid.x + 4 * u, y, bw + 8 * u, rowH))) {   /* drag the volume */
                    const float f = (ctx->input.mouse.pos.x - (mid.x + 8 * u)) / bw; const int v = (int)((f < 0 ? 0 : f > 1 ? 1 : f) * 100 + 0.5f);
                    row = i; focus = 1; if (v != aud_get(i)) aud_set(i, v);
                }
            } else text_in(f_body, mid.x, y, mid.w, rowH, value, vc, val ? 1 : 2);
            if (mouse_ok && val && clicked(la)) { row = i; focus = 1; pg->change(i, -1); }
            else if (mouse_ok && val && clicked(ra)) { row = i; focus = 1; pg->change(i, +1); }
            else if (mouse_ok && !is_audio(tab) && clicked(mid)) { row = i; focus = 1; if (en) pg->change(i, 0); }   /* the value itself: the next one */
            else if (mouse_ok && clicked(r)) { row = i; focus = 1; }
        } else {
            if (sel && focus && en) tri(rx + rw - 30 * u, y + rowH / 2, 9 * u, +1, C_ACCENT);
            if (mouse_ok && clicked(r)) { row = i; focus = 1; if (en) pg->change(i, 0); }
        }
    }
    nk_push_scissor(cv, full);
    if (total > rowsH) {                                  /* the scroll bar */
        const float th = rowsH * rowsH / total, ty = rowsY + (rowsH - th) * (scroll_y / (total - rowsH));
        box(px + pw - 9 * u, ty, 4 * u, th, 2 * u, nk_rgba(255, 255, 255, 60));
    }
    if (shown) {
        const float ny = bodyY + bodyH - notesH;
        box(px + 28 * u, ny, pw - 56 * u, 1 * u, 0, C_LINE);
        for (int i = 0; i < shown; i++) text_in(f_small, px + 28 * u, ny + 14 * u + i * lineH, noteW, lineH, wrapped[i], C_SUB, 0);
    }

    /* THE BUTTONS at the bottom (the pad's or the keyboard's, whichever was used last) */
    if (pad_mode < 0) { const char *e = getenv("ENG_UI_PAD"); pad_mode = e ? atoi(e) != 0 : eng_pad_present() ? 1 : 0; }   /* ($ENG_UI_PAD: tests) */
    const float fy = (float)wh - M - footH / 2;
    const char *g[5], *l[5]; int ng = 0;
    const bool on_val = focus && n > 0 && has_value(tab, row) && row_enabled(tab, row);
    if (pad_mode) {
        if (on_val) { g[ng] = "<>"; l[ng++] = "Change"; }
        g[ng] = "A"; l[ng++] = focus ? "Select" : "Open";
        g[ng] = "B"; l[ng++] = focus ? "Back" : "Close";
        g[ng] = "LB / RB"; l[ng++] = "Category";
        g[ng] = "R3"; l[ng++] = "Resume";
    } else {
        if (on_val) { g[ng] = "<>"; l[ng++] = "Change"; }
        g[ng] = "Enter"; l[ng++] = focus ? "Select" : "Open";
        g[ng] = "Backspace"; l[ng++] = "Back";
        g[ng] = "Tab"; l[ng++] = "Category";
        g[ng] = "Esc"; l[ng++] = "Resume";
    }
    float W = 0; for (int i = 0; i < ng; i++) W += hint_width(g[i], l[i]);
    float x = (float)ww - M - W + 30 * u; if (x < M) x = M;
    for (int i = 0; i < ng; i++) x += hint_glyph(x, fy, g[i], l[i]);

    /* "Restart?" / "Exit?" over everything */
    if (confirm) {
        box(0, 0, (float)ww, (float)wh, 0, nk_rgba(0, 0, 0, 120));
        const float dw = 560 * u < ww - 40 ? 560 * u : (float)ww - 40, dh = 230 * u, dx = ((float)ww - dw) / 2, dy = ((float)wh - dh) / 2;
        box(dx, dy, dw, dh, 14 * u, nk_rgb(28, 33, 46)); box(dx, dy, dw, 5 * u, 2 * u, C_ACCENT);
        text_in(f_title, dx, dy + 28 * u, dw, 44 * u, confirm == 1 ? "Restart the game?" : "Exit the game?", C_TEXT, 1);
        text_in(f_small, dx + 20 * u, dy + 74 * u, dw - 40 * u, 32 * u, confirm == 1 ? "The machine is switched off and on again." : "The program closes. Your settings are saved.", C_SUB, 1);
        const float bw = 200 * u, bh = 54 * u, by = dy + dh - bh - 26 * u;
        const struct nk_rect yes = nk_rect(dx + dw / 2 - bw - 10 * u, by, bw, bh), no = nk_rect(dx + dw / 2 + 10 * u, by, bw, bh);
        box(yes.x, yes.y, yes.w, yes.h, 10 * u, hovered(yes) ? C_ACCENT_H : C_ACCENT);
        box(no.x, no.y, no.w, no.h, 10 * u, hovered(no) ? nk_rgb(80, 86, 100) : nk_rgb(60, 66, 80));
        text_in(f_body, yes.x, yes.y, yes.w, yes.h, pad_mode ? "A  Yes" : "Enter  Yes", C_DARK, 1);
        text_in(f_body, no.x, no.y, no.w, no.h, pad_mode ? "B  No" : "Esc  No", C_TEXT, 1);
        if (clicked(yes)) confirm_yes(); else if (clicked(no)) confirm = 0;
    }
}

void eng_ui_draw(bool *quit)
{
    if (quit_req && quit) *quit = true;
    if (!ctx) return;
    ui_rescale(false);
    if (!open_) {                                    /* the menu-button hint (a pad has no Esc), for a few seconds after the start */
        int lw, lh; SDL_GetWindowSize(uwin, &lw, &lh);
        bool any = draw_link_lights() || (hint_left > 0 && hint_text[0]);   /* (our fork: the link lights) */
        for (int i = 0; i < nlayers; i++) if (layers[i]->draw) { layers[i]->draw(ctx, lw, lh, false); any = true; }
        if (hint_left > 0 && hint_text[0]) {
            hint_left--;
            const float u = S, w0 = tw(f_small, hint_text, (int)strlen(hint_text)) + 48 * u, w = w0 < lw - 16 ? w0 : (float)lw - 16, h = 44 * u;
            if (nk_begin(ctx, "hint", nk_rect(((float)lw - w) / 2, (float)lh - h - 18 * u, w, h), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_NO_INPUT | NK_WINDOW_BACKGROUND)) {
                cv = nk_window_get_canvas(ctx);
                const struct nk_rect b = nk_window_get_bounds(ctx);
                box(b.x, b.y, b.w, b.h, 10 * u, nk_rgba(14, 17, 26, 225)); box(b.x, b.y, 4 * u, b.h, 2 * u, C_ACCENT);
                text_in(f_small, b.x + 18 * u, b.y, b.w - 30 * u, b.h, hint_text, C_TEXT, 1);
            }
            nk_end(ctx);
        }
        if (any) nk_sdl_render(NK_ANTI_ALIASING_ON);
        return;
    }
    int ww, wh;
    SDL_GetWindowSize(uwin, &ww, &wh);
    ui_dump();
    if (rep_k >= 0 && SDL_TICKS_PASSED(SDL_GetTicks(), rep_t)) {   /* a held direction: one more step every ~85 ms */
        nav(rep_k); rep_t = SDL_GetTicks() + (rep_k == K_LEFT || rep_k == K_RIGHT ? 70 : 95);
    }
    /* one window over the whole screen, drawn on its canvas (no Nuklear widgets: the look and the scale are the menu's own) */
    struct nk_style_item bg = nk_style_item_color(nk_rgba(0, 0, 0, 0));
    nk_style_push_style_item(ctx, &ctx->style.window.fixed_background, bg);
    nk_style_push_vec2(ctx, &ctx->style.window.padding, nk_vec2(0, 0));
    nk_style_push_float(ctx, &ctx->style.window.border, 0);
    if (nk_begin(ctx, "eng_menu", nk_rect(0, 0, (float)ww, (float)wh), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BACKGROUND | NK_WINDOW_NO_INPUT)) {
        nk_window_set_bounds(ctx, "eng_menu", nk_rect(0, 0, (float)ww, (float)wh));
        cv = nk_window_get_canvas(ctx);
        draw_menu(ww, wh);
    }
    nk_end(ctx);
    nk_style_pop_float(ctx); nk_style_pop_vec2(ctx); nk_style_pop_style_item(ctx);
    for (int i = 0; i < nlayers; i++) if (layers[i]->draw) layers[i]->draw(ctx, ww, wh, true);   /* on top of the menu */

    nk_sdl_render(NK_ANTI_ALIASING_ON);        /* scales window units to the drawable itself */
}
