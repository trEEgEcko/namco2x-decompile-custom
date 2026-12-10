/*
 * s21_dsp.c -- Winning Run (System 21): the 3D board -- one TMS320C25 and its glue. See s21_dsp.h.
 *
 * The C25's instruction semantics and step are the shared engine's (engine/c25/c25_core.c + c25_sem.h); this file is the chip's BUS
 * (c25_dr/c25_dw/c25_pr/c25_pw/c25_port_in/c25_port_out), as this board wires it (MAME namcos21_dsp, read for behaviour):
 *   program 0x0000-0x0FFF  RAM the master 68000 fills (68000 0x280000): the chip runs in external-program mode, no BIOS;
 *   data    0x2000-0x200F  the custom key chip: the programs read it at fixed places and want fixed answers (MAME cuskey_r, key_r below)
 *           0x4000-0x4FFF  comm RAM, the bank the 68000 does NOT see
 *           0x8000-0xFFFF  the polygon data RAM (68000 0x250000), read only
 *   ports   8 / 9 read     the point ROM word at the address, which then counts up;  8 / 9 write: the address, low / high 16 bits
 *           0xA write      the renderer: a record of 1 + 3 * (AR1 + 1) words -- colour, then a direct quad (colour bit 15, 12 words)
 *                          or the vertex table of a quad list held in POINT RAM from entry `colour` (6 bytes a quad)
 *           0xB write      "busy" (the 68000 reads it at 0x380008);   0xC write bit 0 rising: the chip is reset (frame done)
 *   BIO not wired (reads asserted: BIOZ always branches); no interrupt lines.
 * The chip is halted from power-on until the 68000 writes the program's last word (0x281FFE), as MAME's board does.
 * Clock: 40 MHz crystal / 4 = 10 MIPS; we count retired instructions as cycles.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "c25.h"
#include "s21_dsp.h"
#include "wr_set.h"

bool wr_dsp(c71_t *d, int pc);               /* gen/<set>/wr_dsp.c: the translated program */

#define PTRAM_SIZE  0x20000                  /* point RAM, bytes */
#define PTROM_WORDS 0x40000                  /* point ROM, 16-bit words (one or two chip pairs) */
#define POLY_MAX    (256 * 3 + 1)

void (*s21_quad_out)(const s21_quad *q);
void (*s21_swap_out)(void);

static struct {
    c71_t c;
    uint16_t *ptrom;
    uint16_t poly[0x8000];                   /* polygon data RAM */
    uint16_t com[0x1000];                    /* comm RAM, two banks of 0x800 */
    uint16_t ctl[8];                         /* 0x380000.. */
    uint8_t  ptram[PTRAM_SIZE]; uint32_t ptram_idx; uint16_t ptram_ctl;
    uint32_t ptrom_addr;
    uint16_t busy, complete;
    uint16_t rec[POLY_MAX]; int rec_n, rec_size;
    int halted;
    int nq, nrec, ndir;                      /* DEV counts (WR_DSPSTAT) */
    char error[160];
} B;

static void chip_reset(void)
{
    c71_t *d = &B.c;
    c71_reset(d);
    d->pc = 0; d->imr = 0xFFC0; d->c = 1; d->intm = 0; d->sxm = 1;
    d->tim = 0xFFFF; d->prd = 0xFFFF; d->cnf = 0;
    d->bioz = 1;                             /* BIO held at 0 by the board (MAME set_constant(0) = CLEAR): BIOZ never taken -- the program polls it with BIOZ-self at 07EF */
    d->idle_halts = 1; d->port3_bioz = 0; d->ss22 = 0; d->spin_pc = 0;
    B.rec_n = 0;
}

