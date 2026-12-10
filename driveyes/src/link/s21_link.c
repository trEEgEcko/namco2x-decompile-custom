/*
 * s21_link.c -- see s21_link.h. The link between Driver's Eyes' three boards: each board's C139 is the SHARED engine model
 * (engine/c139.c) with the System 21 settings (C139_MASKED_IRQ | C139_PTR_LAST | C139_HOST_WORDS); this file is the board glue, the
 * per-frame payload and the lockstep exchange (its transport: src/link/s21_lanlink.c).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "s21_link.h"
#include "s21_board.h"
#include "c139.h"


static struct {
    s21_link_state_t state;
    c139_frame out[S21_LINK_PKT_MAX]; int nout;          /* transmitted since the payload was last packed */
    int        delay, log;
    s21_link_transport t; int have_t;
    uint32_t   n_wait_ms, n_pkt_drop, n_rx_frames;
} L = { .delay = 1 };

static bool sci_irq(void) { s21_board_sci_irq(1); return true; }   /* the slave's C148 (SCI level 4 -> its handler 0x37D8) */

static void chip_on(void)
{
    c139_init((uint8_t *)g_s21.c139ram, sci_irq);
    c139_set_mode(C139_MASKED_IRQ | C139_PTR_LAST | C139_HOST_WORDS);
}

/* ================= the board's side ================= */
static uint16_t shadow[8];                               /* what was written, for byte-lane writes */

uint16_t s21_c139_reg_r(uint32_t a)
{
    if (a < 0xB80000 || a >= 0xB80010) return 0;
    const unsigned r = (a >> 1) & 7;
    if (L.state == S21_LINK_OFF) return r == 0 ? 4 : 0; /* unlinked: the stand-in the board always had (MAME's status_r) */
    return c139_reg_read(r);
}

void s21_c139_reg_w(uint32_t a, uint16_t d, uint16_t m)
{
    if (a < 0xB80000 || a >= 0xB80010 || L.state == S21_LINK_OFF) return;
    const unsigned r = (a >> 1) & 7;
    shadow[r] = (uint16_t)((shadow[r] & ~m) | (d & m));
    if (L.log > 2) fprintf(stderr, "[LINK3] f%u w reg%u %04X\n", g_s21.frame, r, shadow[r]);
    c139_reg_write(r, shadow[r]);
}

void s21_c139_slice(int slice)
{
    (void)slice;
    if (L.state == S21_LINK_OFF) return;
    c139_tick();
    c139_frame f;
    while (c139_tx_take(&f)) {
        if (L.log > 1) fprintf(stderr, "[LINK2] f%u TX %u words: %03X %03X %03X .. %03X\n", g_s21.frame, f.n, f.w[0], f.w[1], f.w[2], f.w[f.n - 1]);
        if (L.state == S21_LINK_LOOP) c139_rx_put(&f);   /* a cable from our TX to our RX */
        else if (L.state == S21_LINK_ON) {
            if (L.nout < S21_LINK_PKT_MAX) L.out[L.nout++] = f; else L.n_pkt_drop++;
        }                                                /* GONE / not in a session: an unplugged cable */
    }
}

int s21_link_ring_size(void) { return g_s21.c139ram[0x10] & 0xFF; }
s21_link_state_t s21_link_state(void) { return L.state; }

/* ================= the payload ================= */
size_t s21_link_pack_n(uint8_t *o, size_t cap, int max_pkts)
{
    size_t k = 0;
    if (cap < 1) return 0;
    o[k++] = 0;
    int i = 0;
    for (; i < L.nout && o[0] < max_pkts; i++) {
        const c139_frame *p = &L.out[i];
        const unsigned n = p->n > 255 ? 255 : p->n;
        const size_t need = 1 + n + (n + 7u) / 8;
        if (k + need > cap) break;
        o[k++] = (uint8_t)n;
        for (unsigned j = 0; j < n; j++) o[k++] = (uint8_t)p->w[j];
        for (unsigned j = 0; j < n; j += 8) {
            uint8_t b = 0;
            for (unsigned q = 0; q < 8 && j + q < n; q++) if (p->w[j + q] & 0x100) b |= (uint8_t)(1 << q);
            o[k++] = b;
        }
        o[0]++;
    }
    L.n_pkt_drop += (uint32_t)(L.nout - i);
    L.nout = 0;
    return k;
}
size_t s21_link_pack(uint8_t *o, size_t cap) { return s21_link_pack_n(o, cap, S21_LINK_PKT_MAX); }

bool s21_link_unpack(const uint8_t *in, size_t n)
{
    if (n < 1) return false;
    size_t k = 1;
    L.n_rx_frames++;
    for (int i = 0; i < in[0]; i++) {
        if (k >= n) return false;
        c139_frame p; p.n = in[k++];
        const size_t need = p.n + (p.n + 7u) / 8;
        if (k + need > n) return false;
        for (unsigned j = 0; j < p.n; j++) p.w[j] = in[k + j];
        for (unsigned j = 0; j < p.n; j++) if (in[k + p.n + j / 8] >> (j % 8) & 1) p.w[j] |= 0x100;
        k += need;
        if (L.log > 1) fprintf(stderr, "[LINK2] f%u RX %u words: %03X %03X %03X .. %03X\n", g_s21.frame, p.n, p.w[0], p.w[1], p.w[2], p.w[p.n - 1]);
        c139_rx_put(&p);
    }
    return true;                                         /* a fixed-size (online) payload is zero-padded past its packets */
}

