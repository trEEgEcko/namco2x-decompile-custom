/*
 * s21_board.c -- see s21_board.h. The Winning Run board (all three sets: src/board/wr_set.c) as its three 68000s see it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>                                /* MoveFileExA (the NVRAM save) */
#endif
#include "s21_board.h"
#include "s21_cpu.h"
#include "s21_dsp.h"
#include "s21_snd.h"
#include "s21_io.h"
#include "s21_link.h"
#include "s21_video.h"
#include "wr_set.h"

s21_board_t g_s21;
int s21_ipf = 32000, s21_slices = 525;       /* 32000: the ROM check screen ends at frame ~280, as in MAME */

#define FRAME_CYCLES 205005                 /* 12.288 MHz / (38.808 MHz / 4 * 2 / (616 * 525)) = 59.94 Hz */
#define LINES 525
enum { MASTER, SLAVE, GPU, NCPU };

/* ---------------- C148 x3 (namco_c148): per-source IRQ levels; the 68000 input LINES are per level ---------------- */
enum { SRC_CPU, SRC_EX, SRC_POS, SRC_SCI, SRC_VBL, NSRC };
typedef struct { uint8_t lvl[NSRC], bus; uint8_t line[8], hold[8]; } c148_t;
static c148_t ic[NCPU];

static void line_set(int cpu, int lvl, int state)  /* state: 0 clear, 1 assert, 2 hold */
{
    if (lvl <= 0 || lvl > 7) return;
    ic[cpu].line[lvl] = state != 0; ic[cpu].hold[lvl] = state == 2;
}
static void src_ack(int cpu, int src) { line_set(cpu, ic[cpu].lvl[src], 0); }
static void lvl_w(int cpu, int src, uint8_t d) { src_ack(cpu, src); ic[cpu].lvl[src] = d & 7; }
static void c148_reset(int cpu) { for (int s = 0; s < NSRC; s++) lvl_w(cpu, s, 0); }

int s21_irq_level(int cpu)
{
    for (int l = 7; l > 0; l--) if (ic[cpu].line[l]) return l;
    return 0;
}
void s21_irq_taken(int cpu, int level) { if (ic[cpu].hold[level]) line_set(cpu, level, 0); }
void s21_board_sci_irq(int cpu) { line_set(cpu, ic[cpu].lvl[SRC_SCI], 1); }   /* the C139 (src/link): until acked at 0x1DC000 */

/* ---------------- resets ---------------- */
static void reset_all_subcpus(int asserted)        /* master C148 ext2 bit 0 (0 = hold): the slave, the GPU and the C65 */
{
    const int was = g_s21.sub_reset;
    g_s21.sub_reset = asserted;
    if (was && !asserted) { s21_cpu1_reset(); s21_cpu2_reset(); }   /* released: they start from their reset vectors */
    s21_io_reset(asserted);
    s21_dsp_reset(asserted);
    if (asserted) { c148_reset(SLAVE); c148_reset(GPU); }
}

