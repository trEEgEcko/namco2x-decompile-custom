/*
 * launcher.c -- THE GAME LAUNCHER (namco2x-experimental): every game of this repository on one screen, in the console-style look of
 * the games' own menu (engine/eng_console.h), from the mouse, the keyboard or a pad.
 *
 *   the categories down the left   All games, by board (System 21, 22, Super 22, Gorgon, 23), by genre, Settings
 *   the games as cards             their title logos (launcher/logos/<id>.png beside the program; none: the title), a tag when the
 *                                  program is not built yet or its ROMs are not found
 *   the details on the right       year, board, genre, cabinet, what the game needs and what was found; Play
 *   Settings                       the ROM folder (where your MAME zips are), the update check, the project page
 *
 * FINDING A GAME: beside the launcher (the Windows package: RaveRacer.exe ...), or in the source tree it was built in (<game>/build/,
 * the launcher in launcher/build/ or at the top). PLAYING: the zips it needs are taken from the ROM folder into the game's own roms/
 * (a hard link where the drive allows, else a copy; never moved), then the game starts in its folder and the launcher hides until it
 * closes. Driver's Eyes asks how: one screen, three monitors, or one monitor split in three (driveyes/README.md).
 * UPDATES: at start (Settings can turn it off) the newest RELEASE of the public repository (update_repo in launcher.cfg: the ready-built
 * packages, not the commits) is compared with this launcher's version (LAUNCHER_VERSION, CMakeLists.txt: the release it belongs to, its
 * tag's number -- v0.98.0 ...); a newer one shows a line at the top with a button to the release's download page.
 * Settings: launcher.cfg beside the program.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <math.h>
#include <SDL2/SDL.h>
#include "platform.h"
#include <SDL2/SDL_opengl.h>
#ifndef GL_GENERATE_MIPMAP
#define GL_GENERATE_MIPMAP 0x8191
#endif
#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_IMPLEMENTATION
#define NK_SDL_GL2_IMPLEMENTATION
#include "../../third_party/nuklear.h"
#include "../../third_party/nuklear_sdl_gl2.h"
#include "../../engine/eng_console.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "../../third_party/stb_image.h"
#include "games.h"
#ifdef _WIN32
#define strtok_r strtok_s
#endif

#ifndef LAUNCHER_BUILD_DATE
#define LAUNCHER_BUILD_DATE ""                       /* the commit this launcher was built from (CMake: git log -1 --format=%cI) */
#endif
#ifndef LAUNCHER_VERSION
#define LAUNCHER_VERSION ""
#endif
#ifndef LAUNCHER_BUILD_COMMIT
#define LAUNCHER_BUILD_COMMIT ""
#endif
#define DEFAULT_REPO "PantaRei1983/namco2x-decompile-custom"
#define LAUNCHER_TITLE "namco 2x decomp games launcher"     /* (the header shows it as a picture: logos/launcher-title.png) */
#define NAMCO_RED nk_rgb(232, 28, 36)

static SDL_Window *win;
static struct nk_context *ctx;
static char base[1024];                               /* the launcher's own folder, with the separator */
static char cfg_path[1100];

/* ================= SETTINGS (launcher.cfg) ================= */
static struct { char rom_dir[1024], games_dir[1024], repo[160], last[32]; int update_check, fullscreen; } C = { "", "", DEFAULT_REPO, "", 1, 0 };
static char prog[NGAMES][1024];                       /* a game's program chosen by hand ("program.<id>" in launcher.cfg; "" = look for it) */
static void cfg_load(void)
{
    FILE *f = pf_fopen(cfg_path, "r"); if (!f) return;
    char line[1300];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *eq = strchr(line, '='); if (!eq || line[0] == '#') continue;
        char *k = line, *v = eq + 1; *eq = 0;
        while (*k == ' ') k++; for (char *e = eq - 1; e >= k && *e == ' '; e--) *e = 0;
        while (*v == ' ') v++;
        if (!strcmp(k, "rom_dir")) snprintf(C.rom_dir, sizeof C.rom_dir, "%s", v);
        else if (!strcmp(k, "games_dir")) snprintf(C.games_dir, sizeof C.games_dir, "%s", v);
        else if (!strncmp(k, "program.", 8)) { for (int i = 0; i < NGAMES; i++) if (!strcmp(games[i].id, k + 8)) snprintf(prog[i], sizeof prog[i], "%s", v); }
        else if (!strcmp(k, "update_repo") && *v) snprintf(C.repo, sizeof C.repo, "%s", v);
        else if (!strcmp(k, "last")) snprintf(C.last, sizeof C.last, "%s", v);
        else if (!strcmp(k, "update_check")) C.update_check = atoi(v) != 0;
        else if (!strcmp(k, "fullscreen")) C.fullscreen = atoi(v) != 0;
    }
    fclose(f);
}
static void cfg_save(void)
{
    FILE *f = pf_fopen(cfg_path, "w"); if (!f) return;
    fprintf(f, "# The game launcher's settings (written by the launcher)\n# rom_dir: the folder with your MAME zips. games_dir: another folder with the games (the source folder, or a package).\n"
               "# update_repo: the GitHub repository whose releases it looks for. program.<game> = a game's program chosen by hand.\n");
    fprintf(f, "rom_dir = %s\ngames_dir = %s\nupdate_check = %d\nupdate_repo = %s\nlast = %s\nfullscreen = %d\n", C.rom_dir, C.games_dir, C.update_check, C.repo, C.last, C.fullscreen);
    for (int i = 0; i < NGAMES; i++) if (prog[i][0]) fprintf(f, "program.%s = %s\n", games[i].id, prog[i]);
    fclose(f);
}

/* ================= THE GAMES ON THIS PC ================= */
typedef struct {
    char exe[1100], dir[1100];        /* the program found, its folder ("" = not built) */
    bool by_hand;                     /* the program was chosen by hand (prog[]) */
    bool roms_ok;                     /* every zip in the ROM folder or already in its roms/, or extracted/ already filled */
    bool zips_ok;                     /* every zip found (the game unpacks them into extracted/ beside it) */
    char ex[1200];                    /* an extracted/ already filled (the source tree: the game folder's, beside its build/); "" = none */
    char missing[200];                /* the zips not found */
    int pk;                           /* Linux packages: 0 = a program as built, 1 = namco-2x-launch KEY (.deb), 2 = the game's AppImage */
    GLuint tex; int tw, th;           /* the logo (0 = none) */
} gstate_t;
static gstate_t S[NGAMES];
static GLuint title_tex; static int title_w, title_h;   /* the header's title picture (logos/launcher-title.png) */
static char logo_dir[1200];                             /* where the pictures were found ("" = nowhere) */

static void path_join(char *out, size_t n, const char *a, const char *b) { const size_t l = strlen(a); snprintf(out, n, "%s%s%s", a, l && (a[l - 1] == '/' || a[l - 1] == '\\') ? "" : (char[]){ PF_SEP, 0 }, b); }
static bool found_at(gstate_t *s, const char *p, const char *dir)
{
    if (pf_size(p) <= 0) return false;
    snprintf(s->exe, sizeof s->exe, "%s", p); snprintf(s->dir, sizeof s->dir, "%s", dir); return true;
}
/* ================= THE LINUX PACKAGES (.deb and AppImage) =================
 * In the packages the games are not programs beside the launcher: the .deb installs them in /usr/lib/namco-2x-systems/ with the script
 * namco-2x-launch, which finds the ROM zips, unpacks them into the game's own folder (~/.local/share/namco-2x-systems/<game>/) and
 * starts the game; the AppImages are one file per game (PanicPark-x86_64.AppImage ...) that run the same script inside. So, packaged
 * (games.list beside the launcher, or NAMCO2X_LIB, set by the launcher's own AppImage), a game is started through that script -- with
 * the launcher's ROM folder handed over as NAMCO2X_ROMS -- or as its AppImage, looked for beside the launcher's AppImage, in the games
 * folder of Settings, in ~/Applications and in ~/Downloads. Its settings and log go to ~/.local/share/namco-2x-systems/ (or the
 * portable folder namco-2x-systems-data beside the AppImage), the program's folder being read-only. */
static char pk_lib[1100];                             /* the folder with games.list ("" = not packaged: the source tree, Windows) */
static char pk_root[1100];                            /* the games' data folders: ~/.local/share/namco-2x-systems (or the portable one) */
static struct { char key[40], bin[64], app[64], data[64]; bool have; } PK[NGAMES];
static bool packaged(void) { return pk_lib[0] != 0; }
static void pk_init(void)
{
#ifndef _WIN32
    const char *c[2] = { getenv("NAMCO2X_LIB"), base };
    for (int k = 0; k < 2 && !pk_lib[0]; k++) {
        if (!c[k] || !c[k][0]) continue;
        char gl[1200]; path_join(gl, sizeof gl, c[k], "games.list");
        if (pf_size(gl) > 0) snprintf(pk_lib, sizeof pk_lib, "%s", c[k]);
    }
    if (!pk_lib[0]) return;
    const char *ai = getenv("APPIMAGE");                                     /* portable mode: a folder beside the launcher's AppImage */
    if (ai && *ai) { char d[1100]; snprintf(d, sizeof d, "%s", ai); char *e = strrchr(d, '/'); if (e) *e = 0;
                     char p[1200]; path_join(p, sizeof p, d, "namco-2x-systems-data"); if (pf_isdir(p)) snprintf(pk_root, sizeof pk_root, "%s", p); }
    if (!pk_root[0]) {
        const char *x = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
        if (x && *x) snprintf(pk_root, sizeof pk_root, "%s/namco-2x-systems", x);
        else snprintf(pk_root, sizeof pk_root, "%s/.local/share/namco-2x-systems", h ? h : ".");
    }
    { char t[1100]; snprintf(t, sizeof t, "%s", pk_root); for (char *q = t + 1; *q; q++) if (*q == '/') { *q = 0; pf_mkdir(t); *q = '/'; } pf_mkdir(t); }
    /* games.list: keys|folder|target|bin|app|icon|data|title|zips|extra|style|desc -- matched to the launcher's games by their first zip */
    char gl[1200]; path_join(gl, sizeof gl, pk_lib, "games.list");
    FILE *f = pf_fopen(gl, "r"); if (!f) return;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *fld[12]; int nf = 0; char *q = line;
        while (nf < 12) { fld[nf++] = q; char *bar = strchr(q, '|'); if (!bar) break; *bar = 0; q = bar + 1; }
        if (nf < 9) continue;
        char z[200]; snprintf(z, sizeof z, "%s", fld[8]); char *sp = strchr(z, ' '); if (sp) *sp = 0;
        for (int i = 0; i < NGAMES; i++) {
            char gz[200]; snprintf(gz, sizeof gz, "%s", games[i].zips); char *s2 = strchr(gz, ' '); if (s2) *s2 = 0;
            if (strcmp(z, gz)) continue;
            char *cm = strchr(fld[0], ','); if (cm) *cm = 0;
            snprintf(PK[i].key, sizeof PK[i].key, "%s", fld[0]); snprintf(PK[i].bin, sizeof PK[i].bin, "%s", fld[3]);
            snprintf(PK[i].app, sizeof PK[i].app, "%s", fld[4]); snprintf(PK[i].data, sizeof PK[i].data, "%s", fld[6]); PK[i].have = true;
        }
    }
    fclose(f);
