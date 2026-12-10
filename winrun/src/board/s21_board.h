/*
 * s21_board.h -- the Winning Run (System 21) board: the memory maps of its three 68000s (master, slave, GPU), their three C148
 * interrupt controllers, shared RAM, DPRAM, NVRAM, the GPU's palette / bitmap video RAM / scroll registers, the reset lines, vblank,
 * the GPU's raster interrupt and the slice scheduler. Behaviour written from MAME's namcos21.cpp / namco_c148.cpp (reference only).
 *
 * Every word RAM is a HOST-ORDER u16 array as the 68000 sees it. The DPRAM is bytes (the 68000s see the low byte of each word at
 * 0xA00000, the 6809 at 0x7000, the C65 at 0x5000).
 */
#ifndef S21_BOARD_H
#define S21_BOARD_H
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint16_t mrom[0x20000], srom[0x20000], grom[0x40000];   /* master / slave 256 KB, GPU 512 KB */
    uint16_t data[0x40000], gdata[0x80000];                 /* 0x800000 data 512 KB (master, slave); GPU 0x600000 bitmap graphics 1 MB */
    uint16_t mram[0x8000], sram[0x20000], gram[0x10000];    /* work RAM: master 64 KB, slave 256 KB, GPU 128 KB */
    uint16_t shared[0x8000];                                /* 0x900000 shared RAM 64 KB (master, slave) */
    uint16_t gcom[0x8000];                                  /* GPU comm RAM: master / slave 0x600000, GPU 0x200000 */
    uint8_t  dpram[0x800];                                  /* 0xA00000 (low bytes) / 6809 0x7000 / C65 0x5000 */
    uint8_t  nvram[0x2000];                                 /* 0x180000 odd lane (master only) */
    uint16_t pal[0x8000], palext[0x8000];                   /* GPU 0x400000 / 0x410000 */
    uint8_t  vram[0x80000];                                 /* GPU 0xC00000: the bitmap, 512 x 1024 pens */
    uint16_t greg[8], gcolor;                               /* GPU 0xD00000 (0 x scroll, 1 y scroll) / 0x100000 (colour bank) */
    uint8_t  vmask, posirq_line;                            /* the last video RAM write's pixel mask; the raster IRQ's line / 2 */
    int      video_on;                                      /* the GPU C148's ext1 bit 1 */
    uint16_t c139ram[0x2000];                               /* 0xB00000 */
    uint32_t frame;                                         /* video frames run */
    int      sub_reset, snd_reset;                          /* reset lines, 1 = held */
    uint64_t ins[3];                                        /* 68000 instructions executed */
} s21_board_t;
extern s21_board_t g_s21;

bool s21_init(const char *romdir);           /* the ROMs and the default NVRAM, machine reset */
void s21_board_reset(void);                  /* the operator's restart between frames: CPUs from reset, the NVRAM kept */
void s21_run_frame(void);                    /* one video frame (~59.94 Hz): the three 68000s in slices (one per scanline), vblank */
bool s21_nvram_load(const char *path);
bool s21_nvram_save(const char *path);

/* Scheduler: s21_ipf 68000 instructions per CPU per frame in s21_slices slices (default 32000, one slice per line of the 525; env S21_IPF /
 * S21_SLICES override). The other chips get 12.288 MHz cycles. */
extern int s21_ipf, s21_slices;

/* the other modules: their own headers are the interface (src/dsp/s21_dsp.h, src/snd/s21_snd.h, src/io/s21_io.h) */
void     s21_board_quad_hooks(void (*quad)(const void *q), void (*swap)(void));   /* the DSP's finished quads -> the picture */
#endif
