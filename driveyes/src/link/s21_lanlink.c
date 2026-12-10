/*
 * s21_lanlink.c -- Driver's Eyes' three boards linked over the CABINET LAN, the same system as the other linked games (engine/link_host.c: link.cfg,
 * the Network page, the cabinets gathering at start-up, the link lights, the safety net, the test windows on one PC).
 *
 * The game's own side stays the author's (src/link/s21_link.c): the C139 model and the LOCKSTEP exchange, in which the packets a
 * cabinet sends in frame f are delivered to the other in frame f + 1, so both machines stay deterministic. This file is only the
 * transport for that exchange, over engine/link_net.c instead of the author's UDP socket (which is not in the Windows build):
 *   one link frame = 0x5321, count, count x { frame (low, high word), length in bytes, the bytes two to a word }
 * carrying this cabinet's last 4 frames each time, so a lost datagram is covered by the next one; while a cabinet waits for the
 * other, the newest is sent again every 20 ms (both waiting on each other unblock). Driver's Eyes: up to three boards (centre, left,
 * right) on one PC or several, in a ring (ring_from); each board's screen is its own --screen setting.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
#include "s21_link.h"
#include "s21_board.h"
#include "link_host.h"
#include "link_net.h"

#define MAGIC 0x5322u                                     /* Driver's Eyes: the sender's cabinet number follows */
#define KEEP  4
typedef struct { uint32_t f; uint16_t n; uint8_t d[S21_LINK_PAYLOAD_MAX]; int ok; } slot_t;
static slot_t tx[KEEP];
static int ntx;
static uint32_t last_send, n_resend, n_too_big;

static void flush(void)
{
    uint16_t w[LNK_MAX_WORDS];
    int k = 3; w[0] = (uint16_t)MAGIC; w[1] = 0; w[2] = (uint16_t)link_host_id();
    for (int i = 0; i < KEEP && i < ntx; i++) {
        const slot_t *s = &tx[(ntx - 1 - i) & (KEEP - 1)];
        if (!s->ok) break;
        const int need = 3 + (s->n + 1) / 2;
        if (k + need > LNK_MAX_WORDS) { if (!w[1]) n_too_big++; break; }   /* the newest always goes, unless it alone is too long */
        w[k++] = (uint16_t)s->f; w[k++] = (uint16_t)(s->f >> 16); w[k++] = s->n;
        for (int j = 0; j < s->n; j += 2) w[k++] = (uint16_t)(s->d[j] << 8 | (j + 1 < s->n ? s->d[j + 1] : 0));
        w[1]++;
    }
    if (w[1]) lnk_send(w, k);
    last_send = SDL_GetTicks();
}
static void t_send(void *c, uint32_t f, const uint8_t *p, size_t n)
{
    (void)c;
    slot_t *s = &tx[ntx & (KEEP - 1)];
    s->f = f; s->n = (uint16_t)(n > S21_LINK_PAYLOAD_MAX ? S21_LINK_PAYLOAD_MAX : n); memcpy(s->d, p, s->n); s->ok = 1;
    ntx++;
    flush();
}
/* THE WIRING: which boards a board hears. Cabinet 1 is the centre board, 2 and 3 the sides. Default: the centre's output reaches both
 * sides and the centre hears both (what each frame brings is merged, t_recv). DE_WIRING=ring (tests): 1 -> 2 -> 3 -> 1. */
