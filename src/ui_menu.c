/*
 * ui_menu.c — the menu: Nuklear. namco2x-experimental: the console-style screen of engine/eng_console.h -- Game / Display /
 * Audio / Controls / Levels / Maps / Record / Tools as categories down the left, one row per setting, saved at once.
 *
 * Nuklear is an immediate-mode GUI, so there is no widget tree to keep in
 * sync: the menu is rebuilt every frame from the state below.
 *
 * The SDL/GL2 backend wraps its draw in glPushAttrib/glPopAttrib, which
 * matters here because the rest of the renderer leans on fixed-function
 * state (texture env, alpha test, blend). Draw the UI LAST, after the
 * scene, or it will fight that state.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GL/gl.h>

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_IMPLEMENTATION
#define NK_SDL_GL2_IMPLEMENTATION
#include "../engine/eng_args.h"
#include "../third_party/nuklear.h"
#include "../third_party/nuklear_sdl_gl2.h"
#include "../engine/eng_nk_style.h"
#include "../engine/eng_nk_click.h"
#include "../engine/eng_console.h"      /* the console-style menu (namco2x-experimental) */

#include "ui_menu.h"
#include "propcycl.h"
#include "vaddr.h"
#ifndef W
#define W _W
#endif

/* FREE PLAY / coins required: the game's own setting, 16-bit WRAM 0xE03FF4
 * (register row 168). -1 = not set by the config (game_init's default: free
 * play). Applied only in an INTERACTIVE run (main.c), so a saved choice can
 * never change what a headless gate measures. */
int g_freeplay_cfg = -1;

static struct nk_context *ctx;
static bool menu_open;
static SDL_Window *g_win;
/* display settings (defined in the display section below; saved in the cfg) */
static nk_bool widescreen;
static nk_bool wide_hud_edges = 1;                 /* widescreen: the HUD slides to the corners (default) or stays as the game drew it */
static int cur_aspect, win_mode, want_w, want_h;
static int display_cfg;          /* the cfg carried display settings: apply them at startup */
static int naspect(void);

/* ---- controls ---------------------------------------------------------- */
SDL_Scancode ui_binding[ACT_COUNT];
static const char *act_names[ACT_COUNT] = {
    "Insert coin", "Start", "Service", "Test",
    "Steer left", "Steer right", "Lean up", "Lean down",
    "Pedal"
};
const char *ui_action_name(ui_action a) { return act_names[a]; }

void ui_controls_defaults(void) {
    ui_binding[ACT_COIN]    = SDL_SCANCODE_5;
    ui_binding[ACT_START]   = SDL_SCANCODE_RETURN;
    ui_binding[ACT_SERVICE] = SDL_SCANCODE_9;
    ui_binding[ACT_TEST]    = SDL_SCANCODE_F2;
    ui_binding[ACT_LEFT]    = SDL_SCANCODE_LEFT;
    ui_binding[ACT_RIGHT]   = SDL_SCANCODE_RIGHT;
    ui_binding[ACT_UP]      = SDL_SCANCODE_UP;
    ui_binding[ACT_DOWN]    = SDL_SCANCODE_DOWN;
    /* Space: the pedal is the one control you hold continuously,
     * and every other key on the cabinet is already spoken for. */
    ui_binding[ACT_PEDAL]   = SDL_SCANCODE_SPACE;
}

#include "audio_hle.h"

#define CFG_PATH "propcycl_controls.cfg"

#include "eng_vsync.h"
int g_ui_fps = ENG_VSYNC_DEFAULT;          /* Display > Screen refresh: pictures a second, 0 = Auto, the default (engine/eng_vsync.h; main.c applies it) */

int ui_controls_save(void) {
    FILE *f = fopen(CFG_PATH, "w");
    if (!f) return 0;
    fprintf(f, "# Prop Cycle control bindings (SDL scancodes)\n");
    for (int i = 0; i < ACT_COUNT; i++)
        fprintf(f, "%s=%d\n", act_names[i], (int)ui_binding[i]);
    fprintf(f, "volume=%d\n", (int)(audio_hle_volume() * 100.0f + 0.5f));
    fprintf(f, "freeplay=%d\n", W16(0x3FF4) ? 1 : 0);
    fprintf(f, "widescreen=%d\n", widescreen ? 1 : 0);
    fprintf(f, "wide_hud=%d\n", wide_hud_edges ? 1 : 0);
    fprintf(f, "aspect=%d\n", cur_aspect);
    fprintf(f, "window_mode=%d\n", win_mode);
    fprintf(f, "resolution=%dx%d\n", want_w, want_h);
    fprintf(f, "frame_rate=%d\n", g_ui_fps);
    { extern int g_eng_tex_filter_setting;
      static const char *const nm[5] = { "off", "bilinear", "sharp", "trilinear", "sharp-trilinear" };
      extern int g_eng_tex_aniso_setting;
      fprintf(f, "texture_filter=%s\n", nm[g_eng_tex_filter_setting < 0 || g_eng_tex_filter_setting > 4 ? 0 : g_eng_tex_filter_setting]);
      if (g_eng_tex_aniso_setting) fprintf(f, "texture_aniso=%d\n", g_eng_tex_aniso_setting); else fprintf(f, "texture_aniso=off\n"); }
    { extern int g_sprite_smooth; fprintf(f, "effects_filter=%s\n", g_sprite_smooth ? "on" : "off"); }
    { extern void input_joy_cfg_save(FILE *); input_joy_cfg_save(f); }
    fclose(f);
    return 1;
}

