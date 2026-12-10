/*
 * s21_input.c -- Winning Run's cockpit on a keyboard, gamepads, joysticks and a wheel: steering, gas, brake, shift up / down, Start,
 * coins, the Test switch (a TOGGLE, like MAME's PORT_SERVICE) and the Service button. Every row is bound on the Controls page
 * (engine/twin_stick.c's binding rows): a key, a gamepad button or stick, or any joystick's axis, hat or button -- two joysticks of
 * the same model are told apart. A raw wheel and pedals are bound below.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "eng_cfg.h"
#include "eng_ui.h"
#include "twin_stick.h"
#include "eng_party.h"
#include "s21_host.h"
#include "s21_board.h"
#include "s21_io.h"
#include "ss22_host.h"

/* the Controls page's bindable rows (twin_stick.h: the eight directions first) */
/* WINNING RUN (MAME winrun): wheel AN2 (0x00..0xFF, centre 0x80), gas AN1 and brake AN3 (0x00..0x40), shift up (MCUH 0x20) and
 * down (MCUH 0x08), Start (MCUB 0x20); coins MCUC 0x20 / 0x10, Service MCUC 0x80 */
enum { CS_COIN = TS_NDIR, CS_START, CS_SERVICE, CS_COIN2, CS_TESTSW, CS_NCTL };
static const ts_def cs_ctl[CS_NCTL] = {
    [TS_L_UP]    = { "Gas",          "gas",        "Up,X", "+righttrigger" },  [TS_L_DOWN]  = { "Brake",        "brake",        "Down,Z", "+lefttrigger" },
    [TS_L_LEFT]  = { "Steer left",   "steer_left", "Left", "-leftx,dpleft" },  [TS_L_RIGHT] = { "Steer right",  "steer_right",  "Right", "+leftx,dpright" },
    [TS_R_UP]    = { "Shift up",     "shift_up",   "A", "rightshoulder,dpup" },[TS_R_DOWN]  = { "Shift down",   "shift_down",   "Q", "leftshoulder,dpdown" },
    [TS_R_LEFT]  = { "(not used)",   "unused1",    NULL, NULL },               [TS_R_RIGHT] = { "(not used)",   "unused2",      NULL, NULL },
    [CS_COIN]    = { "Coin",     "coin",    "5", "back" },    [CS_START] = { "Start", "start", "1,Return", "start" },
    [CS_SERVICE] = { "Service button", "service", "9", NULL },
    [CS_COIN2]   = { "Coin 2",       "coin2",      "6", NULL },        [CS_TESTSW] = { "Test switch (press flips it)", "test_switch", "F2", NULL },
};
static void cfg_save(const char *k, const char *v) { eng_cfg_set(k, v); }

static int test_on, test_prev;
static void test_hint(void);                          /* the test menu's keys, on screen while the Test switch is on */

/* ---- A WHEEL AND PEDALS (raw joysticks, the ones SDL has no gamepad mapping for) --------------------------------------------
 * The wheel steers, the pedals are the gas and the brake. Bound on the Controls page (Enter on a row, then move the wheel / press the
 * pedal) and saved as joy_turn / joy_gas / joy_brake in <set>_controls.cfg. An unbound wheel
 * is axis 0 of any raw joystick that has been turned (more than 1/8 of the range from where it first read, so a pedal set resting
 * off centre does not steer); pedals have no default. */
#define MAXJOY 8
static SDL_Joystick *joys[MAXJOY];
typedef struct { int axis; int invert; int dir; int rest; char guid[40]; } rawbind;   /* axis -1 = unbound; dir/rest: a pedal's travel */
static rawbind b_turn = { 0, 0, 0, 0, "" }, b_gas = { -1, 0, 0, 0, "" }, b_brake = { -1, 0, 0, 0, "" };
static int bind_loaded, learn = -1, learn_base[MAXJOY][32], turn_seen[MAXJOY], turn_rest[MAXJOY], turn_live[MAXJOY];