/* ---------------------------------------------------------------- the renderer ---- */
static void quad_emit(const int *sx, const int *sy, const int *z, uint16_t color)
{
    s21_quad q;
    for (int i = 0; i < 4; i++) { q.sx[i] = sx[i]; q.sy[i] = sy[i]; q.z[i] = z[i]; }
    q.color = color;
    B.nq++;
    if (s21_quad_out) s21_quad_out(&q);
}
static void record_done(void)
{
    const uint16_t *src = B.rec + 1; const uint16_t color = B.rec[0];
    B.nrec++; if (color & 0x8000) B.ndir++;
    int sx[4], sy[4], z[4];
    if (color & 0x8000) {                    /* direct quad */
        for (int i = 0; i < 4; i++) { sx[i] = (int16_t)src[i * 3]; sy[i] = (int16_t)src[i * 3 + 1]; z[i] = (int16_t)src[i * 3 + 2]; }
        quad_emit(sx, sy, z, color);
    } else {                                 /* a quad list in point RAM, entry `color`, 6 bytes each: code (bit 7 = last), colour, 4 vertices */
        uint32_t idx = ((uint32_t)color * 6) & (PTRAM_SIZE - 1);
        for (int n = 0; n < PTRAM_SIZE / 6; n++) {
            const uint8_t code = B.ptram[idx]; idx = (idx + 1) & (PTRAM_SIZE - 1);
            const uint16_t c = (uint16_t)(B.ptram[idx] | code << 8); idx = (idx + 1) & (PTRAM_SIZE - 1);
            for (int i = 0; i < 4; i++) {
                const uint8_t v = B.ptram[idx]; idx = (idx + 1) & (PTRAM_SIZE - 1);
                if (v * 3 + 2 < B.rec_size - 1) { sx[i] = (int16_t)src[v * 3]; sy[i] = (int16_t)src[v * 3 + 1]; z[i] = (int16_t)src[v * 3 + 2]; }
                else sx[i] = sy[i] = z[i] = -1;         /* a vertex past the record: the 0xFFFF filler */
            }
            quad_emit(sx, sy, z, c & 0x7FFF);
            if (code & 0x80) break;
        }
    }
    B.rec_n = 0;
}
static void render_w(uint16_t w)
{
    if (B.rec_n == 0) { B.rec_size = (B.c.ar[1] + 1) * 3 + 1; if (B.rec_size > POLY_MAX) B.rec_size = POLY_MAX; }
    B.rec[B.rec_n++] = w;
    if (B.rec_n >= B.rec_size) record_done();
}

