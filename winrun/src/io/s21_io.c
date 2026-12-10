/*
 * s21_io.c -- see s21_io.h. Winning Run's C65 I/O MCU: an HD63705Z0 (6805 family) running its internal ROM (sys2mcpu.bin) and the
 * board's external one (sys2c65c.bin). Interpreted: at 512,000 instruction cycles a second it costs nothing.
 *
 * Memory, as MAME namcoc65 maps it (read for behaviour): 0x00-0x3F the chip's registers (RAM here, but 0x01 port B, 0x02 port C,
 * 0x03 port D = the analog inputs as bits, 0x07 port H, 0x10 / 0x11 the A/D control / data); 0x40-0x1BF RAM (the stack at
 * 0x100-0x17F); 0x1C0-0x1FFF internal ROM; 0x2000 the DIP switches; 0x3000-0x3003 dials; 0x5000-0x57FF the dual-port RAM;
 * 0x6000 the watchdog; 0x8000-0xFFFF the external ROM. Interrupts: the board's vblank on IRQ1 (vector 0x1FF8, held until taken),
 * the A/D's end of conversion (0x1FEA) when the start asked for it. The A/D converts at once (MAME does the same).
 */
#include <stdio.h>
#include <string.h>
#include "s21_io.h"
#include "wr_set.h"

uint8_t g_de_screen = 0x0C;                     /* (the shared host's screen DIP: not used by this board) */

enum { CF = 1, ZF = 2, NF = 4, IF = 8, HF = 16 };
static struct {
	uint8_t a, x, cc, s; uint16_t pc;           /* s: the stack pointer's low 7 bits (S = 0x100 + s, 0x100-0x17F) */
	uint8_t ram[0x1C0];                          /* 0x000-0x1BF */
	const uint8_t *irom, *xrom; uint8_t *dp;
	int hold, irq1, irqad;
	uint8_t adctl, addata, adstate;
	uint64_t cycles;                             /* 2.048 MHz bus units (S21_IO_HZ); the 6805 runs one cycle per 4 */
	s21_inputs in;
	unsigned bad;
} c;

static uint8_t rd(uint16_t a)
{
	if (a < 0x40) {
		switch (a) {
		case 0x01: return c.in.mcub;
		case 0x02: return c.in.mcuc;
		case 0x03: { uint8_t d = 0; for (int i = 0; i < 8; i++) if (c.in.an[i] > 0x7F) d |= (uint8_t)(1 << i); return d; }
		case 0x07: return c.in.mcuh;
		case 0x10: if (c.adstate == 2) c.adstate = 1; return (uint8_t)((c.adstate ? 0x80 : 0) | (c.adctl & 0x3F));
		case 0x11: if (c.adstate == 1) c.adstate = 0; return c.addata;
		default: return c.ram[a];
		}
	}
	if (a < 0x1C0) return c.ram[a];
	if (a < 0x2000) return c.irom[a];
	if (a == 0x2000) return c.in.dsw;
	if (a >= 0x3000 && a < 0x3004) return c.in.dial[a - 0x3000];
	if (a >= 0x5000 && a < 0x5800) return c.dp[a - 0x5000];
	if (a >= 0x8000) return c.xrom[a - 0x8000];
	return 0xFF;
}
static void wr(uint16_t a, uint8_t v)
{
	if (a < 0x1C0) {
		c.ram[a] = v;
		if (a == 0x10) {
			c.adctl = v;
			if (v & 0x40) { c.adstate = 2; c.addata = c.in.an[(v >> 2) & 7]; if (v & 0x20) c.irqad = 1; }
		}
		return;
	}
	if (a >= 0x5000 && a < 0x5800) c.dp[a - 0x5000] = v;
}

