/* PC Engine video: HuC6260 VCE (palette, dot clock) and HuC6270 VDC
 * (VRAM, background, sprites, DMA, raster/vblank interrupts). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifndef PCE_FB_MAX_W
#define PCE_FB_MAX_W 832      /* 32:9 with square pixels: 256 + 2 * VDC_WIDE_MAX */
#endif
#define PCE_FB_MAX_H 256
#define PCE_LINES_PER_FRAME 263

typedef struct Vce {
    uint16_t pal[512];      /* 9-bit GRB entries */
    uint32_t argb[512];     /* cached 0xAARRGGBB */
    uint16_t addr;
    uint8_t ctrl;           /* bits 0-1 dot clock, bit 7 grayscale */
} Vce;

void vce_reset(Vce *v);
/* Smooth fades (host setting, outside the machine state; one picture is drawn at a time per
 * process): the game's fades, which step each colour channel through 8 levels, are drawn
 * blended through 256. Only the picture changes: the palette the game reads and writes, save
 * states and the game's behaviour are the same either way. Off by default. */
void vce_set_smooth_fades(bool on);
/* The 512 colours the picture is drawn with now (Smooth fades' blend while it is on). */
const uint32_t *vce_shown_argb(const Vce *v);
/* The 512 colours the line `row` of the last picture was drawn with (taken every 16 lines: a
 * game can change colours while the picture is drawn, as the title's lightning does). */
const uint32_t *vdc_line_palette(int row);
void vce_write(Vce *v, uint16_t off, uint8_t val);
uint8_t vce_read(Vce *v, uint16_t off);

enum {
    VDC_ST_CR = 0x01,   /* sprite 0 collision */
    VDC_ST_OR = 0x02,   /* sprite overflow */
    VDC_ST_RR = 0x04,   /* raster compare */
    VDC_ST_DS = 0x08,   /* VRAM -> SATB DMA done */
    VDC_ST_DV = 0x10,   /* VRAM -> VRAM DMA done */
    VDC_ST_VD = 0x20,   /* vertical blank */
};

typedef struct Vdc {
    uint16_t vram[0x8000];
    uint16_t satb[256];
    uint16_t reg[32];
    uint8_t ar;
    uint8_t status;
    uint16_t read_latch;
    bool irq;               /* IRQ1 line */
    bool satb_pending;      /* DVSSR written: transfer at next vblank */

    /* per-frame state, latched at frame start */
    int display_start, display_end;
    int bg_y;               /* y scroll of the previously rendered line */
    bool first_line;

    /* framebuffer of the active display */
    uint32_t fb[PCE_FB_MAX_W * PCE_FB_MAX_H];
    int fb_w, fb_h;

    /* Widescreen (host setting, not machine state; cleared in save states): draw this many
     * extra pixels on each side of a 256-pixel picture, from the background map and the
     * sprites the game places there. 0 = off, at most VDC_WIDE_MAX. fb_wide is the amount
     * used for the current frame (latched at its start); the original picture starts at
     * fb[fb_wide]. Background columns of the framebuffer outside [wide_x0, wide_x1) are
     * black (beyond the room's walls); sprites are still drawn there. (These four ints were
     * `reserved[4]` in 0.13-1.2: the machine state keeps its size and layout.) */
    int wide;
    int fb_wide;
    int wide_x0, wide_x1;
} Vdc;

#define VDC_WIDE_MAX ((PCE_FB_MAX_W - 256) / 2)

/* Host-side: where the background beside the original 256 pixels comes from, instead of the map in
 * VRAM (512 pixels wide at most). Asked for every line of a widened picture as it is drawn, with the
 * line's X scroll and its line of the map; true: the line's cells are *out. */
typedef struct VdcSideLine {
    const uint16_t *cells;  /* map entries, 8 pixels each (VDC_SIDE_NONE: nothing there) */
    int x, n;               /* screen X where the first one starts, how many */
    int row;                /* the line inside them, 0-7 */
    int from, to;           /* the original picture's columns that the map has: 0 to 256, or fewer */
    int end_left, end_right, past;   /* where this line's picture ends (screen X), and what is past that, instead of the
                             * room's walls (wide_x0, wide_x1). No sprites are there, but with VDC_PAST_NONE: no ends */
    int fade;               /* black this many pixels past the end (0: VDC_PAST_MIRROR as past a room's walls, VDC_PAST_EDGE never) */
    int turn;               /* ... and the mirror image turns back after as many (0: never): what is further in isn't in it */
} VdcSideLine;
enum { VDC_PAST_WALLS, VDC_PAST_NONE, VDC_PAST_BLACK, VDC_PAST_BACKDROP, VDC_PAST_MIRROR, VDC_PAST_EDGE };
typedef bool (*VdcSideSource)(const Vdc *d, int line, int bxr, int map_y, VdcSideLine *out);
void vdc_set_side_source(VdcSideSource source);