#endif
}
/* the game's AppImage, or (the .deb) the script with the game installed beside it; s->dir = the game's data folder */
static bool pk_find(int i)
{
    gstate_t *s = &S[i];
    if (!PK[i].have) return false;
    char p[1300];
    path_join(s->dir, sizeof s->dir, pk_root, PK[i].data);
    path_join(p, sizeof p, pk_lib, PK[i].bin);
    char sc[1200]; path_join(sc, sizeof sc, pk_lib, "namco-2x-launch");
    if (pf_size(p) > 0 && pf_size(sc) > 0) { snprintf(s->exe, sizeof s->exe, "%s", sc); s->pk = 1; return true; }
    char d[5][1100]; int nd = 0; const char *ai = getenv("APPIMAGE"), *h = getenv("HOME");
    if (ai && *ai) { snprintf(d[nd], 1100, "%s", ai); char *e = strrchr(d[nd], '/'); if (e) { *e = 0; nd++; } }
    if (C.games_dir[0]) snprintf(d[nd++], 1100, "%s", C.games_dir);
    if (h) { snprintf(d[nd++], 1100, "%s/Applications", h); snprintf(d[nd++], 1100, "%s/Downloads", h); }
    for (int k = 0; k < nd; k++) {
        const char *suf[2] = { "-x86_64.AppImage", ".AppImage" };
        for (int j = 0; j < 2; j++) {
            char n[128]; snprintf(n, sizeof n, "%s%s", PK[i].app, suf[j]); path_join(p, sizeof p, d[k], n);
            if (pf_size(p) > 0) { snprintf(s->exe, sizeof s->exe, "%s", p); s->pk = 2; return true; }
        }
    }
    return false;
}

static int roots(char r[6][1100])                       /* where the games are looked for: beside the launcher and up to two
                                                         * folders above, then the games folder of Settings and the one above it */
{
    int n = 0;
    snprintf(r[n++], 1100, "%s", base);
    path_join(r[n++], 1100, base, ".."); path_join(r[n++], 1100, base, ".." "/" "..");
    if (C.games_dir[0]) { snprintf(r[n++], 1100, "%s", C.games_dir); path_join(r[n++], 1100, C.games_dir, ".."); }
    return n;
}
static void find_program(int i)
{
    const game_t *g = &games[i]; gstate_t *s = &S[i];
    s->exe[0] = s->dir[0] = 0; s->by_hand = false; s->pk = 0;
    if (prog[i][0] && pf_size(prog[i]) > 0 && packaged() && strstr(prog[i], ".AppImage") && PK[i].have) {   /* an AppImage chosen by hand */
        snprintf(s->exe, sizeof s->exe, "%s", prog[i]); path_join(s->dir, sizeof s->dir, pk_root, PK[i].data); s->pk = 2; s->by_hand = true; return;
    }
    if (!(prog[i][0] && pf_size(prog[i]) > 0) && packaged()) { pk_find(i); return; }
    if (prog[i][0] && pf_size(prog[i]) > 0) {                                /* chosen by hand */
        char d[1100]; snprintf(d, sizeof d, "%s", prog[i]);
        char *e = strrchr(d, '/'), *e2 = strrchr(d, '\\'); if (e2 > e) e = e2; if (e) e[1] = 0; else snprintf(d, sizeof d, ".");
        found_at(s, prog[i], d); s->by_hand = true;
    }
    char R[6][1100]; const int nr = roots(R);
    /* The names a game's program may have: its Windows name (PantaRei1983's builds and the package: WinningRun.exe, VictoryLap.exe ...),
     * its build target (wrn, vl ...), an older package name (AceDriverVictoryLap), and for the System 21 games built before they had
     * their own names, cs21. Each is looked for beside the launcher (the package) and in the game's build folder (the source tree) */
    const char *names[4]; int nn = 0;
    if (g->pkg) names[nn++] = g->pkg;
    names[nn++] = g->target;
    if (!strcmp(g->id, "victlap")) names[nn++] = "AceDriverVictoryLap";
    if (g->sys == SYS21 && strcmp(g->folder, "cybsled")) names[nn++] = "cs21";
    for (int r = 0; r < nr && !s->exe[0]; r++) {
        char name[160], p[1200];
        for (int k = 0; k < nn && !s->exe[0]; k++) {                        /* the package: the program beside the launcher */
            if (!strcmp(names[k], "cs21")) continue;                         /* (cs21 beside the launcher is Cyber Sled's) */
            snprintf(name, sizeof name, "%s%s", names[k], PF_EXE); path_join(p, sizeof p, R[r], name); found_at(s, p, R[r]);
        }
        if (s->exe[0]) break;
        char d[1150];                                                        /* the source tree: <folder>/<build>/<name> */
        if (!strcmp(g->folder, ".")) path_join(d, sizeof d, R[r], g->build);
        else { char f[1130]; path_join(f, sizeof f, R[r], g->folder); path_join(d, sizeof d, f, g->build); }
        for (int k = 0; k < nn && !s->exe[0]; k++) {
            snprintf(name, sizeof name, "%s%s", names[k], PF_EXE); path_join(p, sizeof p, d, name);
            if (found_at(s, p, d)) break;
#ifndef _WIN32
            char d2[1160]; snprintf(d2, sizeof d2, "%s-linux", d); path_join(p, sizeof p, d2, name); found_at(s, p, d2);   /* (Linux packages) */
#endif
        }
    }
    if (s->exe[0]) { pf_fullpath(s->exe, sizeof s->exe); pf_fullpath(s->dir, sizeof s->dir); }
}
/* one zip group ("a.zip" or "a.zip/b.zip"): the first found in the ROM folder (path) or already in the game's roms/ (inroms) */
static bool zip_find(const char *grp, char *found, size_t fn, char *inroms, size_t rn, const char *gamedir)
{
    char tmp[200]; snprintf(tmp, sizeof tmp, "%s", grp);
    found[0] = inroms[0] = 0;
    for (char *t = strtok(tmp, "/"); t; t = strtok(NULL, "/")) {
        char p[1300];
        if (C.rom_dir[0]) { path_join(p, sizeof p, C.rom_dir, t); if (pf_size(p) > 0) { snprintf(found, fn, "%s", p); return true; } }
        if (gamedir && gamedir[0]) { char r[1200]; path_join(r, sizeof r, gamedir, "roms"); path_join(p, sizeof p, r, t); if (pf_size(p) > 0) { snprintf(inroms, rn, "%s", p); return true; } }
    }
    return false;
}
static void check_roms(int i)
{
    const game_t *g = &games[i]; gstate_t *s = &S[i];
    s->missing[0] = 0; s->roms_ok = true;
    if (packaged() && PK[i].have) {                                           /* the packages: the ROM folder, the game's own roms/ and the places
                                                                               * namco-2x-launch takes zips from (beside the AppImage, ~/Downloads, ~) */
        char gd[1200]; path_join(gd, sizeof gd, pk_root, PK[i].data);
        char list0[300]; snprintf(list0, sizeof list0, "%s", g->zips); char *sv = NULL; const char *h = getenv("HOME");
        char ad[1100] = ""; if (s->pk == 2) { snprintf(ad, sizeof ad, "%s", s->exe); char *e = strrchr(ad, '/'); if (e) *e = 0; }
        for (char *grp = strtok_r(list0, " ", &sv); grp; grp = strtok_r(NULL, " ", &sv)) {
            char f[1300], r[1300]; bool ok = zip_find(grp, f, sizeof f, r, sizeof r, gd);
            char tmp[200]; snprintf(tmp, sizeof tmp, "%s", grp);
            for (char *t = strtok(tmp, "/"); t && !ok; t = strtok(NULL, "/")) {
                char p[1300];
                if (ad[0]) { path_join(p, sizeof p, ad, t); ok = pf_size(p) > 0; if (!ok) { char rr[1200]; path_join(rr, sizeof rr, ad, "roms"); path_join(p, sizeof p, rr, t); ok = pf_size(p) > 0; } }
                if (!ok && h) { snprintf(p, sizeof p, "%s/Downloads/%s", h, t); ok = pf_size(p) > 0; }
                if (!ok && h) { snprintf(p, sizeof p, "%s/%s", h, t); ok = pf_size(p) > 0; }
            }
            if (!ok && grp == list0) {                                        /* the game's own zip (the board's may be inside it) */
                s->roms_ok = false; const size_t l = strlen(s->missing);
                snprintf(s->missing + l, sizeof s->missing - l, "%s%s", l ? ", " : "", grp);
            }
        }
        s->zips_ok = s->roms_ok;
        char ex[1300]; path_join(ex, sizeof ex, gd, "extracted"); s->ex[0] = 0;
        if (pf_dir_has_files(ex)) { snprintf(s->ex, sizeof s->ex, "%s", ex); if (!s->roms_ok) { s->roms_ok = true; s->missing[0] = 0; } }
        return;
    }
    char list[300]; snprintf(list, sizeof list, "%s", g->zips);
    char *save = NULL;
    for (char *grp = strtok_r(list, " ", &save); grp; grp = strtok_r(NULL, " ", &save)) {
        char f[1300], r[1300];
        if (!zip_find(grp, f, sizeof f, r, sizeof r, s->dir)) {
            s->roms_ok = false;
            const size_t l = strlen(s->missing);
            snprintf(s->missing + l, sizeof s->missing - l, "%s%s", l ? ", " : "", grp);
        }
    }
    s->zips_ok = s->roms_ok;
    s->ex[0] = 0;
    if (s->dir[0]) {                                                          /* extracted/ already unpacked: beside the program, or the game
                                                                               * folder's (the source tree: <game>/extracted beside <game>/build/) */
        char c[3][1200], up[1150]; path_join(c[0], sizeof c[0], s->dir, "extracted"); path_join(up, sizeof up, s->dir, ".."); path_join(c[1], sizeof c[1], up, "extracted");
        snprintf(c[2], sizeof c[2], "%s%c%s", c[1], PF_SEP, g->id);                /* (Winning Run: extracted/<set>/) */
        for (int k = !strcmp(g->folder, "winrun") ? 2 : 0; k >= 0 && !s->ex[0]; k = k == 2 ? 0 : k == 0 ? 1 : -1)
            if (pf_dir_has_files(c[k]) && (k == 0 || g->style == 'x')) { snprintf(s->ex, sizeof s->ex, "%s", c[k]); pf_fullpath(s->ex, sizeof s->ex); }
        if (!s->roms_ok && s->ex[0]) { s->roms_ok = true; s->missing[0] = 0; }
    }
}
static void scan_all(void)
{
    for (int i = 0; i < NGAMES; i++) { find_program(i); check_roms(i); }
    char lp[1100]; path_join(lp, sizeof lp, packaged() ? pk_root : base, "launcher.log");                  /* what was found where: for when a game is missing */
    FILE *f = pf_fopen(lp, "w"); if (!f) return;
    char R[6][1100]; const int nr = roots(R);
    fprintf(f, "Game launcher %s %s %.10s\nROM folder: %s\nLooked for the games in:\n", LAUNCHER_VERSION, LAUNCHER_BUILD_COMMIT, LAUNCHER_BUILD_DATE, C.rom_dir[0] ? C.rom_dir : "(none)");
    for (int r = 0; r < nr; r++) { char p[1100]; snprintf(p, sizeof p, "%s", R[r]); pf_fullpath(p, sizeof p); fprintf(f, "  %s\n", p); }
    fprintf(f, "Pictures: %s (title %s)\n\n", logo_dir[0] ? logo_dir : "not found: no logos/ beside the launcher", title_tex ? "found" : "launcher-title.png missing");
    for (int i = 0; i < NGAMES; i++) {
        const game_t *g = &games[i]; const gstate_t *s = &S[i];
        if (s->exe[0]) fprintf(f, "%-9s %s%s\n", g->id, s->exe, s->by_hand ? "  (chosen by hand)" : "");
        else fprintf(f, "%-9s not found: %s%s or %s%c%s%c%s%s\n", g->id, g->pkg ? g->pkg : g->target, PF_EXE, g->folder, PF_SEP, g->build, PF_SEP, g->target, PF_EXE);
        fprintf(f, "%-9s ROMs %s%s%s\n", "", s->roms_ok ? "found" : "missing: ", s->roms_ok ? "" : s->missing, s->ex[0] ? "  (unpacked: " : "");
        if (s->ex[0]) fprintf(f, "%-9s   %s)\n", "", s->ex);
    }
    fclose(f);
}

