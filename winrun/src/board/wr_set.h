/*
 * wr_set.h -- which Winning Run this build is (CMake WR_SET: winrun, winrungp, winrun91; compiled in as WR_SET_N 0 / 1 / 2) and that
 * set's ROMs, as MAME names them. One source tree builds all three; each set's lifted programs live in gen/<set>/.
 */
#ifndef WR_SET_H
#define WR_SET_H
#include <stdint.h>

typedef struct {
    const char *id, *title, *zip;              /* "winrungp", "Winning Run Suzuka Grand Prix", "winrungp.zip" */
    const char *mp[2], *sp[2], *gp[4];          /* master, slave, GPU program pairs (u, l) */
    const char *d[4], *gd[4];                   /* data, bitmap graphics (gd[2..3] NULL: one pair) */
    const char *pt[4];                          /* point ROM pairs (pt[2..3] NULL: one pair) */
    const char *snd, *voi[4];                   /* 6809 program; C140 voice chips by slot (NULL: empty slot) */
    uint32_t voi_size;                          /* each voice chip: 0x40000 (upper half of its 512 KB slot) or 0x80000 */
    uint8_t dsw;                                /* the DIP switches' default (0x20 set = 2M PCM ROM) */
} wr_set_t;
extern const wr_set_t wr_set;

/* the same names as string constants, for the host's file names and titles: <id>.log, <id>.nv, <id>_controls.cfg, <id>_session.rec */
#if WR_SET_N == 0
#define WR_ID "winrun"
#define WR_TITLE "Winning Run"
#define WR_TAG "WR"
#elif WR_SET_N == 1
#define WR_ID "winrungp"
#define WR_TITLE "Winning Run Suzuka Grand Prix"
#define WR_TAG "WG"
#else
#define WR_ID "winrun91"
#define WR_TITLE "Winning Run '91"
#define WR_TAG "W9"
#endif
#endif