static void guid_of(SDL_Joystick *j, char *out) { SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(j), out, 40); }
static void bind_save(const char *key, const rawbind *b)
{
    char v[96]; snprintf(v, sizeof v, "%d,%d,%d,%d,%s", b->axis, b->invert, b->dir, b->rest, b->guid);
    eng_cfg_set(key, v);
}
static void bind_load(const char *key, rawbind *b)
{
    const char *v = eng_cfg_get(key); if (!v) return;
    rawbind t = *b; char g[48] = "";
    if (sscanf(v, "%d,%d,%d,%d,%47s", &t.axis, &t.invert, &t.dir, &t.rest, g) >= 4) { snprintf(t.guid, sizeof t.guid, "%s", g); *b = t; }
}
static void joy_open(int idx)
{
    if (SDL_IsGameController(idx)) return;
    if (!eng_party_allows(idx)) return;                       /* --pad K (a Party window): no wheel / raw joystick (engine/eng_party.h) */
    SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(idx);
    int free_slot = -1;
    for (int i = 0; i < MAXJOY; i++) { if (joys[i] && SDL_JoystickInstanceID(joys[i]) == id) return; if (!joys[i] && free_slot < 0) free_slot = i; }
    if (free_slot < 0) return;
    if ((joys[free_slot] = SDL_JoystickOpen(idx))) {
        turn_seen[free_slot] = turn_live[free_slot] = 0;
        fprintf(stderr, "[INPUT] joystick %d: %s (%d axes, %d buttons) -- wheel / pedals: Controls page, Enter on a row to bind\n", free_slot,
                SDL_JoystickName(joys[free_slot]), SDL_JoystickNumAxes(joys[free_slot]), SDL_JoystickNumButtons(joys[free_slot]));
    }
}
static int joy_axes(int i) { int n = SDL_JoystickNumAxes(joys[i]); return n > 32 ? 32 : n; }
static int bound_to(const rawbind *b, int i) { char g[40]; if (!b->guid[0]) return 1; guid_of(joys[i], g); return !strcmp(g, b->guid); }

/* the wheel, -1 (left) .. +1 (right); *on = it is turned past its deadzone */
static double raw_turn(int *on)
{
    double best = 0;
    for (int i = 0; i < MAXJOY; i++) {
        if (!joys[i] || b_turn.axis < 0 || b_turn.axis >= joy_axes(i) || !bound_to(&b_turn, i)) continue;
        if (!b_turn.guid[0] && ts_uses_joystick(joys[i])) continue;      /* the unbound default is no wheel on a joystick that IS a stick */
        int v = SDL_JoystickGetAxis(joys[i], b_turn.axis);
        if (!turn_seen[i]) { turn_seen[i] = 1; turn_rest[i] = v; }
        if (!turn_live[i] && (b_turn.guid[0] || abs(v - turn_rest[i]) > 4096)) turn_live[i] = 1;
        if (!turn_live[i]) continue;
        if (b_turn.invert) v = -v;
        double f = v / 32767.0;
        f = f > -0.003 && f < 0.003 ? 0 : (f > 0 ? f - 0.003 : f + 0.003) / 0.997;      /* a wheel's own sensor noise and nothing more */
        if (f > 1) f = 1; if (f < -1) f = -1;
        if (fabs(f) > fabs(best)) best = f;
    }
    *on = best != 0;
    return best;
}
static double raw_pedal(const rawbind *b)                /* 0 .. 1 */
{
    double best = 0;
    for (int i = 0; i < MAXJOY; i++) {
        if (!joys[i] || b->axis < 0 || b->axis >= joy_axes(i) || !bound_to(b, i)) continue;
        int r = SDL_JoystickGetAxis(joys[i], b->axis), range = b->dir > 0 ? 32767 - b->rest : b->rest + 32768, d = b->dir > 0 ? r - b->rest : b->rest - r;
        double f = range > 0 ? (double)d / range : 0;
        f = f > 0.03 ? (f - 0.03) / 0.97 : 0;
        if (f > 1) f = 1;
        if (f > best) best = f;
    }
    return best;
}
static void learn_begin(int which)
{
    learn = which;
    for (int i = 0; i < MAXJOY; i++) if (joys[i]) for (int a = 0; a < joy_axes(i); a++) learn_base[i][a] = SDL_JoystickGetAxis(joys[i], a);
    fprintf(stderr, "[INPUT] binding %s: move it now\n", which == 0 ? "the wheel (turn it RIGHT)" : which == 1 ? "the gas pedal (press it)" : "the brake pedal (press it)");
}
static void learn_step(void)
{
    for (int i = 0; i < MAXJOY && learn >= 0; i++) {
        if (!joys[i]) continue;
        for (int a = 0; a < joy_axes(i); a++) {
            int d = SDL_JoystickGetAxis(joys[i], a) - learn_base[i][a];
            if (abs(d) < 16000) continue;
            rawbind *b = learn == 0 ? &b_turn : learn == 1 ? &b_gas : &b_brake;
            b->axis = a; guid_of(joys[i], b->guid);
            if (learn == 0) { b->invert = d < 0; b->dir = b->rest = 0; turn_seen[i] = 0; turn_live[i] = 1; }
            else { b->invert = 0; b->dir = d > 0 ? 1 : -1; b->rest = learn_base[i][a]; }
            bind_save(learn == 0 ? "joy_turn" : learn == 1 ? "joy_gas" : "joy_brake", b);
            fprintf(stderr, "[INPUT] bound to %s axis %d%s\n", SDL_JoystickName(joys[i]), a, learn == 0 && b->invert ? " (inverted)" : "");
            learn = -1;
            break;
        }
    }
}
static s21_inputs cur;                            /* (defined below) */
void s21_input_init(void)
{
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK);
    ts_init(cs_ctl, CS_NCTL, cfg_save);
    ts_load_from(eng_cfg_get);
    s21_io_default_inputs(&cur);                  /* the set's DIP default (wr_set.dsw) and the pedals / wheel at rest */
}

