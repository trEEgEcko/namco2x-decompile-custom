/*
 * s21_rec.c -- a played session, recorded and replayed exactly (Starblade's own: the Super 22 games' is engine/ss22_run.c).
 *
 * A window session writes solvalou_session.rec as it plays: the NVRAM it started from, then a line whenever what the board sees at the
 * start of a frame changes -- the cabinet inputs (s21_inputs) and the picture size the DSPs' view is made for (widescreen changes the
 * 3D maths). The lifted program is deterministic, so a replay that applies the same lines at the same frames reaches any frame exactly.
 *   On a crash (the first trap: engine/lift_cpu.c rr_crash_hook) the recording is copied to crash.rec beside the log; F9 copies it to
 *   captures/capture_<frame>.rec. --replay FILE replays one: headless (tests: straight to the crash), or in a window, where it runs
 *   fast to 10 seconds before the recording's end and then hands the player the cabinet ("Jump to crash.bat").
 *
 *   S21REC 1
 *   NV <0x2000 bytes, hex>
 *   I <frame> <s21_inputs, hex>
 *   V <frame> <width> <height>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "s21_board.h"
#include "s21_io.h"
#include "s21_rec.h"

static FILE *rec; static char rec_name[260];
static s21_inputs rec_in; static int rec_w = -1, rec_h = -1, rec_lines;

static void hex(FILE *f, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) fprintf(f, "%02X", b[i]); }
static bool unhex(const char *s, void *p, size_t n)
{
    uint8_t *b = p;
    for (size_t i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2X", &v) != 1) return false; b[i] = (uint8_t)v; }
    return true;
}

static void rec_close(void) { if (rec) { fclose(rec); rec = NULL; } }
bool s21_rec_start(const char *path)
{
    snprintf(rec_name, sizeof rec_name, "%s", path);
    {   /* the last session kept as <name>.prev.rec: a quick restart does not lose the long game before it */
        char prev[300]; const size_t n = strlen(path);
        snprintf(prev, sizeof prev, "%.*s.prev.rec", (int)(n > 4 && !strcmp(path + n - 4, ".rec") ? n - 4 : n), path);
        remove(prev); rename(path, prev);
    }
    if (!(rec = fopen(path, "w"))) return false;
    atexit(rec_close);
    fprintf(rec, "S21REC 1\nNV "); hex(rec, g_s21.nvram, sizeof g_s21.nvram); fprintf(rec, "\n");
    memset(&rec_in, 0xA5, sizeof rec_in); rec_w = rec_h = -1;
    return true;
}

void s21_rec_frame(int f, int w, int h)
{
    if (!rec) return;
    s21_inputs in; s21_io_get_inputs(&in);
    if (memcmp(&in, &rec_in, sizeof in)) { rec_in = in; fprintf(rec, "I %d ", f); hex(rec, &in, sizeof in); fprintf(rec, "\n"); rec_lines++; }
    if (w != rec_w || h != rec_h) { rec_w = w; rec_h = h; fprintf(rec, "V %d %d %d\n", f, w, h); rec_lines++; }
    if (f % 120 == 0) fflush(rec);
}

bool s21_rec_copy(const char *dst)
{
    if (!rec) return false;
    fflush(rec);
    FILE *a = fopen(rec_name, "rb"), *b = a ? fopen(dst, "wb") : NULL;
    if (!b) { if (a) fclose(a); return false; }
    char buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b);
    fclose(a); fclose(b);
    return true;
}

/* ---------------- the replay ---------------- */
typedef struct { int f; char kind; s21_inputs in; int w, h; } rep_line;
static rep_line *rl; static int nrl, at, last_f = -1;

int s21_rep_open(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    static char line[0x2000 * 2 + 64];
    int ver = 0;
    if (!fgets(line, sizeof line, f) || sscanf(line, "S21REC %d", &ver) != 1 || ver != 1) { fclose(f); return -1; }
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "NV ", 3)) { if (!unhex(line + 3, g_s21.nvram, sizeof g_s21.nvram)) { fclose(f); return -1; } continue; }
        rep_line r; memset(&r, 0, sizeof r); int p = 0;
        if (line[0] == 'I' && sscanf(line, "I %d %n", &r.f, &p) == 1 && unhex(line + p, &r.in, sizeof r.in)) r.kind = 'I';
        else if (sscanf(line, "V %d %d %d", &r.f, &r.w, &r.h) == 3) r.kind = 'V';
        else continue;
        if (!(nrl & 1023)) rl = realloc(rl, (nrl + 1024) * sizeof *rl);
        rl[nrl++] = r; if (r.f > last_f) last_f = r.f;
    }
    fclose(f);
    return last_f;
}

bool s21_rep_apply(int f, int *w, int *h)
{
    static int vw = 496, vh = 480;
    while (at < nrl && rl[at].f <= f) {
        if (rl[at].kind == 'I') s21_io_set_inputs(&rl[at].in);
        else { vw = rl[at].w; vh = rl[at].h; }
        at++;
    }
    *w = vw; *h = vh;
    return f <= last_f;
}