/* one "key=value" setting: eq points at the value (the file's lines, and --set KEY=VALUE from the command line) */
static void load_setting(char *line, char *eq) {
    eq--;                                   /* the lines below read eq + 1 */
    if (!strcmp(line, "volume")) { audio_hle_set_volume(atoi(eq + 1) / 100.0f); return; }
    if (!strcmp(line, "freeplay")) { g_freeplay_cfg = atoi(eq + 1) ? 1 : 0; return; }
    if (!strcmp(line, "widescreen")) { widescreen = atoi(eq + 1) ? 1 : 0; display_cfg = 1; return; }
    if (!strcmp(line, "wide_hud")) { extern int g_wide_hud_center; wide_hud_edges = atoi(eq + 1) ? 1 : 0; g_wide_hud_center = !wide_hud_edges; display_cfg = 1; return; }
    if (!strcmp(line, "aspect")) { int a = atoi(eq + 1); if (a >= 0 && a < naspect()) cur_aspect = a;
                                   else if (a == naspect()) widescreen = 1;   /* the old list's last entry */
                                   display_cfg = 1; return; }
    if (!strcmp(line, "texture_filter")) { extern int g_eng_tex_filter_setting; const char *v = eq + 1;   /* off | bilinear | sharp | trilinear | sharp-trilinear: the 3D polygons only (engine/tex_bake.h) */
                                           g_eng_tex_filter_setting = (!strncmp(v, "sharp-trilinear", 15) || atoi(v) == 4) ? 4 : (!strncmp(v, "trilinear", 9) || atoi(v) == 3) ? 3
                                                                    : (!strncmp(v, "sharp", 5) || atoi(v) == 2) ? 2 : (!strncmp(v, "bilinear", 8) || atoi(v) == 1) ? 1 : 0; return; }
    if (!strcmp(line, "texture_aniso")) { extern int g_eng_tex_aniso_setting; int n = atoi(eq + 1);        /* off | 2 | 4 | 8 | 16: with the trilinear modes */
                                          g_eng_tex_aniso_setting = n >= 16 ? 16 : n >= 8 ? 8 : n >= 4 ? 4 : n >= 2 ? 2 : 0; return; }
    if (!strcmp(line, "effects_filter")) { extern int g_sprite_smooth; const char *v = eq + 1;   /* off | on: the dust / mud / spray sprites (engine/sprite_hw.h) */
                                           g_sprite_smooth = !strncmp(v, "on", 2) || atoi(v) == 1; return; }
    if (!strcmp(line, "frame_rate")) { g_ui_fps = eng_vsync_rate_valid(atoi(eq + 1)); return; }
    if (!strcmp(line, "fullscreen")) { int on = atoi(eq + 1) != 0; if (on && win_mode == 0) win_mode = 1; else if (!on) win_mode = 0; display_cfg = 1; return; }   /* the other games' key (--set fullscreen=1) */
    if (!strcmp(line, "window_mode")) { int m = atoi(eq + 1); if (m >= 0 && m <= 2) win_mode = m; display_cfg = 1; return; }
    if (!strcmp(line, "resolution")) { int w, h; if (sscanf(eq + 1, "%dx%d", &w, &h) == 2 &&
                                                      ((w >= 320 && h >= 240) || (w == 0 && h == 0))) { want_w = w; want_h = h; }
                                       display_cfg = 1; return; }
    { extern int input_joy_cfg(const char *, const char *); if (input_joy_cfg(line, eq + 1)) return; }
    for (int i = 0; i < ACT_COUNT; i++)
        if (!strcmp(line, act_names[i]))
            ui_binding[i] = (SDL_Scancode)atoi(eq + 1);
}
static void load_set(const char *k, const char *v, void *ctx) {   /* --set KEY=VALUE (engine/eng_args.h, GitHub #85): this run only */
    (void)ctx; char kb[128], vb[256];
    snprintf(kb, sizeof kb, "%s", k); snprintf(vb, sizeof vb, "%s", v);
    load_setting(kb, vb);
}

int ui_controls_load(void) {
    FILE *f = fopen(CFG_PATH, "r");
    if (!f) { eng_args_each(load_set, NULL); return 0; }
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        char *eq = strrchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        load_setting(line, eq + 1);
    }
    fclose(f);
    eng_args_each(load_set, NULL);          /* --set KEY=VALUE: over the file, this run only */
    return 1;
}

/* Which action is waiting for a key, or -1. */
static int rebinding = -1;

/* ---- map viewer state --------------------------------------------------- */
static bool  map_on;
static int   map_course;
/* Start looking down at the grid from slightly off-axis: a top-down-ish
 * pitch shows the whole course, which is what the map view is for. */
static float map_yaw = 0.0f, map_pitch = 1.05f, map_zoom = 1.0f;
static float map_cx, map_cy, map_cz;

bool ui_map_active(void) { return map_on; }
int  ui_map_course(void) { return map_course; }

/* Mouse conventions follow the usual 3D-editor ones:
 *   middle drag        orbit          (left drag also orbits, for trackpads)
 *   shift + middle     pan
 *   right drag         pan
 *   wheel              zoom (up = closer)
 */
void ui_map_mouse(int dx, int dy, int buttons, int wheel) {
    if (!map_on) return;
    int mid   = (buttons & SDL_BUTTON(SDL_BUTTON_MIDDLE)) != 0;
    int left  = (buttons & SDL_BUTTON(SDL_BUTTON_LEFT))   != 0;
    int right = (buttons & SDL_BUTTON(SDL_BUTTON_RIGHT))  != 0;
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    int shift = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];

    if ((mid && !shift) || left) {                 /* orbit */
        map_yaw   += dx * 0.005f;
        map_pitch += dy * 0.005f;
        if (map_pitch < -1.5f) map_pitch = -1.5f;
        if (map_pitch >  1.5f) map_pitch =  1.5f;
    } else if ((mid && shift) || right) {          /* pan along view axes */
        float sp = 9.0f * (map_zoom < 1.0f ? 1.0f : map_zoom);   /* see ui_map_input */
        float cy = cosf(map_yaw),   sy = sinf(map_yaw);
        float cp = cosf(map_pitch), sp_ = sinf(map_pitch);
        float rt[3] = { cy, 0.0f, -sy };
        float up[3] = { sy * sp_, cp, cy * sp_ };
        map_cx -= (rt[0] * dx + up[0] * dy) * sp;
        map_cy -= (rt[1] * dx + up[1] * dy) * sp;
        map_cz -= (rt[2] * dx + up[2] * dy) * sp;
    }
    if (wheel) {
        /* multiplicative so each notch feels the same at any distance */
        map_zoom *= (wheel > 0) ? 0.88f : 1.136f;
        if (map_zoom < 0.05f) map_zoom = 0.05f;
        if (map_zoom > 20.0f) map_zoom = 20.0f;
    }
}