/* the mouse wheel in the test menu: a notch = a short press of Menu up / down (8 frames down, then 8 up, so each notch is one step) */
static int wheel_up, wheel_down;
void s21_input_event(const SDL_Event *e)
{
    ts_event(e);
    if (e->type == SDL_MOUSEWHEEL && e->wheel.y > 0 && wheel_up <= 0 && wheel_down <= 0) wheel_up = 16;
    if (e->type == SDL_MOUSEWHEEL && e->wheel.y < 0 && wheel_up <= 0 && wheel_down <= 0) wheel_down = 16;
    if (e->type == SDL_JOYDEVICEADDED) joy_open(e->jdevice.which);
    else if (e->type == SDL_JOYDEVICEREMOVED) {
        for (int i = 0; i < MAXJOY; i++) if (joys[i] && SDL_JoystickInstanceID(joys[i]) == e->jdevice.which) { SDL_JoystickClose(joys[i]); joys[i] = NULL; }
    }
}

static s21_inputs cur = { .mcub = 0xFF, .mcuc = 0xFF, .mcuh = 0xFF, .dsw = 0xFF, .an = { 0xFF, 0x00, 0x80, 0x00, 0xFF, 0xFF, 0xFF, 0xFF }, .dial = { 0xFF, 0xFF, 0xFF, 0xFF } };   /* (DSW: the set's own default, s21_input_init) */

/* move an axis toward a target at the keyboard's 16 counts a frame (MAME's PORT_KEYDELTA(16) for these ports) */
static void toward(int *v, int t) { if (*v < t) *v = *v + 16 > t ? t : *v + 16; else if (*v > t) *v = *v - 16 < t ? t : *v - 16; }

