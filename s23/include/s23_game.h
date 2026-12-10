/* s23_game.h -- ONE GAME = ONE TABLE. The System 23 host in tc2/src is shared by every System 23 / Evolution 2 game (HARD RULE 3: settings and
 * small hooks, never copies). Time Crisis 2 fills it in src/s23_game.c, Crisis Zone in ../crszone/src/csz_game.c; each binary links one.
 * Everything a game differs in that the host must know is here: the ROM files, the board (System 23 or Evolution 2), the clocks, which
 * CPU interrupt pin each device drives. */
#ifndef S23_GAME_H
#define S23_GAME_H
#include <stdint.h>
#include <stddef.h>
#include "eng/romzip.h"
struct f2mc_cpu;
enum { S23_CTL_DEFAULT = 0, S23_CTL_BIKE = 2 };

/* the board's interrupt SOURCES (MAME namcos23.cpp MAIN_*_IRQ); each game's table says which Cause bit (IP2..IP7) a source drives */
enum { S23_SRC_VBLANK, S23_SRC_C361, S23_SRC_SUB, S23_SRC_C435, S23_SRC_C422, S23_SRC_C450, S23_SRC_C451, S23_SRC_RS232, S23_SRC_TIMER, S23_SRC_N };
#define S23_IP(n) (0x400u << (n))                 /* the CPU's IRQn pin = Cause.IP(n+2); the CP0 timer is IP7 = S23_IP(5) */

