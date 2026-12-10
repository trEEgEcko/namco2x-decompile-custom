/* s21_io.h -- Winning Run's C65 I/O MCU (an HD63705 running sys2mcpu.bin + sys2c65c.bin) with the cabinet inputs. */
#ifndef S21_IO_H
#define S21_IO_H
#include <stdint.h>

#define S21_IO_HZ (49152000 / 24)   /* the C65's clock: 2.048 MHz (the 6805 core runs one cycle per 4) */

typedef struct s21_inputs {
	uint8_t mcub;      /* 0x20 START1, 0x10 START2 (active low) */
	uint8_t mcuc;      /* 0x20 COIN1, 0x10 COIN2, 0x40 Service2 (toggle), 0x80 Service1 (active low) */
	uint8_t mcuh;      /* 0x08 shift down, 0x20 shift up (active low) */
	uint8_t dsw;       /* 0x01 Service Mode (low = on), 0x20 PCM ROM (1 = 2M), 0x80 Screen Stop */
	uint8_t an[8];     /* AN1 gas, AN3 brake (0x00..0x40), AN2 wheel (0x80 centre) */
	uint8_t dial[4];   /* 0x3000..0x3003: unused (0xFF) */
} s21_inputs;

extern uint8_t g_de_screen;      /* (the shared host's screen DIP; one board here) */
/* irom: the 8 KB internal ROM; xrom: the 32 KB external one; dpram: the 0x800-byte dual-port RAM (68000 low byte lane, 6809) */
int  s21_io_init(const uint8_t *irom, const uint8_t *xrom, uint8_t *dpram);
void s21_io_default_inputs(s21_inputs *in);
void s21_io_set_inputs(const s21_inputs *in);
void s21_io_get_inputs(s21_inputs *in);
void s21_io_reset(int hold);    /* C148 ext2 bit0 = 0 -> hold in reset; 1 -> run (from the reset vector on release) */
void s21_io_vblank(void);       /* vblank: IRQ1, held until taken */
void s21_io_run(int cycles);    /* advance by S21_IO_HZ cycles */
uint64_t s21_io_cycles(void);
#endif
