/* gp_game.c -- 500 GP's table for the System 23 host (../s23/include/s23_game.h): MAME's 500gp set (US, 5GP3 Ver. C) on Namco SUPER
 * System 23 (MAME machine ss23: the System 23 map and clocks, as Angler King), with the FCA-1 I/O board (JVS namco_fca10: the H8/3334 program
 * of the ASCA-3 under the FCA-1 name, as Angler King's). Values from MAME's namcos23.cpp (namcoss23_state::_500gp, ROM_START(500gp),
 * INPUT_PORTS_START(500gp)) and namcoio.cpp (namco_asca_1_device::in_r, adc_r). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "s23_game.h"

/* The I/O board's JVS identification string, at 0x1082 in its ROM: MAME's current device ROM (asc3_io-c.ic14, namco_fca10.zip) names the
 * board "ASCA-3;Ver2.04", the older dump in 500gp.zip (asc3_io-c1.ic14) "FCA-1;Ver1.00" -- the board 500 GP shipped with. The 8 KB of
 * program are the same; the newer dump is turned into the older one on unpacking (as Angler King's, ../aking/src/ak_game.c). */
#define GP_IO_ID_AT 0x1082
static const char gp_id_asca3[] = "namco ltd.;ASCA-3;Ver2.04;JPN,Multipurpose + Rotary Encoder";
static const char gp_id_fca1[]  = "namco ltd.;FCA-1;Ver1.00;JPN,Multipurpose + Rotary Encoder";
static void gp_io_fca1(uint8_t *d, uint32_t n)
{
    if (n < GP_IO_ID_AT + sizeof gp_id_asca3 || memcmp(d + GP_IO_ID_AT, gp_id_asca3, sizeof gp_id_asca3)) return;
    memset(d + GP_IO_ID_AT, 0, sizeof gp_id_asca3);
    memcpy(d + GP_IO_ID_AT, gp_id_fca1, sizeof gp_id_fca1);
}

static const eng_rom_t chips[] = {
    { "5gp3verc.2", 0x200000, NULL, NULL, 0xE2D43468 }, { "5gp3verc.1", 0x200000, NULL, NULL, 0xF6EFC94A },
    { "5gp3verc.3", 0x80000, NULL, NULL, 0xB323ABDF },
    { "asc3_io-c1.ic14", 0x20000, NULL, "asc3_io-c.ic14", 0xB6627A0E, 0x2F272A7B, gp_io_fca1 },
    { "5gp1mtah.2j", 0x800000, NULL, NULL, 0x246E4B7A }, { "5gp1mtal.2h", 0x800000, NULL, NULL, 0x1BB00C7B },
    { "5gp1mtbh.2m", 0x800000, NULL, NULL, 0x352360E8 }, { "5gp1mtbl.2f", 0x800000, NULL, NULL, 0x66640606 },
    { "5gp1cgll.4m", 0x800000, NULL, NULL, 0x0CC5BF35 }, { "5gp1cglm.4k", 0x800000, NULL, NULL, 0x31557D48 },
    { "5gp1cgum.4j", 0x800000, NULL, NULL, 0x0265B701 }, { "5gp1cguu.4f", 0x800000, NULL, NULL, 0xC411163B },
    { "5gp1ccrl.7f", 0x400000, NULL, NULL, 0xE7C77E1F }, { "5gp1ccrh.7e", 0x200000, NULL, NULL, 0xB2EBA764 },
    { "5gp1pt0h.7a", 0x400000, NULL, NULL, 0x5746A8CD }, { "5gp1pt0l.7c", 0x400000, NULL, NULL, 0xA0ECE0A1 },
    { "5gp1pt1h.5a", 0x400000, NULL, NULL, 0xB1FEB5DF }, { "5gp1pt1l.5c", 0x400000, NULL, NULL, 0x80B25AD2 },
    { "5gp1pt2h.4a", 0x400000, NULL, NULL, 0x9A693771 }, { "5gp1pt2l.4c", 0x400000, NULL, NULL, 0x9289DBEB },
    { "5gp1pt3h.3a", 0x400000, NULL, NULL, 0x26EAA400 }, { "5gp1pt3l.3c", 0x400000, NULL, NULL, 0x480B120D },
    { "5gp1wavel.2c", 0x800000, NULL, NULL, 0xAA634CC2 }, { "5gp1waveh.2a", 0x800000, NULL, NULL, 0x1E3523E8 },
};
/* 500gp.zip, then the device zip current MAME splits the I/O ROM into */
static const char *const zips[] = { "500gp.zip", "namco_fca10.zip" };

int s23_rom_read(const char *dir, const char *name, uint8_t *dst, size_t n);   /* ../s23/src/s23_rom.c */

/* the boot ROM (4 MB at 0x1FC00000): 5gp3verc.2 and .1 byte-interleaved, .2 first (MAME ROM_LOAD16_BYTE): the NMON monitor ("NMON 1.0.8-sys23
 * for SYSTEM23 P1") and, 0x20000 on, the game's ELF (tools/make_prog.py prints the layout) */