/* Host-side: sprites past the table's 64, for a widened picture: added while the game builds its table,
 * shown with it, behind its sprites. y, x, pattern, attr: as the table has them, x past its 10 bits. */
enum { VDC_MORE_SPRITES = 256 };
/* On: past the room's walls (wide_x0, wide_x1) only sprites with this bit in their attributes show (one the
 * console has no use for: a game's screen furniture, moved out to the widened picture's edges). */
enum { VDC_ATTR_OUTSIDE = 0x10 };
void vdc_set_walls_hide(bool on);
/* On, with that: past the walls the room's background again, mirrored, fading to black (else black). */
void vdc_set_walls_mirror(bool on);
/* What is seen once only (the moon), at x0 to x1, y0 to y1 of the original picture, isn't mirrored: what is to its
 * right, from x1 up to x1 + n, is in its place. n 0: nothing like it. */
void vdc_set_mirror_without(int x0, int x1, int y0, int y1, int n);
void vdc_more_sprite(int y, int x, uint16_t pattern, uint16_t attr);

/* Host-side: pictures of the host's own among the game's sprites, for a hero from another game (symphony.h). An entry
 * of the sprite table with VDC_ATTR_PAINTED whose pattern has VDC_PAINTED shows the picture of that number, in its
 * own colors: each goes by one of the game's palette, and as far as that is from what it usually is (the screen
 * fades, he flashes, turns to stone), so far is its own. A sprite of the game's with VDC_ATTR_RECOLORED has the
 * game's colors replaced in the same way. The console has no use for either bit. */
enum { VDC_ATTR_PAINTED = 0x40, VDC_ATTR_RECOLORED = 0x20, VDC_PAINTED = 0x8000 };
typedef struct VdcPainting {
    uint8_t w, h;
    bool plain;             /* its colors are those of its sprite's palette, like any sprite's */
    uint8_t set;            /* else which of the colors below are its own */
    bool light;             /* it is added to what is behind it */
    const uint8_t *pixels;  /* a byte each, 0: nothing there */
} VdcPainting;
typedef struct VdcPaintColors {
    uint32_t own[16];       /* the pictures' colors */
    uint8_t like[16];       /* the game's color each goes by */
} VdcPaintColors;
enum { VDC_PAINT_SETS = 32 };                                /* (a power of two) */
typedef struct VdcPaint {
    const VdcPainting *list;
    int n;
    VdcPaintColors set[VDC_PAINT_SETS];
    uint32_t usual[16];     /* the game's palette as it usually is */
    uint32_t recolored[16]; /* and what its colors are then in a sprite with VDC_ATTR_RECOLORED */
    bool known;             /* the last two are, and `like` */
} VdcPaint;
/* NULL: none. What it points to must stay valid. */
void vdc_set_paint(const VdcPaint *paint);
/* A shadow of such a picture, behind all sprites: made while the game builds its sprite table, shown with it. y, x
 * and attr as in the table; dim: 1, nearly as bright as himself, to VDC_DIMMEST. */
enum { VDC_SHADES = 12, VDC_DIMMEST = 7 };
void vdc_shade(int y, int x, uint16_t painting, uint16_t attr, int dim);
void vdc_shades_go_with_states(void);

void vdc_reset(Vdc *d);
void vdc_write(Vdc *d, uint16_t off, uint8_t val);
uint8_t vdc_read(Vdc *d, uint16_t off);

/* Called at the start of each of the 263 lines (before the CPU runs that line): the raster
 * compare. */
void vdc_line_start(Vdc *d, int line);
/* The end of the picture: the sprite table DMA and the vertical blank interrupt. Called
 * part-way into line display_end, after that line's raster compare has been taken. */
void vdc_vblank(Vdc *d);
/* Called after the CPU has run the line: renders it if it is an active display line. */
void vdc_line_end(Vdc *d, const Vce *vce, int line);

/* Host-side, kept outside the machine state (save states are unchanged; one picture is
 * drawn at a time per process):
 * - vdc_row_scroll: the background X scroll (BXR) each displayed row of the last frame was
 *   drawn with; raster splits give bands of rows their own scroll (rondo_headless
 *   --row-scroll).
 * - vdc_set_sprite_hide: sprites (a bit per sprite table entry) left out of the picture
 *   from now on; 0 = none. They still count toward each line's 16 and sprite 0's
 *   collision, as if drawn: only their pixels are not put in the picture. */
const uint16_t *vdc_row_scroll(void);
void vdc_set_sprite_hide(uint64_t mask);
/* - vdc_set_hide_corner: sprites parked above the screen with at most their last 8 rows in it
 *   (a game parks unused ones there: the save menu's torch flames, peeking into the picture's
 *   top left) left out of the picture, counted as drawn as above. Widescreen's menus: a sliver
 *   in the 4:3 picture's corner stood mid-picture there. */
void vdc_set_hide_corner(bool on);
/* Widescreen's shift (host-side, like the above): the widened picture is drawn this many
 * pixels further right (negative: left) of the game's screen, at most fb_wide either way,
 * so at a level's edge all the extra width goes to the side the level goes on. The
 * original 256 pixels then start at fb[fb_wide - shift]; wide_x0 / wide_x1 are framebuffer
 * columns as before. Latched at the start of each frame, like fb_wide. */