static uint16_t c148_r(int cpu, uint32_t off)
{
    switch (off & 0x3E000) {
    case 0x04000: return ic[cpu].bus;
    case 0x06000: return ic[cpu].lvl[SRC_CPU];
    case 0x08000: return ic[cpu].lvl[SRC_EX];
    case 0x0A000: return ic[cpu].lvl[SRC_POS];
    case 0x0C000: return ic[cpu].lvl[SRC_SCI];
    case 0x0E000: return ic[cpu].lvl[SRC_VBL];
    case 0x16000: src_ack(cpu, SRC_CPU); return 0;
    case 0x18000: src_ack(cpu, SRC_EX); return 0;
    case 0x1A000: src_ack(cpu, SRC_POS); return 0;
    case 0x1C000: src_ack(cpu, SRC_SCI); return 0;
    case 0x1E000: src_ack(cpu, SRC_VBL); return 0;
    case 0x20000: return cpu == GPU ? (g_s21.frame & 1) : 7;   /* ext_r: the GPU's reads the interlace field; the others 7 (nothing) */
    default: return 0;
    }
}
static void c148_w(int cpu, uint32_t off, uint16_t d, uint16_t mask)
{
    const int lo = (mask & 0x00FF) != 0;            /* the byte registers are on the odd lane (umask 0x00ff) */
    switch (off & 0x3E000) {
    case 0x04000: if (lo) ic[cpu].bus = d & 7; break;
    case 0x06000: if (lo) lvl_w(cpu, SRC_CPU, (uint8_t)d); break;
    case 0x08000: if (lo) lvl_w(cpu, SRC_EX, (uint8_t)d); break;
    case 0x0A000: if (lo) lvl_w(cpu, SRC_POS, (uint8_t)d); break;
    case 0x0C000: if (lo) lvl_w(cpu, SRC_SCI, (uint8_t)d); break;
    case 0x0E000: if (lo) lvl_w(cpu, SRC_VBL, (uint8_t)d); break;
    case 0x10000: if (cpu != GPU) line_set(cpu ^ 1, ic[cpu ^ 1].lvl[SRC_CPU], 1); break;   /* master <-> slave: the LINKED C148's cpu irq */
    case 0x16000: src_ack(cpu, SRC_CPU); break;
    case 0x18000: src_ack(cpu, SRC_EX); break;
    case 0x1A000: src_ack(cpu, SRC_POS); break;
    case 0x1C000: src_ack(cpu, SRC_SCI); break;
    case 0x1E000: src_ack(cpu, SRC_VBL); break;
    case 0x22000:                                   /* ext1: the master's resets the sound CPU, the GPU's enables the picture */
        if (!lo) break;
        if (cpu == MASTER) { g_s21.snd_reset = !(d & 1); s21_snd_reset(g_s21.snd_reset); }
        else if (cpu == GPU) g_s21.video_on = (d >> 1) & 1;
        break;
    case 0x24000: if (lo && cpu == MASTER) reset_all_subcpus(!(d & 1)); break;
    default: break;
    }
}

/* ---------------- the bitmap's scroll through the frame (s21_video_bitmap_frame) ----------------
 * MAME draws the screen up to the line before each scroll-register write (update_partial(vpos - 1)), with the colour bank of that
 * moment: a segment starts at the line of a write, with the scroll after it, and takes the colour it has when the next one starts. */
static int cur_line;                                /* the scanline being run (0..524) */
static s21_bmseg seg[S21_H + 1];
static int nseg;
static void seg_begin(void) { nseg = 1; seg[0] = (s21_bmseg){ 0, g_s21.greg[0], g_s21.greg[1], 0 }; }
static void seg_reg_written(void)
{
    if (cur_line >= S21_H) return;                  /* in vblank: the next frame starts with it (seg_begin) */
    s21_bmseg *g = &seg[nseg - 1];
    if (g->line != cur_line && nseg <= S21_H) { g->color = g_s21.gcolor; g = &seg[nseg++]; g->line = cur_line; }
    g->xs = g_s21.greg[0]; g->ys = g_s21.greg[1];
}
static void seg_end(void) { seg[nseg - 1].color = g_s21.gcolor; s21_video_bitmap_frame(seg, nseg); }

/* ---------------- the memory maps, one 16-bit word at a time ---------------- */
static unsigned n_unmapped;
static void unmapped(int cpu, uint32_t a, int w)
{
    static const char *nm[NCPU] = { "master", "slave", "GPU" };
    if (n_unmapped++ < 24) fprintf(stderr, "[S21] %s unmapped %s at %06X (frame %u)\n", nm[cpu], w ? "write" : "read", a, g_s21.frame);
}
#define COMBINE(dst, d, m) ((dst) = (uint16_t)(((dst) & ~(m)) | ((d) & (m))))