/* ---------------------------------------------------------------- the chip's bus ---- */
static uint16_t key_r(uint16_t pc)            /* the key chip, by the reading instruction: MAME's one table for every set (cuskey_r),
                                               * keyed on ITS program counter, which already points at the next instruction */
{
    switch ((uint16_t)(pc + 1)) {
    case 0x0064: return 0xFEBB;
    case 0x006C: return 0xFFFF;
    case 0x0073: return 0x0144;
    case 0x0075: return 0x0024;
    default: return 0;
    }
}
uint16_t c25_dr(c71_t *d, uint32_t a)
{
    a &= 0xFFFF;
    if (a < 6) return a == 2 ? d->tim : a == 3 ? d->prd : a == 4 ? d->imr : d->ram[a];
    if ((a >= 0x60 && a < 0x80) || (a >= 0x300 && a < 0x400)) return d->ram[a];
    if (a >= 0x200 && a < 0x300) return d->cnf ? 0 : d->ram[a];
    if (a >= 0x8000) return B.poly[a - 0x8000];
    { static int lg = -1; static unsigned n; if (lg < 0) lg = getenv("WR_DSPLOG") != NULL;   /* DEV: reads off the usual map */
      if (lg && n < 40 && !(a >= 0x4000 && a < 0x4800)) { n++; fprintf(stderr, "[DSP] read %04X at pc %04X\n", a, d->cur_pc); } }
    if (a >= 0x4000 && a < 0x5000) return B.com[(((~B.ctl[2] & 1) * 0x800) + (a - 0x4000)) & 0xFFF];
    if (a >= 0x2000 && a < 0x2010) return key_r(d->cur_pc);
    return 0;
}
void c25_dw(c71_t *d, uint32_t a, uint32_t v)
{
    a &= 0xFFFF; v &= 0xFFFF;
    if (a < 6) { if (a == 2) d->tim = (uint16_t)v; else if (a == 3) d->prd = (uint16_t)v; else if (a == 4) d->imr = (uint16_t)v; else d->ram[a] = (uint16_t)v; }
    else if ((a >= 0x60 && a < 0x80) || (a >= 0x300 && a < 0x400)) d->ram[a] = (uint16_t)v;
    else if (a >= 0x200 && a < 0x300) { if (!d->cnf) { d->ram[a] = (uint16_t)v; d->prog[0xFF00 + (a - 0x200)] = (uint16_t)v; } }
    else if (a >= 0x4000 && a < 0x5000) B.com[(((~B.ctl[2] & 1) * 0x800) + (a - 0x4000)) & 0xFFF] = (uint16_t)v;
}
uint16_t c25_pr(c71_t *d, uint16_t a) { return a < 0x1000 ? d->prog[a] : a >= 0xFF00 && d->cnf ? d->prog[a] : 0; }
void c25_pw(c71_t *d, uint16_t a, uint16_t v)
{
    if (a < 0x1000) d->prog[a] = v;
    else if (a >= 0xFF00 && d->cnf) { d->prog[a] = v; d->ram[0x200 + (a - 0xFF00)] = v; }
}
uint16_t c25_port_in(c71_t *d, int pa)
{
    (void)d;
    pa &= 0xF;
    if (pa == 8 || pa == 9) { const uint16_t v = B.ptrom[B.ptrom_addr & (PTROM_WORDS - 1)]; B.ptrom_addr++; return v; }
    return 0;
}
void c25_port_out(c71_t *d, int pa, uint16_t v)
{
    (void)d;
    switch (pa & 0xF) {
    case 8:   B.ptrom_addr = (B.ptrom_addr & ~0xFFFFu) | v; break;
    case 9:   B.ptrom_addr = (B.ptrom_addr & 0xFFFF) | (uint32_t)v << 16; break;
    case 0xA: render_w(v); break;
    case 0xB: B.busy = v; break;
    case 0xC: { const int rise = ~B.complete & v & 1; B.complete = v; if (rise) chip_reset(); } break;
    }
}

/* ---------------------------------------------------------------- 68000 side ---- */
uint16_t s21_dsp_poly_r(uint32_t off) { return B.poly[off & 0x7FFF]; }
void s21_dsp_poly_w(uint32_t off, uint16_t data, uint16_t mask) { off &= 0x7FFF; B.poly[off] = (uint16_t)((B.poly[off] & ~mask) | (data & mask)); }
void s21_dsp_prog_w(uint32_t off, uint16_t data, uint16_t mask)
{
    off &= 0xFFF;
    B.c.prog[off] = (uint16_t)((B.c.prog[off] & ~mask) | (data & mask));
    if (off == 0xFFF) B.halted = 0;           /* the program is in: run (MAME's trigger too) */
}
/* THE CAMERA PITCH, WITHOUT ITS ONE-FRAME FLICKERS, when the 3D runs faster than the board's (Display > 3D frame rate).
 * The master hands the DSP the camera's pitch as a sin/cos pair in comm words 3/4 (ROM 0x007BAA..0x007BEA: the pitch at 0x100264
 * eased toward the target at 0x100048). The target moves in whole steps of about 1.1 degrees, and where the road changes slope it
 * often goes back one step for a single 60 Hz tick and forward again: the attract's recorded camera path (ROM 0x87xxxx, one
 * 16-byte record a tick) holds exactly that, e.g. pitch 1245, 1245, 1039, 1245 at the tunnel's end. The board draws a picture
 * every 2-3 ticks and shows only some of those ticks; drawn at 60 a second, every one is a jolt of the whole picture up or down
 * (in the tunnel and over the dip after it). So in that mode each frame's pair is the median of the last three frames' (by sin,
 * which orders the small pitch angles): a lone tick is dropped, a real change arrives one 60 Hz frame later. The board's own
 * frame rate keeps the game's values as they are. CS_PITCH_FILTER=0 for A/B. */
