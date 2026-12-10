/*
 * s21_video.h -- Winning Run (Namco System 21): the picture -- the GPU's bitmap layer, the 3D rasteriser (namcos21_3d: flat quads,
 * back-face cull, per-quad average z in a 16-bit z buffer, depth cue by palette set, double-buffered) and their mixing, as MAME's
 * namcos21.cpp screen_update behaves (see s21_video.c). 496 x 480, palette-indexed, then RGB. The RAM lives in the board.
 */
#ifndef S21_VIDEO_H
#define S21_VIDEO_H
#include <stdint.h>
#include <stdbool.h>

#define S21_W 496
#define S21_H 480

/* one quad as the DSP subsystem hands it to the rasteriser (namcos21_3d blit_single_quad's input): screen x/y relative to the
 * centre, z codes, and the colour word (bits 0-7 colour, 8-14 code: bit 9 clear = the upper half of a 0x200 polygon palette) */
#ifndef S21_QUAD_DEFINED            /* the same definition is in src/dsp/s21_dsp.h, under the same guard */
#define S21_QUAD_DEFINED
typedef struct { int sx[4], sy[4], z[4]; uint16_t color; } s21_quad;
#endif

/* the board's RAM, all host-order u16: the palette (GPU 0x400000, 0x8000 words) and its ext word (0x410000); the bitmap's video RAM
 * (GPU 0xC00000: 0x80000 pens, 512 x 1024); video_on: the GPU C148's ext1 bit 1 */
void s21_video_bind(const uint16_t *pal, const uint16_t *palext, const uint8_t *vram, const int *video_on);
/* the bitmap's scroll through the frame: from screen line `line` on, x scroll xs (low 8 bits), y scroll ys (relative to that line) and
 * the colour bank the segment ended with; the board hands the visible frame's segments over at the end of its last visible line
 * (the video RAM is taken then too) */
typedef struct { int line; uint16_t xs, ys, color; } s21_bmseg;
void s21_video_bitmap_frame(const s21_bmseg *seg, int n);

bool s21_video_init(const char *romdir);

/* 3D: quads go into the WORK frame buffer; swap makes it the visible one and clears the next (the DSP subsystem calls it at the
 * point MAME's namcos21_dsp calls swap_and_clear_poly_framebuffer) */
void s21_video_quad(const s21_quad *q);
void s21_video_swap(void);

/* the frame, done at the end of each video frame (MAME's screen_update). `mode` is a set of outputs:
 *   S21_OUT_SW    the exact software picture (the oracle: 3D z-buffer rasteriser + mixing) into s21_video_rgb() / _pens(), 496x480
 *   S21_OUT_GL    the frame prepared for s21_video_draw_gl(): the 2D (bitmap, backdrop) mixed SYMBOLICALLY at board resolution --
 *                 per pixel what shows with no polygon there and what a polygon pixel becomes (kept, a shadow bank of its pen, or
 *                 a bitmap pen) -- and the palette
 *   S21_OUT_BOTH  both (the GL gate: the GL picture at 496x480 against the software one, same frame)
 * The software rasteriser runs only while s21_video_set_sw3d(true) (the default): the GL picture draws the quads itself. */
enum { S21_OUT_SW = 1, S21_OUT_GL = 2, S21_OUT_BOTH = 3 };
void s21_video_set_sw3d(bool on);
void s21_video_begin_frame(void);
void s21_video_end_frame(int mode);
const uint8_t *s21_video_rgb(void);            /* the last S21_OUT_SW frame, 496*480*3 */
const uint16_t *s21_video_pens(void);          /* the same as palette indices (the gate compares these too) */
bool s21_video_write_ppm(const char *path);

/* THE GL PICTURE (s21_video_gl.c), from the last S21_OUT_GL frame, into the picture rectangle (x, y, w, h: GL window coordinates,
 * bottom-left origin) of the current framebuffer, at that resolution: the quads through the shared engine rasteriser
 * (engine/quad_gl.c: flat colour, the hardware's per-quad z in a depth test) carrying their pen and z, then one GLSL pass that
 * does the board's mixing per output pixel (palette, shadows on the polygon's own pen) with the 2D layer
 * sampled sharp-bilinear (whole board pixels, crisp at any size; exactly the board's pixels at 496x480). Needs GLSL 1.10 and an
 * alpha + depth buffer; false = not available (the caller shows the software picture). */
bool s21_video_draw_gl(int x, int y, int w, int h);
/* EXPERIMENTAL widescreen: a rectangle wider than 4:3 shows the quads past the board's sides (the DSPs project for 496 pixels and
 * cull what is outside the board's view, so only polygons that straddle the edge appear there); the 2D stays in the 4:3 centre */
void s21_video_gl_wide(int on);
void s21_video_set_wide_extra(int e);         /* (the shared host's widescreen 2D: none on this board) */

/* diagnostics */
int s21_video_quads_last(void);                /* quads in the visible 3D frame */
const uint8_t *s21_video_layers(void);         /* per pixel, what drew it last: 0 backdrop, 1 the bitmap, 8 the 3D buffer */
#endif