static uint16_t gpu_r(uint32_t a)
{
    if (a < 0x080000) return g_s21.grom[a >> 1];
    if (a < 0x100002 && a >= 0x100000) return g_s21.gcolor;
    if (a >= 0x180000 && a < 0x1A0000) return g_s21.gram[(a - 0x180000) >> 1];
    if (a >= 0x1C0000 && a < 0x200000) return c148_r(GPU, a - 0x1C0000);
    if (a >= 0x200000 && a < 0x210000) return g_s21.gcom[(a - 0x200000) >> 1];
    if (a >= 0x400000 && a < 0x410000) return g_s21.pal[(a - 0x400000) >> 1];
    if (a >= 0x410000 && a < 0x420000) return g_s21.palext[(a - 0x410000) >> 1];
    if (a >= 0x600000 && a < 0x700000) return g_s21.gdata[(a - 0x600000) >> 1];
    if (a >= 0xC00000 && a < 0xD00000) return (uint16_t)(g_s21.vram[((a - 0xC00000) >> 1) & 0x7FFFF] << 8 | g_s21.vmask);
    if (a >= 0xD00000 && a < 0xD00010) return g_s21.greg[(a - 0xD00000) >> 1];
    if (a >= 0xE0000C && a < 0xE0000E) return 0;
    unmapped(GPU, a, 0); return 0;
}
static void gpu_w(uint32_t a, uint16_t d, uint16_t m)
{
    if (a < 0x080000) return;
    if (a < 0x100002 && a >= 0x100000) { COMBINE(g_s21.gcolor, d, m); return; }
    if (a >= 0x180000 && a < 0x1A0000) { COMBINE(g_s21.gram[(a - 0x180000) >> 1], d, m); return; }
    if (a >= 0x1C0000 && a < 0x200000) { c148_w(GPU, a - 0x1C0000, d, m); return; }
    if (a >= 0x200000 && a < 0x210000) { COMBINE(g_s21.gcom[(a - 0x200000) >> 1], d, m); return; }
    if (a >= 0x400000 && a < 0x410000) { COMBINE(g_s21.pal[(a - 0x400000) >> 1], d, m); return; }
    if (a >= 0x410000 && a < 0x420000) { COMBINE(g_s21.palext[(a - 0x410000) >> 1], d, m); return; }
    if (a >= 0x600000 && a < 0x700000) return;
    if (a >= 0xC00000 && a < 0xD00000) {            /* a word: pixel mask (low byte) and the pen (high byte) for 8 pixels from here */
        const uint32_t o = (a - 0xC00000) >> 1; const uint8_t pen = (uint8_t)(d >> 8);
        g_s21.vmask = (uint8_t)d;
        for (int i = 0; i < 8; i++) if (d >> i & 1) g_s21.vram[(o + i) & 0x7FFFF] = pen;
        return;
    }
    if (a >= 0xD00000 && a < 0xD00010) { COMBINE(g_s21.greg[(a - 0xD00000) >> 1], d, m); seg_reg_written(); return; }
    if (a >= 0xE0000C && a < 0xE0000E) {            /* the raster IRQ: data lines from now (MAME gpu_posirq_w, u8 arithmetic) */
        if (m & 0xFF) { const int vpos = cur_line >= S21_H ? 0 : cur_line / 2; g_s21.posirq_line = (uint8_t)(vpos + ~(d & 0xFF)); }
        return;
    }
    unmapped(GPU, a, 1);
}

