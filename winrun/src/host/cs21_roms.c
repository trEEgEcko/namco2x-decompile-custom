/*
 * cs21_roms.c -- the first run: Winning Run's ROMs straight out of MAME's zips (the shared engine/romzip.c, as every game does).
 *
 * The set is two zips: the game's (winrun.zip, winrungp.zip or winrun91.zip: src/board/wr_set.c) and namcoc65.zip (sys2mcpu.bin, the C65
 * I/O MCU's internal ROM). Every chip is taken
 * by name and size, checked against the zip's own CRC and written into the ROM folder (extracted/). The zips are looked for in the
 * current folder, roms/, the program's folder and its roms/. Chips loose in roms/ work too.
 */
#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>
#include "romzip.h"
#include "s21_host.h"
#include "wr_set.h"

static eng_rom_t cs_roms[40];                 /* the set's chips (src/board/wr_set.c), then the shared ones (MAME -listxml <set> / namcoc65) */
static int N_ROMS;
static void list_roms(void)
{
    const wr_set_t *w = &wr_set;
    N_ROMS = 0;
#define ADD(n, sz) do { if (n) cs_roms[N_ROMS++] = (eng_rom_t){ (n), (sz) }; } while (0)
    for (int i = 0; i < 2; i++) { ADD(w->mp[i], 0x20000); ADD(w->sp[i], 0x20000); }
    for (int i = 0; i < 4; i++) { ADD(w->gp[i], 0x20000); ADD(w->d[i], 0x20000); ADD(w->gd[i], 0x40000); ADD(w->pt[i], 0x20000); ADD(w->voi[i], w->voi_size); }
    ADD(w->snd, 0x20000);
    ADD("sys2c65c.bin", 0x8000);                 /* the C65's external ROM (in the game's zip) */
    ADD("nvram", 0x2000);                        /* the default settings, calibration included */
    ADD("sys2mcpu.bin", 0x2000);                 /* namcoc65.zip */
#undef ADD
}

const char *cs21_rom_setup(const char *romdir, int window)
{
    list_roms();
    if (eng_romzip_missing(romdir, cs_roms, N_ROMS) && !strcmp(romdir, "extracted") && !eng_romzip_missing("roms", cs_roms, N_ROMS))
        return "roms";                                   /* chips unzipped loose into roms/ work too */
    if (!eng_romzip_missing(romdir, cs_roms, N_ROMS)) return romdir;
    const char *const zips[] = { wr_set.zip, "namcoc65.zip" };
    char err[512], *base = SDL_GetBasePath();
    const bool ok = eng_romzip_autosetup(romdir, base, zips, 2, cs_roms, N_ROMS, err, sizeof err);
    SDL_free(base);
    if (ok) return romdir;
    fprintf(stderr, WR_TITLE " needs its ROMs: %s\n", err);
    if (window) {
        char msg[1024];
        snprintf(msg, sizeof msg, WR_TITLE " needs its ROMs.\n\nPut %s and namcoc65.zip (the MAME ROM sets) in the "
                 "\"roms\" folder next to this program, then start it again.\n\n(%s)", wr_set.zip, err);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, WR_TITLE, msg, NULL);
    }
    return NULL;
}
