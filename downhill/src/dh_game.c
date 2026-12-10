/* dh_game.c -- DOWNHILL BIKERS' table for the System 23 host (../s23/include/s23_game.h): MAME's downhillu set (US, DH3 Ver. A -- the one MAME
 * runs; its parent downhill is World DH2 Ver. A) on Namco System 23 (the board Time Crisis II runs on), with the ASCA-3 I/O board (the same
 * H8/3334 program as Angler King's FCA-1, under its own "ASCA-3" name). Values from MAME's namcos23.cpp (namcos23_state::s23 / downhill,
 * ROM_START(downhillu), INPUT_PORTS_START(downhill)) and namcoio.cpp (namco_asca_3_device). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "s23_game.h"

static const eng_rom_t chips[] = {
    { "dh3vera.ic2", 0x200000, NULL, NULL, 0x5D9952E9 }, { "dh3vera.ic1", 0x200000, NULL, NULL, 0x64A236F3 },
    { "dh3vera.ic3", 0x80000, NULL, NULL, 0x98F9FC8B },  { "asc3_io-c.ic14", 0x20000, NULL, NULL, 0x2F272A7B },
    { "dh1mtah.2j", 0x800000, NULL, NULL, 0x3B56FAA7 }, { "dh1mtal.2h", 0x800000, NULL, NULL, 0x9FA07BFE },
    { "dh1cgll.4m", 0x800000, NULL, "dh1cgll.5m", 0xC0D5AD87 }, { "dh1cglm.4k", 0x800000, NULL, "dh1cglm.5k", 0x5D9A5E35 },
    { "dh1cgum.4j", 0x800000, NULL, "dh1cgum.5j", 0x1044D0A0 }, { "dh1cguu.5f", 0x800000, NULL, "dh1cguu.4f", 0x66CB0DD7 },
    { "dh1ccrl.7f", 0x400000, NULL, "dh1ccrl.7m", 0x65C857DF }, { "dh1ccrh.7e", 0x200000, NULL, "dh1ccrh.7k", 0xF21C482D },
    { "dh1pt0h.7a", 0x400000, NULL, NULL, 0x0E84A5D8 }, { "dh1pt0l.7c", 0x400000, NULL, NULL, 0xD120EEE5 },
    { "dh1pt1h.5a", 0x400000, NULL, NULL, 0x88CD4C90 }, { "dh1pt1l.5c", 0x400000, NULL, NULL, 0xDEE2F2BF },
    { "dh1pt2h.4a", 0x400000, NULL, NULL, 0x7E167C65 }, { "dh1pt2l.4c", 0x400000, NULL, NULL, 0x714E3090 },
    { "dh1wavel.2c", 0x800000, NULL, NULL, 0x10954726 }, { "dh1waveh.2a", 0x800000, NULL, NULL, 0x2ADFA312 },
};
/* downhillu.zip (a clone: a split set keeps the shared chips in downhill.zip), the parent, and the I/O board's device zip */
static const char *const zips[] = { "downhillu.zip", "downhill.zip", "namco_asca3.zip" };

int s23_rom_read(const char *dir, const char *name, uint8_t *dst, size_t n);   /* ../s23/src/s23_rom.c */

/* the boot image (4 MB at 0x1FC00000): dh3vera.ic2 and .ic1 byte-interleaved, .ic2 first: the NMON monitor and, at 0x20000, the game's ELF
 * (tools/make_prog.py prints the layout) */
static int rom_boot(const char *dir, uint8_t *boot)
{
    uint8_t *a = malloc(0x200000), *b = malloc(0x200000);
    const int ok = a && b && s23_rom_read(dir, "dh3vera.ic1", a, 0x200000) && s23_rom_read(dir, "dh3vera.ic2", b, 0x200000);
    if (ok) for (uint32_t k = 0; k < 0x200000; k++) { boot[2 * k] = b[k]; boot[2 * k + 1] = a[k]; }
    free(a); free(b);
    return ok;
}
/* the sub-CPU's (H8/3002) program: dh3vera.ic3, word-swapped (MAME ROM_LOAD16_WORD_SWAP) */
static int rom_sub(const char *dir, uint8_t *dst, size_t n)
{
    if (n < 0x80000 || !s23_rom_read(dir, "dh3vera.ic3", dst, 0x80000)) return 0;
    for (uint32_t k = 0; k < 0x80000; k += 2) { const uint8_t t = dst[k]; dst[k] = dst[k + 1]; dst[k + 1] = t; }
    return 1;
}
/* the ASCA-3 I/O board's (H8/3334) program: the first n bytes of asc3_io-c.ic14 (128 KB; the code is the first 8 KB) */
static int rom_io(const char *dir, uint8_t *dst, size_t n)
{
    uint8_t *all = malloc(0x20000);
    const int ok = all && n <= 0x20000 && s23_rom_read(dir, "asc3_io-c.ic14", all, 0x20000);
    if (ok) memcpy(dst, all, n);
    free(all);
    return ok;
}