static uint16_t word_r(int cpu, uint32_t a)
{
    if (cpu == GPU) return gpu_r(a);
    if (a < 0x200000) {
        if (a < 0x040000) return cpu == MASTER ? g_s21.mrom[a >> 1] : g_s21.srom[a >> 1];
        if (cpu == MASTER) {
            if (a >= 0x100000 && a < 0x110000) return g_s21.mram[(a - 0x100000) >> 1];
            if (a >= 0x180000 && a < 0x184000) return g_s21.nvram[(a - 0x180000) >> 1];
        } else if (a >= 0x100000 && a < 0x140000) return g_s21.sram[(a - 0x100000) >> 1];
        if (a >= 0x1C0000) return c148_r(cpu, a - 0x1C0000);
        unmapped(cpu, a, 0); return 0;
    }
    if (cpu == MASTER && a < 0x480000) {            /* the 3D board is the MASTER's alone (src/dsp/s21_dsp.h) */
        if (a >= 0x250000 && a < 0x260000) return s21_dsp_poly_r((a - 0x250000) >> 1);
        if (a >= 0x380000 && a < 0x380010) return s21_dsp_ctl_r((a - 0x380000) >> 1);
        if (a >= 0x3C0000 && a < 0x3C1000) return s21_dsp_com_r((a - 0x3C0000) >> 1);
        if (a >= 0x440000 && a < 0x440002) return s21_dsp_ptram_r();
    }
    if (a >= 0x600000 && a < 0x610000) return g_s21.gcom[(a - 0x600000) >> 1];
    if (a >= 0x800000 && a < 0x880000) return g_s21.data[(a - 0x800000) >> 1];
    if (a >= 0x900000 && a < 0x910000) return g_s21.shared[(a - 0x900000) >> 1];
    if (a >= 0xA00000 && a < 0xA01000) return g_s21.dpram[(a - 0xA00000) >> 1];
    if (a >= 0xB00000 && a < 0xB04000) return g_s21.c139ram[(a - 0xB00000) >> 1];
    if (a >= 0xB80000 && a < 0xB80010) return s21_c139_reg_r(a);
    unmapped(cpu, a, 0); return 0;
}

double (*s21_dsp_speed_hook)(void);                /* the host's 3D frame rate setting (src/host/s21_cabinet.c) */
double s21_dsp_speed(void)                           /* that setting, or CS_DSP_SPEED=<x> (tests: the headless runs have no menu) */
{
    static double env = -1; if (env < 0) { const char *e = getenv("CS_DSP_SPEED"); env = e ? atof(e) : 0; }
    return env > 0 ? env : s21_dsp_speed_hook ? s21_dsp_speed_hook() : 1.0;
}
static void word_w(int cpu, uint32_t a, uint16_t d, uint16_t m)
{
    { static int lg = -1; static uint32_t wa, wb, f0, f1;   /* tests: WR_WWATCH=lo,hi,frame0,frame1 (hex addresses) -- who writes there */
      if (lg < 0) { const char *e = getenv("WR_WWATCH"); lg = e && sscanf(e, "%x,%x,%u,%u", &wa, &wb, &f0, &f1) == 4; }
      if (lg && a >= wa && a <= wb && g_s21.frame >= f0 && g_s21.frame <= f1)
          fprintf(stderr, "[WW] f%u line %d %s pc %06X  %06X = %04X mask %04X\n", g_s21.frame, cur_line, cpu == GPU ? "gpu" : cpu ? "slave" : "master",
                  cpu == GPU ? s21_cpu2_pc() : cpu ? s21_cpu1_pc() : s21_cpu0_pc(), a, d, m); }
    if (cpu == GPU) { gpu_w(a, d, m); return; }
    if (a < 0x200000) {
        if (a < 0x040000) return;
        if (cpu == MASTER) {
            if (a >= 0x100000 && a < 0x110000) { COMBINE(g_s21.mram[(a - 0x100000) >> 1], d, m); return; }
            if (a >= 0x180000 && a < 0x184000) { if (m & 0xFF) g_s21.nvram[(a - 0x180000) >> 1] = (uint8_t)d; return; }
        } else if (a >= 0x100000 && a < 0x140000) { COMBINE(g_s21.sram[(a - 0x100000) >> 1], d, m); return; }
        if (a >= 0x1C0000) { c148_w(cpu, a - 0x1C0000, d, m); return; }
        unmapped(cpu, a, 1); return;
    }
    if (cpu == MASTER && a < 0x480000) {
        if (a >= 0x250000 && a < 0x260000) { s21_dsp_poly_w((a - 0x250000) >> 1, d, m); return; }
        if (a >= 0x260000 && a < 0x270000) return;   /* (RAM nothing reads back: MAME "unused?") */
        if (a >= 0x280000 && a < 0x282000) { s21_dsp_prog_w((a - 0x280000) >> 1, d, m); return; }
        if (a >= 0x380000 && a < 0x380010) { s21_dsp_ctl_w((a - 0x380000) >> 1, d, m); return; }
        if (a >= 0x3C0000 && a < 0x3C1000) { s21_dsp_com_w((a - 0x3C0000) >> 1, d, m); return; }
        if (a >= 0x400000 && a < 0x400002) { s21_dsp_ptram_ctl_w(d, m); return; }
        if (a >= 0x440000 && a < 0x440002) { s21_dsp_ptram_w(d, m); return; }
    }
    if (a >= 0x600000 && a < 0x610000) { COMBINE(g_s21.gcom[(a - 0x600000) >> 1], d, m); return; }
    if (a >= 0x800000 && a < 0x880000) return;
    if (a >= 0x900000 && a < 0x910000) { COMBINE(g_s21.shared[(a - 0x900000) >> 1], d, m); return; }
    if (a >= 0xA00000 && a < 0xA01000) { if (m & 0xFF) g_s21.dpram[(a - 0xA00000) >> 1] = (uint8_t)d; return; }
    if (a >= 0xB00000 && a < 0xB04000) { COMBINE(g_s21.c139ram[(a - 0xB00000) >> 1], d, m); return; }
    if (a >= 0xB80000 && a < 0xB80010) { s21_c139_reg_w(a, d, m); return; }
    unmapped(cpu, a, 1);
}