#define NSRC 3
static slot_t rxs[NSRC][64];
static uint32_t hears(void)
{
    const uint32_t m = lnk_members() & ((1u << NSRC) - 1); const int me = link_host_id();
    static int ring = -1; if (ring < 0) { const char *e = getenv("DE_WIRING"); ring = e && !strcmp(e, "ring"); }
    if (ring) {
        for (int i = me - 1; i >= 0; i--) if (m & (1u << i)) return 1u << i;
        for (int i = NSRC - 1; i > me; i--) if (m & (1u << i)) return 1u << i;
        return 0;
    }
    return (me == 0 ? m & ~1u : m & 1u);
}
static void drain(void)
{
    static uint16_t w[LNK_MAX_WORDS];
    int n;
    while ((n = lnk_recv(w, LNK_MAX_WORDS)) > 0) {
        if (n < 3 || w[0] != MAGIC || w[2] >= NSRC || (int)w[2] == link_host_id()) continue;
        if (lnk_next_hop() >= 0 && lnk_next_hop() != (int)w[2]) lnk_send(w, n);   /* engine/link_net.c sends to the next member only:
                                                                                   * passed on round the ring until back before its sender */
        if (!(hears() & (1u << w[2]))) continue;
        slot_t *const rx = rxs[w[2]];
        int k = 3;
        for (int i = 0; i < w[1]; i++) {
            if (k + 3 > n) break;
            const uint32_t f = w[k] | (uint32_t)w[k + 1] << 16; const uint16_t len = w[k + 2]; k += 3;
            const int nw = (len + 1) / 2;
            if (len > S21_LINK_PAYLOAD_MAX || k + nw > n) break;
            slot_t *s = &rx[f & 63];
            if (!s->ok || s->f != f) {
                s->f = f; s->n = len; s->ok = 1;
                for (int j = 0; j < len; j++) s->d[j] = (uint8_t)(j & 1 ? w[k + j / 2] : w[k + j / 2] >> 8);
            }
            k += nw;
        }
    }
}
static int t_recv(void *c, uint32_t f, uint8_t *p, size_t cap)
{
    (void)c;
    drain();
    const uint32_t h = hears();
    for (int i = 0; i < NSRC; i++) if ((h & (1u << i)) && (!rxs[i][f & 63].ok || rxs[i][f & 63].f != f)) return -1;   /* wait for all */
    size_t k = 1; p[0] = 0;                              /* merged: the packet count, then every board's packets (s21_link_pack's format) */
    for (int i = 0; i < NSRC; i++) {
        if (!(h & (1u << i))) continue;
        const slot_t *s = &rxs[i][f & 63];
        if (s->n < 1 || k + s->n - 1 > cap) continue;
        p[0] = (uint8_t)(p[0] + s->d[0]);
        memcpy(p + k, s->d + 1, s->n - 1); k += s->n - 1;
    }
    return (int)k;
}
static void t_poll(void *c, int ms)
{
    (void)c;
    drain();
    if (ms > 0) {
        SDL_Delay(ms > 2 ? 2 : 1);
        if (ntx && SDL_GetTicks() - last_send > 20) { flush(); n_resend++; }
    }
}

/* ---- the link host's view of the game ---- */
static void no_irq(void) {}                               /* (the C139 here is the author's model, driven by s21_c139_slice) */
static void report(char *b, int n)
{
    snprintf(b, (size_t)n, "game: %s, resent %u%s", s21_link_state() == S21_LINK_ON ? "lockstep" : "unplugged",
             n_resend, n_too_big ? ", a frame too long to send" : "");
}
static bool good(void) { return s21_link_state() == S21_LINK_ON; }   /* the lockstep frames flow (the C139's own RAM says nothing useful: a
                                                                     * ring-size word there reads 0 for minutes in the attract) */
static int  game_id(void) { return link_host_id(); }               /* Driver's Eyes: the board's screen comes from --screen, not the link */
static void (*restart_hook)(void);
static void before_restart(void) { if (restart_hook) restart_hook(); }

bool s21_lanlink_open(bool first_run, void (*save_and_close)(void))
{
    static link_host_game lg;
    lg = (link_host_game){ "DE", no_irq, no_irq, report, good, game_id, NULL, before_restart, 0 };
    lg.max_cabinets = 3;                                  /* Driver's Eyes: the centre, left and right boards */
    restart_hook = save_and_close;
    if (!link_host_open(&lg)) return false;
    if (!link_host_on()) return true;
    (void)first_run;
    static const s21_link_transport t = { NULL, t_send, t_recv, t_poll, NULL };
    if (!s21_link_attach(&t, 1)) { fprintf(stderr, "[LINK] Driver's Eyes: another link is already attached (CS_LINK)\n"); return false; }
    fprintf(stderr, "[LINK] Driver's Eyes: lockstep over the cabinet LAN, cabinet %d%s\n", link_host_id() + 1,
            " (Driver's Eyes: the boards' ring)");
    return true;
}

/* after the start-up wait: a cabinet that is alone in its session (the other one is off, or was already playing -- it is not let in)
 * plays on its own, as a cabinet with its link cable unplugged; a lockstep link would wait for frames that never come */
void s21_lanlink_started(void)
{
    if (s21_link_state() != S21_LINK_ON) return;                 /* not ours (no --link / link.cfg), or already unplugged */
    if (!link_host_on()) { fprintf(stderr, "[LINK] Driver's Eyes: the link was skipped: playing alone\n"); s21_link_detach(); return; }
    const uint32_t others = lnk_members() & ~(1u << link_host_id());
    if (lnk_state() != LNK_LINKED || !others) {
        fprintf(stderr, "[LINK] Driver's Eyes: no other cabinet in this session: playing alone (the link as an unplugged cable)\n");
        s21_link_detach();
    }
}