static GLuint load_png(const char *path, int *w, int *h)
{
    FILE *f = pf_fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *buf = n > 0 ? malloc((size_t)n) : NULL;
    const bool ok = buf && fread(buf, 1, (size_t)n, f) == (size_t)n; fclose(f);
    if (!ok) { free(buf); return 0; }
    int c; unsigned char *px = stbi_load_from_memory(buf, (int)n, w, h, &c, 4); free(buf);
    if (!px) return 0;
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, *w, *h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    stbi_image_free(px);
    return t;
}
static void load_logos(void)
{
    /* logos/ beside the launcher; else the source folder's launcher/logos (a launcher copied without its logos/, or an old one) */
    char c[6][1200]; int n = 0; char t[1100];
    path_join(c[n++], 1200, base, "logos");
    path_join(t, sizeof t, base, ".."); path_join(c[n], 1200, t, "launcher" "/" "logos"); n++;
    path_join(t, sizeof t, base, ".." "/" ".."); path_join(c[n], 1200, t, "launcher" "/" "logos"); n++;
    if (C.games_dir[0]) { path_join(c[n++], 1200, C.games_dir, "logos"); path_join(c[n], 1200, C.games_dir, "launcher" "/" "logos"); n++; }
    logo_dir[0] = 0;
    for (int k = 0; k < n && !logo_dir[0]; k++) { char p[1300]; path_join(p, sizeof p, c[k], "launcher-title.png"); if (pf_size(p) > 0) snprintf(logo_dir, sizeof logo_dir, "%s", c[k]); }
    for (int k = 0; k < n && !logo_dir[0]; k++) if (pf_dir_has_files(c[k])) snprintf(logo_dir, sizeof logo_dir, "%s", c[k]);   /* (game logos only) */
    if (!logo_dir[0]) return;
    pf_fullpath(logo_dir, sizeof logo_dir);
    { char p[1300]; path_join(p, sizeof p, logo_dir, "launcher-title.png"); title_tex = load_png(p, &title_w, &title_h); }
    for (int i = 0; i < NGAMES; i++) {
        char p[1300], f[64]; snprintf(f, sizeof f, "%s.png", games[i].id); path_join(p, sizeof p, logo_dir, f);
        S[i].tex = load_png(p, &S[i].tw, &S[i].th);
    }
}

/* ================= THE UPDATE CHECK (a thread) ================= */
enum { UP_OFF, UP_CHECKING, UP_CURRENT, UP_NEWER, UP_FAILED, UP_NONE };
static SDL_atomic_t up_state;
static char up_date[40], up_msg[160], up_tag[64], up_url[300];   /* the newest release: date, title, tag, its page */
static int ver_cmp(const char *a, const char *b)       /* "v0.98" against "v0.99", "0.11.1f4" ...: the numbers in turn (<0, 0, >0); */
{                                                      /* missing numbers count as 0: v0.98 = v0.98.0 */
    for (;;) {
        while (*a && (*a < '0' || *a > '9')) a++;
        while (*b && (*b < '0' || *b > '9')) b++;
        if (!*a && !*b) return 0;
        const long x = *a ? strtol(a, (char **)&a, 10) : 0, y = *b ? strtol(b, (char **)&b, 10) : 0;
        if (x != y) return x < y ? -1 : 1;
    }
}
static const char *json_str(const char *j, const char *key, char *out, size_t n)   /* the first "key": "value" after j */
{
    char k[64]; snprintf(k, sizeof k, "\"%s\"", key);
    const char *p = strstr(j, k); if (!p) return NULL;
    p = strchr(p + strlen(k), '"'); if (!p) return NULL; p++;
    size_t o = 0;
    while (*p && *p != '"' && o + 1 < n) {
        if (*p == '\\' && p[1]) { p++; if (*p == 'n') break; out[o++] = *p == 't' ? ' ' : *p; p++; continue; }   /* the first line only */
        out[o++] = *p++;
    }
    out[o] = 0; return p;
}
static int update_thread(void *arg)
{
    (void)arg;
    static char buf[1 << 16];
    /* the newest published release (GitHub leaves drafts and pre-releases out of "latest"): its tag against our version */
    char path[256]; snprintf(path, sizeof path, "/repos/%s/releases/latest", C.repo);
    const int n = pf_https_get("api.github.com", path, buf, sizeof buf);
    char tag[64] = "", date[40] = "", name[160] = "", url[300] = "";
    if (n > 0) { json_str(buf, "tag_name", tag, sizeof tag); json_str(buf, "published_at", date, sizeof date);
                 json_str(buf, "name", name, sizeof name); json_str(buf, "html_url", url, sizeof url); }
    if (!tag[0]) {                                     /* no release yet (GitHub's "Not Found"), or no answer */
        SDL_AtomicSet(&up_state, n > 0 && strstr(buf, "Not Found") ? UP_NONE : UP_FAILED);
        fprintf(stderr, "[LAUNCHER] %s: %s\n", C.repo, n > 0 ? "no release found" : "GitHub not reached");
        return 0;
    }
    snprintf(up_tag, sizeof up_tag, "%s", tag); snprintf(up_date, sizeof up_date, "%.10s", date);
    snprintf(up_msg, sizeof up_msg, "%s", name[0] ? name : tag);
    if (strncmp(url, "https://github.com/", 19)) snprintf(url, sizeof url, "https://github.com/%s/releases", C.repo);   /* (only GitHub's own page is opened) */
    snprintf(up_url, sizeof up_url, "%s", url);
    const char *ours = getenv("LAUNCHER_TEST_VERSION") ? getenv("LAUNCHER_TEST_VERSION") : LAUNCHER_VERSION;   /* (tests: pretend an older launcher) */
    SDL_AtomicSet(&up_state, ours[0] && ver_cmp(tag, ours) > 0 ? UP_NEWER : UP_CURRENT);
    fprintf(stderr, "[LAUNCHER] %s: newest release %s (%s, %.10s); this launcher %s\n", C.repo, tag, up_msg, date, ours[0] ? ours : "(version unknown)");
    return 0;
}
static void update_check(void)
{
    if (SDL_AtomicGet(&up_state) == UP_CHECKING) return;
    SDL_AtomicSet(&up_state, UP_CHECKING);
    SDL_Thread *t = SDL_CreateThread(update_thread, "update", NULL);
    if (t) SDL_DetachThread(t); else SDL_AtomicSet(&up_state, UP_FAILED);
}

/* ================= THE SCREEN'S STATE ================= */
enum { CAT_ALL, CAT_SYS0, CAT_GENRE0 = CAT_SYS0 + NSYS, CAT_SETTINGS = CAT_GENRE0 + NGENRE, NCAT };
#define NSET 6
static void locate_program(void);
static int cat, focus = 1, sel, set_row;               /* the category; 0 = the categories have the keys, 1 = the games (or the settings) */
static int list[NGAMES], nlist;
static float scroll, scroll_to;
static bool moved = true;
/* the dialogs over the screen */
enum { DLG_NONE, DLG_MSG, DLG_MODE, DLG_PATH, DLG_QUIT };
static int dlg, dlg_row, dlg_game;
static bool quit;
static char dlg_title[96], dlg_text[3][200];
static void ask_quit(void)                              /* Esc / B / the window's close: "Are you sure?" first (Cancel picked) */
{
    if (dlg == DLG_QUIT) { quit = true; return; }       /* asked again (the window closed twice): go */
    dlg = DLG_QUIT; dlg_row = 1; snprintf(dlg_title, sizeof dlg_title, "Quit");
}
static char path_buf[1024]; static int path_len, path_for;   /* path_for: 0 = the ROM folder, 1 = the games folder */
/* the game(s) running */
static pf_proc procs[3]; static int nprocs; static int running_game = -1;

static const char *cat_name(int c)
{
    if (c == CAT_ALL) return "All games";
    if (c < CAT_GENRE0) return sys_name[c - CAT_SYS0];
    if (c < CAT_SETTINGS) return genre_name[c - CAT_GENRE0];
    return "Settings";
}
static bool in_cat(int i, int c)
{
    if (c == CAT_ALL) return true;
    if (c < CAT_GENRE0) return games[i].sys == c - CAT_SYS0;
    if (c < CAT_SETTINGS) return games[i].genre == c - CAT_GENRE0;
    return false;
}
static void build_list(void)
{
    nlist = 0;
    for (int i = 0; i < NGAMES; i++) if (in_cat(i, cat)) list[nlist++] = i;   /* (the table is by board, then year) */
    if (cat != CAT_ALL && cat >= CAT_GENRE0)                                  /* a genre: by year */
        for (int a = 1; a < nlist; a++) for (int b = a; b > 0 && games[list[b]].year < games[list[b - 1]].year; b--) { const int t = list[b]; list[b] = list[b - 1]; list[b - 1] = t; }
    if (sel >= nlist) sel = nlist ? nlist - 1 : 0;
    moved = true;
}
static void message(const char *title, const char *a, const char *b, const char *c)
{
    dlg = DLG_MSG; snprintf(dlg_title, sizeof dlg_title, "%s", title);
    snprintf(dlg_text[0], sizeof dlg_text[0], "%s", a ? a : ""); snprintf(dlg_text[1], sizeof dlg_text[1], "%s", b ? b : ""); snprintf(dlg_text[2], sizeof dlg_text[2], "%s", c ? c : "");
}

