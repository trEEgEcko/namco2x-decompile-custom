/*
 * cs21_roms.c -- the first run: Driver's Eyes' ROMs straight out of MAME's zips (the shared engine/romzip.c, as every game does).
 *
 * The set is two zips: driveyes.zip (the game, all three boards' chips) and namcoc68.zip (c68.bin, the C68 I/O MCU's internal ROM).
 * Every chip is taken by name and size, checked against the zip's own CRC and written into the ROM folder (extracted/). The zips are
 * looked for in the current folder, roms/, the program's folder and its roms/. Chips loose in roms/ work too.
 */
#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>
#include "romzip.h"
#include "s21_host.h"

static const eng_rom_t cs_roms[] = {          /* MAME -listxml driveyes / namcoc68 */
    { "de2-mp-ub.3j", 0x20000 },  { "de2-mp-lb.1j", 0x20000 },        /* master 68000 (DE2) */
    { "de1-sp-ub.6c", 0x20000 },  { "de1-sp-lb.4c", 0x20000 },        /* slave 68000 */
    { "de1-snd0.8j", 0x20000 },   { "de1-snd0r.8j", 0x20000 },        /* 6809 sound CPU: centre board, side boards */
    { "de1-obj0.5s", 0x40000 },   { "de1-obj1.5x", 0x40000 },   { "de1-obj2.3s", 0x40000 },   { "de1-obj3.3x", 0x40000 },   /* C355 sprites */
    { "de1-obj4.4s", 0x40000 },   { "de1-obj5.4x", 0x40000 },   { "de1-obj6.2s", 0x40000 },   { "de1-obj7.2x", 0x40000 },
    { "de1-data-u.3a", 0x80000 }, { "de1-data-l.1a", 0x80000 },       /* the shared data ROM */
    { "de1-pt0-ub.8j", 0x20000 }, { "de1-pt0-lb.8d", 0x20000 },       /* point ROM */
    { "de1-pt1-u.8l", 0x20000 },  { "de1-pt1-l.8e", 0x20000 },  { "de1-pt2-u.5n", 0x20000 },  { "de1-pt2-l.7n", 0x20000 },
    { "de1-voi0.12b", 0x40000 },  { "de1-voi1.12c", 0x40000 },  { "de1-voi2.12d", 0x40000 },  { "de1-voi3.12e", 0x40000 },  /* C140 samples */
    { "nvram", 0x2000 },                                              /* the default settings, calibration included */
    { "c68.bin", 0x8000 },                                            /* namcoc68.zip */
};
#define N_ROMS ((int)(sizeof cs_roms / sizeof cs_roms[0]))

const char *cs21_rom_setup(const char *romdir, int window)
{
    if (eng_romzip_missing(romdir, cs_roms, N_ROMS) && !strcmp(romdir, "extracted") && !eng_romzip_missing("roms", cs_roms, N_ROMS))
        return "roms";                                   /* chips unzipped loose into roms/ work too */
    if (!eng_romzip_missing(romdir, cs_roms, N_ROMS)) return romdir;
    static const char *const zips[] = { "driveyes.zip", "namcoc68.zip" };
    char err[512], *base = SDL_GetBasePath();
    const bool ok = eng_romzip_autosetup(romdir, base, zips, 2, cs_roms, N_ROMS, err, sizeof err);
    SDL_free(base);
    if (ok) return romdir;
    fprintf(stderr, "Driver's Eyes needs its ROMs: %s\n", err);
    if (window) {
        char msg[1024];
        snprintf(msg, sizeof msg, "Driver's Eyes needs its ROMs.\n\nPut driveyes.zip and namcoc68.zip (the MAME ROM sets) in the "
                 "\"roms\" folder next to this program, then start it again.\n\n(%s)", err);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Driver's Eyes", msg, NULL);
    }
    return NULL;
}