/* THE CONTROLS (MAME INPUT_PORTS_START(downhill)): the HANDLEBAR on A/D channel 6 (JVS analog input 7; 0x0000-0xFFFF, centre 0x8000; the A/D
 * takes the top 10 bits), the PEDALS on rotary encoder 1 (the board counts the crank's turns), two BRAKE levers (left = JVS button 9,
 * p1 bit 9; right = button 8, p1 bit 10), START (button 10, p1 bit 8) and the operator's Select Up / Down / Enter (p1 bits 5, 4, 1). */
#include <SDL2/SDL.h>
#include "ss22_input.h"
extern uint16_t s23_inputs;
extern uint32_t rr_frame;
#define DH_IN_COIN      0x0001
#define DH_IN_PEDAL     0x0002
#define DH_IN_SERVICE   0x0004
#define DH_IN_TEST      0x0008
#define DH_IN_START     0x0010
#define DH_IN_BRAKE_L   0x0020
#define DH_IN_BRAKE_R   0x0040
#define DH_IN_SEL_UP    0x0080
#define DH_IN_SEL_DOWN  0x0100
#define DH_IN_ENTER     0x0200
#define DH_IN_LEFT      0x0400
#define DH_IN_RIGHT     0x0800

/* MAME namco_asca_1_device::in_r with Downhill Bikers' JVS_PLAYER1 */
static uint8_t dh_asca_in(int n, int test_on)
{
    const uint16_t in = s23_inputs;
    switch (n) {
    case 0: return (uint8_t)~((!!(in & DH_IN_ENTER)) << 3 | (!!(in & DH_IN_SEL_DOWN)) << 2 | (!!(in & DH_IN_SEL_UP)) << 1 | test_on);
    case 1: return (uint8_t)~((!!(in & DH_IN_START)) << 1 | (!!(in & DH_IN_BRAKE_L)) << 0);
    case 2: return (uint8_t)~((!!(in & DH_IN_COIN)) << 3 | (!!(in & DH_IN_BRAKE_R)) << 2);
    default: return (uint8_t)~0x03;                 /* both coin counters connected */
    }
}

/* the handlebar: a pad's left stick as it is (past a small dead zone); a key turns it steadily to that side and it springs back to the centre
 * at the same pace when let go. The game subtracts the centre stored by the test menu's I/F INITIALIZE (backup RAM 0x06000004).
 * The pedals: a held key (or a pad button) pedals at a steady cadence; a pad's right trigger sets the cadence. The board reads the counts
 * since its last read (s23_game.rotary_diff) and the sub-CPU passes them on as the pedalling speed: 8 a frame reads 55 km/h 3.5 s after
 * the GO and 84 at 4.5 s (the arcade footage: 76 and 80); from about 12 the speed is the game's top. */
static SDL_GameController *pad;
static int pad_x, pad_rt;                          /* the stick (-32768..32767) and the right trigger (0..32767) */
static uint16_t bar = 0x8000;
/* a key turns the bar to 3/4 of its travel (the game takes 0x1000 either side of the calibrated centre as dead, 0x1800 as a menu move):
 * the whole travel at once spun the bike round; a pad's stick still reaches the ends */
#define DH_KEY_LOCK 0x6000
#define DH_BAR_MAX  0x7000
static int dh_pad_axis(SDL_GameControllerAxis ax)
{
    if (!pad || !SDL_GameControllerGetAttached(pad)) {
        pad = NULL;
        int s23_pad_choice(void); const int only = s23_pad_choice();
        if (only == -3) return 0;
        for (int j = 0, gi = -1; j < SDL_NumJoysticks(); j++) if (SDL_IsGameController(j) && ++gi == (only >= 0 ? only : 0)) { pad = SDL_GameControllerOpen(j); break; }
        if (!pad) return 0;
    }
    const int v = SDL_GameControllerGetAxis(pad, ax);
    if (ax == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) return v > 2000 ? v : 0;
    const int dz = 2500;
    if (v > -dz && v < dz) return 0;
    return v > 0 ? (int)((long)(v - dz) * 32767 / (32767 - dz)) : -(int)((long)(-v - dz) * 32767 / (32768 - dz));
}
extern uint16_t s23_analog_in[8];
extern uint16_t s23_rotary_in[2];
extern float s23_rotary_rate[2];
static void dh_controls_frame(void)
{
    static int scripted = -1; if (scripted < 0) scripted = getenv("S23_ANALOG") != NULL;
    const uint16_t in = s23_inputs;
    if (!scripted) {
        const int l = (in & DH_IN_LEFT) != 0, r = (in & DH_IN_RIGHT) != 0;
        int target = l != r ? (l ? 0x8000 - DH_KEY_LOCK : 0x8000 + DH_KEY_LOCK) : pad_x ? 0x8000 + (int)((long)pad_x * 0x7FFF / 32767) : 0x8000;
        if (target < 0) target = 0;
        if (target > 0xFFFF) target = 0xFFFF;
        if (pad_x && l == r) bar = (uint16_t)target;
        else { int v = bar; const int step = 0x0800; v += target > v ? (target - v < step ? target - v : step) : -(v - target < step ? v - target : step); bar = (uint16_t)v; }
        /* never past 0x7000 from the centre: the game negates (raw - centre) into 16 bits, and a stick pushed fully left (raw 0, centre
         * 0x8000) gave -0x8000 -> +0x8000, read as -32768: full lock to the RIGHT (the user's pad: "it steers right however far left I push") */
        if (bar < 0x8000 - DH_BAR_MAX) bar = 0x8000 - DH_BAR_MAX;
        if (bar > 0x8000 + DH_BAR_MAX) bar = 0x8000 + DH_BAR_MAX;
        s23_analog_in[6] = bar;
    }
    /* the crank: counts a frame (the encoder's running count, 8 bits on the board) */
    int cadence = (in & DH_IN_PEDAL) ? 8 : 0;
    if (pad_rt) cadence = 1 + pad_rt * 13 / 32767;
    static int env = -2; if (env == -2) { const char *e = getenv("DH_PEDAL"); env = e ? atoi(e) : -1; }   /* tests: a fixed cadence */
    if (env >= 0) cadence = env;
    s23_rotary_in[0] = (uint16_t)(s23_rotary_in[0] + cadence);
    s23_rotary_rate[0] = (float)cadence;            /* the board reads the counts since its last read (s23_game.rotary_diff) */
}
static uint16_t dh_analog(int ch)
{
    static uint32_t last = ~0u;
    if (rr_frame != last) { last = rr_frame; dh_controls_frame(); }   /* once a frame, so a replay repeats it */
    return (uint16_t)((s23_analog_in[ch & 7] & 0xFFC0) >> 6);
}
extern uint16_t (*s23_asca_analog)(int ch);
__attribute__((constructor)) static void dh_controls_init(void) { s23_asca_analog = dh_analog; }