uint32_t s21_bus_read(int cpu, uint32_t a, int size)
{
    if (size == 1) { uint16_t w = word_r(cpu, a & ~1u); return (a & 1) ? (w & 0xFF) : (w >> 8); }
    if (size == 2) return word_r(cpu, a & ~1u);
    return (uint32_t)word_r(cpu, a & ~1u) << 16 | word_r(cpu, (a + 2) & 0xFFFFFE);
}
void s21_bus_write(int cpu, uint32_t a, int size, uint32_t v)
{
    if (size == 1) { if (a & 1) word_w(cpu, a & ~1u, v & 0xFF, 0x00FF); else word_w(cpu, a, (v & 0xFF) << 8, 0xFF00); return; }
    if (size == 2) { word_w(cpu, a & ~1u, (uint16_t)v, 0xFFFF); return; }
    word_w(cpu, a & ~1u, (uint16_t)(v >> 16), 0xFFFF);
    word_w(cpu, (a + 2) & 0xFFFFFE, (uint16_t)v, 0xFFFF);
}

/* the trace oracle's hooks (engine/lift_env.c): not used on this board */
int s21_env_in(int cpu, uint32_t a) { (void)cpu; (void)a; return 0; }
void s21_env_irq(int cpu, int level) { (void)cpu; (void)level; }

/* ---------------- ROMs, NVRAM, reset ---------------- */
static bool load_file(const char *dir, const char *name, uint8_t *dst, size_t n)
{
    char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) { fprintf(stderr, "[S21] missing %s\n", p); return false; }
    size_t got = fread(dst, 1, n, f); fclose(f);
    if (got != n) { fprintf(stderr, "[S21] short %s (%zu of %zu)\n", p, got, n); return false; }
    return true;
}
/* ROM_LOAD16_BYTE pair: the 'u' chip is the even (high) byte */
static bool load_pair(const char *dir, const char *u, const char *l, uint16_t *dst, size_t nbytes_each)
{
    uint8_t *bu = malloc(nbytes_each), *bl = malloc(nbytes_each);
    bool ok = bu && bl && load_file(dir, u, bu, nbytes_each) && load_file(dir, l, bl, nbytes_each);
    if (ok) for (size_t i = 0; i < nbytes_each; i++) dst[i] = (uint16_t)(bu[i] << 8 | bl[i]);
    free(bu); free(bl);
    return ok;
}