/* ================= PLAYING ================= */
static const char *const de_modes[3] = { "One screen (the centre)", "Three monitors", "One monitor, split in three" };
/* the zips into the game's roms/: true when it has what it needs (or extracted/ already) */
static bool stage_roms(int i)
{
    const game_t *g = &games[i]; gstate_t *s = &S[i];
    char roms[1200]; path_join(roms, sizeof roms, s->dir, "roms"); pf_mkdir(roms);
    for (int pass = 0; pass < 2; pass++) {
        char list2[300]; snprintf(list2, sizeof list2, "%s", pass ? g->extra : g->zips);
        char *save = NULL;
        for (char *grp = strtok_r(list2, " ", &save); grp; grp = strtok_r(NULL, " ", &save)) {
            char f[1300], r[1300];
            if (!zip_find(grp, f, sizeof f, r, sizeof r, s->dir) || !f[0]) continue;   /* not found (an extra may be absent) or only in roms/ */
            const char *name = strrchr(f, PF_SEP); name = name ? name + 1 : f;
            char to[1300]; path_join(to, sizeof to, roms, name);
            if (pf_size(to) == pf_size(f)) continue;                                 /* there already */
            pf_remove(to);
            if (!pf_link_or_copy(f, to)) fprintf(stderr, "[LAUNCHER] could not copy %s to %s\n", f, to);
            else fprintf(stderr, "[LAUNCHER] %s -> %s\n", f, to);
        }
    }
    check_roms(i);
    return s->roms_ok;
}
static void play(int i, int mode)
{
    const game_t *g = &games[i]; gstate_t *s = &S[i];
    find_program(i);
    if (!s->exe[0] && packaged()) {
        char a[200]; snprintf(a, sizeof a, "Put %s-x86_64.AppImage beside the launcher,", PK[i].have ? PK[i].app : g->pkg ? g->pkg : g->target);
        message(g->title, PK[i].have ? "This game is not installed." : "This game is not in this package.", a, "or set the folder with the AppImages in Settings (F3 picks one).");
        return;
    }
    if (!s->exe[0]) {
        char how[200];
        if (!strcmp(g->folder, "winrun")) snprintf(how, sizeof how, "Build it with:  winrun/build.sh %s", g->id);
        else if (!strcmp(g->folder, ".")) snprintf(how, sizeof how, "Build it with the top folder's build script.");
        else snprintf(how, sizeof how, "Build it with:  %s/build.sh", g->folder);
        message(g->title, "This game's program was not found.", how, "Built somewhere else? F3 picks its program, or set the games folder in Settings.");
        return;
    }
    if (packaged() ? (check_roms(i), !S[i].roms_ok) : !stage_roms(i)) {
        char m[260]; snprintf(m, sizeof m, "Not found in the ROM folder: %s", s->missing);
        message(g->title, m, C.rom_dir[0] ? "Put them there, or choose another folder in Settings." : "Choose the folder with your MAME zips in Settings.", "The zips are not part of this project: you need your own copy.");
        return;
    }
    snprintf(C.last, sizeof C.last, "%s", g->id); cfg_save();
    /* the ROM folder argument: extracted/ beside the program (the game unpacks the zips into it), or the game folder's already filled */
    /* (an extracted/ already unpacked -- the source folder's, beside build/ -- is used as it is: no second copy beside the program) */
    const char *exarg = g->style == 'x' && s->ex[0] ? s->ex : "extracted";
    const char *ax[] = { exarg, "--window", NULL }, *aw[] = { "--window", NULL }, *ap[] = { "extracted", NULL };
    static const char *pc_env[] = { "PROPCYCL_NO_AUTOSTART=1", NULL };
    nprocs = 0;
    if (packaged() && s->pk) {                                                /* the packages: namco-2x-launch KEY [...], or the AppImage [...] */
        static char romenv[1100], libenv[1120]; snprintf(romenv, sizeof romenv, "NAMCO2X_ROMS=%s", C.rom_dir);
        snprintf(libenv, sizeof libenv, "NAMCO2X_LIB=%s", pk_lib);            /* (the .deb's script: its games.list and programs are ours) */
        pf_mkdir(s->dir);
        const int nk = s->pk == 1;                                            /* the .deb's script takes the game's key first */
        if (!strcmp(g->id, "driveyes") && mode > 0) {
            const char *v = mode == 1 ? "DE_DISPLAY" : "DE_SPLIT", *m = mode == 1 ? "--fullscreen" : "--window";
            static char e[3][32]; static const char *env[3][5]; static char cabs[3][4];
            const char *side[3] = { "L", "R", "C" }, *scr[3] = { "left", "right", "centre" }; const int cab[3] = { 2, 3, 1 };
            for (int k = 0; k < 3; k++) {
                snprintf(e[k], sizeof e[k], "%s=%s", v, side[k]);
                env[k][0] = e[k]; env[k][1] = "N22_ONE_PC=1"; env[k][2] = romenv; env[k][3] = nk ? libenv : NULL; env[k][4] = NULL;
                snprintf(cabs[k], sizeof cabs[k], "%d", cab[k]);
                const char *a[12]; int n = 0; if (nk) a[n++] = PK[i].key;
                a[n++] = m; a[n++] = "--screen"; a[n++] = scr[k]; a[n++] = "--link"; a[n++] = cabs[k]; a[n++] = "--link-cabinets"; a[n++] = "3";
                if (k < 2) a[n++] = "--mute"; a[n] = NULL;
                if (pf_spawn(&procs[nprocs], s->exe, a, s->dir, env[k])) nprocs++;
                SDL_Delay(300);
            }
        } else {
            const char *a[3] = { nk ? PK[i].key : NULL, NULL, NULL }; const char *env[3] = { romenv, nk ? libenv : NULL, NULL };
            if (pf_spawn(&procs[0], s->exe, a, s->dir, env)) nprocs = 1;
        }
    } else
    if (!strcmp(g->id, "driveyes") && mode > 0) {                            /* Driver's Eyes' three boards, linked on this PC */
        const char *v = mode == 1 ? "DE_DISPLAY" : "DE_SPLIT", *m = mode == 1 ? "--fullscreen" : "--window";
        static char e[3][32]; static const char *env[3][3]; static char cabs[3][4];
        const char *side[3] = { "L", "R", "C" }, *scr[3] = { "left", "right", "centre" }; const int cab[3] = { 2, 3, 1 };
        for (int k = 0; k < 3; k++) {                                        /* the centre last: it has the keyboard, and the sound */
            snprintf(e[k], sizeof e[k], "%s=%s", v, side[k]);
            env[k][0] = e[k]; env[k][1] = "N22_ONE_PC=1"; env[k][2] = NULL;
            snprintf(cabs[k], sizeof cabs[k], "%d", cab[k]);
            const char *a[] = { exarg, m, "--screen", scr[k], "--link", cabs[k], "--link-cabinets", "3", k < 2 ? "--mute" : NULL, NULL };
            if (pf_spawn(&procs[nprocs], s->exe, a, s->dir, env[k])) nprocs++;
            SDL_Delay(300);
        }
    } else if (pf_spawn(&procs[0], s->exe, g->style == 'x' ? ax : g->style == 'w' ? aw : ap, s->dir, g->style == 'p' ? pc_env : NULL)) nprocs = 1;
    if (!nprocs) { message(g->title, "The game could not be started:", s->exe, NULL); return; }
    fprintf(stderr, "[LAUNCHER] started %s (%s)\n", g->title, s->exe);
    running_game = i;
    SDL_HideWindow(win);
}

/* ================= DRAWING ================= */
static struct nk_command_buffer *cv;
#define U ecm_S
static void draw_logo(int i, float x, float y, float w, float h, float alpha)   /* fitted, centred; no logo: the title */
{
    const gstate_t *s = &S[i];
    if (s->tex) {
        float sw = w, sh = w * s->th / (float)s->tw;
        if (sh > h) { sh = h; sw = h * s->tw / (float)s->th; }
        struct nk_image img = nk_image_id((int)s->tex);
        nk_draw_image(cv, nk_rect(x + (w - sw) / 2, y + (h - sh) / 2, sw, sh), &img, nk_rgba(255, 255, 255, (nk_byte)(255 * alpha)));
    } else {
        const struct nk_font *f = w > 300 * U ? ecm_f_head : ecm_f_title;
        ecm_text(f, x, y, w, h, games[i].title, nk_rgba(238, 240, 245, (nk_byte)(255 * alpha)), 1);
    }
}
/* A SELECTED LINE TOO LONG FOR ITS BOX SCROLLS (the category on the left, the card's title, the details' title): it waits a moment,
 * then runs from right to left, smoothly, and comes round again with a gap -- one text after the other, without a jump. Clipped to the
 * box (inside whatever clip is on: the cards' area). A line that fits, or one not selected, is drawn as before (cut with an ellipsis).
 * slot: which of the three lines (each keeps its own clock, restarted when its text changes). */
