/*
 * s21_dsp.h -- Winning Run (Namco System 21; all three sets): the 3D board -- ONE TMS320C25 (no internal ROM) running the program
 * the master 68000 uploads, the point ROM and point RAM, and the glue to the renderer. Written from the board's behaviour as MAME
 * models it (namcos21_dsp.cpp is the reference; nothing is copied from it). The program runs TRANSLATED: gen/<set>/wr_dsp.c,
 * tools/gen/c25_translate.py --game wr|wrgp|wr91.
 *
 * The master 68000's side of it:
 *   0x250000-0x25FFFF  polygon data RAM (the DSP reads it as data 0x8000-0xFFFF)   s21_dsp_poly_r/_w (word offset)
 *   0x280000-0x281FFF  the DSP's program RAM (write only; the last word written lets the DSP run)   s21_dsp_prog_w
 *   0x380000-0x38000F  control: +4 bit 0 = which comm-RAM bank the 68000 sees (a change swaps the 3D frame), +8 read = DSP busy
 *   0x3C0000-0x3C0FFF  comm RAM (two banks of 0x800 words)                          s21_dsp_com_r/_w
 *   0x400000 point RAM control (resets the index), 0x440000 point RAM data (odd byte)
 */
#ifndef S21_DSP_H
#define S21_DSP_H
#include <stdint.h>
#include <stdbool.h>

#ifndef S21_QUAD_DEFINED            /* the same definition is in src/video/s21_video.h, under the same guard */
#define S21_QUAD_DEFINED
typedef struct { int sx[4], sy[4], z[4]; uint16_t color; } s21_quad;   /* color bit 15: a direct-draw quad */
#endif

bool s21_dsp_init(const char *romdir);              /* point ROM (the set's pt chips) */

uint16_t s21_dsp_poly_r(uint32_t off);
void     s21_dsp_poly_w(uint32_t off, uint16_t data, uint16_t mask);
void     s21_dsp_prog_w(uint32_t off, uint16_t data, uint16_t mask);
uint16_t s21_dsp_ctl_r(uint32_t off);
void     s21_dsp_ctl_w(uint32_t off, uint16_t data, uint16_t mask);
uint16_t s21_dsp_com_r(uint32_t off);
void     s21_dsp_com_w(uint32_t off, uint16_t data, uint16_t mask);
void     s21_dsp_ptram_ctl_w(uint16_t data, uint16_t mask);
uint16_t s21_dsp_ptram_r(void);
void     s21_dsp_ptram_w(uint16_t data, uint16_t mask);

void s21_dsp_reset(int state);                      /* the board's system reset line (the DSP itself is not on it: kept, as MAME) */
void s21_dsp_kick(void);                            /* (Starblade's frame kick: nothing on this board) */
bool s21_dsp_run(long cycles);                      /* 10 MHz instruction cycles; false once the DSP has faulted */
const char *s21_dsp_error(void);

/* widescreen (s21_glutil.c): not on this board yet -- kept so the host builds */
void s21_dsp_set_view_extra(int px);
void s21_set_wide_cull_px(int px);

extern void (*s21_quad_out)(const s21_quad *q);
extern void (*s21_swap_out)(void);
#endif