void s21_input_update(void)
{
    SDL_GameControllerUpdate();
    static int wheel = 0x80;
    s21_inputs in = cur;
    in.an[0] = in.an[4] = in.an[5] = in.an[6] = in.an[7] = 0xFF;   /* unused channels (MAME: IP_ACTIVE_LOW) */
    /* the wheel: a bound raw wheel, else the stick, else the keys at MAME's 10 counts a frame, springing back */
    bool dig; const double st = ts_lever(TS_L_LEFT, TS_L_RIGHT, &dig);
    int on = 0; const double rw = raw_turn(&on);
    if (on) wheel = 0x80 + (int)lround(rw * 0x7F);
    else if (!dig && st != 0) wheel = 0x80 + (int)lround(st * 0x7F);
    else if (dig && st < 0) wheel = wheel - 10 < 0 ? 0 : wheel - 10;
    else if (dig && st > 0) wheel = wheel + 10 > 0xFF ? 0xFF : wheel + 10;
    else toward(&wheel, 0x80);
    in.an[2] = (uint8_t)wheel;
    /* the pedals: bound raw pedals, else the Gas / Brake rows (a trigger: how far; a key: all the way) */
    bool dg; const double pv = ts_lever(TS_L_DOWN, TS_L_UP, &dg);     /* > 0 gas, < 0 brake */
    double gas = pv > 0 ? pv : 0, brk = pv < 0 ? -pv : 0;
    if (b_gas.axis >= 0) { const double r = raw_pedal(&b_gas); if (r > gas) gas = r; }
    if (b_brake.axis >= 0) { const double r = raw_pedal(&b_brake); if (r > brk) brk = r; }
    in.an[1] = (uint8_t)lround(gas * 0x40); in.an[3] = (uint8_t)lround(brk * 0x40);
    const int coin = ts_held(CS_COIN), start = ts_held(CS_START), service = ts_held(CS_SERVICE);
    const int test = ts_held(CS_TESTSW);
    if (test && !test_prev) { test_on = !test_on; fprintf(stderr, "[INPUT] test switch %s\n", test_on ? "ON" : "OFF"); test_hint(); }
    test_prev = test;
    in.mcuh = (uint8_t)(0xFF & ~(ts_held(TS_R_UP) ? 0x20 : 0) & ~(ts_held(TS_R_DOWN) ? 0x08 : 0));
    in.mcuc = (uint8_t)(0xFF & ~(coin ? 0x20 : 0) & ~(ts_held(CS_COIN2) ? 0x10 : 0) & ~(service ? 0x80 : 0));
    in.mcub = (uint8_t)(0xFF & ~(start ? 0x20 : 0));
    in.dsw = (uint8_t)((cur.dsw & ~0x01) | (test_on ? 0 : 1));
    { static s21_inputs prev; static int log = -1; if (log < 0) log = getenv("CS_INLOG") != NULL;   /* CS_INLOG=1: every change of the ports */
      if (log && memcmp(&prev, &in, sizeof in)) { fprintf(stderr, "[INPUT] b %02X c %02X h %02X dsw %02X an %02X %02X %02X\n", in.mcub, in.mcuc, in.mcuh, in.dsw, in.an[1], in.an[2], in.an[3]); prev = in; } }
    s21_io_set_inputs(&in);
}

/* the game's test menu has no help on screen: the wheel moves the cursor (right = down), shift up / down change the value, Service
 * turns the page -- shown with this PC's keys (the first of each binding) */
static void first_key(int c, char *out, size_t n)
{
    char v[128]; ts_value_text(c, v, sizeof v);
    char *e = strchr(v, ','); if (e) *e = 0;
    snprintf(out, n, "%s", *v ? v : "unbound");
}
static void test_hint(void)
{
    if (!test_on) { eng_ui_set_hint("", 0); return; }
    char l[64], r[64], u[64], d[64], sv[64], t[64], h[400];
    first_key(TS_L_LEFT, l, sizeof l); first_key(TS_L_RIGHT, r, sizeof r); first_key(TS_R_UP, u, sizeof u); first_key(TS_R_DOWN, d, sizeof d);
    first_key(CS_SERVICE, sv, sizeof sv); first_key(CS_TESTSW, t, sizeof t);
    snprintf(h, sizeof h, "TEST MENU: STEER (%s / %s) MOVES, SHIFT UP / DOWN (%s / %s) CHANGES, SERVICE (%s) NEXT PAGE, TEST (%s) LEAVES", l, r, u, d, sv, t);
    eng_ui_set_hint(h, 60 * 20);
}