static uint16_t rd16(uint16_t a) { return (uint16_t)(rd(a) << 8 | rd((uint16_t)(a + 1))); }
static uint8_t fetch(void) { return rd(c.pc++); }
static void psh(uint8_t v) { c.ram[0x100 + c.s] = v; c.s = (uint8_t)((c.s - 1) & 0x7F); }
static uint8_t pull(void) { c.s = (uint8_t)((c.s + 1) & 0x7F); return c.ram[0x100 + c.s]; }
static void psh_pc(void) { psh((uint8_t)c.pc); psh((uint8_t)(c.pc >> 8)); }
static uint16_t pull_pc(void) { const uint8_t h = pull(); return (uint16_t)(h << 8 | pull()); }
static void nz(uint8_t r) { c.cc = (uint8_t)((c.cc & ~(NF | ZF)) | (r & 0x80 ? NF : 0) | (r ? 0 : ZF)); }
static void irq(uint16_t vec) { psh_pc(); psh(c.x); psh(c.a); psh(c.cc); c.cc |= IF; c.pc = rd16(vec); }

static void cpu_reset(void)
{
	c.a = c.x = 0; c.cc = IF; c.s = 0x7F; c.irq1 = c.irqad = 0;
	c.adstate = 0; c.adctl = 0; c.addata = 0xAA; c.pc = rd16(0x1FFE);
}

static const uint8_t cyc[256] = {                /* MAME's HD63705 table (illegal opcodes: 2) */
	5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5, 5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5, 3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
	5,2,2,5,5,2,5,5,5,5,5,2,5,4,2,5, 2,2,11,2,2,2,2,2,2,2,2,2,2,2,2,2, 2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
	6,2,2,6,6,2,6,6,6,6,6,2,6,5,2,6, 5,2,2,5,5,2,5,5,5,5,5,2,5,4,2,5, 9,6,2,11,2,2,2,2,2,2,2,2,2,2,4,4,
	2,2,2,2,2,2,2,2,1,1,2,2,2,1,2,2, 2,2,2,2,2,2,2,2,2,2,2,2,2,6,2,2, 3,3,3,3,3,3,3,3,3,3,3,3,2,6,3,3,
	4,4,4,4,4,4,4,4,4,4,4,4,3,7,4,4, 5,5,5,5,5,5,5,5,5,5,5,5,4,7,5,5, 4,4,4,4,4,4,4,4,4,4,4,4,3,6,4,4,
	3,3,3,3,3,3,3,4,3,3,3,3,2,6,3,4 };