bool s21_nvram_load(const char *path)
{
    FILE *f = fopen(path, "rb"); if (!f) return false;
    size_t n = fread(g_s21.nvram, 1, sizeof g_s21.nvram, f); fclose(f);
    return n == sizeof g_s21.nvram;
}
bool s21_nvram_save(const char *path)
{
    char tmp[1100]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb"); if (!f) return false;
    bool ok = fwrite(g_s21.nvram, 1, sizeof g_s21.nvram, f) == sizeof g_s21.nvram;
    ok = (fclose(f) == 0) && ok;
#ifdef _WIN32                                       /* rename() will not replace a file on Windows: the save never landed */
    return ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return ok && rename(tmp, path) == 0;
#endif
}

static void machine_reset(void)
{
    memset(ic, 0, sizeof ic);
    for (int c = 0; c < NCPU; c++) c148_reset(c);
    g_s21.snd_reset = 1; s21_snd_reset(1);
    g_s21.sub_reset = 0; reset_all_subcpus(1);     /* the slave, GPU, C65 held until the master releases them */
    g_s21.video_on = 0;
    s21_cpu0_reset(); s21_cpu1_reset(); s21_cpu2_reset();
}

/* the operator's restart: what leaving test mode after changing a setting does on the cabinet -- every CPU from its reset vector,
   the NVRAM kept as it is in RAM. Between frames only. */
void s21_board_reset(void)
{
    machine_reset();
    fprintf(stderr, "[S21] board reset at frame %u (NVRAM kept)\n", g_s21.frame);
}

bool s21_init(const char *romdir)
{
    const char *e;
    if ((e = getenv("S21_IPF"))) s21_ipf = atoi(e);
    if ((e = getenv("S21_SLICES"))) s21_slices = atoi(e);
    if (s21_slices < 1) s21_slices = 1;
    /* the set this build is (src/board/wr_set.c): master, slave 256 KB, GPU 512 KB, data 512 KB, bitmap graphics 512 KB or 1 MB */
    const wr_set_t *w = &wr_set;
    bool ok = load_pair(romdir, w->mp[0], w->mp[1], g_s21.mrom, 0x20000)
           && load_pair(romdir, w->sp[0], w->sp[1], g_s21.srom, 0x20000)
           && load_pair(romdir, w->gp[0], w->gp[1], g_s21.grom, 0x20000)
           && load_pair(romdir, w->gp[2], w->gp[3], g_s21.grom + 0x20000, 0x20000)
           && load_pair(romdir, w->d[0], w->d[1], g_s21.data, 0x20000)
           && load_pair(romdir, w->d[2], w->d[3], g_s21.data + 0x20000, 0x20000)
           && load_pair(romdir, w->gd[0], w->gd[1], g_s21.gdata, 0x40000)
           && (!w->gd[2] || load_pair(romdir, w->gd[2], w->gd[3], g_s21.gdata + 0x40000, 0x40000));
    if (!ok) return false;
    if (!s21_dsp_init(romdir)) fprintf(stderr, "[S21] DSP init failed: %s\n", s21_dsp_error() ? s21_dsp_error() : "?");
    {
        static uint8_t snd[0x20000], voi[4][0x80000], irom[0x2000], xrom[0x8000];
        bool sok = load_file(romdir, w->snd, snd, sizeof snd);
        for (int i = 0; i < 4; i++)                 /* by slot (MAME ROM_LOAD16_BYTE at i * 0x100000): a 256 KB chip fills the upper half */
            if (w->voi[i]) sok = load_file(romdir, w->voi[i], voi[i] + (0x80000 - w->voi_size), w->voi_size) && sok;
        const uint8_t *vp[4] = { voi[0], voi[1], voi[2], voi[3] };
        if (sok) s21_snd_init(snd, vp, g_s21.dpram);
        if (load_file(romdir, "sys2mcpu.bin", irom, sizeof irom) && load_file(romdir, "sys2c65c.bin", xrom, sizeof xrom))
            s21_io_init(irom, xrom, g_s21.dpram);
    }
    s21_video_bind(g_s21.pal, g_s21.palext, g_s21.vram, &g_s21.video_on);
    char p[1024]; snprintf(p, sizeof p, "%s/nvram", romdir);   /* the default settings incl. calibration (ROM region "nvram") */
    if (!s21_nvram_load(p)) fprintf(stderr, "[S21] no default NVRAM %s -- zeroes\n", p);
    machine_reset();
    s21_link_init_env();
    return true;
}