void ui_map_input(const Uint8 *keys, float dt) {
    if (!map_on) return;
    /* Speed. The course grid is ~786k x 1474k units, so a usable base is
     * "cross the map in a few seconds" -- the old 40000/s took 37 s.
     *
     * Zoom scaling is clamped to >= 1: zooming OUT may speed travel up, but
     * zooming IN must never slow it down. Multiplying straight by map_zoom
     * (which shrinks as you close in) made the camera crawl exactly when
     * you were trying to move around detail. */
    float zs = map_zoom < 1.0f ? 1.0f : map_zoom;
    float sp = 500000.0f * dt * zs;
    if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) sp *= 4.0f;
    if (keys[SDL_SCANCODE_LCTRL]  || keys[SDL_SCANCODE_RCTRL])  sp *= 0.2f;

    /* Ground-plane movement, the way a modeling program's fly/pan navigation
     * (Blender, Maya, ...) keeps WASD: tied to YAW only, never to pitch, so
     * turning the view to look at something doesn't change which way "W"
     * goes. Q/E are a fixed world up/down for the same reason. This map view
     * starts pitched steeply toward straight down (map_pitch = 1.05) to give
     * an overview, and a full view-relative "forward" (the previous version)
     * is mostly STRAIGHT DOWN at that pitch -- pressing W drove the camera
     * into the ground instead of across the map. Mouse-drag panning
     * (ui_map_mouse) is deliberately NOT changed to match: dragging is
     * screen-space -- it needs the tilted view axes so the point under the
     * cursor actually follows the cursor -- which is a different job from a
     * fly key that should mean the same thing at any tilt. */
    float sy = sinf(map_yaw), cy = cosf(map_yaw);
    float fwd[3]   = { sy,   0.0f, cy  };
    float right[3] = { cy,   0.0f, -sy };

    float mv[3] = { 0, 0, 0 };
    if (keys[SDL_SCANCODE_W]) for (int i=0;i<3;i++) mv[i] += fwd[i];
    if (keys[SDL_SCANCODE_S]) for (int i=0;i<3;i++) mv[i] -= fwd[i];
    if (keys[SDL_SCANCODE_D]) for (int i=0;i<3;i++) mv[i] += right[i];
    if (keys[SDL_SCANCODE_A]) for (int i=0;i<3;i++) mv[i] -= right[i];
    if (keys[SDL_SCANCODE_Q]) mv[1] += 1.0f;
    if (keys[SDL_SCANCODE_E]) mv[1] -= 1.0f;

    map_cx += mv[0] * sp;
    map_cy += mv[1] * sp;
    map_cz += mv[2] * sp;
}

/* Q15 orbit matrix + translation for geo_hw. */
void ui_map_camera(float m[3][3], float t[3], float *zoom) {
    float cy = cosf(map_yaw),  sy = sinf(map_yaw);
    float cp = cosf(map_pitch), sp = sinf(map_pitch);
    /* yaw about Y then pitch about X, in the m[src][dst] convention geo_hw
     * uses for the vertex transform */
    m[0][0] =  cy;      m[0][1] =  sy * sp; m[0][2] =  sy * cp;
    m[1][0] =  0.0f;    m[1][1] =  cp;      m[1][2] = -sp;
    m[2][0] = -sy;      m[2][1] =  cy * sp; m[2][2] =  cy * cp;
    t[0] = map_cx; t[1] = map_cy; t[2] = map_cz;
    *zoom = map_zoom;
}

/* ---- display ------------------------------------------------------------ */
/* RESOLUTIONS. A preset list covering 4:3, 16:10, 16:9 and 21:9, plus every
 * mode the monitor itself reports (merged, de-duplicated, sorted). A pick is
 * the RENDER size, not the window size, so in a window or desktop fullscreen
 * any of them is fine -- the picture is scaled to fit. Exclusive fullscreen
 * lists only what the monitor can actually switch to, and still goes through
 * SDL_GetClosestDisplayMode. */
#define MAXMODES 96
static struct { int w, h; } modes[MAXMODES];
static int nmodes;
static const struct { int w, h; } preset_modes[] = {
    { 640, 480 }, { 800, 600 }, { 960, 720 }, { 1024, 768 }, { 1280, 960 }, { 1600, 1200 }, { 1920, 1440 },
    { 1280, 800 }, { 1440, 900 }, { 1680, 1050 }, { 1920, 1200 }, { 2560, 1600 },
    { 1280, 720 }, { 1366, 768 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 },
    { 2560, 1080 }, { 3440, 1440 },
};
static int win_mode;        /* 0 windowed, 1 fullscreen desktop, 2 exclusive */
/* The chosen RESOLUTION: the size the game renders at, scaled to the
 * window (render_target.c). 0 x 0 = native, the window's own pixel size.
 * In exclusive fullscreen it is also the display mode. */
static int want_w, want_h;

static const char *ratio_name(int w, int h) {
    const double r = (double)w / h;
    if (r < 1.30) return "5:4";
    if (r < 1.40) return "4:3";
    if (r < 1.65) return "16:10";
    if (r < 1.85) return "16:9";
    return "21:9";
}
static void mode_add(int w, int h) {
    if (w < 640 || h < 480 || nmodes >= MAXMODES) return;
    for (int i = 0; i < nmodes; i++) if (modes[i].w == w && modes[i].h == h) return;
    modes[nmodes].w = w; modes[nmodes].h = h; nmodes++;
}
static int mode_cmp(const void *a, const void *b) {
    const int *x = a, *y = b;
    /* group by shape (4:3 first), then by size */
    double rx = (double)x[0] / x[1], ry = (double)y[0] / y[1];
    if (rx < ry - 0.02) return -1;
    if (rx > ry + 0.02) return 1;
    return x[0] * x[1] - y[0] * y[1];
}
static void build_modes(void) {
    nmodes = 0;
    int disp = g_win ? SDL_GetWindowDisplayIndex(g_win) : 0;
    if (disp < 0) disp = 0;
    if (win_mode == 2) {
        const int n = SDL_GetNumDisplayModes(disp);
        for (int i = 0; i < n; i++) {
            SDL_DisplayMode dm;
            if (SDL_GetDisplayMode(disp, i, &dm) == 0) mode_add(dm.w, dm.h);
        }
    } else {
        for (size_t i = 0; i < sizeof preset_modes / sizeof preset_modes[0]; i++)
            mode_add(preset_modes[i].w, preset_modes[i].h);
        const int n = SDL_GetNumDisplayModes(disp);   /* plus the monitor's own sizes */
        for (int i = 0; i < n; i++) {
            SDL_DisplayMode dm;
            if (SDL_GetDisplayMode(disp, i, &dm) == 0) mode_add(dm.w, dm.h);
        }
    }
    if (nmodes == 0) mode_add(640, 480);
    qsort(modes, (size_t)nmodes, sizeof modes[0], mode_cmp);
}

/* Aspect: the game renders a 640x480 (4:3) scene. When WIDESCREEN is off a
 * window of another shape either stretches it or gets bars. */
static const struct { float ar; const char *label; } aspects[] = {
    { 0.0f,        "Stretch to window" },
    { 4.0f / 3.0f, "4:3 (pillarboxed)" },
    { 8.0f / 7.0f, "8:7 (hardware pixels)" },
    { 16.0f / 9.0f,"16:9 (crop-free fill)" },
};
#define NASPECT ((int)(sizeof aspects / sizeof aspects[0]))
static int cur_aspect = 1;
/* WIDESCREEN: fill the whole window and widen the 3D view to it
 * (renderer_3d.c g_scene_x0/x1) -- more world at the sides, not a stretch. */