static const ss22_action dh_actions[] = {
    { "Insert coin",      "coin",     SDL_SCANCODE_5,        SDL_SCANCODE_6,       DH_IN_COIN,     0, SS22_PAD(SDL_CONTROLLER_BUTTON_BACK) },
    { "Start",            "start",    SDL_SCANCODE_1,        SDL_SCANCODE_RETURN,  DH_IN_START,    0, SS22_PAD(SDL_CONTROLLER_BUTTON_START) },
    { "Pedal",            "pedal",    SDL_SCANCODE_UP,       SDL_SCANCODE_W,       DH_IN_PEDAL,    0, SS22_PAD(SDL_CONTROLLER_BUTTON_A) },
    { "Handlebar left",   "left",     SDL_SCANCODE_LEFT,     SDL_SCANCODE_A,       DH_IN_LEFT,     0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_LEFT) },
    { "Handlebar right",  "right",    SDL_SCANCODE_RIGHT,    SDL_SCANCODE_D,       DH_IN_RIGHT,    0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) },
    { "Left brake",       "brake_l",  SDL_SCANCODE_Z,        SDL_SCANCODE_DOWN,    DH_IN_BRAKE_L,  0, SS22_PAD(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) },
    { "Right brake",      "brake_r",  SDL_SCANCODE_X,        SDL_SCANCODE_DOWN,    DH_IN_BRAKE_R,  0, SS22_PAD(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) },
    { "Select up",        "sel_up",   SDL_SCANCODE_PAGEUP,   SDL_SCANCODE_UNKNOWN, DH_IN_SEL_UP,   0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_UP) },
    { "Select down",      "sel_down", SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_UNKNOWN, DH_IN_SEL_DOWN, 0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_DOWN) },
    { "Enter",            "enter",    SDL_SCANCODE_HOME,     SDL_SCANCODE_UNKNOWN, DH_IN_ENTER,    0, SS22_PAD(SDL_CONTROLLER_BUTTON_B) },
    { "Service",          "service",  SDL_SCANCODE_9,        SDL_SCANCODE_UNKNOWN, DH_IN_SERVICE,  0, 0 },
    { "Test",             "test",     SDL_SCANCODE_F2,       SDL_SCANCODE_UNKNOWN, DH_IN_TEST,     0, 0 },
};
static void dh_send_inputs(uint16_t pressed, unsigned wheel, unsigned p1, unsigned p2)
{
    (void)wheel; (void)p1; (void)p2;
    static int scripted = -1;
    if (scripted < 0) scripted = getenv("S23_PRESS") != NULL || getenv("S23_REPLAY") != NULL;
    pad_x = dh_pad_axis(SDL_CONTROLLER_AXIS_LEFTX);
    pad_rt = dh_pad_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    if (pad && dh_pad_axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000) pressed |= DH_IN_BRAKE_L | DH_IN_BRAKE_R;   /* left trigger: both brakes */
    if (!scripted) s23_inputs = pressed;
}
static const ss22_input_game dh_input = {
    .actions = dh_actions, .n = (int)(sizeof dh_actions / sizeof *dh_actions),
    .wheel_min = 0x001, .wheel_max = 0x3FF, .wheel_key_span = 0x1FF, .wheel_step = 12,
    .notes = { "Enter, then press the new key (Esc cancels)",
               "Left / Right = handlebar, Up = pedal, Z / X = left / right brake (Down: both), 1 = START, 5 = coin",
               "Pads: left stick = handlebar, right trigger (or A) = pedal, LB / RB = brakes (left trigger: both), Start = START" },
    .send = dh_send_inputs, .test_bit = DH_IN_TEST, .service_bit = DH_IN_SERVICE,
    .light_gun = false,
};