static int rom_boot(const char *dir, uint8_t *boot)
{
    uint8_t *a = malloc(0x200000), *b = malloc(0x200000);
    const int ok = a && b && s23_rom_read(dir, "5gp3verc.1", a, 0x200000) && s23_rom_read(dir, "5gp3verc.2", b, 0x200000);
    if (ok) for (size_t k = 0; k < 0x200000; k++) { boot[2 * k] = b[k]; boot[2 * k + 1] = a[k]; }
    free(a); free(b);
    return ok;
}
/* the sub-CPU's (H8/3002) program: 5gp3verc.3, word-swapped (MAME ROM_LOAD16_WORD_SWAP) */
static int rom_sub(const char *dir, uint8_t *dst, size_t n)
{
    if (n < 0x80000 || !s23_rom_read(dir, "5gp3verc.3", dst, 0x80000)) return 0;
    for (size_t k = 0; k + 1 < 0x80000; k += 2) { const uint8_t t = dst[k]; dst[k] = dst[k + 1]; dst[k + 1] = t; }
    return 1;
}
/* the I/O board's (H8/3334) program: the first n bytes of asc3_io-c1.ic14 (128 KB; only the first 8 KB hold code) */
static int rom_io(const char *dir, uint8_t *dst, size_t n)
{
    uint8_t *all = malloc(0x20000);
    const int ok = all && n <= 0x20000 && s23_rom_read(dir, "asc3_io-c1.ic14", all, 0x20000);
    if (ok) gp_io_fca1(all, 0x20000);              /* an ASCA-3 dump renamed by hand: the FCA-1 name */
    if (ok) memcpy(dst, all, n);
    free(all);
    return ok;
}

/* THE CONTROLS (MAME INPUT_PORTS_START(500gp)): the THROTTLE (JVS analog input 1 = the board's A/D channel 0), the BRAKE (input 2, channel 1),
 * the BANK -- leaning the bike -- (input 3, channel 2); 0x0000-0xFFFF, the A/D takes the top 10 bits. Buttons on JVS_PLAYER1: START (bit 1),
 * Select Up / Down (bits 5, 4), View (bit 9), Tank (bit 12) and the cabinet type (bit 8: 1 = Standard, 0 = Deluxe). */
#include <SDL2/SDL.h>
#include "ss22_input.h"
extern uint16_t s23_inputs;
extern uint32_t rr_frame;
#define GP_IN_COIN      0x0001
#define GP_IN_THROTTLE  0x0002
#define GP_IN_SERVICE   0x0004
#define GP_IN_TEST      0x0008
#define GP_IN_START     0x0010
#define GP_IN_BRAKE     0x0020
#define GP_IN_VIEW      0x0040
#define GP_IN_SEL_UP    0x0080
#define GP_IN_SEL_DOWN  0x0100
#define GP_IN_TANK      0x0200
#define GP_IN_LEFT      0x0400
#define GP_IN_RIGHT     0x0800

/* MAME namco_asca_1_device::in_r with 500 GP's JVS_PLAYER1 */
static int gp_cabinet_run(void);
static uint8_t gp_asca_in(int n, int test_on)
{
    const uint16_t in = s23_inputs;
    const int deluxe = gp_cabinet_run();           /* bit 8: 1 = Standard, 0 = Deluxe (500GP Options > Cabinet) */
    switch (n) {
    case 0: return (uint8_t)~((!!(in & GP_IN_START)) << 3 | (!!(in & GP_IN_SEL_DOWN)) << 2 | (!!(in & GP_IN_SEL_UP)) << 1 | test_on);
    case 1: return (uint8_t)~((!deluxe) << 1 | (!!(in & GP_IN_VIEW)) << 0);
    case 2: return (uint8_t)~((!!(in & GP_IN_COIN)) << 3 | (!!(in & GP_IN_TANK)) << 0);
    default: return (uint8_t)~0x03;                 /* both coin counters connected */
    }
}

/* the analog controls: keys move them at MAME's PORT_KEYDELTA pace (2560 a frame) and they spring back; a pad's left stick banks, its right
 * trigger throttles, its left trigger brakes */
