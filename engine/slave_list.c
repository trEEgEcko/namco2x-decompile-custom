/*
 * slave_list.c -- the SLAVE DSP's job: walk the master DSP's display list in
 * polygon RAM and hand every primitive to the geometry stage (geo_hw.c).
 *
 * One walker for both boards (namcos22_v.cpp simulate_slavedsp). Record
 * layout, from tools/pc_geo_fixed.py (byte-exact vs MAME):
 *   len 0x15  bb0003  viewport: zoom = dspfloat(src[6]),
 *                     view[row][col] = q15(src[0x0c + col*3 + row])
 *   len 0x10  233002  object shift / cz adjust (System 22: + object flags)
 *   len 0x0a  300000  view transform: view[row][col] = q15(src[1+col*3+row])
 *   len 0x0d  200002  primitive (code 0x5 or >= 0x45):
 *                     m[row][col] = q15(src[1+col*3+row])
 *                     t = sext24(src[0xa..0xc])
 *                     combined = (m . view) >> 15, t' = (t . view) >> 15
 * Moved here from src/framedump.c unchanged, apart from the board settings.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "eng.h"
#include "geo_hw.h"
#include "slave_list.h"

extern int g_objlog_on, g_objlog_gate;                          /* ENG_OBJLOG: geo_hw.c prints the quads while it is set (defined in geo_hw.c) */
static int32_t sext_n(uint32_t v, int bits)
{
    uint32_t m = 1u << (bits - 1);
    v &= (1u << bits) - 1u;
    return (int32_t)((v ^ m) - m);
}

static int32_t q15v(uint32_t v) { return sext_n(v & 0xffff, 16); }

/* namcos22_v.cpp:699 dspfloat, as a float (the clip window needs the real
 * value, not the mantissa/shift pair the projection uses). */
static float dspfloatf(uint32_t v)
{
    float mant = (float)sext_n(v & 0xffff, 16);
    int exp = (int)((v >> 16) & 0x3f);
    while (exp < 0x2e) { mant /= 2.0f; exp++; }
    return mant;
}

/* GeoFixed._reflectq: mirror the view by negating a COLUMN of the matrix. */
static void reflectq(int32_t m[3][3], int reflection)
{
    if (reflection & 0x10) for (int r = 0; r < 3; r++) m[r][0] = -m[r][0];
    if (reflection & 0x20) for (int r = 0; r < 3; r++) m[r][1] = -m[r][1];
}