/* THE HUD GLYPH UPLOAD'S TIME BUDGET. The HUD (speed, start / finish, the course-preview box's messages, COURSE PREVIEW) is the C361 text
 * layer: before an item is drawn its glyph set is copied into character RAM by 0x800030E4, a slice a frame, as many halfwords as
 * (500 - the beam register) * 25 -- the time left before line 250. It reads the beam (0x0682000A, line * 2) through 0x8000E69C, called
 * from 0x80003168 (return address 0x80003170), after the frame's work. On the board that work runs past vblank and the beam is low; here
 * the CPU finishes the attract frame inside vblank, the register reads 0x3C1..0x3E7, the budget is 0 and the copy never starts -- the
 * course preview had no text at all (the race, whose frame runs longer, got its slices). That one read sees line 0: the whole budget. */
static int dh_mem_read(uint32_t p, int size, uint32_t *v)
{
    if (p != 0x0682000Au || size != 2) return 0;
    extern uint8_t R[];
    const uint32_t ra = (uint32_t)R[0xFC] << 24 | (uint32_t)R[0xFD] << 16 | (uint32_t)R[0xFE] << 8 | R[0xFF];   /* $ra (Ghidra's 0xF8, BE) */
    if (ra != 0x80003170u) return 0;
    int s23_screen_read(uint32_t, int, uint32_t *);
    if (!s23_screen_read(p, size, v)) return 0;
    *v = 0;                                       /* (any line past the top cut the slice: at line 248, 100 halfwords a frame -- the course preview lost its whole HUD for ~90 frames at each message) */
    return 1;
}

/* the race HUD's section label (7200 "Sprint Section", 7201 "Downhill Section") sits on the text layer's dithered shadow strip above the
 * course bar: on the board (the attract video) the label is over that strip, not dimmed by it */
static int dh_over_text(int model) { return model == 7200 || model == 7201; }

/* AN UNCALIBRATED HANDLEBAR: the game subtracts the centre stored by the test menu's I/F INITIALIZE ("KEEP HANDLEBAR CENTER AND PUSH SERVICE
 * TO STORE THE RESULT": 0x80004060 writes "OK" at backup RAM 0x06000001 / 3 and the centre at 0x06000005 (high byte) / 7 (low); 0x80004F44
 * reads it back at power-on). A blank backup RAM gave a centre of 0: the bar at rest read as full lock and the bike steered itself into
 * the wall. A board without that mark starts with the centre at 0x8000, the resting value here; I/F INITIALIZE still stores a new one. */
static void dh_backup_ready(void)
{
    uint8_t *s23_vram_ptr(uint32_t p);
    uint8_t *b = s23_vram_ptr(0x06000000u);
    if (!b || (b[1] == 'O' && b[3] == 'K')) return;
    b[0] = 0; b[1] = 'O'; b[2] = 0; b[3] = 'K'; b[4] = 0; b[5] = 0x80; b[6] = 0; b[7] = 0x00;
}

/* THE RIDER'S BIO (after RIDER SELECTION): for 8 frames the game draws the left half -- the name / team / bike card, the bike panel -- and a
 * black backdrop (0x8007C6E4), then only the rider's card on the right (0x8007C220) and, later, a little 3D window over the top left. The
 * board does not clear its picture between frames: what was drawn stays until drawn over (the arcade footage keeps the left half through
 * the whole bio). Here every frame starts blank, so the left half went black. Those quads are kept and drawn again in each later frame that
 * has no direct quad but the card (or none: the window frames), behind every model, until the game draws anything else.
 * THE WINDOW FRAMES (the rider's clip over the top left): the game draws only the clip -- not the card on the right nor the 3D rider in
 * front of it, which stay on the arcade's screen as last drawn (the footage: the rider stands there, still, through the whole clip). The
 * last frame that drew the card is kept too (the card and the models: the rider) and drawn again in each window frame. */