static SDL_GameController *pad;
static int pad_x, pad_rt, pad_lt;
static uint16_t ctl_throttle = 0x0100, ctl_brake = 0x0100, ctl_bank = 0x8000;
static int gp_pad_axis(SDL_GameControllerAxis ax)
{
    if (!pad || !SDL_GameControllerGetAttached(pad)) {
        pad = NULL;
        int s23_pad_choice(void); const int only = s23_pad_choice();
        if (only == -3) return 0;
        for (int j = 0, gi = -1; j < SDL_NumJoysticks(); j++) if (SDL_IsGameController(j) && ++gi == (only >= 0 ? only : 0)) { pad = SDL_GameControllerOpen(j); break; }
        if (!pad) return 0;
    }
    const int v = SDL_GameControllerGetAxis(pad, ax);
    if (ax == SDL_CONTROLLER_AXIS_TRIGGERRIGHT || ax == SDL_CONTROLLER_AXIS_TRIGGERLEFT) return v > 2000 ? v : 0;
    const int dz = 2500;
    if (v > -dz && v < dz) return 0;
    return v > 0 ? (int)((long)(v - dz) * 32767 / (32767 - dz)) : -(int)((long)(-v - dz) * 32767 / (32768 - dz));
}
extern uint16_t s23_analog_in[8];
static int toward(int v, int target, int step) { return v < target ? (target - v < step ? target : v + step) : (v - target < step ? target : v - step); }
static void gp_controls_frame(void)
{
    static int scripted = -1; if (scripted < 0) scripted = getenv("S23_ANALOG") != NULL;
    extern int s23_rec_analog_replay;
    if (scripted || s23_rec_analog_replay) return;     /* (a replay of a recording with the analog inputs sets them itself) */
    const uint16_t in = s23_inputs;
    const int step = 2560;
    int t = (in & GP_IN_THROTTLE) ? 0xFFFF : 0x0100, b = (in & GP_IN_BRAKE) ? 0xFFFF : 0x0100;
    if (pad_rt) t = 0x0100 + (int)((long)pad_rt * (0xFFFF - 0x0100) / 32767);
    if (pad_lt) b = 0x0100 + (int)((long)pad_lt * (0xFFFF - 0x0100) / 32767);
    const int l = (in & GP_IN_LEFT) != 0, r = (in & GP_IN_RIGHT) != 0;
    int k = l != r ? (l ? 0x0100 : 0xFFFF) : 0x8000;
    if (pad_x && l == r) { ctl_bank = (uint16_t)(0x8000 + (long)pad_x * 0x7EFF / 32767); }
    else ctl_bank = (uint16_t)toward(ctl_bank, k, step);
    ctl_throttle = (uint16_t)(pad_rt ? t : toward(ctl_throttle, t, step));
    ctl_brake = (uint16_t)(pad_lt ? b : toward(ctl_brake, b, step));
    s23_analog_in[0] = ctl_throttle; s23_analog_in[1] = ctl_brake; s23_analog_in[2] = ctl_bank;
}
/* WIDESCREEN: the race HUD (text layer) out to the edges, as the user marked on his 16:9 screenshots -- POSITION / COURSE RECORD (top left)
 * and the TOP5 panel left, TIME / LAPTIME (top right) right, the rival bar along the bottom (it starts at the 4:3 left edge) left, the
 * speedometer and the tachometer with its needle right (asked next). The course map, LAP and the messages stay. In the race only: the tachometer needle's window is in the list (1808 was the Suzuki's needle only: on the
 * Yamaha nothing moved) */
#include "../../s23/src/s23_c435.h"
#define GP_TAG_GRADE 0x6E5A0001u                  /* (gp_over_text_entry) */
/* widescreen, the title (its logo, model 1747, is in the list only then): the checkered bands carry on into the side strips, their period
 * repeated (s23_game.wide_text_wrap_fn) -- the plain full-row bands made streaks of single colours there */
static int gp_wide_text_wrap(const void *lv)
{
    const s23_render_list *l = lv;
    for (int i = 0; i < l->count; i++) if (l->e[i].type == S23_RE_MODEL && l->e[i].model == 1747) return 0;
    return -1;
}

/* the text layer's pixel at screen x, y of the frame being snapshotted (as s23_text_layer): 1 = opaque */
#include <stddef.h>
#include "../../s23/src/s23_frame.h"
static uint32_t gp_be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int gp_text_opaque(const s23_frame_state *fs, int x, int y)
{
    const uint8_t *chr = fs->text, *map = fs->text + 0x1E000;
    const uint32_t sy = ((uint32_t)y + fs->yscroll) & 0x3FF, px = ((uint32_t)x + fs->linexscroll[sy]) & 0x3FF;
    const uint32_t mo = 2u * (((sy >> 4) << 6) | ((px >> 4) & 0x3F));
    const uint16_t t = (uint16_t)(map[mo] << 8 | map[mo + 1]);
    const uint32_t fxm = (t & 0x0400) ? 0x00 : 0x3C, fym = (t & 0x0800) ? 0x1E : 0x00;
    const uint32_t ca = (uint32_t)(t & 0x03FF) << 5 | (((sy & 0xF) << 1) ^ fym);
    const uint64_t cd = (uint64_t)gp_be32(chr + 4u * ca) << 32 | gp_be32(chr + 4u * (ca | 1));
    return ((cd >> ((((px & 0xF)) << 2) ^ fxm)) & 0xF) != 0xF;
}

/* the sky dome (an entry placed at the camera, v = -1 -1 -1; model 7672 at Suzuka) a little bigger all round: its clipped pieces left a dotted
 * line of the background grey across the sky (the user's cockpit view, plain from 1080p) */
static float gp_crack_fill(const void *ev)
{
    const s23_render_entry *e = ev;
    return e->type == S23_RE_MODEL && e->v[0] == -1 && e->v[1] == -1 && e->v[2] == -1 ? 0.75f : 0.f;
}