/* ================= lockstep (CS_LINK: two cabinets, no server) ================= */
static double now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6; }

static void go_gone(const char *why, uint32_t f)
{
    fprintf(stderr, "[LINK] f%u: the other cabinet is gone (%s) -- the link is now an unplugged cable\n", f, why);
    L.state = S21_LINK_GONE;
}

void s21_link_frame_begin(uint32_t f)
{
    if (L.state == S21_LINK_OFF) return;
    if (L.state != S21_LINK_ON || (int)f < L.delay) return;
    static uint8_t buf[S21_LINK_PAYLOAD_MAX];
    static int first = 1;
    const uint32_t want = f - (uint32_t)L.delay;
    const double t0 = now_ms();
    const char *e;
    const double limit = first ? ((e = getenv("CS_LINK_WAIT")) ? atof(e) * 1000 : 120000.0)
                               : ((e = getenv("CS_LINK_TIMEOUT")) ? atof(e) * 1000 : 5000.0);
    for (;;) {
        int n = L.t.recv(L.t.ctx, want, buf, sizeof buf);
        if (n >= 0) {
            first = 0;
            if (!s21_link_unpack(buf, (size_t)n)) fprintf(stderr, "[LINK] f%u: bad payload for frame %u (%d bytes)\n", f, want, n);
            break;
        }
        if (n == -2) { go_gone("closed", f); return; }
        if (now_ms() - t0 > limit) { go_gone("timeout", f); return; }
        if (L.t.poll) L.t.poll(L.t.ctx, 5);
    }
    L.n_wait_ms += (uint32_t)(now_ms() - t0);
}

void s21_link_frame_end(uint32_t f)
{
    if (L.state == S21_LINK_OFF) return;
    if (L.state == S21_LINK_ON) {
        static uint8_t buf[S21_LINK_PAYLOAD_MAX];
        size_t n = s21_link_pack(buf, sizeof buf);
        L.t.send(L.t.ctx, f, buf, n);
        if (L.t.poll) L.t.poll(L.t.ctx, 0);
    } else L.nout = 0;
    if (L.log) {                                         /* transitions of what the game derives from the link */
        static uint32_t last = 0xFFFFFFFF;
        const uint32_t now = (uint32_t)s21_link_ring_size() << 16 | (uint32_t)(g_s21.c139ram[0x11] & 0xFF) << 8 | (g_s21.c139ram[0x12] & 0xFF);
        if (now != last) fprintf(stderr, "[LINK] f%u ring %u heard %02X%02X\n", f, now >> 16, now >> 8 & 0xFF, now & 0xFF);
        last = now;
        if ((f + 1) % 600 == 0) {
            c139_stats s = c139_get_stats();
            fprintf(stderr, "[LINK] f%u %s: tx %u rx %u irq %u rx-drop %u pkt-drop %u payloads in %u wait %u ms | ring %d 900208 %u\n", f + 1,
                    L.state == S21_LINK_ON ? "lockstep" : L.state == S21_LINK_LOOP ? "loop" : "unplugged",
                    s.tx, s.rx, s.irq, s.rx_drop, L.n_pkt_drop, L.n_rx_frames, L.n_wait_ms, s21_link_ring_size(), g_s21.shared[0x104]);
        }
    }
    { static FILE *df; static int init;                  /* CS_LINKDUMP=file: shared 0x904000..0x9041FF after every frame (tests) */
      if (!init) { init = 1; const char *e = getenv("CS_LINKDUMP"); if (e) df = fopen(e, "wb"); }
      if (df) fwrite(&g_s21.shared[0x2000], 2, 0x100, df); }
}

bool s21_link_attach(const s21_link_transport *t, int delay)
{
    if (L.have_t) return false;
    L.t = *t; L.have_t = 1;
    L.delay = delay < 1 ? 1 : delay;
    L.state = S21_LINK_ON;
    chip_on();
    return true;
}

void s21_link_detach(void)
{
    if (L.have_t && L.t.close) L.t.close(L.t.ctx);
    L.have_t = 0;
    if (L.state == S21_LINK_ON) L.state = S21_LINK_GONE;
}


/* tests: CS_LINKLOG=1|2 logs the exchange, CS_LINK_DELAY=D, CS_LINK=loop a cable from this board's TX to its own RX */
bool s21_link_init_env(void)
{
    const char *e;
    L.log = (e = getenv("CS_LINKLOG")) ? atoi(e) : 0;
    L.delay = (e = getenv("CS_LINK_DELAY")) ? atoi(e) : 1;
    if (L.delay < 1) L.delay = 1;
    e = getenv("CS_LINK");
    if (!e || strcmp(e, "loop")) return false;
    chip_on(); L.state = S21_LINK_LOOP; fprintf(stderr, "[LINK] loopback cable (our TX to our RX)\n");
    return true;
}