static void marquee(int slot, const struct nk_font *f, float x, float y, float w, float h, const char *t, struct nk_color c, int align, bool on)
{
    static const char *last[4]; static Uint32 t0[4];
    const int n = (int)strlen(t); const float W = ecm_tw(f, t, n);
    if (!on || W <= w || w <= 0) { if (on && last[slot] != t) last[slot] = NULL; ecm_text(f, x, y, w, h, t, c, align); return; }
    if (last[slot] != t) { last[slot] = t; t0[slot] = SDL_GetTicks(); }
    const float gap = 48 * U, speed = 38 * U, wait = 1.2f;                 /* (pixels a second) */
    const float cyc = wait + (W + gap) / speed, tt = fmodf((SDL_GetTicks() - t0[slot]) / 1000.0f, cyc);
    const float off = tt < wait ? 0 : (tt - wait) * speed;
    const struct nk_rect old = ecm_cv->clip;
    float cx0 = x > old.x ? x : old.x, cy0 = y > old.y ? y : old.y;
    float cx1 = x + w < old.x + old.w ? x + w : old.x + old.w, cy1 = y + h < old.y + old.h ? y + h : old.y + old.h;
    if (cx1 <= cx0 || cy1 <= cy0) return;
    nk_push_scissor(ecm_cv, nk_rect(cx0, cy0, cx1 - cx0, cy1 - cy0));
    const float ty = y + (h - f->handle.height) / 2;
    nk_draw_text(ecm_cv, nk_rect(x - off, ty, W + 2, f->handle.height), t, n, &f->handle, nk_rgba(0, 0, 0, 0), c);
    if (off > 0) nk_draw_text(ecm_cv, nk_rect(x - off + W + gap, ty, W + 2, f->handle.height), t, n, &f->handle, nk_rgba(0, 0, 0, 0), c);
    nk_push_scissor(ecm_cv, old);
}
static void tag(float x, float y, const char *t, struct nk_color bg, struct nk_color fg)
{
    const float w = ecm_tw(ecm_f_key, t, (int)strlen(t)) + 16 * U, h = 22 * U;
    ecm_box(x - w, y, w, h, 6 * U, bg); ecm_text(ecm_f_key, x - w, y, w, h, t, fg, 1);
}
static void draw_screen(int ww, int wh)
{
    const float M = 28 * U, headH = 64 * U, footH = 44 * U;
    const bool mouse_ok = dlg == DLG_NONE;
    ecm_box(0, 0, (float)ww, (float)wh, 0, nk_rgb(10, 12, 18));
    /* THE HEADER: the title, the ROM folder, the update news */
    if (title_tex) {                                                         /* the title: logos/launcher-title.png, as tall as fits */
        const float aspect = (float)title_w / title_h, room = (float)ww - 2 * M - 330 * U - 100 * U;   /* (and the version's) */   /* (the update banner's room on the right) */
        float h = 30 * U; if (h * aspect > room) h = room / aspect;
        const struct nk_image img = nk_image_id((int)title_tex);
        nk_draw_image(cv, nk_rect(M, M + (headH - 12 * U - h) / 2, h * aspect, h), &img, nk_rgb(255, 255, 255));
        if (LAUNCHER_VERSION[0]) ecm_text(ecm_f_small, M + h * aspect + 12 * U, M + (headH - 12 * U - h) / 2 + h - 22 * U, 140 * U, 22 * U, LAUNCHER_VERSION, ECM_OFF, 0);   /* the release */
    } else ecm_text(ecm_f_head, M, M, (float)ww - 2 * M, headH - 12 * U, LAUNCHER_TITLE, NAMCO_RED, 0);
    ecm_box(M, M + headH - 8 * U, 90 * U, 4 * U, 2 * U, NAMCO_RED);
    ecm_box(M + 96 * U, M + headH - 7 * U, (float)ww - 2 * M - 96 * U, 2 * U, 1 * U, ECM_LINE);
    {   char r[1100]; snprintf(r, sizeof r, "ROMs: %s", C.rom_dir[0] ? C.rom_dir : "no folder chosen yet");
        const int st = SDL_AtomicGet(&up_state);
        float rx = (float)ww - M;
        if (st == UP_NEWER) {
            char t[200]; snprintf(t, sizeof t, "Update available: %s", up_tag);
            const float w = ecm_tw(ecm_f_small, t, (int)strlen(t)) + 30 * U, bx = rx - w;
            const struct nk_rect b = nk_rect(bx, M + 6 * U, w, 34 * U);
            ecm_box(b.x, b.y, b.w, b.h, 8 * U, ecm_hover(b) && mouse_ok ? ECM_ACCENT_H : ECM_ACCENT);
            ecm_text(ecm_f_small, b.x, b.y, b.w, b.h, t, ECM_DARK, 1);
            if (mouse_ok && ecm_clicked(b)) pf_open_url(up_url);
            rx = bx - 16 * U;
        }
        (void)r; (void)rx;                                                    /* (the ROM folder: in the footer, the title has the room) */
    }
    const float bodyY = M + headH + 14 * U, bodyH = (float)wh - bodyY - M - footH - 8 * U;
    /* THE CATEGORIES */
    const float sideW = 210 * U;
    ecm_box(M, bodyY, sideW, bodyH, 12 * U, ECM_SIDE);
    {   float y = bodyY + 8 * U; const float itH = 34 * U;
        for (int c = 0; c < NCAT; c++) {
            if (c == CAT_SYS0 || c == CAT_GENRE0 || c == CAT_SETTINGS) {
                if (c != CAT_SETTINGS) { ecm_text(ecm_f_key, M + 20 * U, y + 4 * U, sideW - 30 * U, 20 * U, c == CAT_SYS0 ? "BY BOARD" : "BY GENRE", ECM_OFF, 0); y += 24 * U; }
                else y += 8 * U;
            }
            const struct nk_rect r = nk_rect(M + 8 * U, y, sideW - 16 * U, itH);
            const bool on = c == cat, hov = mouse_ok && ecm_hover(r);
            if (on && !focus) ecm_box(r.x, r.y, r.w, r.h, 8 * U, ECM_ACCENT);
            else if (on) { ecm_box(r.x, r.y, r.w, r.h, 8 * U, nk_rgba(255, 255, 255, 18)); ecm_box(r.x, r.y + 8 * U, 4 * U, r.h - 16 * U, 2 * U, ECM_ACCENT); }
            else if (hov) ecm_box(r.x, r.y, r.w, r.h, 8 * U, nk_rgba(255, 255, 255, 10));
            int n = 0; for (int i = 0; i < NGAMES; i++) n += in_cat(i, c);
            marquee(0, on ? ecm_f_body : ecm_f_small, r.x + 16 * U, r.y, r.w - (c != CAT_SETTINGS ? 60 : 28) * U, r.h, cat_name(c), on && !focus ? ECM_DARK : on ? ECM_TEXT : ECM_SUB, 0, on);
            if (c != CAT_SETTINGS) { char k[8]; snprintf(k, sizeof k, "%d", n); ecm_text(ecm_f_key, r.x, r.y, r.w - 12 * U, r.h, k, on && !focus ? ECM_DARK : ECM_OFF, 2); }
            if (mouse_ok && ecm_clicked(r)) { if (cat != c) { cat = c; sel = 0; scroll = scroll_to = 0; build_list(); } focus = 0; }
            y += itH + 2 * U;
        }
    }
    const float detW = 340 * U, gx = M + sideW + 18 * U, gw = (float)ww - gx - M - detW - 18 * U, dx = (float)ww - M - detW;
    if (cat == CAT_SETTINGS) {
        /* SETTINGS: rows, as the games' menu */
        const float px = gx, pw = (float)ww - gx - M;
        ecm_box(px, bodyY, pw, bodyH, 12 * U, ECM_PANEL);
        ecm_text(ecm_f_title, px + 28 * U, bodyY + 14 * U, pw - 56 * U, 44 * U, "Settings", ECM_TEXT, 0);
        const char *labels[NSET] = { "ROM folder", "Games folder", "Display", "Look for updates at start", "Look for updates now", "Open the project page" };
        char vals[NSET][300] = { "", "", "", "", "", "" };
        snprintf(vals[0], sizeof vals[0], "%s", C.rom_dir[0] ? C.rom_dir : "Choose...");
        snprintf(vals[1], sizeof vals[1], "%s", C.games_dir[0] ? C.games_dir : "Only beside the launcher (choose...)");
        snprintf(vals[2], sizeof vals[2], "%s", C.fullscreen ? "Full screen (borderless, the desktop's resolution)" : "Window");
        snprintf(vals[3], sizeof vals[3], "%s", C.update_check ? "On" : "Off");
        {   const int st = SDL_AtomicGet(&up_state);
            if (st == UP_CHECKING) snprintf(vals[4], sizeof vals[4], "Looking...");
            else if (st == UP_NEWER) snprintf(vals[4], sizeof vals[4], "New release: %s (%s)  %s", up_tag, up_date, up_msg);
            else if (st == UP_CURRENT) snprintf(vals[4], sizeof vals[4], "Up to date (newest release: %s, %s)", up_tag, up_date);
            else if (st == UP_FAILED) snprintf(vals[4], sizeof vals[4], "Could not reach GitHub");
            else if (st == UP_NONE) snprintf(vals[4], sizeof vals[4], "No release published yet");
        }
        snprintf(vals[5], sizeof vals[5], "github.com/%s", C.repo);
        const float rowH = 46 * U;
        for (int r = 0; r < NSET; r++) {
            const float y = bodyY + 70 * U + r * (rowH + 4 * U);
            const struct nk_rect rr = nk_rect(px + 16 * U, y, pw - 32 * U, rowH);
            const bool on = focus && set_row == r;
            if (on) { ecm_box(rr.x, rr.y, rr.w, rr.h, 9 * U, nk_rgba(245, 170, 35, 46)); ecm_box(rr.x, rr.y + 9 * U, 5 * U, rr.h - 18 * U, 2 * U, ECM_ACCENT); }
            else if (mouse_ok && ecm_hover(rr)) ecm_box(rr.x, rr.y, rr.w, rr.h, 9 * U, nk_rgba(255, 255, 255, 8));
            ecm_text(ecm_f_body, rr.x + 24 * U, y, 380 * U, rowH, labels[r], on ? nk_rgb(255, 255, 255) : ECM_TEXT, 0);
            ecm_text(ecm_f_small, rr.x + 420 * U, y, rr.w - 440 * U, rowH, vals[r], on ? ECM_ACCENT_H : ECM_SUB, 2);
            if (mouse_ok && ecm_clicked(rr)) { focus = 1; set_row = r; extern void settings_select(void); settings_select(); }
        }
        const float ny = bodyY + bodyH - 146 * U;
        ecm_box(px + 28 * U, ny, pw - 56 * U, 1 * U, 0, ECM_LINE);
        ecm_text(ecm_f_small, px + 28 * U, ny + 12 * U, pw - 56 * U, 26 * U, "The ROM folder: where your MAME zips are. Playing takes the zips a game needs into its own roms/ folder.", ECM_SUB, 0);
        ecm_text(ecm_f_small, px + 28 * U, ny + 38 * U, pw - 56 * U, 26 * U, "The games folder: where else the built games are (the source folder or a package), if not beside the launcher.", ECM_SUB, 0);
        ecm_text(ecm_f_small, px + 28 * U, ny + 64 * U, pw - 56 * U, 26 * U, "Updates: the newest change on GitHub is compared with the one this launcher was built from.  Display: F11 too.", ECM_SUB, 0);
        char b[200]; snprintf(b, sizeof b, "This launcher: %s%s%s%s%.10s", LAUNCHER_VERSION, LAUNCHER_VERSION[0] ? ", " : "", LAUNCHER_BUILD_COMMIT[0] ? LAUNCHER_BUILD_COMMIT : "", LAUNCHER_BUILD_COMMIT[0] ? ", " : "", LAUNCHER_BUILD_DATE[0] ? LAUNCHER_BUILD_DATE : "date unknown");
        ecm_text(ecm_f_small, px + 28 * U, ny + 90 * U, pw - 56 * U, 26 * U, b, ECM_OFF, 0);
    } else {
        /* THE GAMES: cards */
        ecm_box(gx, bodyY, gw, bodyH, 12 * U, ECM_PANEL);
        const float pad = 16 * U, gap = 14 * U;
        const float barRoom = 20 * U;                                           /* the scroll bar's lane, right of the cards */
        int cols = (int)((gw - 2 * pad - barRoom + gap) / (180 * U + gap)); if (cols < 1) cols = 1;
        const float cw = (gw - 2 * pad - barRoom - (cols - 1) * gap) / cols, ch = cw * 0.62f;
        const float top = bodyY + pad, areaH = bodyH - 2 * pad;
        const int rows = (nlist + cols - 1) / cols;
        const float total = rows * (ch + gap) - gap;
        if (moved && nlist) {
            const float t = (sel / cols) * (ch + gap), b = t + ch;
            if (t < scroll_to) scroll_to = t;
            if (b > scroll_to + areaH) scroll_to = b - areaH;
            moved = false;
        }
        const struct nk_rect area = nk_rect(gx, top, gw, areaH);
        if (mouse_ok && ecm_hover(area) && ctx->input.mouse.scroll_delta.y != 0) scroll_to -= ctx->input.mouse.scroll_delta.y * (ch + gap);
        if (scroll_to > total - areaH) scroll_to = total - areaH;
        if (scroll_to < 0) scroll_to = 0;
        scroll += (scroll_to - scroll) * 0.3f; if (scroll - scroll_to < 0.5f && scroll_to - scroll < 0.5f) scroll = scroll_to;
        /* the scroll bar: wheel, or the thumb dragged with the mouse, or a click on the track (a page) */
        const bool bar = total > areaH;
        const float barW = 10 * U, barX = gx + gw - barW - 4 * U;
        const float th = bar ? (areaH * areaH / total < 40 * U ? 40 * U : areaH * areaH / total) : areaH;
        static bool dragging; static float grab;
        if (bar) {
            const float ty = top + (areaH - th) * (total > areaH ? scroll / (total - areaH) : 0);
            const struct nk_rect thumb = nk_rect(barX - 4 * U, ty, barW + 8 * U, th), track = nk_rect(barX - 4 * U, top, barW + 8 * U, areaH);
            if (mouse_ok && nk_input_has_mouse_click_down_in_rect(&ctx->input, NK_BUTTON_LEFT, thumb, nk_true) && ctx->input.mouse.buttons[NK_BUTTON_LEFT].clicked)
                { dragging = true; grab = ctx->input.mouse.pos.y - ty; }
            else if (mouse_ok && !dragging && nk_input_has_mouse_click_down_in_rect(&ctx->input, NK_BUTTON_LEFT, track, nk_true) && ctx->input.mouse.buttons[NK_BUTTON_LEFT].clicked)
                scroll_to += ctx->input.mouse.pos.y < ty ? -areaH : areaH;
            if (dragging) {
                if (!ctx->input.mouse.buttons[NK_BUTTON_LEFT].down) dragging = false;
                else { scroll_to = (ctx->input.mouse.pos.y - grab - top) / (areaH - th) * (total - areaH); if (scroll_to < 0) scroll_to = 0; if (scroll_to > total - areaH) scroll_to = total - areaH; scroll = scroll_to; }
            }
        } else dragging = false;
        /* the cards: the selected one zooms in, smoothly, with a soft glow; the others ease back */
        static float zoom[NGAMES], glow[NGAMES]; static Uint32 last_tick;
        const Uint32 now_t = SDL_GetTicks(); float dt = (now_t - last_tick) / 1000.0f; last_tick = now_t; if (dt > 0.1f) dt = 0.1f;
        const float ease = 1.0f - expf(-dt * 12.0f);
        nk_push_scissor(cv, nk_rect(gx + 2 * U, top - 12 * U, gw - barW - 12 * U, areaH + 24 * U));
        for (int pass = 0; pass < 2; pass++)                                   /* the selected card last: on top of its neighbours */
        for (int k = 0; k < nlist; k++) {
            const int i = list[k];
            if ((k == sel) != (pass == 1)) continue;
            const float x = gx + pad + (k % cols) * (cw + gap), y = top + (k / cols) * (ch + gap) - scroll;
            const struct nk_rect r = nk_rect(x, y, cw, ch);
            const bool on = k == sel, hov = mouse_ok && !dragging && ecm_hover(r) && ecm_hover(area);
            zoom[i] += ((on ? 1.0f : hov ? 0.4f : 0.0f) - zoom[i]) * ease;
            glow[i] += ((on ? 1.0f : 0.0f) - glow[i]) * ease;
            if (y + ch < top - 10 * U || y > top + areaH + 10 * U) continue;
            const float z = zoom[i], sc = 1.0f + 0.07f * z;                    /* the card grows by 7%, about its centre */
            const float zw = cw * sc, zh = ch * sc, zx = x - (zw - cw) / 2, zy = y - (zh - ch) / 2, rad = 12 * U;
            const bool ready = S[i].exe[0] && S[i].roms_ok;
            const float gz = glow[i];
            if (gz > 0.02f) {                                                  /* the glow: soft rings of the accent, fading out */
                const struct nk_color ac = focus ? ECM_ACCENT : nk_rgb(150, 110, 40);
                for (int g = 4; g >= 1; g--) { const float e = g * 3 * U; ecm_box(zx - e, zy - e, zw + 2 * e, zh + 2 * e, rad + e, nk_rgba(ac.r, ac.g, ac.b, (nk_byte)(gz * (focus ? 26 : 14) * (5 - g)))); }
                ecm_box(zx - 2 * U, zy - 2 * U, zw + 4 * U, zh + 4 * U, rad + 2 * U, nk_rgba(ac.r, ac.g, ac.b, (nk_byte)(gz * (focus ? 255 : 140))));   /* a clean rounded rim */
            }
            const int base = 24 + (int)(z * 18), hv = hov && !on ? 6 : 0;
            ecm_box(zx, zy, zw, zh, rad, nk_rgb(base + hv, base + 4 + hv, base + 15 + hv));
            if (z > 0.02f) ecm_box(zx, zy, zw, zh * 0.5f, rad, nk_rgba(255, 255, 255, (nk_byte)(z * 10)));   /* a light from above */
            const float lz = 1.0f + 0.06f * z;                                 /* the logo zooms a little more than the card */
            const float lw = (zw - 28 * U) * lz, lh = (zh - 52 * U) * lz;
            draw_logo(i, zx + (zw - lw) / 2, zy + 12 * U + (zh - 52 * U - lh) / 2, lw, lh, (ready ? 0.8f : 0.5f) + 0.2f * z);
            const struct nk_color tc = nk_rgb((nk_byte)(170 + 85 * z), (nk_byte)(176 + (on ? 20 : 79) * z), (nk_byte)(190 + (on ? -100 : 65) * z));
            marquee(1, ecm_f_small, zx + 12 * U, zy + zh - 34 * U, zw - 24 * U, 26 * U, games[i].title, on ? (focus ? nk_rgb(255, (nk_byte)(255 - 50 * z), (nk_byte)(255 - 190 * z)) : ECM_TEXT) : tc, 1, on);
            if (!S[i].exe[0]) tag(zx + zw - 8 * U, zy + 8 * U, "NOT FOUND", nk_rgb(60, 66, 80), ECM_SUB);
            else if (!S[i].roms_ok) tag(zx + zw - 8 * U, zy + 8 * U, "NO ROMS", nk_rgb(150, 50, 45), nk_rgb(255, 230, 225));
            if (mouse_ok && !dragging && ecm_clicked(r) && ecm_hover(area)) {
                static Uint32 last_t; static int last_k = -1;
                if (last_k == k && now_t - last_t < 400) play(i, 0);              /* a double click plays */
                sel = k; focus = 1; last_k = k; last_t = now_t;
            }
        }
        nk_push_scissor(cv, nk_rect(0, 0, (float)ww, (float)wh));
        if (bar) {                                                             /* the bar itself */
            const float ty = top + (areaH - th) * (scroll / (total - areaH));
            const struct nk_rect thumb = nk_rect(barX - 4 * U, ty, barW + 8 * U, th);
            const bool hb = mouse_ok && ecm_hover(thumb);
            ecm_box(barX, top, barW, areaH, barW * 0.4f, nk_rgba(255, 255, 255, 12));
            ecm_box(barX, ty, barW, th, barW * 0.4f, dragging ? ECM_ACCENT : hb ? nk_rgba(255, 255, 255, 120) : nk_rgba(255, 255, 255, 60));
        }
        /* THE DETAILS */
        ecm_box(dx, bodyY, detW, bodyH, 12 * U, ECM_PANEL);
        if (nlist) {
            const int i = list[sel]; const game_t *g = &games[i]; const gstate_t *s = &S[i];
            draw_logo(i, dx + 24 * U, bodyY + 20 * U, detW - 48 * U, 120 * U, 1.0f);
            float y = bodyY + 152 * U;
            marquee(2, ecm_f_title, dx + 24 * U, y, detW - 48 * U, 36 * U, g->title, ECM_TEXT, 0, true); y += 38 * U;
            char l[200]; snprintf(l, sizeof l, "%d  \xC2\xB7  %s  \xC2\xB7  %s", g->year, g->board, genre_name[g->genre]);
            ecm_text(ecm_f_small, dx + 24 * U, y, detW - 48 * U, 24 * U, l, ECM_ACCENT_H, 0); y += 26 * U;
            ecm_text(ecm_f_small, dx + 24 * U, y, detW - 48 * U, 24 * U, g->cab, ECM_SUB, 0); y += 34 * U;
            /* the description, wrapped */
            {   const char *p = g->about; const float w = detW - 48 * U;
                while (*p && y < bodyY + bodyH - 200 * U) {
                    int len = (int)strlen(p), cut = len;
                    if (ecm_tw(ecm_f_small, p, len) > w) { cut = 0; for (int k = 1; k <= len; k++) if (p[k] == ' ' || !p[k]) { if (ecm_tw(ecm_f_small, p, k) <= w) cut = k; else break; } if (!cut) cut = len; }
                    char b[256]; snprintf(b, sizeof b, "%.*s", cut, p);
                    ecm_text(ecm_f_small, dx + 24 * U, y, w, 24 * U, b, ECM_TEXT, 0); y += 24 * U;
                    p += cut; while (*p == ' ') p++;
                }
            }
            y += 10 * U;
            ecm_box(dx + 24 * U, y, detW - 48 * U, 1 * U, 0, ECM_LINE); y += 12 * U;
            char z[260]; snprintf(z, sizeof z, "ROMs: %s", g->zips);
            ecm_text(ecm_f_small, dx + 24 * U, y, detW - 48 * U, 24 * U, z, ECM_SUB, 0); y += 26 * U;
            if (!s->roms_ok) { snprintf(z, sizeof z, "Not found: %s", s->missing); ecm_text(ecm_f_small, dx + 24 * U, y, detW - 48 * U, 24 * U, z, nk_rgb(240, 120, 100), 0); }
            else ecm_text(ecm_f_small, dx + 24 * U, y, detW - 48 * U, 24 * U, "ROMs found", nk_rgb(120, 200, 110), 0);
            y += 26 * U;
            ecm_text(ecm_f_small, dx + 24 * U, y, detW - 48 * U, 24 * U, s->exe[0] ? (s->by_hand ? "Program found (chosen by hand)" : "Program found") : "Program not found", s->exe[0] ? nk_rgb(120, 200, 110) : ECM_OFF, 0);
            y += 30 * U;
            {   /* LOCATE: its program, by hand (F3) */
                const char *lt = s->exe[0] ? "Another program...  (F3)" : "Locate the program...  (F3)";
                const struct nk_rect lb = nk_rect(dx + 24 * U, y, ecm_tw(ecm_f_small, lt, (int)strlen(lt)) + 28 * U, 32 * U);
                if (lb.y + lb.h < bodyY + bodyH - 84 * U) {
                    const bool h = mouse_ok && ecm_hover(lb);
                    ecm_box(lb.x, lb.y, lb.w, lb.h, 7 * U, h ? nk_rgb(66, 74, 92) : nk_rgb(44, 50, 64));
                    ecm_text(ecm_f_small, lb.x, lb.y, lb.w, lb.h, lt, ECM_TEXT, 1);
                    if (mouse_ok && ecm_clicked(lb)) locate_program();
                }
            }
            /* PLAY */
            const struct nk_rect b = nk_rect(dx + 24 * U, bodyY + bodyH - 76 * U, detW - 48 * U, 56 * U);
            const bool ok = s->exe[0] && s->roms_ok;
            ecm_box(b.x, b.y, b.w, b.h, 10 * U, ok ? (mouse_ok && ecm_hover(b) ? ECM_ACCENT_H : ECM_ACCENT) : nk_rgb(60, 66, 80));
            ecm_text(ecm_f_title, b.x, b.y, b.w, b.h, "PLAY", ok ? ECM_DARK : ECM_SUB, 1);
            if (mouse_ok && ecm_clicked(b)) { extern void play_selected(void); play_selected(); }
        }
    }
    /* THE BUTTONS */
    if (ecm_padmode < 0) ecm_padmode = SDL_NumJoysticks() > 0;
    const float fy = (float)wh - M - footH / 2;
    const char *gl[7], *ll[7]; int ng = 0;
    if (cat == CAT_SETTINGS) { gl[ng] = ecm_padmode ? "A" : "Enter"; ll[ng++] = "Select"; }
    else { gl[ng] = ecm_padmode ? "A" : "Enter"; ll[ng++] = focus ? "Play" : "Open"; }
    gl[ng] = ecm_padmode ? "LB / RB" : "Tab"; ll[ng++] = "Category";
    gl[ng] = ecm_padmode ? "Y" : "F2"; ll[ng++] = "ROM folder";
    if (!ecm_padmode && cat != CAT_SETTINGS && nlist && !S[list[sel]].exe[0]) { gl[ng] = "F3"; ll[ng++] = "Locate program"; }
    if (SDL_AtomicGet(&up_state) == UP_NEWER) { gl[ng] = ecm_padmode ? "X" : "F5"; ll[ng++] = "Download page"; }
    gl[ng] = ecm_padmode ? "B" : "Esc"; ll[ng++] = focus ? "Back" : "Quit";
    float W = 0; for (int k = 0; k < ng; k++) W += ecm_hint_w(gl[k], ll[k]);
    float x = (float)ww - M - W + 30 * U; if (x < M) x = M;
    for (int k = 0; k < ng; k++) x += ecm_hint(x, fy, gl[k], ll[k]);
    {   /* left: the games and the ROM folder (its end, when long) */
        char c[1200]; const char *rd = C.rom_dir[0] ? C.rom_dir : "no ROM folder chosen yet (F2)";
        snprintf(c, sizeof c, "%d games  \xC2\xB7  ROMs: %s", NGAMES, rd);
        const float lim = ((float)ww - M - W + 30 * U) - M - 24 * U;
        if (ecm_tw(ecm_f_small, c, (int)strlen(c)) > lim) {                  /* too long: keep the path's end */
            const char *p = rd;
            while (*p) { char t[1200]; snprintf(t, sizeof t, "%d games  \xC2\xB7  ROMs: \xE2\x80\xA6%s", NGAMES, p); if (ecm_tw(ecm_f_small, t, (int)strlen(t)) <= lim) { snprintf(c, sizeof c, "%s", t); break; } p++; }
        }
        ecm_text(ecm_f_small, M, fy - 15 * U, lim, 30 * U, c, C.rom_dir[0] ? ECM_OFF : nk_rgb(240, 120, 100), 0);
    }

    /* THE DIALOGS */
    if (dlg != DLG_NONE) {
        ecm_box(0, 0, (float)ww, (float)wh, 0, nk_rgba(0, 0, 0, 150));
        const float w = 660 * U < ww - 40 ? 660 * U : (float)ww - 40, h = (dlg == DLG_MODE ? 330 : dlg == DLG_QUIT ? 220 : 260) * U, x0 = ((float)ww - w) / 2, y0 = ((float)wh - h) / 2;
        ecm_box(x0, y0, w, h, 14 * U, nk_rgb(28, 33, 46)); ecm_box(x0, y0, w, 5 * U, 2 * U, ECM_ACCENT);
        ecm_text(ecm_f_title, x0 + 24 * U, y0 + 20 * U, w - 48 * U, 40 * U, dlg_title, ECM_TEXT, 1);
        if (dlg == DLG_MSG) {
            for (int k = 0; k < 3; k++) ecm_text(ecm_f_small, x0 + 24 * U, y0 + 70 * U + k * 28 * U, w - 48 * U, 26 * U, dlg_text[k], k ? ECM_SUB : ECM_TEXT, 1);
            const struct nk_rect b = nk_rect(x0 + w / 2 - 100 * U, y0 + h - 76 * U, 200 * U, 52 * U);
            ecm_box(b.x, b.y, b.w, b.h, 10 * U, ecm_hover(b) ? ECM_ACCENT_H : ECM_ACCENT);
            ecm_text(ecm_f_body, b.x, b.y, b.w, b.h, "OK", ECM_DARK, 1);
            if (ecm_clicked(b)) dlg = DLG_NONE;
        } else if (dlg == DLG_MODE) {
            for (int k = 0; k < 3; k++) {
                const struct nk_rect r = nk_rect(x0 + 40 * U, y0 + 80 * U + k * 64 * U, w - 80 * U, 54 * U);
                const bool on = dlg_row == k;
                ecm_box(r.x, r.y, r.w, r.h, 10 * U, on ? ECM_ACCENT : ecm_hover(r) ? nk_rgb(60, 66, 80) : nk_rgb(44, 50, 64));
                ecm_text(ecm_f_body, r.x, r.y, r.w, r.h, de_modes[k], on ? ECM_DARK : ECM_TEXT, 1);
                if (ecm_clicked(r)) { dlg = DLG_NONE; play(dlg_game, k); }
            }
        } else if (dlg == DLG_QUIT) {
            ecm_text(ecm_f_body, x0 + 24 * U, y0 + 72 * U, w - 48 * U, 30 * U, "Are you sure you want to exit?", ECM_TEXT, 1);
            static const char *const qb[2] = { "Quit", "Cancel" };
            for (int k = 0; k < 2; k++) {
                const struct nk_rect r = nk_rect(x0 + w / 2 + (k ? 12 : -212) * U, y0 + h - 76 * U, 200 * U, 52 * U);
                const bool on = dlg_row == k, hv = ecm_hover(r);
                ecm_box(r.x, r.y, r.w, r.h, 10 * U, on ? (hv ? ECM_ACCENT_H : ECM_ACCENT) : hv ? nk_rgb(60, 66, 80) : nk_rgb(44, 50, 64));
                ecm_text(ecm_f_body, r.x, r.y, r.w, r.h, qb[k], on ? ECM_DARK : ECM_TEXT, 1);
                if (hv) dlg_row = k;
                if (ecm_clicked(r)) { if (k == 0) quit = true; dlg = DLG_NONE; }
            }
        } else if (dlg == DLG_PATH) {
            ecm_text(ecm_f_small, x0 + 24 * U, y0 + 66 * U, w - 48 * U, 26 * U, path_for ? "Type the folder with the built games, then Enter (Esc: cancel)." : "Type the folder with your MAME zips, then Enter (Esc: cancel).", ECM_SUB, 1);
            ecm_box(x0 + 30 * U, y0 + 110 * U, w - 60 * U, 50 * U, 8 * U, nk_rgb(14, 16, 24));
            char shown[1100]; snprintf(shown, sizeof shown, "%s%s", path_buf, (SDL_GetTicks() / 500) % 2 ? "_" : " ");
            ecm_text(ecm_f_body, x0 + 44 * U, y0 + 110 * U, w - 88 * U, 50 * U, shown, ECM_TEXT, 0);
        }
    }
}