static void gp_list_hook(void *lv)
{
    s23_render_list *l = (s23_render_list *)lv;
    for (int i = 0; i < l->count; i++) if (l->e[i].type == S23_RE_MODEL && l->e[i].model == 1672)   /* the grade letter (gp_over_text_entry) */
        for (int j = 0; j < l->count; j++) { s23_render_entry *e = &l->e[j];
            if (j != i && e->type == S23_RE_MODEL && e->v[0] == l->e[i].v[0] && e->v[1] == l->e[i].v[1] && e->v[2] == l->e[i].v[2]) e->tag = GP_TAG_GRADE; }
    int s23_gl_wide(void); extern int g_eng_hud_edges_on; const int ex = s23_gl_wide();
    if (ex <= 0 || !g_eng_hud_edges_on) return;
    int race = 0;
    for (int i = 0; i < l->count && !race; i++)        /* the tachometer needle's window (the needle: model 1808 Suzuki / Honda, 1810 Yamaha) */
        if (l->e[i].vp_size_x == 48 && l->e[i].vp_size_y == 56 && l->e[i].vp_offset_x == 255 && l->e[i].vp_offset_y == -164) race = 1;
    if (!race) return;
    /* the text layer's blocks (x0, y0, x1, y1 in 4:3 board pixels) and which way they go */
    static const int16_t sh[5][4] = {
        { 0, 0, 200, 126 },                            /* POSITION, COURSE RECORD (x 0-192, y 27-116) */
        { 0, 126, 160, 380 },                          /* TOP5 (x 0-159, y 132-368) -- READY!'s left checker starts at x 160 (y 188-222) */
        { 444, 0, 640, 300 },                          /* TIME, LAPTIME and the laps before under it (y1: below; the corner-speed panel ends at 440) */
        { 0, 394, 476, 480 },                          /* the rival bar (x 0-467, y 397-479) */
        { 500, 300, 640, 470 } };                      /* the speedometer and the tachometer (x 513-640, y 320-450); its needle: below */
    static const int dir[5] = { -1, -1, 1, -1, 1 };
    int start = 0;                                     /* the start: the lights' window (96x72) is up, READY! slides across -- its right checker
                                                        * passes x 444-520 at y 188-222, so TIME's block stops at y 126 then (no laps before yet) */
    for (int i = 0; i < l->count && !start; i++) if (l->e[i].vp_size_x == 96 && l->e[i].vp_size_y == 72) start = 1;
    for (int i = 0; i < 5; i++) { memcpy(l->tshift[i], sh[i], sizeof sh[i]); l->tshift[i][4] = (int16_t)(dir[i] * ex); }
    if (start) l->tshift[2][3] = 126;
    else {                                             /* the laps before, stacked under LAPTIME (x 475-626): TIME's block reaches down as far as
                                                        * the text at x 600 runs on from LAPTIME's box (gaps up to 8 rows) -- a banner lower down
                                                        * (READY!'s kind, y 188-222) is not taken along unless the boxes reach it */
        const s23_frame_state *fs = (const s23_frame_state *)(const void *)((const char *)lv - offsetof(s23_frame_state, list));
        int last = 116;
        for (int y = 117; y < 300 && y - last <= 8; y++) if (gp_text_opaque(fs, 600, y)) last = y;
        l->tshift[2][3] = (int16_t)(last + 2 > 126 ? last + 2 : 126);
    }
    l->ntshift = 5;
    /* the direct quads go with the same blocks, but beside TIME only above y 126: the opponents' name boards are direct quads too */
    static const int16_t dsh[5][4] = { { 0, 0, 200, 126 }, { 0, 126, 160, 380 }, { 444, 0, 640, 126 }, { 0, 394, 476, 480 }, { 500, 300, 640, 470 } };
    /* the tachometer's needle (model 1808 / 1810) is drawn through its own 48x56 window at 255,-164: the window goes along */
    for (int k = 0; k < l->count; k++) { s23_render_entry *e = &l->e[k];
        if (e->vp_size_x == 48 && e->vp_size_y == 56 && e->vp_offset_x == 255 && e->vp_offset_y == -164) e->vp_offset_x = (int16_t)(255 + ex); }
    /* what the HUD draws over the text as direct quads goes along with its block: TOP5's places, flags, names and gaps, the rival bar's gap */
    for (int k = 0; k < l->count; k++) {
        s23_render_entry *e = &l->e[k];
        if (e->type != S23_RE_DIRECT) continue;
        int cx = 0, cy = 0;
        for (int v = 0; v < 4; v++) { cx += (int16_t)e->d[4 + v * 6 + 2]; cy += (int16_t)e->d[4 + v * 6 + 3]; }
        cx = cx / 4 + 320; cy = cy / 4 + 240;
        for (int i = 0; i < 5; i++)
            if (cx >= dsh[i][0] && cx < dsh[i][2] && cy >= dsh[i][1] && cy < dsh[i][3]) {
                for (int v = 0; v < 4; v++) e->d[4 + v * 6 + 2] = (uint16_t)(int16_t)((int16_t)e->d[4 + v * 6 + 2] + dir[i] * ex);
                break;
            }
    }
}

/* over the text layer:
 * - the ranking page's circuit picture (models 1683 Jerez, 1684 Paul Ricard, 1685 Suzuka), inside the box the text layer draws round it --
 *   under the redrawn text the box's dark fill hid it (the arcade footage shows the picture);
 */
static int gp_over_text(int model) { return model >= 1683 && model <= 1685; }
/* - the RESULT page's grade letter: the stylised checkered flag behind it is text layer, and redrawn over the letter it showed the letter
 *   only through its holes (the user: the letter goes in front). The letter spins in through a run of models (1630, 1634 ... in our
 *   time-over run); what marks it is its spot, the one of model 1672 (a flat piece there) -- the list hook tags the entries sharing it */
static int gp_over_text_entry(const void *ev) { const s23_render_entry *e = ev; return e->tag == GP_TAG_GRADE; }

static void gp_vblank(void) { gp_controls_frame(); }   /* once a frame, at the vertical blank: what the recording keeps (s23_game.rec_analog) */