extern double s21_dsp_speed(void);                   /* src/board/s21_board.c */
static void pitch_filter(uint16_t *bank)
{
    static int off = -1; if (off < 0) { const char *e = getenv("CS_PITCH_FILTER"); off = e && *e == '0'; }
    static uint16_t h[3][2]; static int n;
    if (off || s21_dsp_speed() <= 1.0) { n = 0; return; }
    h[0][0] = h[1][0]; h[0][1] = h[1][1]; h[1][0] = h[2][0]; h[1][1] = h[2][1];
    h[2][0] = bank[3]; h[2][1] = bank[4];
    if (n < 2) { n++; return; }
    const int a = (int16_t)h[0][0], b = (int16_t)h[1][0], c = (int16_t)h[2][0];
    const int m = (a > b) ? (b > c ? 1 : a > c ? 2 : 0) : (a > c ? 0 : b > c ? 2 : 1);
    bank[3] = h[m][0]; bank[4] = h[m][1];
}

uint16_t s21_dsp_ctl_r(uint32_t off) { off &= 7; return off == 4 ? B.busy : B.ctl[off]; }
void s21_dsp_ctl_w(uint32_t off, uint16_t data, uint16_t mask)
{
    off &= 7;
    const uint16_t was = B.ctl[2];
    B.ctl[off] = (uint16_t)((B.ctl[off] & ~mask) | (data & mask));
    if ((was ^ B.ctl[2]) & 1) {                    /* the comm bank flips: the 3D frame drawn becomes the one shown */
        pitch_filter(&B.com[(was & 1) * 0x800]);
        if (s21_swap_out) s21_swap_out();
        static int lg = -1; static unsigned n; if (lg < 0) lg = getenv("WR_DSPSTAT") != NULL;   /* DEV: quads and records per frame */
        if (lg && !(n++ % 60)) fprintf(stderr, "[DSP] swap %u: %d quads, %d records, %d direct, pc %04X, steps %llu, halted %d\n", n, B.nq, B.nrec, B.ndir, B.c.pc, (unsigned long long)B.c.steps, B.halted);
        B.nq = B.nrec = B.ndir = 0;
    }
}
uint16_t s21_dsp_com_r(uint32_t off) { return B.com[(B.ctl[2] & 1) * 0x800 + (off & 0x7FF)]; }
void s21_dsp_com_w(uint32_t off, uint16_t data, uint16_t mask)
{
    uint16_t *w = &B.com[(B.ctl[2] & 1) * 0x800 + (off & 0x7FF)];
    *w = (uint16_t)((*w & ~mask) | (data & mask));
}
void s21_dsp_ptram_ctl_w(uint16_t data, uint16_t mask) { B.ptram_ctl = (uint16_t)((B.ptram_ctl & ~mask) | (data & mask)); B.ptram_idx = 0; }
uint16_t s21_dsp_ptram_r(void) { return B.ptram[B.ptram_idx]; }
void s21_dsp_ptram_w(uint16_t data, uint16_t mask)
{
    if (mask & 0xFF) { B.ptram[B.ptram_idx] = (uint8_t)data; B.ptram_idx = (B.ptram_idx + 1) & (PTRAM_SIZE - 1); }
}

void s21_dsp_reset(int state) { (void)state; }
void s21_dsp_kick(void) {}
/* WIDESCREEN: THE BACKDROP QUAD IS MADE WIDER. The DSP program draws the sky bands and the grey ground under the track as one
 * piece of geometry (DSP 0x00D7..0x01D3): a strip square to the view, 600 units ahead, whose half-width is the word at DSP RAM
 * 0x250 -- 360 + 80 = 440 (`LACK 80 ; ADD dp:50 ; SACL dp:50` at 0x00F9..0x00FB). That projects to x -280 .. 276, just past the
 * board's +-248, so in 4:3 nothing shows; in widescreen the strip ended there and the sky colour showed under the track at both
 * sides. After that SACL the word is used only for the strip's width (the height took 360 before), so it is scaled there to reach
 * px board pixels past each 4:3 edge. The strip is still dropped whole past +-1024 projected (0x01B0), far wider than any picture.
 * Keyed on the program's words, so another program is left alone. CS_WIDE_BACKDROP_DSP=0 for A/B. */