/* ================= THE KEYS ================= */
void play_selected(void)
{
    if (!nlist) return;
    const int i = list[sel];
    if (!strcmp(games[i].id, "driveyes") && S[i].exe[0] && S[i].roms_ok) { dlg = DLG_MODE; dlg_row = 0; dlg_game = i; snprintf(dlg_title, sizeof dlg_title, "Driver's Eyes: how?"); return; }
    play(i, 0);
}
static void set_fullscreen(bool on)                     /* Settings > Display, F11: borderless full screen at the desktop's own resolution, or a window */
{
    C.fullscreen = on;
    SDL_SetWindowFullscreen(win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    if (!on) { SDL_SetWindowSize(win, 1280, 720); SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED); }
    cfg_save();
}
static void choose_folder(void)
{
    char got[1024];
    if (pf_have_picker()) {
        if (pf_pick_folder("The folder with your MAME zips", C.rom_dir, got, sizeof got)) { snprintf(C.rom_dir, sizeof C.rom_dir, "%s", got); cfg_save(); scan_all(); }
    } else { dlg = DLG_PATH; path_for = 0; snprintf(path_buf, sizeof path_buf, "%s", C.rom_dir); path_len = (int)strlen(path_buf); SDL_StartTextInput(); }
}
static void choose_games_folder(void)
{
    char got[1024];
    if (pf_have_picker()) {
        if (pf_pick_folder("The folder with the built games (the source folder, or a package)", C.games_dir, got, sizeof got)) { snprintf(C.games_dir, sizeof C.games_dir, "%s", got); cfg_save(); scan_all(); }
    } else { dlg = DLG_PATH; path_for = 1; snprintf(path_buf, sizeof path_buf, "%s", C.games_dir); path_len = (int)strlen(path_buf); SDL_StartTextInput(); }
}
static void locate_program(void)                        /* the selected game's program, chosen by hand */
{
    if (!nlist || cat == CAT_SETTINGS) return;
    const int i = list[sel]; char got[1024], start[1100];
    snprintf(start, sizeof start, "%s", S[i].dir[0] ? S[i].dir : C.games_dir[0] ? C.games_dir : base);
    char t[160]; snprintf(t, sizeof t, "%s: its program", games[i].title);
    if (pf_pick_file(t, start, got, sizeof got)) { snprintf(prog[i], sizeof prog[i], "%s", got); cfg_save(); find_program(i); check_roms(i); }
}
void settings_select(void)
{
    if (set_row == 0) choose_folder();
    else if (set_row == 1) choose_games_folder();
    else if (set_row == 2) set_fullscreen(!C.fullscreen);
    else if (set_row == 3) { C.update_check = !C.update_check; cfg_save(); }
    else if (set_row == 4) update_check();
    else { char u[256]; snprintf(u, sizeof u, "https://github.com/%s", C.repo); pf_open_url(u); }
}
static int grid_cols(void)                              /* (as draw_screen lays them out) */
{
    int ww, wh; SDL_GetWindowSize(win, &ww, &wh);
    const float M = 28 * U, gx = M + 210 * U + 18 * U, gw = (float)ww - gx - M - 340 * U - 18 * U, pad = 16 * U, gap = 14 * U;
    int cols = (int)((gw - 2 * pad - 20 * U + gap) / (180 * U + gap)); return cols < 1 ? 1 : cols;
}
static void nav(int k)
{
    if (dlg == DLG_MSG) { if (k == ECM_OK || k == ECM_BACK || k == ECM_CLOSE) dlg = DLG_NONE; return; }
    if (dlg == DLG_MODE) {
        if (k == ECM_UP) dlg_row = (dlg_row + 2) % 3; else if (k == ECM_DOWN) dlg_row = (dlg_row + 1) % 3;
        else if (k == ECM_OK) { dlg = DLG_NONE; play(dlg_game, dlg_row); } else if (k == ECM_BACK || k == ECM_CLOSE) dlg = DLG_NONE;
        return;
    }
    if (dlg == DLG_QUIT) {
        if (k == ECM_LEFT || k == ECM_RIGHT || k == ECM_UP || k == ECM_DOWN) dlg_row ^= 1;
        else if (k == ECM_OK) { if (dlg_row == 0) quit = true; dlg = DLG_NONE; }
        else if (k == ECM_BACK || k == ECM_CLOSE) dlg = DLG_NONE;
        return;
    }
    if (dlg == DLG_PATH) return;
    const int cols = grid_cols();
    switch (k) {
    case ECM_TABPREV: case ECM_TABNEXT: cat = (cat + (k == ECM_TABNEXT ? 1 : NCAT - 1)) % NCAT; sel = 0; set_row = 0; scroll = scroll_to = 0; build_list(); return;
    case ECM_CLOSE: if (focus) focus = 0; else ask_quit(); return;
    case ECM_BACK: if (focus) focus = 0; else ask_quit(); return;
    default: break;
    }
    if (!focus) {
        if (k == ECM_UP || k == ECM_DOWN) { cat = (cat + (k == ECM_DOWN ? 1 : NCAT - 1)) % NCAT; sel = 0; set_row = 0; scroll = scroll_to = 0; build_list(); }
        else if (k == ECM_RIGHT || k == ECM_OK) focus = 1;
        return;
    }
    if (cat == CAT_SETTINGS) {
        if (k == ECM_UP) set_row = (set_row + NSET - 1) % NSET; else if (k == ECM_DOWN) set_row = (set_row + 1) % NSET;
        else if (k == ECM_LEFT) focus = 0; else if (k == ECM_OK) settings_select();
        return;
    }
    if (!nlist) { if (k == ECM_LEFT) focus = 0; return; }
    switch (k) {
    case ECM_LEFT:  if (sel % cols == 0) focus = 0; else sel--; break;
    case ECM_RIGHT: if (sel + 1 < nlist && (sel + 1) % cols) sel++; break;
    case ECM_UP:    if (sel >= cols) sel -= cols; break;
    case ECM_DOWN:  if (sel + cols < nlist) sel += cols; else if (sel / cols < (nlist - 1) / cols) sel = nlist - 1; break;
    case ECM_OK:    play_selected(); break;
    }
    moved = true;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1"); SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");   /* (Windows: the window's icon, res/launcher.ico) */
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    { char *b = SDL_GetBasePath(); snprintf(base, sizeof base, "%s", b ? b : "./"); if (b) SDL_free(b); }
    pk_init();                                                               /* the Linux packages (games.list beside the launcher) */
    path_join(cfg_path, sizeof cfg_path, packaged() ? pk_root : base, "launcher.cfg");   /* (packaged: the program's folder is read-only) */
    cfg_load();
    if (!C.rom_dir[0]) {                                                     /* first start: a roms/ folder beside it, if there is one */
        char r[1100]; path_join(r, sizeof r, base, "roms"); if (pf_isdir(r)) snprintf(C.rom_dir, sizeof C.rom_dir, "%s", r);
    }
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    win = SDL_CreateWindow(LAUNCHER_TITLE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
                           SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (C.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
    SDL_GLContext gl = SDL_GL_CreateContext(win); SDL_GL_MakeCurrent(win, gl); SDL_GL_SetSwapInterval(1);
    ctx = nk_sdl_init(win);
    ecm_init(ctx, win, LAUNCHER_TITLE, 15.0f);
    ecm_paused = false;
    for (int j = 0; j < SDL_NumJoysticks(); j++) if (SDL_IsGameController(j)) SDL_GameControllerOpen(j);
    load_logos();
    scan_all();
    for (int i = 0; i < NGAMES; i++) if (!strcmp(games[i].id, C.last)) { sel = i; break; }
    build_list();
    if (C.update_check) update_check();
    { const char *t = getenv("LAUNCHER_SHOT"); if (t) { int c = atoi(t); if (c >= 0 && c < NCAT) { cat = c; build_list(); } } }   /* tests */
    if (getenv("LAUNCHER_ASK_QUIT")) ask_quit();                                               /* tests: the quit question open */
    { const char *t = getenv("LAUNCHER_PLAY"); if (t) for (int i = 0; i < NGAMES; i++) if (!strcmp(games[i].id, t)) play(i, 0); }   /* tests */

    Uint32 shot_at = getenv("LAUNCHER_SHOT_FILE") ? SDL_GetTicks() + 1500 : 0;
    while (!quit) {
        if (running_game >= 0) {                                              /* a game is on: wait, then come back */
            SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) {}
            bool any = false; for (int k = 0; k < nprocs; k++) any |= pf_running(&procs[k]);
            static Uint32 gone_at;                                            /* when the watched copies ended (0: running) */
            if (any) gone_at = 0;
            else {                                                            /* ended, or restarted as a new copy (Windows): watch that one */
                if (!gone_at) gone_at = SDL_GetTicks() | 1;
                const int n = pf_adopt_by_exe(S[running_game].exe, procs, 3);
                if (n > 0) { nprocs = n; gone_at = 0; fprintf(stderr, "[LAUNCHER] %s restarted itself: watching the new copy\n", games[running_game].title); }
                else if (SDL_TICKS_PASSED(SDL_GetTicks(), gone_at + 1500)) { gone_at = 0; running_game = -1; scan_all(); SDL_ShowWindow(win); SDL_RaiseWindow(win); }
            }
            SDL_Delay(200); continue;
        }
        SDL_Event e;
        nk_input_begin(ctx);
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) ask_quit();
            else if (e.type == SDL_CONTROLLERDEVICEADDED) SDL_GameControllerOpen(e.cdevice.which);
            if (dlg == DLG_PATH) {
                if (e.type == SDL_TEXTINPUT) { const size_t l = strlen(e.text.text); if (path_len + l < sizeof path_buf - 1) { memcpy(path_buf + path_len, e.text.text, l + 1); path_len += (int)l; } }
                else if (e.type == SDL_KEYDOWN) {
                    if (e.key.keysym.sym == SDLK_BACKSPACE && path_len) { do path_len--; while (path_len && (path_buf[path_len] & 0xC0) == 0x80); path_buf[path_len] = 0; }
                    else if (e.key.keysym.sym == SDLK_RETURN) { if (path_for) snprintf(C.games_dir, sizeof C.games_dir, "%s", path_buf); else snprintf(C.rom_dir, sizeof C.rom_dir, "%s", path_buf); cfg_save(); scan_all(); dlg = DLG_NONE; SDL_StopTextInput(); }
                    else if (e.key.keysym.sym == SDLK_ESCAPE) { dlg = DLG_NONE; SDL_StopTextInput(); }
                }
                continue;
            }
            if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                const SDL_Keycode s = e.key.keysym.sym;
                if (s == SDLK_F11) { set_fullscreen(!C.fullscreen); continue; }
                if (s == SDLK_F2 && dlg == DLG_NONE) { choose_folder(); continue; }
                if (s == SDLK_F3 && dlg == DLG_NONE) { locate_program(); continue; }
                if (s == SDLK_F5 && SDL_AtomicGet(&up_state) == UP_NEWER) { pf_open_url(up_url); continue; }
            }
            if (e.type == SDL_CONTROLLERBUTTONDOWN && dlg == DLG_NONE) {
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_Y) { ecm_padmode = 1; choose_folder(); continue; }
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_X && SDL_AtomicGet(&up_state) == UP_NEWER) { pf_open_url(up_url); continue; }
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_START) { ecm_padmode = 1; if (cat != CAT_SETTINGS && focus) play_selected(); continue; }
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) { ask_quit(); continue; }
            }
            const int k = ecm_key(&e);
            if (k == ECM_CLOSE && e.type == SDL_CONTROLLERBUTTONDOWN) continue;     /* (R3 / Start: not the menu's close here) */
            if (k >= 0) nav(k);
            nk_sdl_handle_event(&e);
        }
        nk_input_end(ctx);
        if (ecm_rep >= 0 && SDL_TICKS_PASSED(SDL_GetTicks(), ecm_rep_t)) { nav(ecm_rep); ecm_rep_t = SDL_GetTicks() + 110; }

        ecm_ctx = ctx; ecm_rescale(ctx, win, true, false);
        int ww, wh; SDL_GetWindowSize(win, &ww, &wh);
        nk_style_push_style_item(ctx, &ctx->style.window.fixed_background, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
        nk_style_push_vec2(ctx, &ctx->style.window.padding, nk_vec2(0, 0));
        nk_style_push_float(ctx, &ctx->style.window.border, 0);
        if (nk_begin(ctx, "launcher", nk_rect(0, 0, (float)ww, (float)wh), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BACKGROUND | NK_WINDOW_NO_INPUT)) {
            nk_window_set_bounds(ctx, "launcher", nk_rect(0, 0, (float)ww, (float)wh));
            cv = ecm_cv = nk_window_get_canvas(ctx);
            draw_screen(ww, wh);
        }
        nk_end(ctx);
        nk_style_pop_float(ctx); nk_style_pop_vec2(ctx); nk_style_pop_style_item(ctx);
        int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
        glViewport(0, 0, dw, dh); glClearColor(0.04f, 0.05f, 0.07f, 1); glClear(GL_COLOR_BUFFER_BIT);
        nk_sdl_render(NK_ANTI_ALIASING_ON);
        if (shot_at && SDL_TICKS_PASSED(SDL_GetTicks(), shot_at)) {          /* tests: LAUNCHER_SHOT_FILE=<x.ppm>, the screen after 1.5 s */
            unsigned char *px = malloc((size_t)dw * dh * 3);
            if (px) { glReadPixels(0, 0, dw, dh, GL_RGB, GL_UNSIGNED_BYTE, px); FILE *f = fopen(getenv("LAUNCHER_SHOT_FILE"), "wb");
                if (f) { fprintf(f, "P6\n%d %d\n255\n", dw, dh); for (int y = dh - 1; y >= 0; y--) fwrite(px + (size_t)y * dw * 3, 1, (size_t)dw * 3, f); fclose(f); } free(px); }
            quit = true;
        }
        SDL_GL_SwapWindow(win);
    }
    cfg_save();
    nk_sdl_shutdown();
    SDL_GL_DeleteContext(gl); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