/* ---- WIDE SIDES (500GP Options > Wide sides; a deliberate change, "off" = the arcade) -----------------------------------
 * FUN_80072614 picks the trackside scenery to draw each frame (the 2026-12-02 study, frames 9140-9160 of the user's Jerez race):
 *   - the course position (gp-0x5EE0 / 32, 0..0xAF) chooses a PRE-MADE list of objects (table gp-0x57F0: halfword indices, -1 ends);
 *   - each object (gp-0x57EC + 12 * index: +2 its model, +4 / +8 its x / z) is kept if it lies inside a WEDGE: the camera's heading
 *     (0x8020C22E, + gp-0x56C8) +- half the field of view (gp-0x69E0 degrees), the apex moved back by gp-0x76D0 / sin(half) so an
 *     object near an edge is not lost -- the two edge normals from the table at *(0xA8600000), sin / cos from *(0xA8600004);
 *   - the kept models go to 0x8016B600 (512 halfwords to 0x8016BA00), the count to gp-0x6168; FUN_8007258C draws them.
 * The wedge is the 4:3 picture's, so in widescreen the objects at the sides came on only once inside the 4:3 view (the user: "pop-up
 * at the 16:9 edges"). On: the host's copy with the wedge as wide as the picture (+ 3 degrees). Off = the lifted function itself.
 * TRIED AND DROPPED (2026-12-03): a longer draw distance by adding the lists of the course positions around this one. The lists are
 * not "what is near": each position's list holds the objects (and the detail versions) meant to be seen FROM there -- borrowed ones
 * stacked a second version of the kerbs (z-fighting) and drew Paul Ricard's finish-line stand as huge grey planes over the attract
 * mode's ranking (the user's video). */
#include "lift_rt.h"
#include "eng_cfg.h"
void L_80072614_at(uint32_t pc);
void rr_jump(uint32_t t, uint32_t at);
static int gp_wide = -1;                                      /* 500GP Options: Wide sides 0 / 1 */
static void gp_draw_load(void)
{
    if (gp_wide >= 0) return;
    gp_wide = eng_cfg_int("wide_sides", -1);
    if (gp_wide < 0) { const int old = eng_cfg_int("draw_distance", -1); gp_wide = old >= 0 ? old >= 1 : 1; }   /* (the first version's setting) */
    const char *e = getenv("GP_WIDE"); if (e) gp_wide = atoi(e);    /* tests */
    gp_wide = gp_wide != 0;
}
/* THE CABINET TYPE (MAME's "Cabinet" setting, JVS_PLAYER1 bit 8): the game reads it from the I/O board every frame (the switch word
 * at 0x80172E90, bit 0) and plays differently in the Deluxe cabinet, the one whose bike the player moves bodily:
 *   - before the selections, "Motorcycle lock will be released. N more seconds" and "Watch out for your near front!";
 *   - after them, a PRACTICE session teaching the moving bike ("Keep your feet on the step", "Heave or swing the motorcycle left and
 *     right"; the View button cancels it);
 *   - the View button's camera settings: the handler at 0x80066290 steps through five, the Standard cabinet skips the fourth (a
 *     test run: Deluxe switched between the chase view and the rider's eye);
 *   - its own scale for the bike's outputs (0x8007F924..: the drive the Deluxe frame has, nothing to see here).
 * Checked in a window (GP_DELUXE=1): attract, selections, practice and a race run as with the Standard cabinet, nothing waits on the
 * Deluxe frame's hardware.
 * Read at power-on only: switching it in the middle of a game would leave the game's flow half in one cabinet and half in the other,
 * so a change in the menu waits for File > Restart. Config: cabinet = 0 (Standard, the default, as MAME) / 1 (Deluxe). */