#include "../../s23/src/s23_c435.h"
static void dh_bio(s23_render_list *l)
{
    static s23_render_entry keep[4], last[768]; static int nkeep, nlast, active, frames;
    int panels = 0, card = 0, other = 0;
    for (int i = 0; i < l->count; i++) {
        const s23_render_entry *e = &l->e[i];
        if (e->type != S23_RE_DIRECT) continue;
        int x0 = 9999, x1 = -9999;                      /* the quad's screen columns (each corner: u, v, x, y, ...) */
        for (int v = 0; v < 4; v++) { const int x = (int16_t)e->d[4 + v * 6 + 2] + 320; if (x < x0) x0 = x; if (x > x1) x1 = x; }
        if (e->d[1] == 0x0000 && x0 == 16 && x1 == 336) panels++;          /* the left half: name card, bike panel (any rider) */
        else if (e->d[1] == 0x0F00 && x0 == 336 && x1 == 624) card++;     /* the rider's card */
        else if (!(e->d[1] == 0x0FFF && e->d[0] == 0x0FF0)) other++;     /* (the backdrop) */
    }
    if (panels) {                                       /* the bio's first frames: keep its quads (the panels and the backdrop) */
        nkeep = 0; nlast = 0;
        for (int i = 0; i < l->count && nkeep < 4; i++) if (l->e[i].type == S23_RE_DIRECT) keep[nkeep++] = l->e[i];
        for (int k = 0; k < nkeep; k++) if (keep[k].d[1] == 0x0000) { keep[k].d[1] = 0x0E5F; keep[k].d[0] = (uint16_t)((keep[k].d[0] & 0xF000) | 0x0FFF); }
            /* redrawn behind the 3D models: direct_prio 7 (bits 9-11), one priority step further (bits 6-8 = 1) and the deepest depth step
             * (0x1FFFF) -- behind every model, in front of the page's backdrop (priority 15). What stays on the board's screen is only what
             * nothing draws over: in front of the 3D window's sky dome (as before) the name card's "Name / Signature" rows showed through
             * the top of the rider's clip, where the arcade footage shows the clip's sky */
        active = 1; frames = 0;
        return;
    }
    if (!active) return;
    if (other || ++frames > 600) { active = 0; return; }
    if (card) {                                         /* the rider's frames: remember the card and the models (the rider, in its own window on the right) */
        nlast = 0;
        for (int i = 0; i < l->count && nlast < 768; i++) { const s23_render_entry *e = &l->e[i];
            if (e->type == S23_RE_DIRECT ? e->d[1] == 0x0F00 : e->type == S23_RE_MODEL)
                last[nlast++] = *e; }
    } else for (int k = 0; k < nlast && l->count < S23_RENDER_MAX; k++) l->e[l->count++] = last[k];   /* a window frame: they stay on screen */
    for (int k = 0; k < nkeep && l->count < S23_RENDER_MAX; k++) l->e[l->count++] = keep[k];
}

/* WIDESCREEN (16:9 on): the flat 2D pictures end at the 4:3 edges. Two kinds of direct quad that reach an edge are continued into the side
 * strip, by copies of a slice at that edge as wide as the texture's own period there (else one 16-pixel tile): the pages' backdrops and the
 * panels framing a model window (texture page 0xA000, palette 0x5100: the attract's cream and blue-striped pages, the selections) -- the
 * panels then mask the model's overflow in the strips too -- and the race HUD bar (page 0x9000, palette 0x7400, at the bottom). Not the
 * tread bars with their titles, not the dark gradient pages (the warning, GAME OVER), and nothing in a frame whose bike pictures (page
 * 0x1000) reach an edge (the Results' scrolling tiles). 4:3 is untouched. */