struct s23_sprite;                                /* (spr_wide, below; src/s23_frame.h) */
typedef struct {
    const char *title;                            /* "Time Crisis 2": windows, messages */
    const char *tag;                              /* "tc2": the cfg / backup / log file names */
    int cz_fog;                                   /* 1 = draw the C412 depth fog (CZ flag + PCZ table, Super 22's model: src/s23_render.c). Angler King on;
                                                   * TC2 asks for it too (frame 3720's forest) but stays off until checked (the author's 0.10) */
    int beam_plain;                               /* 1 = the beam counter (0x0682000A) reads as a plain line count, 0 where the picture enters vblank (as on
                                                   * Evolution 2), not MAME's line * 2 | vblank: Motocross Go!'s attract film decodes "while the count < 485"
                                                   * from just after vblank and waits at 520 for the wrap below 12 -- in MAME's format the count is already
                                                   * 960 there, nothing was ever decoded and the film stayed black (in MAME too) */
    int cmode1_over_text;                         /* 1 = a model polygon of colour mode 1 stays OVER the text layer (prioverchar 7: MAME's render_direct_poly
                                                   * rule, applied to models too): Motocross Go!'s attract film plays on the text layer and its letter masks
                                                   * (models 0x48DA/0x48DB, cmode 1) cover it -- under the redrawn text the film filled the whole screen */
    int uv_clamp;                                 /* 1 = GPU: a polygon's texel (plain, unfiltered) kept inside its own uv box -- the first texel and the last one
                                                   * its corners reach -- as the filters already do (500 GP: thin white lines and jagged white edges where the
                                                   * sky's pieces meet, at internal resolutions above 1x: the pixel centres along an edge stepped onto the next
                                                   * texel of the tile map, another picture) */
    int cmode_shift29;                            /* 1 = a model polygon's colour mode is type bits 29-30 (MAME up to 0.27x: >> 29), not 28-30 (MAME 0.286's
                                                   * fix for Motocross Go's Shinzo pilot, MT 09403). 500 GP's trackside jumbotrons (type A70934E0, models
                                                   * 10302-10863, the only ones with bit 29) are 8-bit pictures: read as 4-bit (+0xE0) they came out heat
                                                   * yellow / orange (MT 09461) */
    int direct_cmode1_over_text;                  /* 1 = a DIRECT quad of colour mode 1 stays over the text layer (prioverchar 7: MAME render_direct_poly's own
                                                   * rule, which its render_flush then overrides with 2). 500 GP's title: the (c) line, the namco logo and
                                                   * CREDIT are direct quads over the checkered text band; the band (a text-layer fade-in) covered them */
    int lit_raw_normal;                           /* 1 = a light-mode-3 normal is NOT normalised: its length is the brightness, 511 = 1 (MAME normalises it).
                                                   * Panic Park's stages bake their light into it: Electric Panic's wall panels carry normals 12 long (dark)
                                                   * and 128 / 256 long where the current runs (lit), as the arcade shows them; the characters' are ~511 */
    int uv_edge;                                  /* 1 = model polygons sample their texture range as written (no +0.5 texel, MAME's): Angler King's water seams */
    const char *subtitles;                        /* NULL, or the English subtitle table beside the game (src/s23_subs.c): Angler King's captions are pictures */
    int io_asca3;                                 /* 1 = the I/O board is an ASCA-3 / FCA-1 (Angler King: switches 0x6000-3, outputs 0x6004/5, rotary 0x6006/7) */
    int super23;                                  /* 1 = SUPER System 23 (Angler King): a write to 0x0100005C acknowledges the C361 (raster) interrupt */
    const char *window_title;                     /* "Time Crisis II" */
    const char *mame_set;                         /* "timecrs2": the set name the output protocol announces (recoil hooks key on it) */
    const char *zip_help;                         /* what the player must supply, for the missing-ROM message */
    const char *const *zips; int nzips;           /* the MAME zips searched (a split set keeps a device ROM in its own zip) */
    const eng_rom_t *chips; int nchips;           /* every ROM file: name, size, CRC (src/eng/romzip.c) */

    int twin;                                     /* 1 = a TWIN-CABINET game (Time Crisis 2: Left/Red + Right/Blue on the C422 RS-422 link): the menu's
                                                   * Cabinet choice (the I/O board's Link ID) and online play (src/s23_link.c) */
    int evo2;                                     /* 1 = System 23 EVOLUTION 2: the chips at +0x10000000, 29-bit decode, C450 DMA, IRQ status regs */
    const struct s23_gorgon_ops *gorgon;          /* Namco GORgON ("System 22.5": Rapid River, Final Furlong): &s23_gorgon (src/s23_gorgon.c, linked
                                                   * by those games only, so other games' builds and save states are untouched): System 23's chips
                                                   * at other addresses (folded), + sprites (C435 DMA in sprite mode, C404 sprite RAM) and the CZ RAM */
    uint32_t clock;                               /* the main CPU, Hz (cycles as MAME charges them) */
    uint32_t px_num, px_den;                      /* pixel clocks (25.6 MHz) per main cycle, exactly */
    uint32_t sub_div;                             /* main cycles per sub-CPU (H8/3002) state */
    uint32_t io_num, io_den;                      /* I/O board (H8/3334) states = main cycles * io_num / io_den */
    uint32_t c352_div;                            /* main cycles per C352 sample (88200 Hz) */
    uint32_t ip[S23_SRC_N];                       /* the Cause bit each source drives (0 = not wired) */
    int irq_prompt;                               /* 1 = an interrupt a device raises mid-slice is polled at once (MAME takes it at the next instruction);
                                                   * 0 = at the end of the slice, as Time Crisis 2's gates were measured with. Crisis Zone waits on ~550
                                                   * C450 DMA interrupts a frame: a slice's delay each (up to S23_SLICE instructions) halved its frame rate */

    /* the program images, made from the ROM files at start-up (tools/make_prog.py writes the same for the translators) */
    uint32_t boot_size;                           /* the boot ROM as the CPU sees it, ending at 0x1FFFFFFF (4 MB System 23, 8 MB Evolution 2) */
    int (*rom_boot)(const char *dir, uint8_t *dst);
    int (*rom_sub)(const char *dir, uint8_t *dst, size_t n);
    int (*rom_io)(const char *dir, uint8_t *dst, size_t n);
    uint32_t io_rom_size;                         /* how much of the I/O board's program its H8 maps */
    int no_direct_buf;                            /* 1 = the C435 direct buffer (S23 0x0CC00000) is not decoded: Rapid River (GORgON has none) */
    int direct_off_bit;                           /* 1 = a C435 direct quad whose colour word (d[2]) has bit 15 set is not drawn. Crisis Zone: its direct buffer
                                                   * (0x1CC00000, which MAME leaves unmapped) carries the attract demo's RULES panels ("PRESS PEDAL : GO&SHOOT",
                                                   * "OUT OF AMMO"...: bit 15 clear) beside a full-screen quad and two letterbox bars it keeps every frame with
                                                   * bit 15 set -- drawn, they covered the namco / GASHIN logos and the story's sky, which the arcade shows */
    int text_xscroll_from;                        /* optional: the text layer's x scroll only from this screen row down (0 = all rows,
                                                   * MAME). Crisis Zone 448: the zone select writes its bottom ticker's scroll for the whole
                                                   * picture (in vblank, no raster split) yet only the ticker moves on the arcade */
    int (*over_text_entry)(const void *entry);    /* optional, the same for one entry of the list (a s23_render_entry: src/s23_c435.h) -- 500 GP: the RESULT
                                                   * page's grade letter, an animated run of models, found by its spot */
    int (*over_text)(int model);                  /* optional: 1 = this model's polygons stay over the text layer (prioverchar 7, as an
                                                   * immediate's cmode 1). Crisis Zone: the HUD's bullet / life icons over the green bar (arcade footage) */
    int (*zbias_scale)(int model);                /* a model's polygons' z-bias word multiplied by this when sorting (NULL / 0 = 1, as MAME). Gunmen Wars:
                                                   * the blue suit-up's cheek plate 0x0AD7 (bias -0x320) sits on the same surface as the dark head layer;
                                                   * at x1 the two near-tie and the plate blinks out (black), x4 holds it as in the arcade footage. NOT global:
                                                   * x4 everywhere pulled the chest doors' frames (bias -5000) over the closed chest plate */
    int text_no_range;                            /* 1 = the C404's pen range (0x12..0x13) does not make text see-through, only the 0x14 nibble (Rapid River:
                                                   * range EC..EC hit the HOW TO PLAY banner's red, 0x7FEC -- see-through, scenery edges showing through it; the cabinet's is solid) */
    int (*depth_role)(int model);                 /* optional, with exact depth: 1 = the model owns its pixels against role 2; 2 = never in the pre-pass,
                                                   * never drawn where a role-1 model is nearest (Rapid River: the wake's foam disc runs under the raft -- above
                                                   * its sunken floor, so exact depth put water inside the raft; painter order put foam there) */
    int direct_v_shift;                           /* texels added to a direct polygon's v (0 = MAME's). Panic Park -1: its namco logo is a black plate over a full-screen
                                                   * direct quad that samples ONE texel of the text palette's colour swatch (tile 0x6C0, v 0x6CF0) -- row F is white,
                                                   * the arcade's logo is red: row E (FF0000) */
    int zoff_state;                               /* the C435's state type 9 (MAME: unknown; six 1.0s, then a depth and 0x1FFFFF), sent after a "model 0" break:
                                                   * 6 = an 18-bit SIGNED depth offset, added to what follows. Panic Park's are round numbers: +20000 (the
                                                   * practice road's volcano, behind the castle gate as in TeknoParrot), -500 (the Panic King cans' score
                                                   * digits, in front of the can), -5000 (the gate's sign), -23000 (the title's PANIC PARK letters, in front
                                                   * of the island). Read unsigned (add, scale) each got one scene wrong ($S23_ZOFFMODE) */
    int vp_clip_asym;                             /* 1 = the clip window's bottom edge is the C435 clip set's own bottom plane, not the mirror of the top one
                                                   * (Downhill Bikers: the race view is centred 32 lines up, 208 lines above it and 272 below -- MAME's
                                                   * symmetric window left the bottom 64 lines empty in the start fly-over, where the HUD bar is not up yet) */
    int imm4f38_type1;                            /* 1 = a 0x4F38 state entry (the immediate quad's own size) whose type word is 0x0001 is still an immediate
                                                   * quad, not the interrupt set (MAME's reading: dropped). Panic Park's attract starburst ("A FUN 1 PLAYER
                                                   * GAME"): its last sector comes with type 1 -- one wedge of the orange star and its red tip were black */
    int vp_zero_closed;                           /* 1 = a clip set whose top and bottom planes stand at the centre line (y term 0, normal 1) is a window of
                                                   * no height -- nothing shows -- instead of a set ignored (the window before it kept). Downhill Bikers'
                                                   * CONTROLS: for 48 frames before the race clip's box opens (from 160 x 16, growing) the game sends its
                                                   * set at height 0; kept at the full-screen size before it, the race filled the left of the page over the
                                                   * dummy getting on the bike, where the arcade shows only the dummy */
    int rotary_diff;                              /* 1 = the ASCA-3 rotary register reads the counts since the last read (MAME's rotary_diff_r), not Angler
                                                   * King's running count: Downhill Bikers' sub-CPU passes the byte on as the pedal speed (0x044034B0) --
                                                   * a running count read as a speed that climbed and flipped to full reverse every 256 counts */
    int shade_full;                               /* 1 = a vertex shade may brighten up to 255 / 64 (MAME's clamp; 0x40 = unity) instead of stopping at 1.0:
                                                   * Downhill Bikers' sky dome brightens its rim (shade 0xFF) to the pale blue of the horizon strip below it --
                                                   * stopped at 1.0 the dome's cloudy edge ran in a hard line across the sky */
    int prio_vpp;                                 /* 1 = a key above the priority: a model's viewport state (0x46) word 3, low 3 bits, higher = farther; every
                                                   * direct quad counts as 4 (the usual 0x24). Downhill Bikers' CONTROLS pages: the race clip in its window
                                                   * (0x20) is over the panels framing the mannequin's view, the mannequin (0x24) under them and over the
                                                   * backdrop -- by priority alone the panels (6) hid the clip (8): the user's 4:17 of the attract footage */
    int wide_text_wrap;                           /* 1 = widescreen: a text-layer row whose 48 edge columns are one pen continues into the side strip in that pen
                                                   * (Downhill Bikers: the black lines of HOW TO RIDE, also beside its box), and from row wide_text_wrap_y0 down
                                                   * a row whose edge repeats (160 pixels of it) repeats it (the dithered strip over the race HUD); the plain
                                                   * full-row bands are not used (the tread bars with their titles stay 4:3) */
    int wide_text_wrap_y0;
    int rec_analog;                               /* the session recording (<tag>_last.rec) keeps this many analog inputs (s23_analog_in[0..]) too, " A v0 v1 .."
                                                   * after the F line's fields, and a replay sets them (s23_rec_analog_replay = 1). 500 GP: throttle, brake, bank */
    int (*wide_text_wrap_fn)(const void *list);   /* optional: this frame's wide_text_wrap_y0 (>= 0: wrap on, from that row down the repeat search too), -1 = no
                                                   * wrap -- the frame's render list (s23_render_list) to tell its screen. 500 GP: the title's checkered bands */
    int direct_uv_edge;                           /* 1 = direct quads sample their texture range as written (no +0.5 texel, MAME's): Downhill Bikers' full-screen
                                                   * pictures showed the next texel column / row along their right and bottom edge (coloured dashes) */
    int wide_fill;                                /* 1 = widescreen: a flat full-screen model rectangle that reaches a 4:3 edge goes on into the side strip
                                                   * (copies of its edge slice: src/s23_render.c wide_fill_models) -- Downhill Bikers' ranking page */
    int direct_key_pal;                           /* with direct_key_pen: a DIRECT quad of this palette (s23_poly.color_base) leaves out the texels of these two
                                                   * pens (transparent). 500 GP: its title's (c) line, namco logo and CREDIT / FREE PLAY, and the race's TOP5
                                                   * names, come out of one texture page whose letters sit on pen 0x5E (2,1,2: black) and 0x5F (2,1,50: navy);
                                                   * on the arcade they stand on the picture with no box (the cabinet footage). 0 = none */
    uint8_t direct_key_pen[2];
    int direct_key_pal2;                          /* a second palette, with its own two key pens (direct_key_pen2): 500 GP's staff roll -- palette 0x7800,
                                                   * its letters (white, D1..DF the edge ramp) on pen 0xD0 (2,9,42: navy): a navy box round every name
                                                   * over the ending's replay (the report; the cabinet footage: white letters). 0 = none */
    uint8_t direct_key_pen2[2];
    int (*shadow_once)(int model, int color_base, int tbase);   /* optional: 1 = this half-transparent (blend) polygon is part of a SHADOW -- a pixel any
                                                   * number of them cover is darkened once (the cabinet: one even shadow under a rider; drawn as MAME
                                                   * does, each of its overlapping pieces darkened the ground again, a patchwork) */
    int (*alpha_entry)(const void *entry);        /* optional, per model entry (an s23_render_entry, src/s23_c435.h): 0 = the C404 polygon alpha never applies
                                                   * to its polygons. Motocross Go!'s result screen: only the stadium behind fades, the rider, the bike and
                                                   * the mechanic stay solid (the author's call until arcade footage shows it) */
    int (*poly_solid)(const void *entry, int tbase, int u0, int v0, int u1, int v1, uint32_t *rgb);   /* optional, per model polygon (its raw
                                                   * uv box): 1 = draw it in one colour *rgb, 2 = *rgb where the texel's pen is 0 and nothing elsewhere (unused yet),
                                                   * 3 = one colour, the palette's pen *rgb (0..0x7FFF) this frame.
                                                   * Downhill Bikers' letters: their texture is noise on every board we can emulate, solid colours on the
                                                   * arcade footage */
    int direct_zneg;                              /* 1 = a DIRECT quad's depth offset that goes below 0 still orders it: between equal keys (MAME clamps them all
                                                   * to 0, then list order decides), the one further below 0 is drawn in front. Final Furlong's "how to sit"
                                                   * page: the two picture panels (offset -69648) lie over the tiled green backdrop (-4096), sent after them */
    int direct_prio;                              /* 1 = a DIRECT quad's word 1 bits 9-11 (MAME masks them off) move its priority by (bits - 4): higher = farther.
                                                   * Fitted to Downhill Bikers (the arcade footage): 7 on the backdrop, the title bars and the rider cards
                                                   * the 3D riders (priority 8) stand in front of; 4 on the HUD bar and the panels framing a model window,
                                                   * which stay over the 3D view; 0 on the message box and the arrows */
    int vp_win_scene;                             /* > 0: a viewport WINDOW (any size / offset but the full 320x240) that collects more than this many models
                                                   * before the game puts the full view back is the 3D scene sent into it by mistake: those models get the full
                                                   * view that follows. 500 GP sends its scene between the Solo / ADVICE icon window and the restore on the
                                                   * frames its icon task skips (the screen white with the scene in the icon box for a second, single flicker
                                                   * frames every ~5 s); the arcade footage shows the full scene there. Its real windows hold < 20 models.
                                                   * A full-width letterbox (320 wide, centred: the ending's replay) is not such a window */
    int vp_sticky_win;                            /* 1 = a model drawn through a viewport window in the list before stays in it when it slips out of it: drawn
                                                   * before the game sets its window (full screen), or after the next one (in another model's window). 500 GP:
                                                   * the tachometer needle (model 1808, its 48x56 window) huge in the middle of the screen for a frame now and
                                                   * then, the start lights in the needle's window. Its HUD task and the window commands race */
    int vp_front0;                                /* 1 = the viewport state's (0x46) word 3, low 3 bits, is a PRIORITY above depth: lower draws in front (MAME: unused).
                                                   * Panic Park: 7 the scene, 5 the Panic King intro's START button (over the torch statue), 3 a mini-game's timer,
                                                   * 1 its score / lives can (over the flames of Fire Panic), 0 the PANIC PARK plate (over the monitor's NEEDED
                                                   * picture) -- as the arcade footage and TeknoParrot show them ($S23_VPPRIO=4; 5 = only 0 in front) */
    int vp_hide0;                                 /* 1 = an entry whose viewport state (0x46) word 3 ends in 0 is not drawn ($S23_VPHIDE) */
    int win_layer;                                /* 1 = what is drawn through a window (a viewport smaller than the screen) goes over every full-screen polygon of
                                                   * the stretches of the list before it (Panic Park: the NEEDED picture's ball, z 4500, behind the monitor's
                                                   * face, z 3000, by depth; the window sits in that face) ($S23_WINLAYER) */
    float win_zref;                               /* > 0: a model drawn through a narrower projection (a window's) sorts at z * its scale / win_zref -- its depth
                                                   * in the main view's terms. Panic Park 555.375: the NEEDED picture's ball (z 4500 in the monitor's own view,
                                                   * scale 276) went behind the monitor's face (z 3000) it is shown in ($S23_WINZREF) */
    int win_zref_from;                            /* ... only from this stretch of the list on (Panic Park 2: its monitor pictures come after the machine, the eyes and
                                                   * the monitor itself; the INTERACTIVE CONTROLS demo's window, stretches 0-1, came over the blue player) */
    int window_memory;                            /* 1 = a model drawn through a window (a viewport smaller than the screen) keeps that window while it is drawn
                                                   * frame after frame and the game sends no window (Panic Park's RULE and NEEDED monitor pictures: the window
                                                   * comes every other frame, then not at all for seconds -- drawn full size in between, twice as large, off the
                                                   * monitor) */
    int null_model;                               /* window_memory: a model the game sends as a marker, in every stretch, with no polygons (Panic Park 0x6EF) --
                                                   * left out of it, or one window spread to the whole list (the monitor itself drawn shrunk) */
    int seg_order;                                /* 1 = the render list's STRETCHES (split by the C435-interrupt "model 0" the game sends between them) are drawn in
                                                   * order, each over the one before, whatever their depths -- each sorted on its own ($S23_SEGMODE; no game) */
    int depth_within;                             /* 2 = exact depth always, between models too (Rapid River: the pyramid's inner door, the wake's foam inside the raft);
                                                   * 1 = exact depth between one model's own polygons, always (the menu's Depth adds other models; forcing that on lost the Nile gate's roof) (Rapid River: the Nile gate's sloping
                                                   * sand, part of the wall's model, sorted over the wall's foot -- yellow wedges the arcade does not show) */
    int (*wide_stretch)(int model);              /* widescreen: 1 = this model is a flat backdrop painted for the 4:3 screen -- stretched sideways to fill the wide
                                                   * one instead of leaving black bars (Panic Park: UFO Panic's night sky). Only such pictures: a 3D scene gets
                                                   * Hor+ (more world at the sides), never stretched */
    int no_depth;                                 /* 1 = Display > Depth "exact" is not offered and stays off (Panic Park: the game orders its pictures itself --
                                                   * the title letters, the Panic King scores, the RULE pictures -- and exact depth undid it) */
    int sort_clip;                                /* 1 = a polygon's depth key (min / max / middle of its corners) is taken from the part INSIDE the view --
                                                   * clipped to the viewport (widescreen: the wide picture) in screen space -- not from corners far off screen.
                                                   * 500 GP: a wall face reaching from beside the camera kept its near corner's key and covered the board on
                                                   * the wall (Jerez's grid, the namco board cut at the bottom left). $S23_SORTCLIP=0/1 for tests */
    int depth_default;                            /* Display > Depth when tc2.cfg has no choice yet: 1 = "exact" (Time Crisis 2), 0 = the arcade's order.
                                                   * Crisis Zone 0: with "exact" its hotel scene (frame 2280) loses the sky (the background colour shows where
                                                   * coverage proves the sky polygons drawn) and gains black bands top and bottom -- cause not found yet (NOT
                                                   * transparent texels: System 23 has none, only the stencil, which the pre-pass honours) */
    uint32_t beam_wait_lo, beam_wait_hi;          /* 0, or the game's routine that does nothing but wait on the beam counter (0x0682000A): its
                                                   * reads are fast-forwarded to the next line (src/s23_screen.c poll_skip). Crisis Zone's ticker wait */
    uint32_t beam_wait_ra;                        /* 0, or the only return address ($ra) for which beam_wait_lo..hi is fast-forwarded: Motocross Go!'s
                                                   * counter routine also serves the boot's data ROM check, one line skipped per item slowed it */
    uint16_t c417_status;                         /* the C417 status read's fixed bits (MAME: System 23 0x008E; crszone_state::c417_status_r 0) | test mode << 15 */
    uint16_t gun_x0, gun_xw, gun_y0, gun_yh;      /* the light gun's port range (MAME JVS_SCREEN_POSITION_INPUT_X1/Y1 PORT_MINMAX): first value + width */
    uint8_t io_6001_held;                         /* bits of the I/O board's 0x6001 that read as PRESSED always (MAME namco_tss_io_device::in_r: bit 3 =
                                                   * BUTTON5, which crszone's port declares active-low and unused -> pressed; "Motor test shows NG if this is not pressed") */
    uint8_t sub_p7;                               /* what the sub-CPU reads on port 7 (MAME: timecrs2 0, crszone 0x80) */
    const char *data_rom[2][2];                   /* the data ROMs: [half][high, low] byte-interleaved */
    int npt; const char *pt_rom[4][2];            /* the point ROM chip pairs [high, low] */
    const char *ccrl, *ccrh, *cg[4];              /* texture tile maps and tiles */
    int ccrl_half;                                /* 1 = the low tile map (ccrl) is a 2 MB chip, mirrored (Panic Park; GORgON always): MAME textilemapl 0x200000 */
    const char *spr[4];                           /* GORgON: the sprite tile ROMs (4 MB each, 32x32 8-bit tiles), NULL elsewhere */
	 int spr_alpha;                                /* GORgON sprites in the C404's alpha bank: 1 = pens AT OR ABOVE the alpha pen take the sprite's alpha (Final
                                                   * Furlong: panel backgrounds are pen FD -- the race map with the alpha pen at FB went solid white by MAME's
                                                   * "pen == alpha pen"; making every pen see-through washed out the select screens' text, pens 00-1A / E7);
                                                   * 0 = MAME's rule */
    int c422_mame;                                /* the C422 as MAME has it: registers kept, the interrupt raised by 0xFFFB and acked by 0x000F written
                                                   * to +2, no data path (Final Furlong alone; linked, its .link models the chip: finfurl/src/ff_link.c) */
	int spr_fe_over;                              /* GORgON: 1 = sprites with cz 0xFE stay over the text layer (MAME's prioverchar; Final Furlong's course
                                                   * select: the see-through text-layer band washed out "ROYAL GARDEN'S CUP" over it) */
    int spr_first_top;                            /* GORgON sprites of equal depth: 1 = the list's first on top (Final Furlong, against arcade footage: the
                                                   * message board over "4/8 POSITION", the horse dots over the course-map panel); 0 = the last on top (MAME) */
    int no_hud_shift;                             /* 1 = no widescreen move of screen-plane models to the edges (Final Furlong: its HUD is sprites; the move
                                                   * pulled the rider's arms off the hands in the attract's TURN LEFT / RIGHT) */
    int ap_wrap;                                  /* 1 = a polygon's priority adjust (z-shift bits 18-20) wraps in 3 bits: Final Furlong's island (priority 6,
                                                   * adjust 7 -> 5) sits on the sea; MAME's plain add (13) drew it under the sea (attract fly-over: sea only). MODELS ONLY: the
                                                   * attract's scrolling tile background (direct polygons, 6 + 7 too) must stay at 13, behind the jockey */
    uint32_t cg_chip;                             /* the texture tile chips' size: 0 = 8 MB; Final Furlong 4 MB (the 16 MB region mirrored, as an address wraps) */
    const char *wave[2];                          /* the C352's samples: low, high */
    int recoil_hold;                              /* 1 = 0x6002 bit 0 stays on WHILE the gun fires (Crisis Zone's machine gun: measured on a player's
                                                   * session, on for the whole burst), 0 = a 3-frame pulse per shot (Time Crisis 2) */
    int io_analog_out;                            /* 1 = the I/O board has MAME's namco_csz1 analog output at 0x6003 (Crisis Zone): published as analog0 */
    /* the SPEECH, on its own gain (Audio > Voice volume, GitHub #46): a C352 voice in speech_voices, or a key-on from a sample bank in
     * speech_bank_lo..speech_bank_hi (hi 0 = no range), is mixed as speech. Measured per game with C352_KEYLOG on a recorded session */
    uint32_t speech_voices;
    uint8_t speech_bank_lo, speech_bank_hi;
    /* the game's OWN hardware beside the System 23 chips (Gunmen Wars: the GMEN board): asked first for an address no System 23 chip
     * decodes (the 28-bit physical address); 1 = handled. NULL = none */
    int no_smooth;                                /* 1 = motion smoothing (in-between frames) off: Gunmen Wars crashed Intel's GL driver with it (cause not found yet) */
    int io_asca;                                  /* 1 = the I/O board is an ASCA (Gunmen Wars' ASCA-5): switches at 0x6000-3, controls on its A/D */
    uint8_t (*asca_in)(int n, int test_on);       /* optional, with io_asca or io_asca3 (Downhill Bikers): the switch byte at 0x6000 + n (MAME namco_asca_1_device::in_r) from the game's own
                                                   * buttons (Panic Park: two START buttons, the operator's Up / Down / Enter); test_on = the Test switch's state */
    int (*mem_read)(uint32_t p, int size, uint32_t *v);
    int (*mem_write)(uint32_t p, int size, uint32_t v);
    float (*crack_fill)(const void *entry);       /* optional: > 0 = an opaque polygon of this render-list entry (s23_render_entry) is drawn that many screen
                                                   * pixels bigger all round. 500 GP: the sky dome (placed at the camera, v -1 -1 -1) -- its clipped pieces left
                                                   * a dotted line of the background colour across the sky, plain at internal resolutions above 1x */
    void (*vblank_inputs)(void);                  /* optional: at each vertical blank, before the session recording / replay takes the inputs -- a game's analog
                                                   * controls made from the keys / pad here are what s23_game.rec_analog records and the next frame reads */
    void (*list_hook)(void *list);
    const uint16_t (*spr_fx)[2]; int n_spr_fx;   /* optional, GORgON: the effect sprites (water spray, foam) by first tile, lo..hi inclusive: the display
                                                   * option "Effects" draws them filtered instead of nearest-stretched (src/s23_gl.c spr_fx_run) */
    int (*spr_wide)(const struct s23_sprite *s);  /* optional, GORgON: -1 / +1 = this sprite is HUD, moved out to that edge in widescreen; 0 = stays */
    int (*hide_crosshair)(void);                  /* optional: 1 = the crosshair is not drawn now (Gunmen Wars: the FPS layout, where the mouse turns
                                                   * and the crosshair's spot means nothing -- Options page "Crosshair (FPS)") */
    int (*hide_pointer)(void);                    /* optional: 1 = the OS pointer is hidden in play now, whatever the crosshair setting (Panic Park: with
                                                   * the mouse as the lever, Panic Park Options > Mouse (P1)); the menu still shows it */
    int (*hud_wide_ok)(const void *list);
    void (*imm_adjust)(const void *imm, float *v_add, int *boost, int *uv_pal);   /* imm = the s23_immediate (src/s23_c435.h); uv_pal[3] =
                                                   * u, v, palette to use instead (uv_pal[2] >= 0)   /* optional: an immediate polygon's texture v
                                                   * offset and 2x brightness (Gunmen Wars: the namco ball / letters, matched to the arcade footage) */
    int (*wide_pillar)(void);                     /* optional: 1 = outside the in-game HUD (hud_wide_ok 0) the whole picture stays 4:3 in widescreen
                                                   * (Gunmen Wars: its attract fly-throughs are sets built only as far as the 4:3 camera sees) */        /* the widescreen HUD shift applies to this list? (NULL = always; Gunmen Wars: only with the in-game HUD up) */
    void (*backup_ready)(void);                   /* optional: at power-on, after the backup RAM is loaded (or left blank): fill in what an operator would have
                                                   * set up (Downhill Bikers: the handlebar centre of an uncalibrated board) */
    void (*menu_pages)(void);                     /* optional: add the game's own pages to the Esc menu (eng_ui_add_page), after Controls */
    const void *input;                            /* optional: the game's own controls (an ss22_input_game: rows, keys, the Controls page notes);
                                                   * NULL = the light-gun cabinet's (src/s23_input.c: trigger, pedal, reload) */
    int mounted_gun;                              /* 1 = a mounted gun, not a light gun (Gunmen Wars): the Display page leaves out the light gun's
                                                   * shot flash and the recoil / lamp outputs */
    int photo_page;                               /* the texture page (polygon tbase) whose texels the GMEN camera board supplies, not the ROM
                                                   * (Gunmen Wars: 0x1F000, the players' photos); 0 = none. Drawn from s23_photo_tex (src/s23_render.c) */
    int no_xycull;                                /* 1 = keep translucent polygons with far off-screen corners (the Crisis Zone smoke rule, src/s23_render.c
                                                   * finish(), would drop Gunmen Wars' near water: the river went black under the camera) */
    int imm_right;                                /* 1 = C435 0.2 without bit 8 is t = m2 * transpose(immediate) (Gunmen Wars; src/s23_c435.c) */
    int model_fov_max;                            /* 1 = MODELS use the largest projection scale among the frame's clip sets, immediates keep their own
                                                   * (Gunmen Wars, against the footage: the game opens each frame with a 90-degree set (320) its world is
                                                   * NOT drawn with -- fighters, team intro, the select card need the 60-degree set (554) it sends last;
                                                   * the suit-up close-ups open with their own narrower set (1955) and need that one) */
    float znear;                                  /* optional: the near plane for everything; 0 = MAME's 0.0001 */
    float znear_model;                            /* optional: near plane (C435 units) for models in the 3D view; 0 = the default */                /* optional: adjust the frame's render list (a s23_render_list *) before it is drawn */
    struct { uint32_t pc, flag; } idle[4];         /* optional: the game's WAIT LOOPS (src/s23_cpu.c rr_tick): a poll from pc (the loop branch's delay
                                                   * slot) while the word at flag (a main-RAM address) is still 0 skips to the next event --
                                                   * Gunmen Wars waits for its vblank flag so (19% of the main thread, measured) */
    const struct s23_link_ops *link;              /* optional: the game's OWN cabinet link in place of the C422 twin-cabinet one (src/s23_c422.c);
                                                   * Gunmen Wars: the GMEN boards' IEEE 1394 bus (gunwars/src/gw_link.c). NULL = the C422 */
    /* a SECOND JVS board chained behind the ASCA-3: the Motocross Go! AMC (MB90611A, src/s23_amc.c) -- rom_amc NULL = none. Its program is the
     * game's TRANSLATION (tools/f2mc16/f2mc_translate.py): amc_run, and amc_check(rom, size) = the ROM holds what was translated */
    int (*rom_amc)(const char *dir, uint8_t *dst, size_t n);
    int controls;                                 /* the cabinet's controls (src/s23_input.c): 0 = the light gun, or Angler King's rod on an ASCA-3
                                                   * game; S23_CTL_BIKE = Motocross Go!'s motorbike (steering + bank, throttle, brake, start, view, select) */
    uint16_t analog_init[8];                      /* the ASCA-3's analogue inputs at power-on where non-zero (MAME's constants: Motocross Go!'s channel 4
                                                   * "FREEZE/RELAY", 0x200 -- below it the game reports BANK ERR) */
    void (*amc_run)(struct f2mc_cpu *c);
    int (*amc_check)(const uint8_t *rom, uint32_t size);
} s23_game_t;