static int view_extra;
static bool wr_dsp_wide(c71_t *d, int pc)
{
    if (!wr_dsp(d, pc)) return false;
    if (pc == 0x00FB && d->prog[0x00F9] == 0xCA50 && d->prog[0x00FA] == 0x0050 && d->prog[0x00FB] == 0x6050) {
        uint16_t *w = &d->ram[((unsigned)d->dp << 7 | 0x50) & 0xFFFF];
        const int v = (int16_t)*w * (248 + view_extra) / 276;
        *w = (uint16_t)(v > 0x7FFF ? 0x7FFF : v);
    }
    return true;
}
void s21_dsp_set_view_extra(int px)
{
    static int off = -1; if (off < 0) { const char *e = getenv("CS_WIDE_BACKDROP_DSP"); off = e && *e == '0'; }
    view_extra = off || px <= 0 ? 0 : px;
    B.c.xlat = view_extra ? wr_dsp_wide : wr_dsp;
}
void s21_set_wide_cull_px(int px) { (void)px; }
const char *s21_dsp_error(void) { return B.error[0] ? B.error : NULL; }

bool s21_dsp_run(long cycles)
{
    { static int lg = -1; static long acc; if (lg < 0) lg = getenv("WR_DSPSTAT") != NULL;   /* DEV: every ~10 frames' worth of cycles */
      if (lg && (acc += cycles) > 1700000) { acc = 0; fprintf(stderr, "[DSP] run: %d quads, %d records, pc %04X, busy %04X complete %04X ctl %04X %04X %04X, halted %d\n", B.nq, B.nrec, B.c.pc, B.busy, B.complete, B.ctl[0], B.ctl[2], B.ctl[4], B.halted); B.nq = B.nrec = 0; } }
    if (B.halted || B.error[0] || cycles <= 0) return !B.error[0];
    if (!c71_run(&B.c, cycles)) {
        snprintf(B.error, sizeof B.error, "DSP at %04X: %s", B.c.cur_pc, B.c.error[0] ? B.c.error : "fault");
        return false;
    }
    return true;
}

static bool load(const char *dir, const char *name, uint8_t *dst, size_t n)
{
    char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) { snprintf(B.error, sizeof B.error, "missing %s", p); return false; }
    const size_t got = fread(dst, 1, n, f); fclose(f);
    if (got != n) { snprintf(B.error, sizeof B.error, "short %s", p); return false; }
    return true;
}

bool s21_dsp_init(const char *romdir)
{
    memset(&B, 0, sizeof B);
    if (!(B.ptrom = calloc(PTROM_WORDS, sizeof *B.ptrom))) return false;
    /* ROM_LOAD16_BYTE: the u chip the high byte; the set's pairs (src/board/wr_set.c) at words 0, 0x20000 */
    static uint8_t hi[0x20000], lo[0x20000];
    for (int k = 0; k < 2 && wr_set.pt[2 * k]; k++) {
        const char *pt[2] = { wr_set.pt[2 * k], wr_set.pt[2 * k + 1] };
        if (!load(romdir, pt[0], hi, sizeof hi) || !load(romdir, pt[1], lo, sizeof lo)) return false;
        for (int i = 0; i < 0x20000; i++) B.ptrom[k * 0x20000 + i] = (uint16_t)(hi[i] << 8 | lo[i]);
    }
    B.c.xlat = wr_dsp;
    chip_reset();
    B.halted = 1;                             /* until the 68000 has uploaded the program */
    return true;
}