int eng_walk_list(eng_word_fn pw, const eng_list_cfg *cfg, geo_quad_cb cb, void *user)
{
    /* ---- camera state, persistent across records ---- */
    int32_t viewq[3][3] = {{0x7FFF,0,0},{0,0x7FFF,0},{0,0,0x7FFF}};
    int have_view = 0;                 /* oracle: `if not hasattr(self,"viewq")` */
    int32_t zoom_mant = 0x7FFF; int zoom_shift = 15;
    int32_t vx = 0, vy = 0;
    int32_t absolute_priority = 0, objectshift = 0, cz_adjust = 0;
    int reflection = 0, cullflip = 0;
    int32_t amb_fx = 0, pow_fx = 0, light_fx[3] = {0, 0, 0};
    float cl = 0, cr = 0, cu = 0, cd = 0; int have_clip = 0;

    /* Fixed list head (simulate_slavedsp): Super 22 starts at 0x304, System 22
     * at 0x2FF. Deriving it from a pointer word and skipping an FFFE prologue
     * (what this once did) is not what the hardware does. */
    int src = cfg->head;
    int objectflags = 0;

    int guard = 0, prims = 0;
    while (guard++ < 4096) {
        uint32_t code = pw(src) & 0xFFFF;
        uint32_t len  = pw(src + 1) & 0xFFFF;
        if (code == 0xFFF8 && cfg->pdp_in_list) {      /* MAME: pdp_handle_commands(index - 2); src += 0x56; continue */
            cfg->pdp_in_list(src);
            src += 2 + 0x56;
            continue;
        }
        const int p = src + 2;                        /* payload base */

        if (len == 0x15) {                            /* bb0003: viewport */
            absolute_priority = (int32_t)((pw(p + 3) >> 16) & 0xffff);
            vx = sext_n((pw(p + 5) >> 16) & 0xffff, 12);
            vy = sext_n( pw(p + 5)        & 0xffff, 12);
            uint32_t z = pw(p + 6);
            zoom_mant = sext_n(z & 0xffff, 16);
            { int e = (int)((z >> 16) & 0x3f); int sh = 0x2e - e;
              zoom_shift = sh < 0 ? 0 : sh; }
            amb_fx = (int32_t)((pw(p + 1) >> 16) & 0xffff);
            pow_fx = (int32_t)( pw(p + 1)        & 0xffff);
            for (int k = 0; k < 3; k++) light_fx[k] = q15v(pw(p + 2 + k));
            {   /* scene clip window, and the reflection swaps that go with it */
                float zf = dspfloatf(z);
                /* WHOLE PIXELS, as MAME (namcos22.h: int m_camera_vl/vr/vu/vd; rr_video.c does the same): the half-pixel offset is
                 * truncated here, not after adding the centre. Kept as floats, cx + vl truncated a pixel lower on the left and top --
                 * a sub-window (Ridge Racer 2's / Rave Racer's rear-view mirror) spilled one pixel past its frame on those sides. */
                cl = (float)(int32_t)(dspfloatf(pw(p + 8)) * zf - 0.5f);   /* vl = src[8] */
                cr = (float)(int32_t)(dspfloatf(pw(p + 7)) * zf - 0.5f);   /* vr = src[7] */
                cu = (float)(int32_t)(dspfloatf(pw(p + 9)) * zf - 0.5f);
                cd = (float)(int32_t)(dspfloatf(pw(p + 10)) * zf - 0.5f);
            }
            reflection = (int)((pw(p + 2) >> 16) & 0x30);
            cullflip   = (reflection == 0x10 || reflection == 0x20);
            if (reflection & 0x10) { float t2 = cl; cl = cr; cr = t2; }
            if (reflection & 0x20) { float t2 = cu; cu = cd; cd = t2; }
            have_clip = 1;
            for (int col = 0; col < 3; col++)
                for (int row = 0; row < 3; row++)
                    viewq[row][col] = q15v(pw(p + 0x0c + col * 3 + row));
            reflectq(viewq, reflection);
            { static double yaw = -1e9; if (yaw < -1e8) { const char *e = getenv("ENG_VIEWYAW"); yaw = e ? atof(e) * 3.14159265358979 / 180.0 : 0; }
              /* ENG_VIEWYAW=degrees: the camera turned about the vertical axis (Ridge Racer Full Scale's side screens: a copy of the centre
               * board's picture, one screen to the left or right). camera = point x viewq, so viewq x Ry */
              if (yaw != 0) { const double c = cos(yaw), s = sin(yaw);
                  for (int r = 0; r < 3; r++) { const double x = viewq[r][0], z = viewq[r][2];
                      viewq[r][0] = (int32_t)lround(x * c - z * s); viewq[r][2] = (int32_t)lround(x * s + z * c); } } }
            { static int vl = -1; static unsigned n; if (vl < 0) vl = getenv("ENG_VIEWLOG") != NULL;   /* ENG_VIEWLOG=1 (tests): each viewport record */
              if (vl && n++ < 400) fprintf(stderr, "[VIEW] vx %d vy %d zoom %d>>%d clip l %.0f r %.0f u %.0f d %.0f refl %X m0 %d %d %d\n", (int)vx, (int)vy,
                                         (int)zoom_mant, zoom_shift, cl, cr, cu, cd, reflection, (int)viewq[0][0], (int)viewq[0][1], (int)viewq[0][2]); }
            have_view = 1;
            cz_adjust = objectshift = 0;   /* viewport resets the shift group */
            objectflags = 0;
        } else if (len == 0x10) {                     /* 233002: object shift */
            cz_adjust   = (int32_t)(pw(p + 1) & 0xffffff);
            objectshift = (int32_t)(pw(p + 2) & 0xffffff);
            if (cfg->s22_objectflags) objectflags = (int)((pw(p + 3) >> 21) & 7);
        } else if (len == 0x0a) {                     /* 300000: view xform */
            for (int col = 0; col < 3; col++)
                for (int row = 0; row < 3; row++)
                    viewq[row][col] = q15v(pw(p + 1 + col * 3 + row));
            reflectq(viewq, reflection);
            { static double yaw = -1e9; if (yaw < -1e8) { const char *e = getenv("ENG_VIEWYAW"); yaw = e ? atof(e) * 3.14159265358979 / 180.0 : 0; }
              /* ENG_VIEWYAW=degrees: the camera turned about the vertical axis (Ridge Racer Full Scale's side screens: a copy of the centre
               * board's picture, one screen to the left or right). camera = point x viewq, so viewq x Ry */
              if (yaw != 0) { const double c = cos(yaw), s = sin(yaw);
                  for (int r = 0; r < 3; r++) { const double x = viewq[r][0], z = viewq[r][2];
                      viewq[r][0] = (int32_t)lround(x * c - z * s); viewq[r][2] = (int32_t)lround(x * s + z * c); } } }
            { static int vl = -1; static unsigned n; if (vl < 0) vl = getenv("ENG_VIEWLOG") != NULL;   /* ENG_VIEWLOG=1 (tests): each viewport record */
              if (vl && n++ < 400) fprintf(stderr, "[VIEW] vx %d vy %d zoom %d>>%d clip l %.0f r %.0f u %.0f d %.0f refl %X m0 %d %d %d\n", (int)vx, (int)vy,
                                         (int)zoom_mant, zoom_shift, cl, cr, cu, cd, reflection, (int)viewq[0][0], (int)viewq[0][1], (int)viewq[0][2]); }
            have_view = 1;
        } else if (len == 0x0d) {                     /* 200002: primitive */
            if ((code == 0x5 || code >= 0x45) && have_view) {
                int32_t m[3][3], t[3];
                for (int col = 0; col < 3; col++)
                    for (int row = 0; row < 3; row++)
                        m[row][col] = q15v(pw(p + 1 + col * 3 + row));
                for (int k = 0; k < 3; k++)
                    t[k] = sext_n(pw(p + 0x0a + k), 24);

                geo_view gv;
                memset(&gv, 0, sizeof gv);
                for (int r = 0; r < 3; r++)
                    for (int c = 0; c < 3; c++)
                        gv.m[r][c] = (int32_t)(((int64_t)m[r][0] * viewq[0][c] +
                                                (int64_t)m[r][1] * viewq[1][c] +
                                                (int64_t)m[r][2] * viewq[2][c]) >> 15);
                { static int q15 = -1; if (q15 < 0) { const char *e = getenv("ENG_GEO_Q15"); q15 = e && *e == '1'; }   /* ENG_GEO_Q15=1: Q15 only, as before */
                  gv.mh_on = !q15 && !cfg->geo_q15;
                  for (int r = 0; r < 3; r++)                 /* and at full precision (geo_hw.h mh): MAME's float product */
                      for (int c = 0; c < 3; c++)
                          gv.mh[r][c] = (int64_t)m[r][0] * viewq[0][c] + (int64_t)m[r][1] * viewq[1][c] + (int64_t)m[r][2] * viewq[2][c];
                  gv.th_on = gv.mh_on;                        /* the translation too, not floored to a unit first */
                  for (int c = 0; c < 3; c++)
                      gv.th[c] = ((int64_t)t[0] * viewq[0][c] + (int64_t)t[1] * viewq[1][c] + (int64_t)t[2] * viewq[2][c]) * 32768; }
                for (int c = 0; c < 3; c++)
                    gv.t[c] = (int32_t)(((int64_t)t[0] * viewq[0][c] +
                                         (int64_t)t[1] * viewq[1][c] +
                                         (int64_t)t[2] * viewq[2][c]) >> 15);
                gv.zoom_mant = zoom_mant; gv.zoom_shift = zoom_shift;
                gv.vx = vx; gv.vy = vy;
                gv.objectshift = objectshift;
                gv.cz_adjust = cz_adjust;
                gv.cl = cl; gv.cr = cr; gv.cu = cu; gv.cd = cd;
                gv.have_clip = have_clip;
                gv.absolute_priority = absolute_priority;
                gv.cullflip = cullflip;
                memcpy(gv.viewq, viewq, sizeof viewq);
                gv.light[0] = light_fx[0]; gv.light[1] = light_fx[1];
                gv.light[2] = light_fx[2];
                gv.ambient = amb_fx; gv.power = pow_fx;
                gv.objectflags = objectflags;
                geo_hw_set_view(&gv);
                g_bbox_cur = (int)code;
                { static int olog = -2; if (olog == -2) { const char *e = getenv("ENG_OBJLOG"); olog = e ? (int)strtol(e, NULL, 0) : -1; }
                  if (g_objlog_gate && (olog == (int)code || olog == 0)) {     /* ENG_OBJLOG=<code>: that model's record and every quad it gives; 0 = every model */
                      fprintf(stderr, "[OBJ] code %d t %d %d %d  ap %d objshift %06X cz %06X\n", (int)code, gv.t[0], gv.t[1], gv.t[2],
                              absolute_priority, (unsigned)objectshift & 0xFFFFFF, (unsigned)cz_adjust & 0xFFFFFF);
                      { static int raw = -1; if (raw < 0) raw = getenv("ENG_OBJRAW") != NULL;   /* ENG_OBJRAW: the record's own m and t, and the view matrix */
                        if (raw) fprintf(stderr, "[OBJRAW] code %d m %d %d %d / %d %d %d / %d %d %d  t %d %d %d  view %d %d %d / %d %d %d / %d %d %d at %d\n", (int)code,
                            m[0][0], m[0][1], m[0][2], m[1][0], m[1][1], m[1][2], m[2][0], m[2][1], m[2][2], t[0], t[1], t[2],
                            viewq[0][0], viewq[0][1], viewq[0][2], viewq[1][0], viewq[1][1], viewq[1][2], viewq[2][0], viewq[2][1], viewq[2][2], src); }
                      g_objlog_on = 1;
                  } }
                geo_hw_object((int32_t)code, cb, user);
                g_objlog_on = 0;
                g_bbox_cur = -1;
                objectflags &= ~2;             /* blit_polyobject: per object */
                prims++;
            }
        } else {
            break;                                    /* unknown length */
        }

        /* The next record must follow IMMEDIATELY; anything else ends the
         * list (oracle: `if nxt != index + length + 2: break`). */
        int nxt = (int)(pw(src + len + 3) & 0x7FFF);
        if (nxt != src + (int)len + 4) break;
        src = nxt;
    }
    if (cfg->out_zoom_mant) { *cfg->out_zoom_mant = zoom_mant; *cfg->out_zoom_shift = zoom_shift;
                              *cfg->out_vx = vx; *cfg->out_vy = vy; }
    return prims;
}