void s21_input_set_test(int on) { if (test_on != !!on) fprintf(stderr, "[INPUT] test switch %s\n", on ? "ON" : "OFF"); test_on = !!on; test_hint(); }

void s21_input_neutral(void)
{
    s21_inputs in = cur; in.dsw = (uint8_t)((cur.dsw & ~0x01) | (test_on ? 0 : 1));
    s21_io_set_inputs(&in);
}

/* the Controls page: every control (twin_stick.c), the axis deadzone, the Test switch, the wheel and pedals, a reset */
enum { P_DEADZONE = CS_NCTL, P_TEST, P_RESET, P_WHEEL, P_N = P_WHEEL + 3 };   /* the wheel, gas and brake of a raw wheel set */
static int nrows(void) { return P_N; }
static bool has_value(int r) { return r != P_RESET; }
static bool capture_cb(const SDL_Event *e, void *u) { (void)u; return ts_capture_event(e); }
static void text(int r, char *l, size_t ln, char *v, size_t vn)
{
    if (r < CS_NCTL) { snprintf(l, ln, "%s", ts_label(r)); ts_value_text(r, v, vn); return; }
    switch (r) {
    case P_DEADZONE: snprintf(l, ln, "Stick deadzone"); snprintf(v, vn, "%d%%", ts_deadzone()); break;
    case P_TEST: snprintf(l, ln, "Test switch"); snprintf(v, vn, "%s", test_on ? "ON" : "OFF"); break;
    case P_RESET: snprintf(l, ln, "Reset all controls"); snprintf(v, vn, "Enter: every row above back to its defaults"); break;
    default: {
        const int w = r - P_WHEEL;
        const rawbind *b = w == 0 ? &b_turn : w == 1 ? &b_gas : &b_brake;
        snprintf(l, ln, "%s", w == 0 ? "Racing wheel (optional): turn" : w == 1 ? "Racing wheel (optional): gas" : "Racing wheel (optional): brake");
        if (learn == w) snprintf(v, vn, "%s", w == 0 ? "turn the wheel RIGHT ..." : "press the pedal ...");
        else if (b->axis < 0) snprintf(v, vn, "not bound (Enter to bind)");
        else snprintf(v, vn, "axis %d%s (Enter to rebind, Left clears)", b->axis, b->invert ? " inverted" : "");
    } }
}
static void change(int r, int dir)
{
    if (r < CS_NCTL) {
        ts_change(r, dir);
        if (dir == 0) eng_ui_capture_input(capture_cb, NULL);
        return;
    }
    switch (r) {
    case P_DEADZONE: { int v = ts_deadzone() + (dir ? dir : 1) * 5; if (!dir && v > 50) v = 0; ts_set_deadzone(v); break; }   /* Enter cycles */
    case P_TEST: test_on = !test_on; fprintf(stderr, "[INPUT] test switch %s\n", test_on ? "ON" : "OFF"); break;
    case P_RESET: if (dir == 0) for (int c = 0; c < CS_NCTL; c++) ts_change(c, +1); break;
    default: {
        const int w = r - P_WHEEL;
        rawbind *b = w == 0 ? &b_turn : w == 1 ? &b_gas : &b_brake;
        if (dir < 0) { b->axis = w == 0 ? 0 : -1; b->guid[0] = 0; b->invert = b->dir = b->rest = 0; bind_save(w == 0 ? "joy_turn" : w == 1 ? "joy_gas" : "joy_brake", b); learn = -1; }
        else if (dir == 0) learn_begin(w);
    } }
}
static void notes(void (*line)(const char *fmt, ...))
{
    line("Enter on a row, then press a key or button, push a hat or move a stick (Esc cancels).");
    line("A key replaces the row's keys, a pad input its pad inputs; a joystick fills one of two joystick slots.");
    line("Left clears a row, Right puts its defaults back. Two joysticks of the same model are told apart (#2).");
}
static const eng_ui_page page = { "Controls", 640, 170, 20, nrows, has_value, NULL, text, change, notes };
const eng_ui_page *s21_input_page(void) { return &page; }