static const uint8_t *dh_tex; static const uint32_t *dh_tm; static const uint8_t *dh_ta;
static int dh_texel(uint32_t u, uint32_t v)            /* the pen at texel u, v (MAME texture_lookup, without the palette) */
{
    const uint32_t id = ((u >> 4) & 0xFF) | ((v << 4) & 0x1FFF00u);
    const uint32_t t = dh_tm[id], a = dh_ta[id];
    if (a & 1) v = ~v;
    if (a & 2) u = ~u;
    if (a & 4) { const uint32_t w = u; u = v; v = w; }
    return dh_tex[t | ((v << 4) & 0xF0) | (u & 0x0F)];
}
#define DQ_U(e, k) ((int)((e)->d[4 + (k) * 6] >> 4))
#define DQ_V(e, k) ((int)((e)->d[4 + (k) * 6 + 1] >> 4))
#define DQ_X(e, k) ((int)(int16_t)(e)->d[4 + (k) * 6 + 2] + 320)
#define DQ_Y(e, k) ((int)(int16_t)(e)->d[4 + (k) * 6 + 3] + 240)
static void dh_wide_fill(s23_render_list *l, int ex)
{
    if (!dh_tex) { void s23_render_assets(const uint8_t **, const uint32_t **, const uint8_t **); s23_render_assets(&dh_tex, &dh_tm, &dh_ta); if (!dh_tex) return; }
    const int n0 = l->count;
    for (int i = 0; i < n0; i++) {                       /* the Results page: no strips at all */
        const s23_render_entry *e = &l->e[i];
        if (e->type != S23_RE_DIRECT || ((e->d[2] & 0xF) << 12 | ((e->d[2] >> 7) & 1) << 16) != 0x1000) continue;
        for (int k = 0; k < 4; k++) if (DQ_X(e, k) <= 0 || DQ_X(e, k) >= 640) return;
    }
    for (int i = 0; i < n0; i++) {
        const s23_render_entry *e = &l->e[i];
        if (e->type != S23_RE_DIRECT || e->vp_size_x != 320 || e->vp_size_y != 240 || e->vp_offset_x || e->vp_offset_y) continue;
        int x0 = 9999, x1 = -9999, y0 = 9999, y1 = -9999;
        for (int k = 0; k < 4; k++) { if (DQ_X(e, k) < x0) x0 = DQ_X(e, k); if (DQ_X(e, k) > x1) x1 = DQ_X(e, k); if (DQ_Y(e, k) < y0) y0 = DQ_Y(e, k); if (DQ_Y(e, k) > y1) y1 = DQ_Y(e, k); }
        if (x1 - x0 < 16 || (x0 > 0 && x1 < 640)) continue;
        { const int tb_ = (e->d[2] & 0xF) << 12 | ((e->d[2] >> 7) & 1) << 16, pal_ = e->d[2] & 0x7F00;
          if (!((tb_ == 0xA000 && pal_ == 0x5100) || (tb_ == 0x9000 && pal_ == 0x7400 && y0 >= 400))) continue; }
        int ok = 1, ua = 0, ub = 0, va = 0, vb = 0;            /* an upright rectangle, u along x only, v along y only */
        for (int k = 0; k < 4 && ok; k++) {
            const int x = DQ_X(e, k), y = DQ_Y(e, k);
            if ((x != x0 && x != x1) || (y != y0 && y != y1)) ok = 0;
            for (int j = 0; j < 4; j++) { if (DQ_X(e, j) == x && DQ_U(e, j) != DQ_U(e, k)) ok = 0; if (DQ_Y(e, j) == y && DQ_V(e, j) != DQ_V(e, k)) ok = 0; }
            if (x == x0) ua = DQ_U(e, k); else ub = DQ_U(e, k);
            if (y == y0) va = DQ_V(e, k); else vb = DQ_V(e, k);
        }
        if (!ok) continue;
        const uint32_t tb = (uint32_t)((e->d[2] & 0xF) << 12 | ((e->d[2] >> 7) & 1) << 16);
        const float dudx = (float)(ub - ua) / (float)(x1 - x0);
        for (int side = 0; side < 2; side++) {
            if (side == 0 ? x0 > 0 : x1 < 640) continue;
            const int edge = side == 0 ? x0 : x1, dir = side == 0 ? 1 : -1;   /* inward from the edge */
            int per = 0;
            for (int P = 8; P <= 256 && !per; P += 8) {   /* the texture's period inward from the edge, in pixels */
                int same = 1;
                for (int yy = y0; yy < y1 && same; yy += 3) {
                    const int vv = va + (int)((float)(vb - va) * (float)(yy - y0) / (float)(y1 - y0));
                    const int win = P > 128 ? P : 128;            /* (at least 128 columns must repeat: a few alike columns are no period) */
                    if (win + P > x1 - x0) { same = 0; break; }
                    for (int q = 0; q < win && same; q += 1) {
                        const int xa = edge + (dir > 0 ? q : -1 - q), xb = xa + dir * P;
                        const int u1 = ua + (int)(dudx * (float)(xa - x0)), u2 = ua + (int)(dudx * (float)(xb - x0));
                        if (dh_texel((uint32_t)u1, (uint32_t)vv + tb) != dh_texel((uint32_t)u2, (uint32_t)vv + tb)) same = 0;
                    }
                }
                if (same) per = P;
            }
            if (!per) per = 16;
            if (per > x1 - x0) per = x1 - x0;
            /* the slice: edge .. edge + dir * per, copied outward k times */
            const int sa = side == 0 ? x0 : x1 - per, sb = sa + per;
            const int usa = ua + (int)(dudx * (float)(sa - x0)), usb = ua + (int)(dudx * (float)(sb - x0));
            for (int k = 1; k * per < ex + per && l->count < S23_RENDER_MAX; k++) {
                const int sh = side == 0 ? -k * per : k * per;
                if (side == 0 ? sb + sh <= -ex : sa + sh >= 640 + ex) break;
                s23_render_entry c = *e;
                for (int j = 0; j < 4; j++) {
                    const int lo = DQ_X(e, j) == x0;           /* this corner on the quad's left */
                    c.d[4 + j * 6] = (uint16_t)((lo ? usa : usb) << 4 | (e->d[4 + j * 6] & 0xF));
                    c.d[4 + j * 6 + 2] = (uint16_t)(int16_t)((lo ? sa : sb) + sh - 320);
                }
                l->e[l->count++] = c;
            }
        }
    }
}

/* THE LETTERS ("ready", "set", "go!", "time is up!", the ranking and name-entry initials; models 7232 + letter, "a" first): every polygon
 * samples a patch of noise texels (u 0x1A0-0x200, v 0xF80-0xFE0 of page 0x1000, palette 0x1C -- coloured static, as MAME shows them); on
 * the arcade footage each letter is ONE colour, and it changes: "ready / set / go!" flash, the ranking's initials fade from one colour to
 * the next. The colour is a pen the game animates in palette bank 0, chosen by the model's texture-scroll offset (C435 state 4.2, "tx",
 * the header's 0x200 bit): pen 0x80 + tx. Measured 2026-12-03: the race words are sent with tx 1 and pen 0x81 flips yellow / red every
 * frame; the ranking's five rows with tx 2..6, pens 0x82-0x86 sliding green -> orange -> red over its pages, nothing else changing (the
 * C435 states, palette 0x1C). So each glyph polygon is drawn in that pen (s23_game.h poly_solid 3). */
