/* wr_set.c -- see wr_set.h: the three sets' ROMs (MAME winrun / winrungp / winrun91). */
#include <stddef.h>
#include "wr_set.h"

#if WR_SET_N == 0
const wr_set_t wr_set = {
    "winrun", "Winning Run", "winrun.zip",
    { "wr2-mpub.3k", "wr2-mplb.1k" }, { "wr1-spu.6b", "wr1-spl.4b" }, { "wr1-gp0u.1k", "wr1-gp0l.3k", "wr1-gp1u.1l", "wr1-gp1l.3l" },
    { "wr1-d0u.3a", "wr1-d0l.1a", "wr1-d1u.3b", "wr1-d1l.1b" }, { "wr1-gd0u-2.1p", "wr1-gd0l-2.3p", NULL, NULL },
    { "wr1-pt0u.8j", "wr1-pt0l.8d", NULL, NULL },
    "wr1-snd0.7c", { "wr-voi-0.11b", "wr-voi-1.11c", "wr-voi-2.11d", "wr-voi-3.11e" }, 0x40000,
    0xFF };
#elif WR_SET_N == 1
const wr_set_t wr_set = {
    "winrungp", "Winning Run Suzuka Grand Prix", "winrungp.zip",
    { "sg1-mp-ub.3k", "sg1-mp-lb.1k" }, { "sg1-sp-u.6b", "sg1-sp-l.4b" }, { "sg1-gp0-u.1j", "sg1-gp0-l.3j", "sg1-gp1-u.1l", "sg1-gp1-l.3l" },
    { "sg1-data0-u.3a", "sg1-data0-l.1a", "sg1-data1-u.3b", "sg1-data1-l.1b" }, { "sg1-gd0-u.1p", "sg1-gd0-l.3p", "sg1-gd1-u.1s", "sg1-gd1-l.3s" },
    { "sg1-pt0-u.8j", "sg1-pt0-l.8d", "sg1-pt1-u.8l", "sg1-pt1-l.8e" },
    "sg1-snd0.7c", { NULL, "sg-voi-1.11c", NULL, "sg-voi-3.11e" }, 0x80000,
    0xDF };
#else
const wr_set_t wr_set = {
    "winrun91", "Winning Run '91", "winrun91.zip",
    { "r911-mpu.3k", "r911-mpl.1k" }, { "r911-spu.6b", "r911-spl.4b" }, { "r911-gp0u.1j", "r911-gp0l.3j", "r911-gp1u.1l", "r911-gp1l.3l" },
    { "r911-d0u.3a", "r911-d0l.1a", "r911-d1u.3b", "r911-d1l.1b" }, { "r911-gd0u.1p", "r911-gd0l.3p", "r911-gd1u.1s", "r911-gd1l.3s" },
    { "r911-pt0u.8j", "r911-pt0l.8d", "r911-pt1u.8l", "r911-pt1l.8e" },
    "r911-snd0.7c", { NULL, "r911-avo1.11c", NULL, "r911-avo3.11e" }, 0x80000,
    0xDF };
#endif