/* A GAME'S OWN CABINET LINK (s23_game.link): the engine calls these where it would call the C422's (src/s23_c422.c) */
typedef struct s23_link_ops {
    const char *title;                            /* the power-on wait screen's first line */
    void (*gate)(int (*pump)(const char *l1, const char *l2));   /* power-on: wait for the other cabinets (pump: the window, or NULL) */
    void (*tick)(void);                           /* time passed (each slice): the cable read, kept in step */
    void (*report)(void);                         /* closing: the totals to the log, the others told */
    int  (*linked)(void);                         /* 1 = in a linked session (no pause: the others would lose this one) */
    int  (*lights)(int kind[2], int lit[2]);      /* the link lights as s23_c422_lights; NULL = none */
	int  (*c422_read)(unsigned k, uint32_t *v);   /* optional: the game's own model of the C422's registers (k = word 0-7); 0 = not now (the
                                                   * engine's model answers) -- Final Furlong's ring link (finfurl/src/ff_link.c) */
    int  (*c422_write)(unsigned k, uint32_t v);
} s23_link_ops;

/* THE GORgON BOARD (s23_game.gorgon; src/s23_gorgon.c): the engine calls these only on that board */
struct s23_sprite;                                /* src/s23_frame.h */
typedef struct s23_gorgon_ops {
    uint32_t (*fold)(uint32_t p);                 /* a GORgON physical address -> System 23's for the same chip (unchanged when it has none) */
    int  (*read)(uint32_t p, int size, uint32_t *v);   /* its own registers (CZ RAM ...), before the fold: 1 = answered */
    int  (*write)(uint32_t p, int size, uint32_t v);   /* its own registers (CZ RAM, sprite RAM ...), before the fold: 1 = taken */
    void (*pio_mode)(uint32_t v);                 /* C435 0x0100005C: bit 0 = the DMA carries sprite data */
    int  (*sprite_mode)(void);
    void (*sprite_w)(uint16_t w);                 /* a DMA word in sprite mode (MAME c435_sprite_w) */
    void (*bufpos0)(void);                        /* C435 0x01000060: restart the word count */
    int  (*sprites)(struct s23_sprite *out, int max);   /* this frame's sprites, placed on the screen (MAME gorgon_state::render_run): the count */
    int  (*fog)(uint16_t pcz[256], int *rev, int *delta);   /* the depth fog's table in use (CZ RAM bank), its reverse mask and level offset: 1 = on */
} s23_gorgon_ops;
extern const s23_gorgon_ops s23_gorgon;

extern const s23_game_t s23_game;                 /* the one this binary was built for */
#endif
