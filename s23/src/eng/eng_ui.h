/* TIME CRISIS 2'S OWN COPY of namco-2x-systems engine/eng_ui.h (copied 2026-10-05). TC2 is independent of the System 22 project: change it here. */
/*
 * eng_ui.h -- every game's menu (src/eng/eng_ui.c): Nuklear. namco2x-experimental: a CONSOLE-STYLE screen over the paused game.
 *
 * The pages down the left (the categories: Game, Display, Audio, then the game's own -- Controls, Options...), the chosen page's
 * rows on the right (label, value between arrows; volumes and levels as bars), the page's notes under them, the buttons at the
 * bottom (a pad's or the keyboard's, whichever was used last). Laid out for 1280 x 720 and scaled to the window (4K = 3x), with
 * its own font (Poppins: fonts/ beside the program, from s23/third_party/fonts; without it, the classic font).
 *   pad    D-pad / left stick move (held: repeat), A select, B back (on the categories: close), LB / RB category, R3 / Start close
 *   keys   arrows, Enter / Space select, Backspace back, Esc close, Tab / PgUp / PgDn category
 *   mouse  click a category or a row (the arrows step a value, a volume bar can be dragged), the wheel scrolls
 * Game > Restart and Exit ask first. The game pauses while the menu is open (the host stops feeding the emulation) and gets no keys.
 * Every change goes through eng_display / eng_cfg, so it is applied at once and saved.
 *
 * One translation unit defines Nuklear's implementation (third_party/nuklear.h is the tree's one copy): a binary links either
 * this or Prop Cycle's src/ui_menu.c, never both.
 */
#ifndef ENG_UI_H
#define ENG_UI_H
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct eng_ui_page {
    const char *name;                                    /* the title on the bar */
    float drop_w;                                        /* the dropdown's width (0 = 340) */
    float label_w;                                       /* the label column's width (0 = 120) */
    float row_h;                                         /* row height (0 = 26) */
    int  (*nrows)(void);
    bool (*has_value)(int row);                          /* takes Left/Right (a value) rather than being an action; NULL = all */
    bool (*enabled)(int row);                            /* NULL = all */
    void (*text)(int row, char *label, size_t ln, char *value, size_t vn);
    void (*change)(int row, int dir);                    /* dir 0 = Enter / click, -1 / +1 = Left / Right */
    void (*notes)(void (*line)(const char *fmt, ...));   /* lines under the rows; NULL = none */
} eng_ui_page;

bool eng_ui_init(SDL_Window *win, const char *title);    /* after the GL context; false = no menu (the game runs without) */
void eng_ui_shutdown(void);
void eng_ui_add_page(const eng_ui_page *p);              /* after the standard three, in the order added */
bool eng_ui_is_open(void);
void eng_ui_set_open(bool on);
bool eng_ui_quit_requested(void);                        /* File > Exit */
bool eng_ui_restart_requested(void);                     /* File > Restart: the host re-launches the program */
void eng_ui_input_begin(void);                           /* around the host's SDL_PollEvent loop */
void eng_ui_input_end(void);
bool eng_ui_event(SDL_Event *e);                         /* true = the menu consumed it (it is open) */
void eng_ui_draw(bool *quit);
void eng_ui_draw_message(const char *const *lines, int n);   /* centred lines in a box (the link's power-on wait) */
void eng_ui_set_hint(const char *text, int frames);       /* a one-line hint at the bottom of the window for `frames` frames while the menu is closed */                            /* over the picture, into the window, before the swap */
/* the next key press is handed to cb (SDL_SCANCODE_UNKNOWN if cancelled with Esc): a key-binding row's "press a key" */
void eng_ui_capture_key(void (*cb)(SDL_Scancode sc, void *u), void *u);
/* Capture any input; return true when complete. NULL cancels on menu close. */
void eng_ui_capture_input(bool (*cb)(const SDL_Event *e, void *u), void *u);
bool eng_ui_capturing(void);
void eng_ui_goto(int page, int row);                     /* tests */
void eng_ui_nav(char k);                                 /* tests: u d l r o(k) b(ack) n(ext page) p(revious page) */
/* A LAYER: windows of its own on top of the menu (or over the game while the menu is closed), and first sight of the input --
 * the online lobby and chat (src/eng/eng_net_ui.c). draw() runs every frame inside the menu's Nuklear frame; event() sees every
 * event first, menu open or closed, and returns true to consume it (closed: the game does not see it). modal(): while true the
 * menu's own keyboard/pad navigation is off (the layer's window has the keyboard), the mouse still reaches every window. */
struct nk_context;
typedef struct eng_ui_layer {
    void (*draw)(struct nk_context *ctx, int ww, int wh, bool menu_open);
    bool (*event)(SDL_Event *e, bool menu_open);
    bool (*modal)(void);
} eng_ui_layer;
void eng_ui_add_layer(const eng_ui_layer *l);
#endif