static nk_bool widescreen;
static int naspect(void) { return NASPECT; }
float ui_aspect(void) { return widescreen ? -1.0f : aspects[cur_aspect].ar; }
/* The size actually rendered. WIDESCREEN puts the chosen resolution into
 * the window's own shape: its HEIGHT is kept and the width follows the
 * window, so 640x480 in a 16:9 window renders 854x480 and fills it with
 * more world at the sides -- no bars, no stretch. */
void ui_render_res(int *w, int *h) {
    *w = want_w; *h = want_h;
    if (!widescreen || want_w <= 0 || want_h <= 0 || !g_win) return;
    int dw, dh; SDL_GL_GetDrawableSize(g_win, &dw, &dh);
    if (dw < 1 || dh < 1) SDL_GetWindowSize(g_win, &dw, &dh);
    if (dw < 1 || dh < 1) return;
    *w = ((int)((double)want_h * dw / dh + 0.5) + 1) & ~1;
}

static void apply_display(void) {
    if (!g_win) return;
    /* The window's SIZE is the player's (drag it, maximise it); only the
     * mode is set here. The resolution is applied by the renderer. */
    if (win_mode == 0) {
        SDL_SetWindowFullscreen(g_win, 0);             /* SDL restores the windowed size */
    } else if (win_mode == 1) {
        SDL_SetWindowFullscreen(g_win, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
        int disp = SDL_GetWindowDisplayIndex(g_win); if (disp < 0) disp = 0;
        SDL_DisplayMode want = { 0, want_w, want_h, 0, 0 }, got;
        if (want_w <= 0 || want_h <= 0 || !SDL_GetClosestDisplayMode(disp, &want, &got))
            SDL_GetDesktopDisplayMode(disp, &got);     /* native: the desktop's own mode */
        SDL_SetWindowFullscreen(g_win, 0);
        SDL_SetWindowDisplayMode(g_win, &got);
        if (SDL_SetWindowFullscreen(g_win, SDL_WINDOW_FULLSCREEN) != 0) {
            fprintf(stderr, "[DISPLAY] exclusive %dx%d failed (%s), using desktop fullscreen\n",
                    got.w, got.h, SDL_GetError());
            win_mode = 1;
            SDL_SetWindowFullscreen(g_win, SDL_WINDOW_FULLSCREEN_DESKTOP);
        } else { want_w = got.w; want_h = got.h; }
    }
    build_modes();
    { int w, h; SDL_GetWindowSize(g_win, &w, &h);
      fprintf(stderr, "[DISPLAY] mode %d want %dx%d -> window %dx%d%s\n", win_mode, want_w, want_h, w, h,
              (SDL_GetWindowFlags(g_win) & SDL_WINDOW_MAXIMIZED) ? " (maximized)" : ""); }
}

/* ---- lifecycle ---------------------------------------------------------- */
void ui_init(SDL_Window *win) {
    g_win = win;
    ctx = nk_sdl_init(win);
    ecm_init(ctx, win, "Prop Cycle", 13);   /* the fonts: the classic one (the picker windows) and the menu's */
    ecm_paused = true;                      /* (the game stops while this menu is open: main.c menu_frozen) */
    eng_nk_style_highlight(ctx);
    ui_controls_defaults();
    ui_controls_load();          /* a saved remap wins over the defaults */
    /* PROPCYCL_MENU_OPEN=1: start with the menu up, so a headless
     * screenshot can verify it actually renders. */
    { const char *e = getenv("PROPCYCL_MENU_OPEN"); if (e && *e != '0') menu_open = true; }
    /* The saved display choice (Escape -> Display). Only a SHOWN window: a
     * headless run keeps its fixed 640x480 offscreen frame. */
    if (display_cfg && g_win && !(SDL_GetWindowFlags(g_win) & SDL_WINDOW_HIDDEN)) apply_display();
    /* PROPCYCL_FULLSCREEN=1: start in desktop fullscreen (the Steam Deck launcher) */
    { const char *e = getenv("PROPCYCL_FULLSCREEN");
      if (e && *e != '0' && g_win && !(SDL_GetWindowFlags(g_win) & SDL_WINDOW_HIDDEN)) { win_mode = 1; apply_display(); } }
    /* PROPCYCL_MAP=<course>: open the map viewer straight away, so it can be
     * verified headlessly. */
    { const char *e = getenv("PROPCYCL_MAP");
      if (e) { map_course = atoi(e) & 3; map_on = true; } }
}

void ui_shutdown(void) { if (ctx) nk_sdl_shutdown(); ctx = NULL; }
bool ui_is_open(void) { return menu_open; }
bool ui_cancel_capture(void) { if (rebinding < 0) return false; rebinding = -1; return true; }   /* Escape while a key is being rebound */
static const ecm_ops menu_ops;
void ui_toggle(void) {
    if (!menu_open) ecm_open(&menu_ops);         /* opens on Game > Resume */
    menu_open = !menu_open;
    if (!menu_open) rebinding = -1;
    SDL_SetRelativeMouseMode(SDL_FALSE);
}

void ui_input_begin(void) { if (ctx) { nk_input_begin(ctx); nkc_begin(); } }
void ui_input_end(void)   { if (ctx) nk_input_end(ctx); }

bool ui_handle_event(SDL_Event *e) {
    if (!ctx) return false;
    /* Capture a key for rebinding before the menu sees it (Esc / pad B: cancel). */
    if (menu_open && rebinding >= 0) {
        if (e->type == SDL_KEYDOWN && !e->key.repeat) {
            if (e->key.keysym.scancode != SDL_SCANCODE_ESCAPE) { ui_binding[rebinding] = e->key.keysym.scancode; rebinding = -1; ui_controls_save(); }
            else rebinding = -1;
        } else if (e->type == SDL_CONTROLLERBUTTONDOWN && e->cbutton.button == SDL_CONTROLLER_BUTTON_B) rebinding = -1;
        return true;
    }
    if (!menu_open) return false;
    const int k = ecm_key(e);
    if (k >= 0) { ecm_nav(&menu_ops, k); return true; }
    if (e->type == SDL_KEYDOWN || e->type == SDL_KEYUP || e->type == SDL_CONTROLLERAXISMOTION || e->type == SDL_CONTROLLERBUTTONUP) return true;
    nkc_event(e);                /* the mouse (a quick click held a frame: engine/eng_nk_click.h) */
    return true;                 /* menu open: the game does not see input */
}

/* The object picker's state, and the renderer side of it. */
static bool objects_open = false;
static int  pinned_code  = -1;
int  render_objlist_count(void);
void render_objlist_get(int i, int *code, int *quads);
void render_pick_set(int code);

/* ---- Billboards (2D sprite billboards -- particle effects etc, register
 * row 134/137/138) and Banners (text-tilemap blocks, register row 62) --
 * same picker UX as Objects, built on src/game_core.c / src/game_hud.c's
 * per-frame call lists and src/renderer_3d.c's screen-space highlight. */
static bool billboards_open = false;
static int  pinned_billboard = -1;   /* index, not a stable id -- see note below */
int  render_billboard_list_count(void);
void render_billboard_list_get(int i, int *tile, int *x0, int *y0, int *w, int *h);
void render_billboard_pick_set(int idx);

static bool banners_open = false;
static int  pinned_banner = -1;
int  banner_calls_count(void);
void banner_calls_get(int i, int *col, int *row, int *w, int *h, int *base, int *pal);
void render_banner_pick_set(int idx);

static bool restart_req = false;
bool ui_restart_requested(void) { return restart_req; }

/* ---- THE MENU: the console-style screen of engine/eng_console.h (namco2x-experimental) -------------------------------------
 * The pages: Game, Display, Audio, Controls, Levels, Maps, Record, Tools (the object / billboard / banner pickers). Every choice is
 * applied at once and saved (ui_controls_save) -- no Save buttons. */
enum { P_GAME, P_DISPLAY, P_AUDIO, P_CONTROLS, P_LEVELS, P_MAPS, P_RECORD, P_TOOLS, P_N };
static const char *const page_names[P_N] = { "Game", "Display", "Audio", "Controls", "Levels", "Maps", "Record", "Tools" };
static bool quit_req;
static int end_phase = 0;                                   /* Levels > Ending phase */
static const char *const ph_lbl[13] = { "0 fly-in", "1", "2", "3 staff roll", "4", "5", "6", "7 landing", "8 portrait", "9 BAD ending", "10", "11 re-enter", "12 END card" };
enum { DR_WIDE, DR_HUD, DR_MODE, DR_RES, DR_ASPECT, DR_FPS, DR_TEXF, DR_ANISO, DR_FX, DR_N };
enum { LV_ADV0 = 0, LV_NOV0 = 4, LV_CLEARED = 7, LV_BAD, LV_PHASE, LV_GO, LV_N };
static int pc_cyc(int v, int d, int n) { return ((v + d) % n + n) % n; }
static int pc_res_index(void) { for (int i = 0; i < nmodes; i++) if (modes[i].w == want_w && modes[i].h == want_h) return i; return -1; }   /* -1 = Native */

static int o_npages(void) { return P_N; }
static const char *o_name(int t) { return page_names[t]; }
static int o_nrows(int t)
{
    switch (t) {
    case P_GAME: return 5;
    case P_DISPLAY: return DR_N;
    case P_AUDIO: return 1;
    case P_CONTROLS: return 1 + ACT_COUNT + 1;
    case P_LEVELS: return LV_N;
    case P_MAPS: return 5;
    case P_RECORD: return 1;
    case P_TOOLS: return 3;
    }
    return 0;
}
static bool o_has_value(int t, int r)
{
    if (t == P_DISPLAY || t == P_AUDIO || t == P_RECORD || t == P_TOOLS) return true;
    if (t == P_CONTROLS) return r == 0;
    if (t == P_LEVELS) return r == LV_PHASE;
    return false;
}
static bool o_enabled(int t, int r)
{
    extern int g_eng_tex_filter_setting;
    if (t == P_DISPLAY && r == DR_HUD) return widescreen;
    if (t == P_DISPLAY && r == DR_ASPECT) return !widescreen;
    if (t == P_DISPLAY && r == DR_ANISO) return g_eng_tex_filter_setting >= 3;
    if (t == P_MAPS && r == 4) return map_on;
    return true;
}
static void o_text(int t, int r, char *l, size_t ln, char *v, size_t vn)
{
    extern int g_eng_tex_filter_setting, g_eng_tex_aniso_setting, g_sprite_smooth;
    *l = 0; *v = 0;
    switch (t) {
    case P_GAME: { extern int input_test_on(void);
        static const char *const nm[5] = { "Resume", "Test mode", "Service button", "Restart", "Exit" };
        snprintf(l, ln, "%s", nm[r]);
        if (r == 1) snprintf(v, vn, "%s", input_test_on() ? "ON" : "OFF");
        else if (r == 2) snprintf(v, vn, "press");
        break; }
    case P_DISPLAY:
        switch (r) {
        case DR_WIDE:   snprintf(l, ln, "Widescreen"); snprintf(v, vn, "%s", widescreen ? "ON (fill the window)" : "OFF (4:3 picture)"); break;
        case DR_HUD:    snprintf(l, ln, "Widescreen HUD"); snprintf(v, vn, "%s", wide_hud_edges ? "at the corners" : "original (centre)"); break;
        case DR_MODE:   { static const char *const wm[3] = { "Windowed", "Fullscreen (desktop)", "Fullscreen (exclusive)" };
                          snprintf(l, ln, "Window mode"); snprintf(v, vn, "%s", wm[win_mode < 0 || win_mode > 2 ? 0 : win_mode]); break; }
        case DR_RES:    snprintf(l, ln, "Resolution");
                        if (want_w <= 0 || want_h <= 0) snprintf(v, vn, "Native (window size)"); else snprintf(v, vn, "%d x %d  %s", want_w, want_h, ratio_name(want_w, want_h)); break;
        case DR_ASPECT: snprintf(l, ln, "Aspect ratio"); snprintf(v, vn, "%s", widescreen ? "(widescreen is on)" : aspects[cur_aspect].label); break;
        case DR_FPS:    snprintf(l, ln, "Screen refresh"); snprintf(v, vn, "%s", eng_vsync_rate_name(g_ui_fps)); break;
        case DR_TEXF:   { static const char *const nm[5] = { "Off (arcade)", "Bilinear (3D only)", "Sharp bilinear (3D only)", "Trilinear (3D only)", "Sharp trilinear (3D only)" };
                          snprintf(l, ln, "3D texture filter"); snprintf(v, vn, "%s", nm[g_eng_tex_filter_setting < 0 || g_eng_tex_filter_setting > 4 ? 0 : g_eng_tex_filter_setting]); break; }
        case DR_ANISO:  snprintf(l, ln, "Anisotropic filter"); if (g_eng_tex_aniso_setting) snprintf(v, vn, "%dx", g_eng_tex_aniso_setting); else snprintf(v, vn, "Off"); break;
        case DR_FX:     snprintf(l, ln, "Effects (dust, mud, spray)"); snprintf(v, vn, "%s", g_sprite_smooth ? "Smooth (2D effects only)" : "Off (arcade)"); break;
        }
        break;
    case P_AUDIO: snprintf(l, ln, "Volume"); snprintf(v, vn, "%d%%", (int)(audio_hle_volume() * 100.0f + 0.5f)); break;
    case P_CONTROLS:
        if (r == 0) { snprintf(l, ln, "Free play"); snprintf(v, vn, "%s", W16(0x3FF4) ? "ON (no coins needed)" : "OFF (coins)"); }
        else if (r <= ACT_COUNT) {
            const int a = r - 1; const char *k = SDL_GetScancodeName(ui_binding[a]);
            snprintf(l, ln, "%s", act_names[a]);
            snprintf(v, vn, "%s", rebinding == a ? "press a key..." : (k && *k) ? k : "(none)");
        } else snprintf(l, ln, "Reset keyboard defaults");
        break;
    case P_LEVELS: {
        static const char *const adv[4] = { "Day 1  Level 1 CLIFF ROCK", "Day 2  Level 2 WIND WOODS", "Day 3  Level 3 INDUSTARN", "Day 4  FINAL STAGE" };
        static const char *const nov[3] = { "Level 1 CLIFF ROCK", "Level 2 WIND WOODS", "Level 3 INDUSTARN" };
        if (r < LV_NOV0) { snprintf(l, ln, "Advanced: %s", adv[r]); }
        else if (r < LV_CLEARED) snprintf(l, ln, "Novice: %s", nov[r - LV_NOV0]);
        else if (r == LV_CLEARED) snprintf(l, ln, "Ending: cleared");
        else if (r == LV_BAD) snprintf(l, ln, "Ending: bad (time up)");
        else if (r == LV_PHASE) { snprintf(l, ln, "Ending phase"); snprintf(v, vn, "%s", ph_lbl[end_phase]); }
        else snprintf(l, ln, "Go to the ending phase");
        break; }
    case P_MAPS: if (r < 4) snprintf(l, ln, "Course %d map (free look)", r); else snprintf(l, ln, "Exit map view"); break;
    case P_RECORD: { extern int flight_rec_active(void);
        snprintf(l, ln, "Flight recording"); snprintf(v, vn, "%s", flight_rec_active() ? "ON (recording...)" : "OFF"); break; }
    case P_TOOLS: {
        static const char *const nm[3] = { "Object list", "Billboard list", "Banner list" };
        const bool on = r == 0 ? objects_open : r == 1 ? billboards_open : banners_open;
        snprintf(l, ln, "%s", nm[r]); snprintf(v, vn, "%s", on ? "shown" : "hidden"); break; }
    }
}
static void o_change(int t, int r, int dir)
{
    extern int g_eng_tex_filter_setting, g_eng_tex_aniso_setting, g_sprite_smooth;
    const int d = dir ? dir : 1;
    switch (t) {
    case P_GAME: { extern int input_test_on(void); extern void input_set_test(int), input_service_pulse(void);
        if (r == 1) { input_set_test(!input_test_on()); ui_toggle(); }          /* on to see the test menu; off to leave it */
        else if (dir != 0) break;
        else if (r == 0) ui_toggle();
        else if (r == 2) { input_service_pulse(); ui_toggle(); }
        else if (r == 3) { restart_req = true; quit_req = true; }               /* power-cycle: main() re-launches the program */
        else quit_req = true;
        break; }
    case P_DISPLAY:
        switch (r) {
        case DR_WIDE:   widescreen = !widescreen; break;
        case DR_HUD:    { extern int g_wide_hud_center; wide_hud_edges = !wide_hud_edges; g_wide_hud_center = !wide_hud_edges; break; }
        case DR_MODE:   win_mode = pc_cyc(win_mode, d, 3); apply_display(); break;
        case DR_RES: {
            if (nmodes == 0) build_modes();
            const int i = pc_cyc(pc_res_index() + 1, d, nmodes + 1) - 1;          /* -1 = Native, then the modes */
            want_w = i < 0 ? 0 : modes[i].w; want_h = i < 0 ? 0 : modes[i].h;
            if (want_w > 0 && (double)want_w / want_h > 1.4 && !widescreen && cur_aspect != 0) widescreen = 1;   /* a wide resolution is what widescreen is for */
            if (win_mode == 2) apply_display();                                   /* exclusive: it is the display mode too */
            break; }
        case DR_ASPECT: cur_aspect = pc_cyc(cur_aspect, d, NASPECT); break;
        case DR_FPS:    g_ui_fps = eng_vsync_rate_step(g_ui_fps, d); break;
        case DR_TEXF:   g_eng_tex_filter_setting = pc_cyc(g_eng_tex_filter_setting, d, 5); break;
        case DR_ANISO:  { static const int lv[5] = { 0, 2, 4, 8, 16 }; int i = 0; for (int k = 0; k < 5; k++) if (lv[k] == g_eng_tex_aniso_setting) i = k;
                          g_eng_tex_aniso_setting = lv[pc_cyc(i, d, 5)]; break; }
        case DR_FX:     g_sprite_smooth = !g_sprite_smooth; break;
        }
        ui_controls_save();
        break;
    case P_AUDIO: {
        int v = (int)(audio_hle_volume() * 100.0f + 0.5f) + (dir ? dir * 5 : 10);
        if (v > 100) v = dir ? 100 : 0;                                           /* select wraps 100 -> mute */
        if (v < 0) v = 0;
        audio_hle_set_volume(v / 100.0f); ui_controls_save();
        break; }
    case P_CONTROLS:
        if (r == 0) { const int fp = !W16(0x3FF4); W16_SET(0x3FF4, fp ? 1 : 0); g_freeplay_cfg = fp; ui_controls_save(); }
        else if (dir != 0) break;
        else if (r <= ACT_COUNT) rebinding = r - 1;                                /* the next key (ui_handle_event) */
        else { ui_controls_defaults(); ui_controls_save(); }
        break;
    case P_LEVELS: { extern void level_select_request(int adv, int course); extern void level_select_ending(int cleared, int phase, int32_t total);
        if (r == LV_PHASE) { end_phase = pc_cyc(end_phase, d, 13); break; }
        if (dir != 0) break;
        if (r < LV_NOV0) level_select_request(1, r);
        else if (r < LV_CLEARED) level_select_request(0, r - LV_NOV0);
        else if (r == LV_CLEARED) level_select_ending(1, -1, 8995);
        else if (r == LV_BAD) level_select_ending(0, -1, 8995);
        else level_select_ending(end_phase != 9, end_phase, 8995);
        menu_open = false;
        break; }
    case P_MAPS:
        if (dir != 0) break;
        if (r < 4) { map_course = r; map_on = true; menu_open = false; map_yaw = 0.0f; map_pitch = 1.05f; map_zoom = 1.0f; map_cx = map_cy = map_cz = 0.0f; }
        else map_on = false;
        break;
    case P_RECORD: { extern int flight_rec_active(void); extern void flight_rec_start(void), flight_rec_stop(void);
        if (flight_rec_active()) flight_rec_stop(); else flight_rec_start(); break; }
    case P_TOOLS:
        if (r == 0) objects_open = !objects_open; else if (r == 1) billboards_open = !billboards_open; else banners_open = !banners_open;
        break;
    }
}
static void o_notes(int t, int r, void (*line)(const char *fmt, ...))
{
    (void)r;
    switch (t) {
    case P_GAME:
        line("Resume: back to the game.  Test mode / Service: the cabinet's test switch (F2) and service button (9).");
        line("Restart: switch the machine off and on again.  Exit: close the program. Settings are saved as soon as they are changed.");
        break;
    case P_DISPLAY: {
        int pw, ph; SDL_GL_GetDrawableSize(g_win, &pw, &ph); if (pw < 1 || ph < 1) SDL_GetWindowSize(g_win, &pw, &ph);
        int rw, rh; ui_render_res(&rw, &rh); if (rw <= 0 || rh <= 0) { rw = pw; rh = ph; }
        line("Rendering %d x %d %s  ->  window %d x %d.", rw, rh, ratio_name(rw, rh), pw, ph);
        line("Resolution is the render size: the window keeps its own size. Widescreen: more world at the sides, the HUD in the corners.");
        line("Screen refresh: how often the picture goes to the monitor. The game always makes 60 frames a second: above 60 each one is shown again (none are made up), below 60 some are skipped.");
        break; }
    case P_AUDIO: line("Left / Right: 5%% steps (hold to slide).  Select: +10%%, from 100%% back to mute."); break;
    case P_CONTROLS: line("Select an action, then press its new key (Esc cancels). Saved at once."); break;
    case P_LEVELS:
        line("Start any stage directly. ADVANCED is the story mode: day N puts the story where the machine has it after the stages before it.");
        line("The ending: the good one (final stage cleared), the bad one (time up), or any of its 13 phases.  Keys: 1-3 NOVICE, 4 final stage.");
        break;
    case P_MAPS: line("MMB / LMB drag = orbit.  Shift+MMB / RMB = pan.  Wheel = zoom.  WASD / QE = fly, Shift fast, Ctrl slow."); break;
    case P_RECORD: { extern int flight_rec_active(void), flight_rec_frames(void), flight_rec_contacts(void), flight_rec_resets(void); extern const char *flight_rec_path(void);
        if (flight_rec_active()) {
            line("REC  %d frames, %d contact, %d resets.", flight_rec_frames(), flight_rec_contacts(), flight_rec_resets());
            { const char *p = flight_rec_path(); if (p) line("%s", p); }
            line("Fly the route, then stop.");
        } else {
            line("Records position, attitude, stick and the COLLISION COLUMN per frame; a frame with contact=1 is a wall.");
            line("Key: F9 toggles it without the menu.");
        }
        break; }
    case P_TOOLS:
        line("Object list: every object drawn this frame -- hover a row to highlight it on screen, click to pin it.");
        line("Billboard list: 2D sprite billboards (particle effects etc).  Banner list: text-tilemap blocks (title / tutorial / results text).");
        line("Pause first (P), then open the menu: the lists stay still.");
        break;
    }
}
static bool o_bar(int t, int r, float *f) { if (t != P_AUDIO || r != 0) return false; *f = audio_hle_volume(); return true; }
static void o_bar_set(int t, int r, float f) { if (t == P_AUDIO && r == 0) { audio_hle_set_volume((float)(int)(f * 100 + 0.5f) / 100.0f); ui_controls_save(); } }
static const char *o_confirm(int t, int r, const char **d)
{
    if (t != P_GAME || r < 3) return NULL;
    *d = r == 3 ? "The machine is switched off and on again." : "The program closes. Your settings are saved.";
    return r == 3 ? "Restart the game?" : "Exit the game?";
}
static void o_close(void) { if (menu_open) ui_toggle(); }
static bool o_busy(void) { return rebinding >= 0; }
static const ecm_ops menu_ops = { o_npages, NULL, o_name, o_nrows, o_text, o_has_value, o_enabled, o_change, o_notes, o_bar, o_bar_set, o_confirm, o_close, o_busy };

/* a one-line hint at the bottom of the window while the menu is closed (a pad has no Esc: how to reach the menu) */
static char hint_text[96]; static int hint_left;
void ui_set_hint(const char *text, int frames) { snprintf(hint_text, sizeof hint_text, "%s", text ? text : ""); hint_left = frames; }

void ui_draw(SDL_Window *win, bool *quit) {
    if (quit_req) *quit = true;
    if (ctx && !menu_open && hint_left > 0 && hint_text[0]) {
        hint_left--;
        ecm_draw_hint(ctx, win, hint_text, 0);
        nk_sdl_render(NK_ANTI_ALIASING_ON);
        return;
    }
    if (!ctx || !menu_open) return;
    int ww, wh;
    SDL_GetWindowSize(win, &ww, &wh);
    { static int lw, lh; if (ww != lw || wh != lh) { fprintf(stderr, "[DISPLAY] f%u window now %dx%d\n", g_sys.frame_count, ww, wh); lw = ww; lh = wh; } }
    { static int done; if (!done && getenv("ENG_UI_DUMP")) { done = 1;   /* ENG_UI_DUMP=1 (tests: menu audits): every page's rows as text to the log */
        for (int t = 0; t < P_N; t++) { const int n = o_nrows(t); fprintf(stderr, "[UIDUMP] == %s (%d rows)\n", page_names[t], n);
            for (int r = 0; r < n; r++) { char l[160] = "", v[200] = ""; o_text(t, r, l, sizeof l, v, sizeof v); fprintf(stderr, "[UIDUMP] %s | %s | %s\n", page_names[t], l, v); } } } }
    if (nmodes == 0) build_modes();
    ecm_draw(ctx, win, &menu_ops, true);

    /* ---- THE OBJECT PICKER -------------------------------------------------
     * Every object drawn this frame, scrollable, with its quad count. Hovering
     * a row paints that object magenta in the scene behind this panel; clicking
     * pins it so the mouse can be moved away.
     *
     * It exists because identifying an object by its code is otherwise a
     * guessing game: a user reporting "the water disappears" cost a whole
     * session of chasing the wrong code (395-402, the sea-level sheet, which
     * the watch later proved was drawing normally the whole time). Pointing at
     * the thing is not a nicety, it is the shortest path to the right object.
     *
     * Pause first (P), THEN open the menu -- while the menu is up the game does
     * not see keys, and a frozen display list makes the list stable to read. */
    if (objects_open) {
        int n = render_objlist_count();
        if (nk_begin(ctx, "Objects on screen", nk_rect(8, 34, 240, 420),
                     NK_WINDOW_TITLE | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
                     NK_WINDOW_CLOSABLE | NK_WINDOW_BORDER)) {
            int hovered = -1;
            char buf[64];
            nk_layout_row_dynamic(ctx, 20, 1);
            snprintf(buf, sizeof buf, "%d objects drawn", n);
            nk_label(ctx, buf, NK_TEXT_LEFT);
            if (nk_button_label(ctx, "Clear highlight")) pinned_code = -1;

            nk_layout_row_dynamic(ctx, 18, 1);
            for (int i = 0; i < n; i++) {
                int code = -1, quads = 0;
                render_objlist_get(i, &code, &quads);
                snprintf(buf, sizeof buf, "%-5d  %3d quad%s", code, quads,
                         quads == 1 ? "" : "s");
                struct nk_rect b = nk_widget_bounds(ctx);
                int sel = (code == pinned_code);
                if (nk_selectable_label(ctx, buf, NK_TEXT_LEFT, &sel))
                    pinned_code = sel ? code : -1;
                if (nk_input_is_mouse_hovering_rect(&ctx->input, b)) hovered = code;
            }
            render_pick_set(hovered >= 0 ? hovered : pinned_code);
        } else {
            objects_open = false;           /* the window's close box */
            render_pick_set(-1);
        }
        nk_end(ctx);
    } else if (pinned_code >= 0) {
        render_pick_set(-1);
        pinned_code = -1;
    }

    /* ---- THE BILLBOARD PICKER -----------------------------------------
     * Same UX as Objects, but for the 2D sprite billboards (particle
     * effects like the water-contact spray, register row 134/137/138)
     * that never appear in the Objects list -- those go through the
     * SPRITE layer (sprite_draw_2d), not the 3D geometry stage. Indexed
     * by POSITION in this frame's list (not a stable code the way object
     * codes are), which is fine because the list is only meant to be read
     * while paused (P), when the display list -- and so this list -- is
     * frozen and stable, exactly like the Objects picker's own contract. */
    if (billboards_open) {
        int n = render_billboard_list_count();
        if (nk_begin(ctx, "Billboards on screen", nk_rect(8, 34, 260, 420),
                     NK_WINDOW_TITLE | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
                     NK_WINDOW_CLOSABLE | NK_WINDOW_BORDER)) {
            int hovered = -1;
            char buf[64];
            nk_layout_row_dynamic(ctx, 20, 1);
            snprintf(buf, sizeof buf, "%d billboards drawn", n);
            nk_label(ctx, buf, NK_TEXT_LEFT);
            if (n == 0) nk_label(ctx, "(pause first -- P -- for a", NK_TEXT_LEFT);
            if (n == 0) nk_label(ctx, "stable, readable list)", NK_TEXT_LEFT);
            if (nk_button_label(ctx, "Clear highlight")) pinned_billboard = -1;

            nk_layout_row_dynamic(ctx, 18, 1);
            for (int i = 0; i < n; i++) {
                int tile, x0, y0, w, h;
                render_billboard_list_get(i, &tile, &x0, &y0, &w, &h);
                snprintf(buf, sizeof buf, "tile %-5d  (%d,%d) %dx%d", tile, x0, y0, w, h);
                struct nk_rect b = nk_widget_bounds(ctx);
                int sel = (i == pinned_billboard);
                if (nk_selectable_label(ctx, buf, NK_TEXT_LEFT, &sel))
                    pinned_billboard = sel ? i : -1;
                if (nk_input_is_mouse_hovering_rect(&ctx->input, b)) hovered = i;
            }
            render_billboard_pick_set(hovered >= 0 ? hovered : pinned_billboard);
        } else {
            billboards_open = false;
            render_billboard_pick_set(-1);
        }
        nk_end(ctx);
    } else if (pinned_billboard >= 0) {
        render_billboard_pick_set(-1);
        pinned_billboard = -1;
    }

    /* ---- THE BANNER PICKER ---------------------------------------------
     * Every text_draw_rect_blink call this frame (title/tutorial/results
     * text, register row 62 -- 58 of these lost their base-code/palette
     * arguments to decompilation and drew tile 0 for a long time; this is
     * the tool to spot any that STILL do, or that show z-fighting against
     * an overlapping banner at the same tilemap cells). Same
     * index-while-paused contract as Billboards above. */
    if (banners_open) {
        int n = banner_calls_count();
        if (nk_begin(ctx, "Banners on screen", nk_rect(8, 34, 280, 420),
                     NK_WINDOW_TITLE | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
                     NK_WINDOW_CLOSABLE | NK_WINDOW_BORDER)) {
            int hovered = -1;
            char buf[80];
            nk_layout_row_dynamic(ctx, 20, 1);
            snprintf(buf, sizeof buf, "%d banner draws this frame", n);
            nk_label(ctx, buf, NK_TEXT_LEFT);
            if (n == 0) nk_label(ctx, "(pause first -- P -- for a", NK_TEXT_LEFT);
            if (n == 0) nk_label(ctx, "stable, readable list)", NK_TEXT_LEFT);
            if (nk_button_label(ctx, "Clear highlight")) pinned_banner = -1;

            nk_layout_row_dynamic(ctx, 18, 1);
            for (int i = 0; i < n; i++) {
                int col, row, w, h, base, pal;
                banner_calls_get(i, &col, &row, &w, &h, &base, &pal);
                snprintf(buf, sizeof buf, "c%-2d r%-2d %2dx%-2d base 0x%-4x pal %d",
                         col, row, w, h, base, pal);
                struct nk_rect b = nk_widget_bounds(ctx);
                int sel = (i == pinned_banner);
                if (nk_selectable_label(ctx, buf, NK_TEXT_LEFT, &sel))
                    pinned_banner = sel ? i : -1;
                if (nk_input_is_mouse_hovering_rect(&ctx->input, b)) hovered = i;
            }
            render_banner_pick_set(hovered >= 0 ? hovered : pinned_banner);
        } else {
            banners_open = false;
            render_banner_pick_set(-1);
        }
        nk_end(ctx);
    } else if (pinned_banner >= 0) {
        render_banner_pick_set(-1);
        pinned_banner = -1;
    }

    nk_sdl_render(NK_ANTI_ALIASING_ON);
}