static int32_t run_cpu(int c, int32_t b)
{
    return c == MASTER ? s21_cpu0_run(b) : c == SLAVE ? s21_cpu1_run(b) : s21_cpu2_run(b);
}

void s21_run_frame(void)
{
    static int32_t credit[NCPU];
    static double dsp_acc, io_acc;
    static int dsp_dead;
    const int per = s21_ipf / s21_slices > 0 ? s21_ipf / s21_slices : 1;
    s21_cpu0_set_frame(g_s21.frame); s21_cpu1_set_frame(g_s21.frame); s21_cpu2_set_frame(g_s21.frame);
    s21_link_frame_begin(g_s21.frame);
    seg_begin();
    int vbl_done = 0, pos_line = -1;
    for (int s = 0; s < s21_slices; s++) {
        const int line = s * LINES / s21_slices, next = (s + 1) * LINES / s21_slices;
        cur_line = line;
        /* the scanline events this slice covers: the raster IRQ (line == posirq * 2) and vblank (line 480) */
        for (int l = line; l < next || (l == line && next == line); l++) {
            if (l == g_s21.posirq_line * 2 && l != pos_line) { pos_line = l; line_set(GPU, ic[GPU].lvl[SRC_POS], 1); }
            if (l == S21_H && !vbl_done) {
                vbl_done = 1; seg_end();
                for (int c = 0; c < NCPU; c++) line_set(c, ic[c].lvl[SRC_VBL], 2);
                s21_io_vblank();
            }
        }
        const int cyc = FRAME_CYCLES / s21_slices;
        for (int c = 0; c < NCPU; c++) {
            if (c != MASTER && g_s21.sub_reset) { credit[c] = 0; continue; }
            const int32_t b = per + credit[c];
            const int32_t ran = run_cpu(c, b);
            credit[c] = b - ran;
            if (credit[c] < -per) credit[c] = -per; else if (credit[c] > per) credit[c] = per;
            g_s21.ins[c] += (uint64_t)ran;
        }
        dsp_acc += (double)cyc * 10.0 * s21_dsp_speed() / 12.288;   /* DSP 10 MHz */
        io_acc += cyc / 6.0;                                                                        /* 6809 and C65 2.048 MHz */
        { const long n = (long)dsp_acc; dsp_acc -= n;
          if (!dsp_dead && !s21_dsp_run(n)) { dsp_dead = 1; fprintf(stderr, "[S21] the DSP stopped (frame %u): %s\n", g_s21.frame, s21_dsp_error() ? s21_dsp_error() : "?"); } }
        { const int n = (int)io_acc; io_acc -= n;
          /* both 2.048 MHz CPUs run to ONE absolute board time (each run ends a part-instruction past its target) */
          static uint64_t board_t; if (!board_t) board_t = s21_io_cycles() > s21_snd_cycles() ? s21_io_cycles() : s21_snd_cycles();
          board_t += (uint64_t)n;
          if (board_t > s21_io_cycles()) s21_io_run((int)(board_t - s21_io_cycles()));
          if (board_t > s21_snd_cycles()) s21_snd_run((int)(board_t - s21_snd_cycles())); }
        s21_c139_slice(s);
    }
    if (!vbl_done) seg_end();
    s21_link_frame_end(g_s21.frame);
    g_s21.frame++;
}

void s21_board_quad_hooks(void (*quad)(const void *q), void (*swap)(void))
{
    s21_quad_out = (void (*)(const s21_quad *))quad;
    s21_swap_out = swap;
}
uint32_t s21_frame_no(void) { return g_s21.frame; }