static int dh_poly_solid(const void *ev, int tbase, int u0, int v0, int u1, int v1, uint32_t *rgb)
{
    const s23_render_entry *e = (const s23_render_entry *)ev;
    if (tbase == 0x1000 && u0 >= 0x1A0 && u1 <= 0x200 && v0 >= 0xF80 && v1 <= 0xFE0) { *rgb = 0x80u + ((uint32_t)e->tx & 0x7Fu); return 3; }
    return 0;
}

/* THE FILM'S COLLAGE (the attract's riding film, after the woods run): four little windows open one after the other in the corners -- top
 * right, top left, bottom left, bottom right -- then one grows from the middle back to the full screen. The game draws only the window of
 * the moment and nothing else (no backdrop): on the board, which does not clear its picture between frames (dh_bio above), the last
 * full-screen picture of the film stays around them and every window keeps its last picture when the next one opens (the arcade footage).
 * Here every frame starts blank: each window stood alone on black. So in a frame whose models are all inside windows and which has no
 * direct quad, the last full-screen frame's models are drawn again behind everything (vp_prio 7: the furthest key, include/s23_game.h
 * prio_vpp) and each earlier window's last models in front of them (6), each still clipped to its own window; a frame with a direct quad
 * or a full-screen model is drawn as it is and becomes the new picture to keep. */
static int dh_win_full(const s23_render_entry *e) { return e->vp_size_x == 320 && e->vp_size_y == 240 && !e->vp_offset_x && !e->vp_offset_y; }
static int dh_win_same(const s23_render_entry *a, const s23_render_entry *b)
{ return a->vp_size_x == b->vp_size_x && a->vp_size_y == b->vp_size_y && a->vp_offset_x == b->vp_offset_x && a->vp_offset_y == b->vp_offset_y; }
static void dh_collage(s23_render_list *l)
{
    enum { NBG = 1500, NWIN = 6, NWE = 700 };
    static s23_render_entry bg[NBG], win[NWIN][NWE]; static int nbg, nwin, nwe[NWIN];
    int direct = 0, full = 0, part = 0;
    for (int i = 0; i < l->count; i++) { const s23_render_entry *e = &l->e[i];
        if (e->type != S23_RE_MODEL) { direct++; continue; }
        if (dh_win_full(e)) full++; else part++; }
    static int lg = -1; if (lg < 0) lg = getenv("DH_COLLAGE_LOG") != NULL;
    if (lg) { extern uint32_t rr_frame; fprintf(stderr, "[COLLAGE] f%u direct %d full %d window %d kept %d + %d windows\n", rr_frame, direct, full, part, nbg, nwin); }
    if (direct || (full && part) || (!full && !part)) { nbg = nwin = 0; return; }
    if (full) {                                         /* a full-screen picture: the one to keep */
        nbg = 0; nwin = 0;
        for (int i = 0; i < l->count && nbg < NBG; i++) bg[nbg++] = l->e[i];
        return;
    }
    if (!nbg) return;                                   /* windows with no film picture before them: not the collage */
    const int n0 = l->count;
    for (int k = 0; k < nbg && l->count < S23_RENDER_MAX; k++) { l->e[l->count] = bg[k]; l->e[l->count++].vp_prio = 0x27; }
    for (int w = 0; w < nwin; w++) {
        int now = 0; for (int i = 0; i < n0 && !now; i++) now = dh_win_same(&l->e[i], &win[w][0]);
        if (now) continue;                              /* this window is drawn anew */
        for (int k = 0; k < nwe[w] && l->count < S23_RENDER_MAX; k++) { l->e[l->count] = win[w][k]; l->e[l->count++].vp_prio = 0x26; }
    }
    int s23_gl_wide(void);
    if (s23_gl_wide() > 0)                              /* WIDESCREEN: a window at a 4:3 edge goes on to the screen's edge (s23_render_entry.wide_ext) -- with all
                                                         * four up, the film picture kept behind them no longer shows in the side strips */
        for (int i = 0; i < l->count; i++) { s23_render_entry *e = &l->e[i];
            if (dh_win_full(e)) continue;
            const int cl = 320 - e->vp_size_x + e->vp_offset_x, cr = 320 + e->vp_size_x + e->vp_offset_x;
            e->wide_ext = (uint8_t)((cl <= 0) | (cr >= 640) << 1); }
    for (int i = 0; i < n0; i++) {                      /* remember this frame's windows */
        int w = 0; while (w < nwin && !dh_win_same(&l->e[i], &win[w][0])) w++;
        if (w == nwin) { if (nwin == NWIN) continue; nwe[nwin++] = 0; }
        int done = 0; for (int j = 0; j < i && !done; j++) done = dh_win_same(&l->e[j], &l->e[i]);
        if (!done) nwe[w] = 0;                          /* the first of this window's entries in this frame: start its list again */
        if (nwe[w] < NWE) win[w][nwe[w]++] = l->e[i];
    }
}

