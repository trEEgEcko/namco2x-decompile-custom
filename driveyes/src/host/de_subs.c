/*
 * de_subs.c -- Driver's Eyes in English: every Japanese caption of the three screens, drawn in English in its place (the sprites are
 * found and set aside in src/video/s21_video.c; this file is the table and the lettering). Off with the Cabinet page's "Text" row
 * (de_english = 0) or DE_JAPANESE=1. Keys are the DE_CAPDUMP names (a hash of the sprite's tiles).
 *
 * Lettering: Segoe UI Bold (Arial Bold, DejaVu Sans Bold elsewhere), baked by Nuklear's stb_truetype at even sizes, one pen, no
 * smoothing (the Japanese has none) -- the largest size whose lines fit the Japanese's box; each line centred.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "eng_ui.h"
#include "eng_nk.h"
#include "s21_video.h"

static const s21_caption tab[] = {
    /* centre: the cockpit tour (attract) */
    { 0x89F0485F, 0, 0, 0, 0, 0, "SPEEDOMETER" },
    { 0xA6017BD3, 0, 0, 0, 0, 0, "TACHOMETER" },
    { 0xC8D7EFE0, 0, 0, 0, 0, 0, "SELECT SWITCH" },
    { 0xF96B310C, 0, 0, 0, 0, 0, "GEAR LEVER" },
    { 0xF062EDB7, 0, 0, 0, 0, 0, "CLUTCH" },
    { 0x2DF63B0A, 0, 0, 0, 0, 0, "BRAKE" },
    { 0x02508F83, 0, 0, 0, 0, 0, "ACCELERATOR" },
    /* centre: HOW TO SELECT, Select 1, Select 2 (each page two sprites) */
    { 0x62BF3A16, 1, 0, 0, 0, 0, "Choose a class and|a gearbox, one after the other." },
    { 0xBE737EA0, 1, 0, 0, 0, 0, "" },
    { 0x476EF032, 2, 0, 0, 0, 0, "SELECT 1|First, choose|your class." },
    { 0x3BB57007, 2, 0, 0, 0, 0, "" },
    { 0xB2659772, 3, 0, 0, 0, 0, "SELECT 2|Next, choose|your gearbox." },
    { 0x8A28E2A3, 3, 0, 0, 0, 0, "" },
    /* centre: the class and gearbox screens */
    { 0x37BF1CBF, 0, 0, 0, 0, 0, "CHOOSE YOUR CLASS" },
    { 0x43BBFC84, 0, 0, 0, 0, 0, "CHOOSE YOUR GEARBOX" },
    { 0xB4EEF84A, 0, 132, 4, 58, 38, "EASY" },                         /* NOVICE [初級] CLASS */
    { 0xB09A2FE8, 0, 132, 4, 58, 38, "HARD" },                         /* SUPER [上級] CLASS */
    { 0xB77C8192, 0, 6, 22, 132, 38, "For beginners|Learn to drive" },  /* LAPS / 初心者向け / 操縦に慣れろ */
    { 0x9A425163, 0, 6, 22, 132, 38, "For experts|Go for 1st place" },  /* LAPS / 上級者向け / 1位を目指せ */
    /* centre: the race */
    { 0xDA6DD157, 0, 0, 0, 0, 0, "WRONG WAY" },
    /* left screen: the seat adjuster, the novice class */
    { 0x6C10995D, 4, 0, 0, 0, 0, "*SEAT ADJUSTER" },
    { 0x172FD2AA, 4, 0, 0, 0, 0, "" },
    { 0x9BEC296F, 0, 0, 150, 114, 51, "Unlocks the|seat to|move it." },
    { 0x79A6BF50, 0, 0, 150, 114, 35, "Locks the|seat." },
    { 0x36E1F28F, 0, 133, 0, 74, 27, "EASY" },                         /* NOVICE [初級] CLASS (side screens) */
    { 0x06FB7F23, 0, 0, 0, 0, 0, "Set up for beginners:" },
    { 0x730C7D91, 0, 0, 0, 0, 0, "pass as many cars as you can." },
    { 0xBC95BD6B, 0, 0, 0, 0, 0, "6-speed automatic gearbox." },
    { 0xF3F38D87, 0, 0, 0, 0, 0, "No clutch pedal|or gear lever|to use." },
    /* right screen: the select switch, the super class */
    { 0xE9BFFCBF, 7, 0, 0, 0, 0, "*SELECT SWITCH" },
    { 0xCAA946FB, 7, 0, 0, 0, 0, "" },                                 /* its last kana */
    { 0x910B00A3, 0, 132, 0, 74, 27, "HARD" },                         /* SUPER [上級] CLASS (side screens) */
    { 0x47E69203, 5, 0, 0, 0, 0, "For experts: set up for over|300 km/h, at high speed.|Start from the back of the grid|and go for 1st (WINNER)." },
    { 0x0286AD09, 5, 0, 0, 0, 0, "" },
    { 0x3AFB7D16, 6, 0, 0, 0, 0, "Closer to a real car: a 6-speed|manual gearbox, with the clutch." },
    { 0x9A217582, 6, 0, 0, 0, 0, "" },
    { 0xC22D5E5F, 0, 0, 0, 0, 0, "Uses the clutch pedal|and gear lever." },
};
#define NTAB ((int)(sizeof tab / sizeof tab[0]))