static int gp_cab_cfg = -1, gp_cab_on = -1;
static void gp_cab_load(void)
{
    if (gp_cab_cfg >= 0) return;
    gp_cab_cfg = eng_cfg_int("cabinet", 0) != 0;
}
static int gp_cabinet_run(void)
{
    if (gp_cab_on < 0) {
        gp_cab_load(); gp_cab_on = gp_cab_cfg;
        const char *e = getenv("GP_DELUXE"); if (e) gp_cab_on = atoi(e) != 0;    /* tests */
    }
    return gp_cab_on;
}
static float gp_f32(uint32_t a) { const uint32_t v = rr_read(a, 4); float f; memcpy(&f, &v, 4); return f; }
static inline int32_t gp_s16(uint32_t v) { return (int16_t)(uint16_t)v; }
static int gp_cull_native(int wide, uint16_t *out, int cap)   /* -> the count; out = the models (wide 0: the arcade's exact rule) */
{
    const uint32_t gp = (uint32_t)RG8(0xE0);
    const uint32_t sct = rr_read(0xA8600004u, 4), nrm = rr_read(0xA8600000u, 4);   /* sin / cos pairs (8 bytes), edge normals (2 halfwords) */
    const float fov = gp_f32(gp - 0x69E0);
    uint32_t half = (uint32_t)(int32_t)(fov * 4096.f / 45.f);                         /* half the view, 65536 = a turn */
    if (wide) {                                                  /* the wedge as wide as the picture, + a margin */
        int s23_gl_wide(void); const int ex = s23_gl_wide();
        const double h = (double)(half & 0xFFFF) * 6.283185307179586 / 65536.0;
        double w = atan(tan(h) * (320.0 + ex) / 320.0) + 0.05;  /* (+3 degrees) */
        if (w > 1.45) w = 1.45;
        half = (uint32_t)(w * 65536.0 / 6.283185307179586);
    }
    half &= 0xFFFF;
    const float r = gp_f32(gp - 0x76D0) / gp_f32(sct + half * 8u);
    const uint32_t cam = 0x8020C220u;
    const uint32_t yaw = rr_read(cam + 0xE, 2), yoff = rr_read(gp - 0x56C8, 2);
    const uint32_t a3 = (yaw - half - 0x4000u + yoff) & 0xFFFF, a2 = (yaw + half - 0x4000u + yoff) & 0xFFFF, hd = (yaw + yoff) & 0xFFFF;
    const int32_t ax = (int32_t)rr_read(cam, 4) + (int32_t)(r * gp_f32(sct + hd * 8u));
    const int32_t az = (int32_t)rr_read(cam + 8, 4) + (int32_t)(r * gp_f32(sct + hd * 8u + 4));
    const int32_t n1x = gp_s16(rr_read(nrm + a3 * 4u, 2)), n1z = gp_s16(rr_read(nrm + a3 * 4u + 2, 2));
    const int32_t n2x = gp_s16(rr_read(nrm + a2 * 4u, 2)), n2z = gp_s16(rr_read(nrm + a2 * 4u + 2, 2));
    int32_t seg = (int32_t)(gp_f32(gp - 0x5EE0) * 0.03125f);
    uint32_t seg16 = (uint32_t)seg & 0xFFFF;
    if (gp_s16(seg16) >= 0xB0) {                                 /* past the last position (as the lifted code) */
        if (-1.0f < gp_f32(gp - 0x5EE8)) seg16 = 0xAF;
        else if (gp_s16(rr_read(gp - 0x59FC, 2)) < 0) seg16 = 0xAF;
    }
    const uint32_t lists = rr_read(gp - 0x57F0, 4), objs = rr_read(gp - 0x57EC, 4);
    int n = 0;
    uint32_t lp = rr_read(lists + (uint32_t)(gp_s16(seg16) * 4), 4);
    for (int guard = 0; guard < 4096; guard++, lp += 2) {
        const int32_t idx = gp_s16(rr_read(lp, 2)); if (idx == -1) break;
        const uint32_t o = objs + (uint32_t)(idx * 12);
        int32_t dx = (int32_t)rr_read(o + 4, 4) - ax; if (dx < 0) dx += 0xFF; dx >>= 8;
        int32_t dz = (int32_t)rr_read(o + 8, 4) - az; if (dz < 0) dz += 0xFF; dz >>= 8;
        if ((int32_t)((uint32_t)dx * (uint32_t)n1x + (uint32_t)dz * (uint32_t)n1z) <= 0) continue;
        if ((int32_t)((uint32_t)dx * (uint32_t)n2x + (uint32_t)dz * (uint32_t)n2z) >= 0) continue;
        if (n < cap) out[n++] = (uint16_t)rr_read(o + 2, 2);
    }
    rr_budget -= 40;
    return n;
}
void gp_cull_hook(void)
{
    gp_draw_load();
    static int chk = -1; if (chk < 0) chk = getenv("GP_CULL_CHECK") != NULL;   /* test: the copy at "Original" against the lifted function */
    if (!gp_wide || chk) {
        L_80072614_at(0x80072614U);
        if (chk) { const uint32_t gp = (uint32_t)RG8(0xE0); uint16_t m[512]; const int n = gp_cull_native(0, m, 512), n0 = gp_s16(rr_read(gp - 0x6168, 2));
            int same = n == n0; for (int i = 0; same && i < n; i++) same = m[i] == (uint16_t)rr_read(0x8016B600u + 2u * (uint32_t)i, 2);
            extern uint32_t rr_frame; static int said; if (!same && said++ < 20) fprintf(stderr, "[CULL] f%u differs: copy %d, lifted %d\n", rr_frame, n, n0);
            static unsigned ok; if (same && (++ok % 600) == 0) fprintf(stderr, "[CULL] %u calls equal\n", ok); }
        return;
    }
    uint16_t m[511]; const int n = gp_cull_native(1, m, 511);
    { static int lg = -1; static int mx; if (lg < 0) lg = getenv("GP_CULL_LOG") != NULL; extern uint32_t rr_frame;   /* test: the counts */
      if (lg && rr_frame % 300 == 0) fprintf(stderr, "[CULL] f%u: %d objects\n", rr_frame, n); (void)mx; }
    const uint32_t gp = (uint32_t)RG8(0xE0);
    for (int i = 0; i < n; i++) rr_write(0x8016B600u + 2u * (uint32_t)i, 2, m[i]);
    rr_write(gp - 0x6168, 2, (uint32_t)n);
    rr_budget -= 120 + 20 * n;
    const uint32_t t = (uint32_t)RG8(0xF8) & ~1u;                 /* jr ra */
    if (rr_return(t)) return;
    rr_jump(t, 0x80072848U);
}
static int gp_opt_rows(void) { return 2; }
static void gp_opt_text(int row, char *l, size_t ln, char *v, size_t vn)
{
    gp_draw_load(); gp_cab_load();
    if (row == 0) { snprintf(l, ln, "Wide sides"); snprintf(v, vn, "%s", gp_wide ? "on: scenery across the whole widescreen" : "off: the arcade's 4:3 view"); return; }
    snprintf(l, ln, "Cabinet");
    snprintf(v, vn, "%s%s", gp_cab_cfg ? "Deluxe (the moving bike)" : "Standard", gp_cab_cfg != gp_cabinet_run() ? " -- after File > Restart" : "");
}
static void gp_opt_change(int row, int dir)
{
    (void)dir;
    if (row == 0) { gp_draw_load(); gp_wide = !gp_wide; eng_cfg_set_int("wide_sides", gp_wide); return; }
    gp_cab_load(); gp_cab_cfg = !gp_cab_cfg; eng_cfg_set_int("cabinet", gp_cab_cfg);
}
static void gp_opt_notes(void (*line)(const char *, ...))
{
    line("Wide sides: the trackside scenery is drawn across the whole widescreen");
    line("picture. Off = as the arcade, which keeps only what lies inside the 4:3");
    line("view: in widescreen, objects pop in at the side edges. Applied at once.");
    line("Cabinet: Deluxe = the cabinet with the bike you move bodily: the bike-lock");
    line("countdown before the selections, a practice session after them (View");
    line("skips it), its own camera views. Takes effect after File > Restart.");
}
#include "eng_ui.h"
static const eng_ui_page gp_opt_page = { "500GP Options", 620, 130, 26, gp_opt_rows, NULL, NULL, gp_opt_text, gp_opt_change, gp_opt_notes };
static void gp_menu_pages(void) { eng_ui_add_page(&gp_opt_page); }
static uint16_t gp_analog(int ch)
{
    const uint16_t v = (ch & 7) <= 2 ? s23_analog_in[ch & 7] : 0x8000;
    return (uint16_t)((v & 0xFFC0) >> 6);
}
extern uint16_t (*s23_asca_analog)(int ch);
__attribute__((constructor)) static void gp_controls_init(void)
{
    s23_asca_analog = gp_analog;
    s23_analog_in[0] = 0x0100; s23_analog_in[1] = 0x0100; s23_analog_in[2] = 0x8000;
}