static void dh_list_hook(void *lv)
{
    s23_render_list *l = (s23_render_list *)lv;
    dh_bio(l);
    dh_collage(l);
    int s23_gl_wide(void); const int ex = s23_gl_wide();
    if (ex > 0) dh_wide_fill(l, ex);
}

#include "eng_ui.h"
extern const eng_ui_page ff_link_page;            /* the Network page (../finfurl/src/ff_link.c) */
extern const s23_link_ops ff_link_ops;            /* the cabinet link: up to 4 cabinets on the C422 ring (../finfurl/src/ff_link.c) */
static void dh_menu_pages(void) { eng_ui_add_page(&ff_link_page); }

const s23_game_t s23_game = {
    .link = &ff_link_ops, .menu_pages = dh_menu_pages,   /* linked: up to 4 cabinets on the C422 ring (each its own PCB ID,
                                                   * GAME OPTIONS, RAM 0x8037DD62); its Network page */
    .title = "Downhill Bikers", .tag = "downhill", .window_title = "Downhill Bikers", .mame_set = "downhillu",
    .zip_help = "MAME's downhillu.zip (Downhill Bikers, US DH3 Ver. A) with its parent downhill.zip, and namco_asca3.zip",
    .zips = zips, .nzips = (int)(sizeof zips / sizeof zips[0]), .chips = chips, .nchips = (int)(sizeof chips / sizeof chips[0]),
    .io_asca3 = 1, .asca_in = dh_asca_in, .input = &dh_input, .mem_read = dh_mem_read, .over_text = dh_over_text,
    .prio_vpp = 1,                                /* the CONTROLS pages' race clip over the frame (include/s23_game.h) */
    .no_depth = 1,                                /* Display > Depth not offered: no change here, and its bands are 7 bits */
    .direct_prio = 1,                             /* the rider cards behind the riders (include/s23_game.h) */
    .direct_cmode1_over_text = 1,                 /* the attract's striped title boxes (colour mode 1) over the text layer: HOW TO RIDE THE BICYCLE's
                                                   * scanline shade (text-layer rows) no longer crosses its title box's top and bottom (the arcade video) */
    .vp_clip_asym = 1,                            /* the race view down to the bottom line (include/s23_game.h) */
    .vp_zero_closed = 1,                          /* CONTROLS: no race clip before its box opens (include/s23_game.h) */
    .backup_ready = dh_backup_ready, .list_hook = dh_list_hook,
    .wide_fill = 1,                               /* 16:9: full-screen picture models into the side strips (include/s23_game.h) */
    .wide_text_wrap = 1, .wide_text_wrap_y0 = 392,  /* 16:9: the text layer's black lines and the HUD's dithered strip (include/s23_game.h) */
    .direct_uv_edge = 1,                          /* the full-screen pictures without the next texel along their edges (include/s23_game.h) */
    .poly_solid = dh_poly_solid,                  /* the letters in one colour: palette pen 0x80 + their tx (include/s23_game.h) */
    .uv_edge = 1,                                 /* the title logo's right and bottom edge without the next texels (include/s23_game.h) */
    .shade_full = 1,                              /* the sky dome's bright rim (include/s23_game.h) */
    .rotary_diff = 1,                             /* the pedal encoder: counts since the last read (include/s23_game.h) */
    .irq_prompt = 1,
    .twin = 0, .evo2 = 0,
    .clock = 169344000u,                          /* BUSCLOCK * 5 */
    .px_num = 200, .px_den = 1323,                /* 25.6 MHz / 169.344 MHz */
    .sub_div = 10,                                /* 16.9344 MHz */
    .io_num = 64, .io_den = 735,                  /* 14.7456 MHz */
    .c352_div = 1920,                             /* 88200 Hz */
    /* MAME namcos23_state::machine_start: IRQ0 vblank, IRQ1 C361 + sub-CPU, IRQ2 C435, IRQ3 C422, IRQ5 RS-232 */
    .ip = { [S23_SRC_VBLANK] = S23_IP(0), [S23_SRC_C361] = S23_IP(1), [S23_SRC_SUB] = S23_IP(1), [S23_SRC_C435] = S23_IP(2),
            [S23_SRC_C422] = S23_IP(3), [S23_SRC_TIMER] = S23_IP(5) },
    .boot_size = 0x400000, .rom_boot = rom_boot, .rom_sub = rom_sub, .rom_io = rom_io, .io_rom_size = 0x4000, .c417_status = 0x008E, .depth_default = 0,
    .data_rom = { { "dh1mtah.2j", "dh1mtal.2h" }, { NULL, NULL } },
    .npt = 3, .pt_rom = { { "dh1pt0h.7a", "dh1pt0l.7c" }, { "dh1pt1h.5a", "dh1pt1l.5c" }, { "dh1pt2h.4a", "dh1pt2l.4c" } },
    .ccrl = "dh1ccrl.7f", .ccrh = "dh1ccrh.7e", .cg = { "dh1cgll.4m", "dh1cglm.4k", "dh1cgum.4j", "dh1cguu.5f" },
    .wave = { "dh1wavel.2c", "dh1waveh.2a" },
};