void vdc_set_wide_shift(int shift);
int vdc_fb_shift(void);
/* Side tiles (host-side, like the above), for screens whose map holds nothing of theirs
 * past the 256 pixels (Rondo's menus): background map entries (BAT words) drawn there
 * instead, VDC_SIDE_TILES a map row (64 rows): left[row * VDC_SIDE_TILES + k] for the k-th
 * column before the first shown in the original 256 pixels, right[...] for the k-th after the
 * last (the furthest repeated beyond); VDC_SIDE_NONE draws the background colour. No
 * sprites are drawn beside the 256 pixels meanwhile. NULL for none; the arrays must stay
 * valid while frames are drawn. vdc_row_map_y: the background map's Y (pixels) each
 * displayed line of the last frame was drawn from. */
#define VDC_SIDE_TILES 37
#define VDC_SIDE_NONE 0xFFFF
void vdc_set_side_tiles(const uint16_t *left, const uint16_t *right);
/* While set (a menu's pages, 256 pixels apart, sliding over), the two pages the scroll is between show beside the
 * original 256 pixels too, with their sprites: the one on the left less and less far out the further it has gone, the
 * one on the right more and more, so that at both ends of the way neither is beside the other. The rest is `ground`,
 * the menu's own (as `left`, from when a page stood still). NULL: none is sliding. */
void vdc_set_side_slide(const uint16_t *ground);
/* the background moved by dx pixels on top of its scroll, on lines showing map Y map_lo up to
 * map_hi and on lines scrolled to X `at` (-1: none) (a backdrop whose scroll ignores the
 * camera, held still while the picture's shift moves the rest) */
void vdc_set_bg_dx(int dx, int map_lo, int map_hi, int at);
/* While set, asked at each word the CPU writes to the first 4096 (the map) of video RAM; true: it isn't written.
 * NULL: none. */
void vdc_set_map_hook(bool (*hook)(int cell, uint16_t entry));
const uint16_t *vdc_row_map_y(void);
/* Sprite pixels (host-side, like the above): 1 where the last picture shows a sprite's pixel
 * (in front of the background, or over its colour 0), PCE_FB_MAX_W a row (graphic
 * enhancements: telling the background's scenery from sprites drawn over it). */
const uint8_t *vdc_sprite_pixels(void);
/* ... and what is behind the background at each pixel: the colour of a sprite it hides there,
 * else the background colour (what would show if the background's pixel were taken away). */
const uint32_t *vdc_behind_pixels(void);
/* Pixel notes (host-side, like the above; smooth scrolling, tools/frontend/subpix.h), kept
 * while vdc_set_pixel_notes is on, for each pixel of the last picture:
 * - vdc_sprite_entries: the sprite table entry (0-63) a shown sprite pixel came from;
 *   VDC_ENTRY_EXTRA a sprite past the table's 64 (vdc_more_sprite), VDC_ENTRY_NONE no sprite.
 *   PCE_FB_MAX_W a row.
 * - vdc_bg_pixels: the background's colour there, sprites or not (the background colour where
 *   it shows nothing, black beyond a widened room's walls), and one column past the picture's
 *   right edge. VDC_BG_PITCH a row. */
#define VDC_ENTRY_NONE 0xFF
#define VDC_ENTRY_EXTRA 0xFE
#define VDC_ENTRY_SHADE 0xFD   /* a shadow (vdc_shade): it stays where it is in the level */
#define VDC_BG_PITCH (PCE_FB_MAX_W + 1)
void vdc_set_pixel_notes(bool on);
const uint8_t *vdc_sprite_entries(void);
const uint32_t *vdc_bg_pixels(void);
/* Sprite tags (host-side, like the above): VDC_TAGS bytes of the host's that go with the sprite
 * table the game builds, as the hardware's table goes with the picture: the host writes them
 * while the game builds the table in VRAM (vdc_sprite_tags_building); they are copied when the
 * table is transferred to the VDC (at the vertical blank, as the table is) and are in effect
 * from the next picture's first line (vdc_sprite_tags_shown: those of the last picture drawn). */
#define VDC_TAGS 128
uint8_t *vdc_sprite_tags_building(void);
const uint8_t *vdc_sprite_tags_shown(void);
/* Map fill (host-side, like the above): background map entries drawn instead of the map's
 * own beside the original 256 pixels, by map position: fill[row * VDC_FILL_W + column]
 * (64 rows), VDC_SIDE_NONE for the map's own. For scenery the game drew only as far as its
 * 4:3 picture ever shows, carried on in its own tiles (wide.c). NULL for none. */
#define VDC_FILL_W 128
#define VDC_FILL_FLIP 0x0800   /* a fill entry with this bit is drawn flipped (not a tile bit here) */
void vdc_set_map_fill(const uint16_t *fill);