static const ss22_action gp_actions[] = {
    { "Insert coin",  "coin",     SDL_SCANCODE_5,        SDL_SCANCODE_6,       GP_IN_COIN,     0, SS22_PAD(SDL_CONTROLLER_BUTTON_BACK) },
    { "Start",        "start",    SDL_SCANCODE_1,        SDL_SCANCODE_RETURN,  GP_IN_START,    0, SS22_PAD(SDL_CONTROLLER_BUTTON_START) },
    { "Throttle",     "gas",      SDL_SCANCODE_UP,       SDL_SCANCODE_X,       GP_IN_THROTTLE, 0, SS22_PAD(SDL_CONTROLLER_BUTTON_A) },
    { "Brake",        "brake",    SDL_SCANCODE_DOWN,     SDL_SCANCODE_Z,       GP_IN_BRAKE,    0, SS22_PAD(SDL_CONTROLLER_BUTTON_B) },
    { "Bank left",    "left",     SDL_SCANCODE_LEFT,     SDL_SCANCODE_A,       GP_IN_LEFT,     0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_LEFT) },
    { "Bank right",   "right",    SDL_SCANCODE_RIGHT,    SDL_SCANCODE_D,       GP_IN_RIGHT,    0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) },
    { "View",         "view",     SDL_SCANCODE_V,        SDL_SCANCODE_C,       GP_IN_VIEW,     0, SS22_PAD(SDL_CONTROLLER_BUTTON_Y) },
    { "Tank",         "tank",     SDL_SCANCODE_T,        SDL_SCANCODE_UNKNOWN, GP_IN_TANK,     0, SS22_PAD(SDL_CONTROLLER_BUTTON_X) },
    { "Select up",    "sel_up",   SDL_SCANCODE_PAGEUP,   SDL_SCANCODE_W,       GP_IN_SEL_UP,   0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_UP) },
    { "Select down",  "sel_down", SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_S,       GP_IN_SEL_DOWN, 0, SS22_PAD(SDL_CONTROLLER_BUTTON_DPAD_DOWN) },
    { "Service",      "service",  SDL_SCANCODE_9,        SDL_SCANCODE_UNKNOWN, GP_IN_SERVICE,  0, 0 },
    { "Test",         "test",     SDL_SCANCODE_F2,       SDL_SCANCODE_UNKNOWN, GP_IN_TEST,     0, 0 },
};
static void gp_send_inputs(uint16_t pressed, unsigned wheel, unsigned p1, unsigned p2)
{
    (void)wheel; (void)p1; (void)p2;
    static int scripted = -1;
    if (scripted < 0) scripted = getenv("S23_PRESS") != NULL || getenv("S23_REPLAY") != NULL;
    pad_x = gp_pad_axis(SDL_CONTROLLER_AXIS_LEFTX);
    pad_rt = gp_pad_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    pad_lt = gp_pad_axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    if (!scripted) s23_inputs = pressed;
}
static const ss22_input_game gp_input = {
    .actions = gp_actions, .n = (int)(sizeof gp_actions / sizeof *gp_actions),
    .wheel_min = 0x001, .wheel_max = 0x3FF, .wheel_key_span = 0x1FF, .wheel_step = 12,
    .notes = { "Enter, then press the new key (Esc cancels)",
               "Left / Right = bank, Up = throttle, Down = brake, V = view, 1 = START, 5 = coin",
               "Pads: left stick = bank, right trigger (or A) = throttle, left trigger (or B) = brake, Y = view, Start = START" },
    .send = gp_send_inputs, .test_bit = GP_IN_TEST, .service_bit = GP_IN_SERVICE,
    .light_gun = false,
};