static int english = 1;
void de_subs_set(int on) { english = on; }
static const s21_caption *find(unsigned key)
{
    if (!english) return NULL;
    for (int i = 0; i < NTAB; i++) if (tab[i].key == key) return &tab[i];
    return NULL;
}

/* ---- the lettering ---- */
#define NSIZE 24                                         /* 8, 10, .. 54 px */
static struct nk_font_atlas fatlas;
static struct nk_font *fsize[NSIZE];
static uint8_t *fimg; static int fimg_w, font_state;
static int font_load(void)
{
    if (font_state) return font_state > 0;
    font_state = -1;
    const char *paths[7] = { getenv("DE_SUBFONT"), NULL, NULL, "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
                             "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf", NULL };
    static char p1[600], p2[600]; const char *wd = getenv("WINDIR");
    if (wd) { snprintf(p1, sizeof p1, "%s\\Fonts\\segoeuib.ttf", wd); snprintf(p2, sizeof p2, "%s\\Fonts\\arialbd.ttf", wd); paths[1] = p1; paths[2] = p2; }
    const char *use = NULL;
    for (int i = 0; i < 6 && !use; i++) if (paths[i] && *paths[i]) { FILE *f = fopen(paths[i], "rb"); if (f) { fclose(f); use = paths[i]; } }
    if (!use) { fprintf(stderr, "[SUB] no bold font found: the Japanese stays\n"); return 0; }
    nk_font_atlas_init_default(&fatlas);
    nk_font_atlas_begin(&fatlas);
    for (int i = 0; i < NSIZE; i++) {
        struct nk_font_config cfg = nk_font_config((float)(8 + 2 * i));
        cfg.oversample_h = 1; cfg.oversample_v = 1; cfg.pixel_snap = nk_true; cfg.coord_type = NK_COORD_PIXEL;
        cfg.range = nk_font_default_glyph_ranges();
        if (!(fsize[i] = nk_font_atlas_add_from_file(&fatlas, use, (float)(8 + 2 * i), &cfg))) { fprintf(stderr, "[SUB] cannot read %s\n", use); return 0; }
    }
    int w = 0, h = 0;
    const void *img = nk_font_atlas_bake(&fatlas, &w, &h, NK_FONT_ATLAS_ALPHA8);
    if (!img || !(fimg = malloc((size_t)w * (size_t)h))) return 0;
    memcpy(fimg, img, (size_t)w * (size_t)h); fimg_w = w;
    nk_font_atlas_end(&fatlas, nk_handle_id(0), NULL);
    font_state = 1;
    fprintf(stderr, "[SUB] English drawn in the game with %s\n", use);
    return 1;
}
static int text_w(const struct nk_font *f, const char *s, int n)
{
    float w = 0;
    for (int i = 0; i < n; i++) { const struct nk_font_glyph *g = nk_font_find_glyph(f, (nk_rune)(uint8_t)s[i]); if (g) w += g->xadvance; }
    return (int)(w + 0.99f);
}
static int line_h(const struct nk_font *f) { return (int)(f->info.ascent - f->info.descent + 0.99f); }
static void put(const struct nk_font *f, const char *s, int n, int x, int y, uint16_t pen, uint16_t *bm, int stride, int bx0, int by0, int bx1, int by1)
{
    float px = (float)x;
    for (int i = 0; i < n; i++) {
        const struct nk_font_glyph *g = nk_font_find_glyph(f, (nk_rune)(uint8_t)s[i]);
        if (!g) continue;
        const int gx = (int)(px + g->x0), gy = y + (int)g->y0, gw = (int)(g->u1 - g->u0), gh = (int)(g->v1 - g->v0);
        for (int v = 0; v < gh; v++) for (int u = 0; u < gw; u++) {
            const int X = gx + u, Y = gy + v;
            if (X < bx0 || X > bx1 || Y < by0 || Y > by1) continue;
            if (fimg[(size_t)((int)g->v0 + v) * (size_t)fimg_w + (size_t)((int)g->u0 + u)] >= 110) bm[Y * stride + X] = pen;
        }
        px += g->xadvance;
    }
}
static void draw(const char *text, uint16_t *bm, int stride, int x0, int y0, int x1, int y1, const uint16_t *pens, int npens)
{
    if (!font_load()) return;
    const char *ln[16]; int len[16], n = 0;
    for (const char *p = text; n < 16; ) { const char *e = strchr(p, '|'); ln[n] = p; len[n] = e ? (int)(e - p) : (int)strlen(p); n++; if (!e) break; p = e + 1; }
    const int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
    int k = 0;                                           /* the largest size that fits (the lines may run 6 px past the box's height) */
    for (int i = NSIZE - 1; i >= 0; i--) {
        bool ok = n * line_h(fsize[i]) <= bh + 6;
        for (int j = 0; j < n && ok; j++) if (text_w(fsize[i], ln[j], len[j]) > bw) ok = false;
        if (ok) { k = i; break; }
    }
    const struct nk_font *f = fsize[k];
    const int lh = line_h(f), top = y0 + (bh - n * lh) / 2;
    for (int j = 0; j < n; j++) {
        const int w = text_w(f, ln[j], len[j]);
        put(f, ln[j], len[j], x0 + (bw - w) / 2, top + j * lh, pens[j < npens ? j : npens - 1], bm, stride, x0, y0 - 3 < 0 ? 0 : y0 - 3, x1, y1 + 3 > S21_H - 1 ? S21_H - 1 : y1 + 3);
    }
}

void de_subs_init(void) { s21_caption_find = find; s21_caption_draw = draw; }