static int step(void)
{
	if ((c.irq1 || c.irqad) && !(c.cc & IF)) {
		if (c.irq1) { c.irq1 = 0; irq(0x1FF8); } else { c.irqad = 0; irq(0x1FEA); }
		return 11;
	}
	const uint16_t at = c.pc;
	const uint8_t op = fetch(), hi = op >> 4, lo = op & 15;
	switch (hi) {
	case 0x0: {                                                     /* BRSET / BRCLR n, dir, rel: C = the bit */
		const uint8_t m = rd(fetch()); const int8_t r = (int8_t)fetch(); const int bit = (m >> (lo >> 1)) & 1;
		c.cc = (uint8_t)((c.cc & ~CF) | bit);
		if (bit == !(lo & 1)) c.pc = (uint16_t)(c.pc + r);
		break; }
	case 0x1: {                                                     /* BSET / BCLR n, dir */
		const uint8_t d = fetch(), m = rd(d), b = (uint8_t)(1 << (lo >> 1));
		wr(d, (lo & 1) ? (uint8_t)(m & ~b) : (uint8_t)(m | b));
		break; }
	case 0x2: {                                                     /* branches: even = the test, odd = its opposite */
		const int8_t r = (int8_t)fetch(); int t;
		switch (lo >> 1) {
		case 0: t = 1; break;                                       /* BRA */
		case 1: t = !(c.cc & (CF | ZF)); break;                     /* BHI */
		case 2: t = !(c.cc & CF); break;                            /* BCC */
		case 3: t = !(c.cc & ZF); break;                            /* BNE */
		case 4: t = !(c.cc & HF); break;                            /* BHCC */
		case 5: t = !(c.cc & NF); break;                            /* BPL */
		case 6: t = !(c.cc & IF); break;                            /* BMC */
		default: t = c.irq1; break;                                 /* BIL: the INT pin is low (MAME test_il) */
		}
		if (lo & 1) t = !t;
		if (t) c.pc = (uint16_t)(c.pc + r);
		break; }
	case 0x3: case 0x4: case 0x5: case 0x6: case 0x7: {           /* read-modify-write: dir, A, X, ix1, ix */
		uint16_t ea = 0;
		if (hi == 0x3) ea = fetch(); else if (hi == 0x6) ea = (uint16_t)(fetch() + c.x); else if (hi == 0x7) ea = c.x;
		uint8_t v = hi == 0x4 ? c.a : hi == 0x5 ? c.x : rd(ea);
		switch (lo) {
		case 0x0: c.cc = (uint8_t)((c.cc & ~CF) | (v ? CF : 0)); v = (uint8_t)-v; break;   /* NEG */
		case 0x3: v = (uint8_t)~v; c.cc |= CF; break;                                     /* COM */
		case 0x4: c.cc = (uint8_t)((c.cc & ~CF) | (v & 1)); v >>= 1; break;               /* LSR */
		case 0x6: { const int ci = c.cc & CF; c.cc = (uint8_t)((c.cc & ~CF) | (v & 1)); v = (uint8_t)(v >> 1 | ci << 7); break; }
		case 0x7: c.cc = (uint8_t)((c.cc & ~CF) | (v & 1)); v = (uint8_t)((v >> 1) | (v & 0x80)); break;
		case 0x8: c.cc = (uint8_t)((c.cc & ~CF) | (v >> 7)); v = (uint8_t)(v << 1); break;
		case 0x9: { const int ci = c.cc & CF; c.cc = (uint8_t)((c.cc & ~CF) | (v >> 7)); v = (uint8_t)(v << 1 | ci); break; }
		case 0xA: v--; break;
		case 0xC: v++; break;
		case 0xD: nz(v); return cyc[op];                                                   /* TST */
		case 0xF: v = 0; break;
		default: goto bad;
		}
		nz(v);
		if (hi == 0x4) c.a = v; else if (hi == 0x5) c.x = v; else wr(ea, v);
		break; }
	case 0x8:
		switch (lo) {
		case 0x0: c.cc = pull(); c.a = pull(); c.x = pull(); c.pc = pull_pc(); break;     /* RTI */
		case 0x1: c.pc = pull_pc(); break;                                                 /* RTS */
		case 0x3: irq(0x1FFA); break;                                                      /* SWI */
		case 0xE: case 0xF: break;                                                         /* STOP / WAIT */
		default: goto bad;
		}
		break;
	case 0x9:
		switch (lo) {
		case 0x7: c.x = c.a; break;
		case 0x8: c.cc &= (uint8_t)~CF; break;
		case 0x9: c.cc |= CF; break;
		case 0xA: c.cc &= (uint8_t)~IF; break;
		case 0xB: c.cc |= IF; break;
		case 0xC: c.s = 0x7F; break;
		case 0xD: break;
		case 0xF: c.a = c.x; break;
		default: goto bad;
		}
		break;
	default: {                                                      /* 0xA imm, 0xB dir, 0xC ext, 0xD ix2, 0xE ix1, 0xF ix */
		uint16_t ea;
		switch (hi) {
		case 0xA: ea = c.pc++; break;
		case 0xB: ea = fetch(); break;
		case 0xC: ea = rd16(c.pc); c.pc += 2; break;
		case 0xD: ea = (uint16_t)(rd16(c.pc) + c.x); c.pc += 2; break;
		case 0xE: ea = (uint16_t)(fetch() + c.x); break;
		default: ea = c.x; break;
		}
		if (op == 0xAD) { const int8_t r = (int8_t)rd(ea); psh_pc(); c.pc = (uint16_t)(c.pc + r); break; }   /* BSR */
		if (hi == 0xA && (lo == 0x7 || lo == 0xC || lo == 0xF)) goto bad;
		switch (lo) {
		case 0x0: case 0x1: case 0x2: case 0x3: {                   /* SUB CMP SBC CPX */
			const uint8_t m = rd(ea), d = lo == 3 ? c.x : c.a; const int b = lo == 2 ? (c.cc & CF) : 0;
			const int r = d - m - b;
			c.cc = (uint8_t)((c.cc & ~CF) | (r < 0 ? CF : 0)); nz((uint8_t)r);
			if (lo == 0 || lo == 2) c.a = (uint8_t)r;
			break; }
		case 0x4: c.a &= rd(ea); nz(c.a); break;
		case 0x5: nz((uint8_t)(c.a & rd(ea))); break;
		case 0x6: c.a = rd(ea); nz(c.a); break;
		case 0x7: wr(ea, c.a); nz(c.a); break;
		case 0x8: c.a ^= rd(ea); nz(c.a); break;
		case 0x9: case 0xB: {                                       /* ADC ADD */
			const uint8_t m = rd(ea); const int r = c.a + m + (lo == 9 ? (c.cc & CF) : 0);
			c.cc = (uint8_t)((c.cc & ~(HF | CF)) | (((c.a ^ m ^ r) & 0x10) ? HF : 0) | (r > 0xFF ? CF : 0));
			c.a = (uint8_t)r; nz(c.a); break; }
		case 0xA: c.a |= rd(ea); nz(c.a); break;
		case 0xC: c.pc = ea; break;
		case 0xD: psh_pc(); c.pc = ea; break;
		case 0xE: c.x = rd(ea); nz(c.x); break;
		default: wr(ea, c.x); nz(c.x); break;
		}
		break; }
	}
	return cyc[op];
bad:
	if (c.bad++ < 8) fprintf(stderr, "[C65] illegal opcode %02X at %04X\n", op, at);
	return 2;
}