/* THE RIDERS' SHADOWS: each part of a bike and its rider (wheels, body, arms ...) has its own flat shadow piece, half-transparent (blend), on
 * texture page 0x1A000 with palette 0x7A00. They overlap: drawn one by one each overlap darkened the track again and the pieces showed as a
 * patchwork, where the cabinet shows one even shadow (the user's photo of a race). Drawn as one shadow (s23_game.h shadow_once) */
static int gp_shadow_once(int model, int color_base, int tbase) { (void)model; return tbase == 0x1A000 && color_base == 0x7A00; }

const s23_game_t s23_game = {
    .title = "500 GP", .tag = "500gp", .window_title = "500 GP", .mame_set = "500gp",
    .zip_help = "MAME's 500gp.zip (500 GP, US, 5GP3 Ver. C), plus namco_fca10.zip if your MAME set has one (current sets keep the I/O board ROM there)",
    .zips = zips, .nzips = (int)(sizeof zips / sizeof zips[0]), .chips = chips, .nchips = (int)(sizeof chips / sizeof chips[0]),
    .super23 = 1, .io_asca3 = 1, .asca_in = gp_asca_in, .input = &gp_input,
    .cz_fog = 1,                                  /* the C404 fog (the attract film's blue haze over the road) */
    .over_text = gp_over_text, .over_text_entry = gp_over_text_entry,                    /* the ranking's circuit picture */
    .direct_cmode1_over_text = 1,                 /* the title's (c) line, namco logo and CREDIT over the checkered band (s23_game.h) */
    .direct_key_pal = 0x7C00, .direct_key_pen = { 0x5E, 0x5F },   /* ... with no black / navy box round them, nor round the race's TOP5 names (s23_game.h) */
    .direct_key_pal2 = 0x7800, .direct_key_pen2 = { 0xD0, 0xD0 },   /* ... nor round the staff roll's names over the ending's replay (s23_game.h) */
    .shadow_once = gp_shadow_once,                /* one even shadow under each rider */
    .vp_win_scene = 64,                           /* the scene sent into the Solo / ADVICE icon window: full view (s23_game.h) */
    .direct_uv_edge = 1,                          /* the title's (c) line and logo without the next texel along their edges (s23_game.h) */
    .cmode_shift29 = 1,                           /* the trackside jumbotrons in colour (MT 09461, s23_game.h) */
    .vblank_inputs = gp_vblank,
    .crack_fill = gp_crack_fill,                  /* the sky dome without the dotted line */
    .rec_analog = 3,                              /* the recording keeps throttle, brake and bank (a pad's race replays) */
    .sort_clip = 1,                               /* depth keys from the part of each polygon on the screen (s23_game.h): Jerez grid's namco board */
    .no_hud_shift = 1,                            /* widescreen: no generic move of "screen-plane" models -- 500 GP's HUD is text, direct quads and windows
                                                   * (gp_list_hook); the generic move caught the scenery passing at the projection's depth (~554): wall
                                                   * pieces and boards jumped sideways (Jerez's start: a piece of the sponsor wall gone, flicker at the sides) */
    .list_hook = gp_list_hook,
    .menu_pages = gp_menu_pages,                  /* 500GP Options: Wide sides (gp_cull_hook), Cabinet (gp_cabinet_run) */
    .wide_text_wrap_fn = gp_wide_text_wrap,       /* 16:9: the title's checkered bands into the sides */                    /* widescreen: the race HUD out to the edges */
    .vp_sticky_win = 1,                           /* the tachometer needle kept in its window (s23_game.h) */
    .uv_clamp = 1,                                /* GPU: no stray texel along the sky pieces' edges (s23_game.h) */
    .clock = 169344000u,                          /* BUSCLOCK * 5 (MAME ss23) */
    .px_num = 200, .px_den = 1323,                /* 25.6 MHz / 169.344 MHz */
    .sub_div = 10,                                /* 16.9344 MHz */
    .io_num = 64, .io_den = 735,                  /* 14.7456 MHz */
    .c352_div = 1920,                             /* 88200 Hz */
    .ip = { [S23_SRC_VBLANK] = S23_IP(0), [S23_SRC_C361] = S23_IP(1), [S23_SRC_SUB] = S23_IP(1), [S23_SRC_C435] = S23_IP(2),
            [S23_SRC_C422] = S23_IP(3), [S23_SRC_TIMER] = S23_IP(5) },
    .boot_size = 0x400000, .rom_boot = rom_boot, .rom_sub = rom_sub, .rom_io = rom_io, .io_rom_size = 0x4000, .c417_status = 0x008E,
    .data_rom = { { "5gp1mtah.2j", "5gp1mtal.2h" }, { "5gp1mtbh.2m", "5gp1mtbl.2f" } },
    .npt = 4, .pt_rom = { { "5gp1pt0h.7a", "5gp1pt0l.7c" }, { "5gp1pt1h.5a", "5gp1pt1l.5c" }, { "5gp1pt2h.4a", "5gp1pt2l.4c" }, { "5gp1pt3h.3a", "5gp1pt3l.3c" } },
    .ccrl = "5gp1ccrl.7f", .ccrh = "5gp1ccrh.7e", .cg = { "5gp1cgll.4m", "5gp1cglm.4k", "5gp1cgum.4j", "5gp1cguu.4f" },
    .wave = { "5gp1wavel.2c", "5gp1waveh.2a" },
};