int s21_io_init(const uint8_t *irom, const uint8_t *xrom, uint8_t *dpram)
{
	memset(&c, 0, sizeof c);
	c.irom = irom; c.xrom = xrom; c.dp = dpram;
	s21_io_default_inputs(&c.in);
	c.hold = 1;
	return 0;
}
void s21_io_default_inputs(s21_inputs *in)
{
	memset(in, 0xFF, sizeof *in);
	in->dsw = wr_set.dsw;                                       /* the set's DIP default (its PCM ROM size) */
	in->an[1] = 0x00; in->an[2] = 0x80; in->an[3] = 0x00;     /* gas up, wheel centred, brake up */
}
void s21_io_set_inputs(const s21_inputs *in) { c.in = *in; }
void s21_io_get_inputs(s21_inputs *in) { *in = c.in; }
void s21_io_reset(int hold) { if (c.hold && !hold) cpu_reset(); c.hold = hold; }
void s21_io_vblank(void) { if (!c.hold) c.irq1 = 1; }
void s21_io_run(int cycles)
{
	const uint64_t end = c.cycles + (uint64_t)cycles;
	if (c.hold) { c.cycles = end; return; }
	while (c.cycles < end) c.cycles += (uint64_t)step() * 4;
}
uint64_t s21_io_cycles(void) { return c.cycles; }

#ifdef C65_SELFTEST                                             /* gcc -DC65_SELFTEST s21_io.c: a few instructions checked */
int main(void)
{
	static uint8_t irom[0x2000], xrom[0x8000], dp[0x800];
	const uint8_t prog[] = { 0xA6, 0x80, 0x4C, 0xAB, 0x80, 0xB7, 0x50, 0x10, 0x51, 0x05, 0x51, 0x02, 0xA6, 0x01, 0xAD, 0x02, 0x20, 0xFE, 0x4C, 0x81 };
	memcpy(xrom, prog, sizeof prog);                 /* LDA #$80 INCA ADD #$80 STA $50 BSET 0,$51 BRSET 2,$51,+2 LDA #1 BSR +2 BRA * INCA RTS */
	irom[0x1FFE] = 0x80; irom[0x1FFF] = 0x00;
	s21_io_init(irom, xrom, dp); s21_io_reset(1); s21_io_reset(0);
	s21_io_run(400);
	printf("A=%02X CC=%02X [50]=%02X [51]=%02X PC=%04X\n", c.a, c.cc, c.ram[0x50], c.ram[0x51], c.pc);
	return !(c.ram[0x50] == 0x01 && c.ram[0x51] == 0x01 && c.a == 0x02 && c.pc == 0x8010);
}
#endif
