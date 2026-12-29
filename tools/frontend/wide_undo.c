/* Widescreen up to version 1.6 changed the game's machine code as it ran (Blind77a's work, whose notes on each change
 * these are). The game's own C needs none of that, but save states of those versions hold the changed code and what it
 * moved: here it is all put back. See wide.h. */
#include "wide.h"

#include <string.h>

/* A change to the game: `len` bytes at physical bank:offset, applied only when the bytes
 * there are `orig` (so other code loaded into the same RAM is left alone). An `orig` of
 * {0} stands for our bank $00's RTS filler ($60s): no real original starts with BRK. */
typedef struct Patch {
    const char *what;
    uint8_t bank;
    uint16_t off;          /* offset within the 8 KiB bank */
    uint8_t len;
    uint8_t orig[64];
    uint8_t wide[96];
    /* a byte of `wide` set while the game runs (VAR_*, at var_at), 0 = none: compared as
     * anything, written with that frame's value */
    uint8_t var, var_at;
} Patch;

/* Values that followed the picture each frame: how far past the screen
 * sprites are built, how far out objects spawn and start moving, and where a room's first
 * drawing started. */
enum { VAR_NONE, VAR_SPRITE_RIGHT, VAR_SPRITE_LEFT, VAR_ECHO_RIGHT, VAR_SPAWN_RIGHT, VAR_SPAWN_LEFT,
       VAR_MOVE_RIGHT, VAR_MOVE_LEFT, VAR_ROOM_START, VAR_SWEEP_RIGHT, VAR_SWEEP_LEFT, VAR_COUNT };

static const uint8_t RTS_FILLER[96] = {
    0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60,
    0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60,
    0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60,
    0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60,
    0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60,
    0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60};

#define FILL60 /* 52 bytes of our bank $00's RTS filler */ \
    {0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, \
     0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, \
     0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, \
     0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60}

#define E WIDE_MAX         /* every patch is made for the widest supported view */
#ifndef STREAM
#define STREAM 0x50        /* columns streamed this far past the edge (see patches[0]) */
#endif

/* (patches without a varying byte leave var and var_at out: 0) */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
static const Patch patch_tab[] = {
    /* Background streaming (bank $6F, the scroll-layer code; every layer and both axes
     * use it): when the camera crosses a 32-pixel column, the game draws the column 64
     * pixels past the edge it is moving towards. The table holds that distance (low
     * byte; the page byte after it stays +1/-1). STREAM = 80 covers WIDE_MAX (a column
     * comes in at least that far past the edge). No further: a scenery band can show map
     * columns other layers stream into (Stage 2-1: the far trees, layer 1, is not streamed
     * itself; the playfield and middle layers' columns, blank at the top, fill its rows),
     * and the game keeps those writes out of its view only near its own 64. At 96 or 112
     * (0.6-0.12) they landed in view: a black strip drifting across the sky. */
    {"background columns streamed further out", 0x6F, 0x0780, 2, {0x40, 0xC0}, {STREAM, 0x100 - STREAM}},
    /* Some layers (the scenery of the Stage 0 carriage chase) are first drawn by stage
     * code out to the old 64 px only, which would leave a 48 px gap the new distance
     * never fills. So each streamed column (6F:A7A5) is drawn twice: at the old distance,
     * then at the new one, by code in free space in our own bank $00 (mapped at $E000
     * throughout) that switches the table above between the two. */
    {"streamed columns drawn at the old and the new distance", 0x6F, 0x07A5, 3, {0xBD, 0x66, 0x3E}, {0x4C, 0x10, 0xFE}},
    {"column drawing at both distances", 0x00, 0x1E10, 52, FILL60,
     {0x5A,                     /* PHY                              */
      0xDA,                     /* PHX                              */
      0xA9, 0x40,               /* LDA #$40      the old distances  */
      0x8D, 0x80, 0xA7,         /* STA $A780                        */
      0xA9, 0xC0,               /* LDA #$C0                         */
      0x8D, 0x81, 0xA7,         /* STA $A781                        */
      0x20, 0x2E, 0xFE,         /* JSR draw                         */
      0xFA,                     /* PLX                              */
      0x7A,                     /* PLY                              */
      0xA9, STREAM,             /* LDA #STREAM   the new distances  */
      0x8D, 0x80, 0xA7,         /* STA $A780                        */
      0xA9, 0x100 - STREAM,     /* LDA #-STREAM                     */
      0x8D, 0x81, 0xA7,         /* STA $A781                        */
      0x4C, 0x2E, 0xFE,         /* JMP draw (returns to the caller) */
      0xBD, 0x66, 0x3E,         /* draw: LDA $3E66,X  (as at A7A5)  */
      0x4C, 0xA8, 0xA7,         /* JMP $A7A8                        */
      0x40, 0xC0,               /* $FE34: the old distances, kept for vertical use */
      0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60}},
    /* The table is also read for vertical distances: where full-height columns start
     * (64 px above the camera, 6F:A7C4) and how far rows are streamed above and below
     * (6F:A8A4). Those stay as they were, read from the copy at $FE34; scenery layers
     * shorter than the map would otherwise be drawn into each other's rows. */
    {"columns start 64 px above the camera, as before", 0x6F, 0x07C5, 2, {0x80, 0xA7}, {0x34, 0xFE}},
    {"rows streamed 64 px above and below, as before", 0x6F, 0x08A5, 2, {0x80, 0xA7}, {0x34, 0xFE}},
    /* Room start (6F:A94C): the game draws 13 columns from 64 px left of the camera by
     * moving a temporary camera 384 px left and stepping it right 32 px at a time. With
     * the table above each column lands STREAM - 64 px further right, so start 480 px left
     * (camera + 0x20 - 0x200) and draw all 16 columns: the whole 512-pixel map, from
     * camera - 224 + STREAM. */
    {"room start draws 16 columns", 0x6F, 0x0963, 7,
     {0xA9, 0x0C, 0x85, 0x16, 0xA9, 0x80, 0x44}, {0xA9, 0x0F, 0x85, 0x16, 0xA9, 0x20, 0x44}, VAR_ROOM_START, 5},
    /* Rows streamed while the camera moves up or down (6F:A8D5) span the original 256
     * pixels from the camera; draw 16 blocks from 112 px left instead (the whole map). */
    {"rows drawn 512 px wide", 0x6F, 0x08D5, 7,
     {0xAD, 0x66, 0x3E, 0x29, 0x7F, 0x85, 0x08}, {0xA9, 0x10, 0x85, 0x08, 0xEA, 0xEA, 0xEA}},
    {"rows start 112 px left", 0x6F, 0x08EC, 2, {0x10, 0x15}, {0xEA, 0xEA}},

    /* Objects. The game spawns them 64 px out (camera + $140 / - $40, bank $69), lets them
     * move from there (70:A0B0 / A0BD) and removes them 128 px out: enough for 16:9 with the
     * TV's pixels (42 a side), where they are left exactly as the game has them. Square
     * pixels show 70: there (and only there, see OBJECT_REACH) objects spawn and start moving
     * 72 px out instead, and the screen-fixed generators at 320 / -64 move out to match
     * (move_generators). Put in or out as a room starts, with the background. (0.6-0.12,
     * going to 112 px for 21:9, moved all of this out to 128 px.) */
    {"objects spawn 72 px right of the screen", 0x69, 0x1E68, 2, {0x69, 0x40}, {0x69, 0x48}, VAR_SPAWN_RIGHT, 1},
    {"objects spawn 72 px left of the screen", 0x69, 0x1E7F, 2, {0x69, 0xC0}, {0x69, 0xB8}, VAR_SPAWN_LEFT, 1},
    {"objects move from 72 px left of the screen", 0x70, 0x00B0, 1, {0xC0}, {0xB8}, VAR_MOVE_LEFT, 0},
    {"objects move from 72 px right of the screen", 0x70, 0x00BD, 1, {0x40}, {0x48}, VAR_MOVE_RIGHT, 0},
    /* As a room (or a part of one entered through a door) starts, the game makes the
     * objects already within reach by sweeping its spawn line from the camera out to
     * camera + $140 (69:5D3E: $0141 steps); after that, objects are made only as the line
     * reaches them. With the line further out, those between $140 and it were never made
     * (Stage 3's skeleton room left the hero behind the background: the object that puts
     * him back in front was one of them). The sweep goes out to the spawn line. */
    {"room start makes objects out to the spawn line", 0x69, 0x1D61, 2, {0xA9, 0x41}, {0xA9, 0x49}, VAR_SWEEP_RIGHT, 1},
    /* ... and to the left, which the game sweeps 64 px ($41 steps): objects between that and
     * the spawn line to the left were never made either (Stage 3's middle chain, which comes
     * back with its ball, did not after the hero climbed back up to it). */
    {"room start makes objects out to the left spawn line", 0x69, 0x1D86, 2, {0xA9, 0x41}, {0xA9, 0x49}, VAR_SWEEP_LEFT, 1},
    /* The spawn list holds events as well as objects (type 6: a routine run as the camera
     * comes to it). The sweep above made events between $140 and the spawn line happen as
     * the room started, which the game does only when the camera gets there: one, in
     * Stage 2's behemoth chase, set the flag ($92) that has the behemoth remove itself as it
     * appears, so it never broke through the wall. While sweeping (the game's own $2744 is
     * 1), events past $140 ahead or 64 px behind are left out, as the game's sweep has them. */
    {"events past $140 left out of the sweep", 0x69, 0x1FDA, 4, {0xA5, 0x08, 0x0A, 0xA8}, {0x20, 0xA0, 0xFF, 0xEA}},
    {"room start sweep: events as the game has them", 0x00, 0x1F90, 75, {0},
     {0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60,
      0xAD, 0x44, 0x27,         /* FFA0 entry: LDA $2744  1 while sweeping        */
      0xF0, 0x2D,               /* FFA3 BEQ go       not sweeping                */
      0xA5, 0x08,               /* FFA5 LDA <$08     the entry's type            */
      0xC9, 0x06,               /* FFA7 CMP #6                                   */
      0xD0, 0x27,               /* FFA9 BNE go       not an event                */
      0x38,                     /* FFAB SEC                                      */
      0xA5, 0x12,               /* FFAC LDA <$12     its X - the camera's        */
      0xED, 0x08, 0x3E,         /* FFAE SBC $3E08                                */
      0x48,                     /* FFB1 PHA                                      */
      0xA5, 0x13,               /* FFB2 LDA <$13                                 */
      0xED, 0x96, 0x3E,         /* FFB4 SBC $3E96                                */
      0xF0, 0x18,               /* FFB7 BEQ goP      0..255 ahead                */
      0xC9, 0x01,               /* FFB9 CMP #1                                   */
      0xF0, 0x06,               /* FFBB BEQ one                                  */
      0xC9, 0xFF,               /* FFBD CMP #$FF                                 */
      0xF0, 0x09,               /* FFBF BEQ minus                                */
      0x80, 0x14,               /* FFC1 BRA skipP    further either way          */
      0x68,                     /* FFC3 one: PLA                                 */
      0xC9, 0x41,               /* FFC4 CMP #$41                                 */
      0x90, 0x0A,               /* FFC6 BCC go       up to $140 ahead            */
      0x80, 0x0E,               /* FFC8 BRA skip                                 */
      0x68,                     /* FFCA minus: PLA                               */
      0xC9, 0xC0,               /* FFCB CMP #$C0                                 */
      0xB0, 0x03,               /* FFCD BCS go       up to 64 behind             */
      0x80, 0x07,               /* FFCF BRA skip                                 */
      0x68,                     /* FFD1 goP: PLA                                 */
      0xA5, 0x08,               /* FFD2 go: LDA <$08 (as at 69:5FDA)             */
      0x0A,                     /* FFD4 ASL                                      */
      0xA8,                     /* FFD5 TAY                                      */
      0x60,                     /* FFD6 RTS                                      */
      0x68,                     /* FFD7 skipP: PLA                               */
      0x68,                     /* FFD8 skip: PLA    (our return address:        */
      0x68,                     /* FFD9 PLA           the entry is left)         */
      0x60}},                   /* FFDA RTS                                      */

    /* ---- drawing: follows each frame's choice of wide or 4:3 (sprites past the 256
     * pixels would only take up the 64 hardware sprites in a 4:3 picture) ---- */

    /* Sprite building (bank $72, 72:8000): each sprite piece is dropped unless its X
     * (screen + 32) is 0..$11F; let pieces through from -E to $11F + E. */
    {"sprites drawn up to WIDE_MAX px right of the screen", 0x72, 0x0133, 1, {0x20}, {0x20 + E}, VAR_SPRITE_RIGHT, 0},
    {"sprites with X 0..15 drawn (unless parked: see $FE62)", 0x72, 0x013A, 3, {0xDD, 0xA1, 0x81}, {0x4C, 0x62, 0xFE}},
    /* The piece's X high byte decides (72:8123: 0 -> 8138, positive -> 812A, negative ->
     * dropped): through $FC40, which does the same, negatives going to the check below,
     * except for the copies of echoed objects (see $FC00). */
    {"piece culling through $FC40 (echoes)", 0x72, 0x0123, 7, {0xF0, 0x13, 0x10, 0x03, 0x4C, 0x8C, 0x81},
     {0x4C, 0x40, 0xFC, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* Each object is drawn (72:803F: STX <$D9, BSR $8066) through $FC00, which draws echoed
     * objects twice more. */
    {"objects drawn through $FC00 (echoes)", 0x72, 0x003F, 6, {0x86, 0xD9, 0x44, 0x23, 0x30, 0x20},
     {0x20, 0x00, 0xFC, 0x30, 0x21, 0xEA}},
    /* Echoes: an object the ECHO_TABLE marks (written before every frame: screen-wide weather
     * such as Stage 2's rain, two objects fixed to the screen whose drops spread about 128 px
     * either side of them, so they only ever cover the 256 pixels) is drawn again 256 px to
     * the right and 256 px to the left, and the rain tiles across the wider picture. Only
     * while 16 sprite entries are left for the objects after it. Generated by a small
     * assembler; the culling below tells the copies apart by $8066's return address. */
    {"echoed objects drawn 256 px either side", 0x00, 0x1C00, 53, {0},
     {0x86, 0xD9,               /* FC00 STX <$D9                                */
      0x20, 0x66, 0x80,         /* FC02 JSR $8066     the object as the game has it */
      0x30, 0x2D,               /* FC05 BMI ret       sprite table full         */
      0xA6, 0xD9,               /* FC07 LDX <$D9                                */
      0xBD, 0xC0, 0xFC,         /* FC09 LDA $FCC0,X   ECHO_TABLE                */
      0xF0, 0x24,               /* FC0C BEQ ok                                  */
      0xA5, 0x17,               /* FC0E LDA <$17      sprite entries left       */
      0xC9, 0x10,               /* FC10 CMP #$10                                */
      0x90, 0x1E,               /* FC12 BCC ok                                  */
      0xFE, 0x70, 0x2B,         /* FC14 INC $2B70,X   X + 256                   */
      0x20, 0x66, 0x80,         /* FC17 JSR $8066     (returns to FC1A)         */
      0x08,                     /* FC1A PHP                                     */
      0xA6, 0xD9,               /* FC1B LDX <$D9                                */
      0xDE, 0x70, 0x2B,         /* FC1D DEC $2B70,X                             */
      0x28,                     /* FC20 PLP                                     */
      0x30, 0x11,               /* FC21 BMI ret                                 */
      0xDE, 0x70, 0x2B,         /* FC23 DEC $2B70,X   X - 256                   */
      0x20, 0x66, 0x80,         /* FC26 JSR $8066     (returns to FC29)         */
      0x08,                     /* FC29 PHP                                     */
      0xA6, 0xD9,               /* FC2A LDX <$D9                                */
      0xFE, 0x70, 0x2B,         /* FC2C INC $2B70,X                             */
      0x28,                     /* FC2F PLP                                     */
      0x30, 0x02,               /* FC30 BMI ret                                 */
      0xA9, 0x00,               /* FC32 ok: LDA #0    N clear: the next object  */
      0x60}},                   /* FC34 ret: RTS                                */
    /* A = the piece's X high byte (flags from it), X = its size index. The copies keep only
     * pieces past the 256 pixels on their own side, so the original picture is untouched:
     * the copy 256 right keeps screen X 256..255+E, the copy 256 left X < 0 (from -E, as
     * the negative check has it). */
    {"echo copies culled to the sides", 0x00, 0x1C40, 78, {0},
     {0x48,                     /* FC40 PHA                                     */
      0xDA,                     /* FC41 PHX                                     */
      0xBA,                     /* FC42 TSX                                     */
      0xBD, 0x04, 0x21,         /* FC43 LDA $2104,X   $8066's return address hi */
      0xC9, 0xFC,               /* FC46 CMP #$FC                                */
      0xD0, 0x0B,               /* FC48 BNE normal                              */
      0xBD, 0x03, 0x21,         /* FC4A LDA $2103,X   ... and lo                */
      0xC9, 0x19,               /* FC4D CMP #$19      the copy 256 right        */
      0xF0, 0x13,               /* FC4F BEQ plus                                */
      0xC9, 0x28,               /* FC51 CMP #$28      the copy 256 left         */
      0xF0, 0x22,               /* FC53 BEQ minus                               */
      0xFA,                     /* FC55 normal: PLX                             */
      0x68,                     /* FC56 PLA                                     */
      0xF0, 0x05,               /* FC57 BEQ n0                                  */
      0x10, 0x06,               /* FC59 BPL npos                                */
      0x4C, 0x00, 0xFE,         /* FC5B JMP $FE00     negative X check          */
      0x4C, 0x38, 0x81,         /* FC5E n0: JMP $8138                           */
      0x4C, 0x2A, 0x81,         /* FC61 npos: JMP $812A                         */
      0xFA,                     /* FC64 plus: PLX                               */
      0x68,                     /* FC65 PLA                                     */
      0xC9, 0x01,               /* FC66 CMP #1                                  */
      0xD0, 0x21,               /* FC68 BNE drop                                */
      0xA5, 0x05,               /* FC6A LDA <$05                                */
      0xC9, 0x20,               /* FC6C CMP #$20      at or past screen X 256   */
      0x90, 0x1B,               /* FC6E BCC drop                                */
      0xC9, 0x20 + E,           /* FC70 CMP #$20+E                              */
      0xB0, 0x17,               /* FC72 BCS drop                                */
      0x4C, 0x3F, 0x81,         /* FC74 JMP $813F     keep                      */
      0xFA,                     /* FC77 minus: PLX                              */
      0x68,                     /* FC78 PLA                                     */
      0xF0, 0x07,               /* FC79 BEQ m0                                  */
      0xC9, 0xFF,               /* FC7B CMP #$FF                                */
      0xD0, 0x0C,               /* FC7D BNE drop                                */
      0x4C, 0x00, 0xFE,         /* FC7F JMP $FE00     negative X check          */
      0xA5, 0x05,               /* FC82 m0: LDA <$05                            */
      0xC9, 0x20,               /* FC84 CMP #$20      left of screen X 0        */
      0xB0, 0x03,               /* FC86 BCS drop                                */
      0x4C, 0x38, 0x81,         /* FC88 JMP $8138                               */
      0x4C, 0x8C, 0x81},        /* FC8B drop: JMP $818C                         */
     VAR_ECHO_RIGHT, 0x31},
    /* ...in free space in our own bank $00 (RTS filler; mapped at $E000 throughout):
     * A = X high byte (negative). Keep the piece if it is $FF and the low byte >= -E. */
    {"negative sprite X check", 0x00, 0x1E00, 16,
     {0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60},
     {0xC9, 0xFF,               /* CMP #$FF          */
      0xD0, 0x09,               /* BNE drop          */
      0xA5, 0x05,               /* LDA <$05          */
      0xC9, 0x100 - E,          /* CMP #-E           */
      0x90, 0x03,               /* BCC drop          */
      0x4C, 0x50, 0xFE,         /* JMP $FE50         */
      0x4C, 0x8C, 0x81},        /* drop: JMP $818C   */
     VAR_SPRITE_LEFT, 7},
    /* ...then the piece's object (slot in zp $D9 while the builder draws it) is dropped if
     * the parked-object table (PARKED_TABLE, written before every frame) marks it: something
     * the game parks just off the left of its 256 pixels, such as the Prologue's waiting
     * horses, stays out of sight in the wider picture too. */
    {"objects parked off the left not drawn", 0x00, 0x1E50, 17,
     {0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60},
     {0xDA,                     /* PHX               */
      0xA6, 0xD9,               /* LDX <$D9  (slot)  */
      0xBD, 0x80, 0xFE,         /* LDA $FE80,X       */
      0xFA,                     /* PLX               */
      0xC9, 0x00,               /* CMP #0            */
      0xD0, 0x03,               /* BNE drop          */
      0x4C, 0x3F, 0x81,         /* JMP $813F (keep)  */
      0x4C, 0x8C, 0x81}},       /* drop: JMP $818C   */
    /* Pieces up to 32 px left of the screen (X + 32 = 0..31, A = that, X = the size index):
     * kept, except for a parked object, which gets the game's own lower bound again. */
    {"pieces just left of the screen: parked objects culled as before", 0x00, 0x1E62, 27,
     {0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60,
      0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60},
     {0x48,                     /* PHA               */
      0xDA,                     /* PHX               */
      0xA6, 0xD9,               /* LDX <$D9  (slot)  */
      0xBD, 0x80, 0xFE,         /* LDA $FE80,X       */
      0xFA,                     /* PLX               */
      0xC9, 0x00,               /* CMP #0            */
      0xF0, 0x09,               /* BEQ keep          */
      0x68,                     /* PLA               */
      0xDD, 0xA1, 0x81,         /* CMP $81A1,X       */
      0x90, 0x06,               /* BCC drop          */
      0x4C, 0x3F, 0x81,         /* go: JMP $813F     */
      0x68,                     /* keep: PLA         */
      0x80, 0xFA,               /* BRA go            */
      0x4C, 0x8C, 0x81}},       /* drop: JMP $818C   */

    /* Hits: the game tests its weapons (and the hero) against the other objects in 8-bit
     * screen X (in Stage 1, 6B:9413 builds the weapons' boxes, 6B:9466 each object's),
     * leaving out anything whose box is not within the 256 pixels: a skeleton in the wider
     * picture could not be hit. Both are worked out through this code of ours, which first
     * takes HIT_BIAS (written before every frame) off X: the 256 pixels tested
     * are moved to where the hero faces in the wider picture; the spot a hit spark is shown
     * at gets it back. The game's code is in each stage's own bank $6B, at a different place
     * in each: found by its bytes and sent here by HIT_SITES, not by this table. */
    {"hit boxes moved by HIT_BIAS", 0x00, 0x1F40, 79, {0},
     {0x18,                     /* FF40 weapon: CLC                              */
      0x7D, 0xC8, 0x2B,         /* FF41 ADC $2BC8,X   X low (as at 6B:9434)      */
      0x9D, 0x10, 0x27,         /* FF44 STA $2710,X                              */
      0xBD, 0x70, 0x2B,         /* FF47 LDA $2B70,X                              */
      0x65, 0x00,               /* FF4A ADC <$00                                 */
      0x9D, 0x30, 0x27,         /* FF4C STA $2730,X   X high                     */
      0x38,                     /* FF4F SEC                                      */
      0xBD, 0x10, 0x27,         /* FF50 LDA $2710,X                              */
      0xED, 0xD8, 0xFE,         /* FF53 SBC $FED8     HIT_BIAS low               */
      0x9D, 0x10, 0x27,         /* FF56 STA $2710,X                              */
      0xBD, 0x30, 0x27,         /* FF59 LDA $2730,X                              */
      0xED, 0xD9, 0xFE,         /* FF5C SBC $FED9     ... high                   */
      0x9D, 0x30, 0x27,         /* FF5F STA $2730,X                              */
      0x60,                     /* FF62 RTS                                      */
      0x18,                     /* FF63 object: CLC   (as at 6B:9495)            */
      0x7D, 0xC8, 0x2B,         /* FF64 ADC $2BC8,X                              */
      0x8D, 0xFF, 0x26,         /* FF67 STA $26FF                                */
      0xBD, 0x70, 0x2B,         /* FF6A LDA $2B70,X                              */
      0x65, 0x00,               /* FF6D ADC <$00                                 */
      0x48,                     /* FF6F PHA                                      */
      0x38,                     /* FF70 SEC                                      */
      0xAD, 0xFF, 0x26,         /* FF71 LDA $26FF                                */
      0xED, 0xD8, 0xFE,         /* FF74 SBC $FED8                                */
      0x8D, 0xFF, 0x26,         /* FF77 STA $26FF                                */
      0x68,                     /* FF7A PLA                                      */
      0xED, 0xD9, 0xFE,         /* FF7B SBC $FED9     Z: within the 256 (BNE)    */
      0x60,                     /* FF7E RTS                                      */
      0xAD, 0xFF, 0x26,         /* FF7F spark: LDA $26FF                         */
      0x18,                     /* FF82 CLC                                      */
      0x6D, 0xD8, 0xFE,         /* FF83 ADC $FED8     back on the screen         */
      0x60,                     /* FF86 RTS                                      */
      0xAD, 0x13, 0x27,         /* FF87 spark: LDA $2713                         */
      0x18,                     /* FF8A CLC                                      */
      0x6D, 0xD8, 0xFE,         /* FF8B ADC $FED8                                */
      0x60}},                   /* FF8E RTS                                      */
};
#pragma GCC diagnostic pop
#define N_PATCHES (int)(sizeof patch_tab / sizeof patch_tab[0])
/* The patches as they apply to the code loaded now (patch_tab moved to the layout of bank
 * $6F the stage has: see layout_6f) */
static Patch patches[N_PATCHES];

/* Bank $6F, the scroll-layer code, comes in two layouts: most stages' (its room start at
 * $A94C), and Stage 5's ship's (area $32, Death), where the same code stands $390 bytes
 * further on ($ACDC), the streaming table at $AB10 instead of $A780. The patches to it, and
 * the code of ours in bank $00 that reads and writes that table and jumps back into it, are
 * moved to whichever layout is loaded: shift_6f bytes on. */
static int shift_6f = -1;   /* -1: not worked out yet */
static bool layout_ok;      /* the layout loaded is one the patches fit (layout_6f) */
static const uint8_t ROOM_START_A[] = {0x82, 0xA9, 0x90, 0x9D, 0x66, 0x3E};   /* A94C (+ shift_6f) */
/* A9B1 (+ shift_6f): LDY $45; LDA $A994,Y (the table's address moves with the code) */
static uint8_t ROOM_START_B[] = {0xA4, 0x45, 0xB9, 0x94, 0xA9, 0x82};
static void patches_moved(int shift)
{
    memcpy(patches, patch_tab, sizeof patches);
    for (int i = 0; i < N_PATCHES; i++) {
        Patch *q = &patches[i];
        if (q->bank == 0x6F) q->off = (uint16_t)(q->off + shift);
        else if (!(q->bank == 0x00 && q->off == 0x1E10)) continue;   /* ("column drawing at both distances") */
        /* addresses in the table's code: $A780, $A781 (the table) and $A7A8 (back into the
         * column drawing) */
        for (int k = 0; k + 1 < q->len; k++)
            for (int which = 0; which < 2; which++) {
                uint8_t *b = which ? q->wide : q->orig;
                if (which == 0 && !q->orig[0]) continue;   /* (RTS filler) */
                if (b[k + 1] == 0xA7 && (b[k] == 0x80 || b[k] == 0x81 || b[k] == 0xA8)) {
                    int a = (0xA700 | b[k]) + shift;
                    b[k] = (uint8_t)a;
                    b[k + 1] = (uint8_t)(a >> 8);
                }
            }
    }
}
static void layout_6f(Pce *p);
#define N_WORLD 8          /* patches[0..7] change how the room's background is streamed into
                            * the map (put in or out as a room starts) */
#define WORLD_PATCHES ((1u << N_WORLD) - 1)
#define OBJECT_PATCHES (((1u << 8) - 1) << N_WORLD)   /* patches[8..15]: objects further out */
#define DRAW_PATCHES (((1u << N_PATCHES) - 1) & ~WORLD_PATCHES & ~OBJECT_PATCHES)   /* the rest */

static uint8_t *at(Pce *p, const Patch *q) { return p->page[q->bank] ? p->page[q->bank] + q->off : NULL; }
static const uint8_t *orig_of(const Patch *q) { return q->orig[0] ? q->orig : RTS_FILLER; }

/* 0.6-0.12 and the first 16:9 build sent negative pieces to $FE00 with a patch at 72:8127
 * alone, now part of the one at 72:8123: a save state from then holds it. Put the game's
 * bytes back, so the patch here finds them. */
static void undo_old_patches(Pce *p)
{
    static const uint8_t old[7] = {0xF0, 0x13, 0x10, 0x03, 0x4C, 0x00, 0xFE};
    uint8_t *m = p->page[0x72] ? p->page[0x72] + 0x0123 : NULL;
    if (m && !memcmp(m, old, sizeof old)) {
        pce_patch(p, 0x72, 0x0123 + 5, (uint8_t[2]){0x8C, 0x81}, 2);
    }
    /* interim builds changed the column drawing at $FE10 (52 or 64 bytes): a save state
     * holds that code, in use (6F:A7A5 jumps to it), so it is put back in place */
    const Patch *t = &patches[2];   /* "column drawing at both distances" */
    uint8_t *c = at(p, t);
    if (c && c[0] == 0xE0 && c[1] == 0x00 && c[0x24] == 0x40 && c[0x25] == 0xC0) {
        uint8_t code[64];
        memset(code, 0x60, sizeof code);
        memcpy(code, t->wide, t->len);
        pce_patch(p, t->bank, t->off, code, 64);
    }
    /* ... and the room start sweep's event check at $FFA0 (earlier: 52 or 68 bytes, the
     * right side only), in use while the spawner's call to it is in: replaced in place */
    for (int i = 0; i < N_PATCHES; i++) {
        const Patch *q = &patches[i];
        if (q->bank != 0x00 || q->off != 0x1F90) continue;
        uint8_t *e = at(p, q);
        if (e && memcmp(e, q->wide, q->len) &&
            ((e[0x10] == 0xAD && e[0x11] == 0x44 && e[0x12] == 0x27 && e[0x14] == 0x26) ||
             (e[0] == 0xA9 && e[2] == 0x8D && e[3] == 0xDA && e[4] == 0xFE))) {
            pce_patch(p, q->bank, q->off, q->wide, q->len);
        }
    }
}

/* The patch's bytes are at m (its varying byte, if any, holding whatever value). */
static bool is_in(const uint8_t *m, const Patch *q)
{
    if (!q->var) return !memcmp(m, q->wide, q->len);
    return !memcmp(m, q->wide, q->var_at) &&
           !memcmp(m + q->var_at + 1, q->wide + q->var_at + 1, (size_t)(q->len - q->var_at - 1));
}

/* Takes the changes in `mask` out where they are found. */
static void undo_patches(Pce *p, uint32_t mask)
{
    for (int i = 0; i < N_PATCHES; i++) {
        const Patch *q = &patches[i];
        const uint8_t *m = mask & 1u << i ? at(p, q) : NULL;
        if (m && is_in(m, q)) pce_patch(p, q->bank, q->off, orig_of(q), q->len);
    }
}

/* Is the scroll code at `sh` bytes on? Its room start, and the streaming table and the
 * column drawing where the patches expect them (as the game has them, or patched). */
static bool layout_fits(const uint8_t *b, int sh)
{
    if (sh < 0 || sh > 0x1000) return false;
    const uint8_t *t = b + 0x0780 + sh, *c = b + 0x07A5 + sh;
    return !memcmp(b + 0x094C + sh, ROOM_START_A, sizeof ROOM_START_A) &&
           ((t[0] == 0x40 && t[1] == 0xC0) || (t[0] == STREAM && t[1] == 0x100 - STREAM)) &&
           ((c[0] == 0xBD && c[1] == 0x66 && c[2] == 0x3E) || (c[0] == 0x4C && c[1] == 0x10 && c[2] == 0xFE));
}

/* Which layout of bank $6F is loaded: the room start found anywhere in the bank, the table
 * and column drawing checked where they would then stand (most stages: 0; Stage 5's ship:
 * $390; area $1C's castle: $389). None that fits: the bank is left alone (layout_ok false,
 * its background patches cannot be in it). On a change, what of ours the old
 * layout put in is taken out first, and the patches moved. */
static void layout_6f(Pce *p)
{
    const uint8_t *b = p->page[0x6F];
    int sh = shift_6f;
    bool ok = false;
    if (b && sh >= 0 && layout_fits(b, sh)) ok = true;
    else if (b) {
        for (int i = 0x094C; i + (int)sizeof ROOM_START_A <= 0x2000 && !ok; i++)
            if (b[i] == ROOM_START_A[0] && layout_fits(b, i - 0x094C)) {
                sh = i - 0x094C;
                ok = true;
            }
    }
    if (!ok && sh < 0) sh = 0;
    /* (our column drawing in bank $00, made for another layout and left there, as a save
     * state from another stage holds it, writes into the middle of this layout's code: put
     * back to the filler, unless this layout's patch jumps to it) */
    uint8_t *fe = p->page[0x00] ? p->page[0x00] + 0x1E10 : NULL;
    if (fe && fe[0] == 0x5A && fe[1] == 0xDA && fe[2] == 0xA9 && fe[3] == 0x40 && fe[4] == 0x8D) {
        Patch cur = patch_tab[2];
        if (sh != shift_6f || shift_6f < 0) {
            patches_moved(sh);
            cur = patches[2];
            if (shift_6f >= 0) patches_moved(shift_6f);
        } else {
            cur = patches[2];
        }
        const uint8_t *c = b ? b + 0x07A5 + sh : NULL;
        bool jumps = ok && c && c[0] == 0x4C && c[1] == 0x10 && c[2] == 0xFE;
        if (!ok || (memcmp(fe, cur.wide, cur.len) && !jumps)) {
            pce_patch(p, 0x00, 0x1E10, RTS_FILLER, cur.len);
        }
    }
    if (sh == shift_6f && ok == layout_ok) return;
    if (shift_6f >= 0 && layout_ok) undo_patches(p, WORLD_PATCHES);
    shift_6f = sh;
    layout_ok = ok;
    patches_moved(sh);
    int a = 0xA994 + sh;
    ROOM_START_B[3] = (uint8_t)a;
    ROOM_START_B[4] = (uint8_t)(a >> 8);
}

/* The hit test's four places in bank $6B (see "hit boxes moved by HIT_BIAS"): each stage
 * has its own copy of the bank, the code at a different offset, so they are found by their
 * bytes (each unique in the bank). */
static const struct { uint8_t len; uint8_t orig[15], wide[15]; } HIT_SITES[4] = {
    {15, {0x18, 0x7D, 0xC8, 0x2B, 0x9D, 0x10, 0x27, 0xBD, 0x70, 0x2B, 0x65, 0x00, 0x9D, 0x30, 0x27},
     {0x20, 0x40, 0xFF, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* (the object's: up to its BNE, which stays) */
    {12, {0x18, 0x7D, 0xC8, 0x2B, 0x8D, 0xFF, 0x26, 0xBD, 0x70, 0x2B, 0x65, 0x00},
     {0x20, 0x63, 0xFF, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {6, {0xAD, 0xFF, 0x26, 0x8D, 0xEB, 0x3B}, {0x20, 0x7F, 0xFF, 0x8D, 0xEB, 0x3B}},
    {6, {0xAD, 0x13, 0x27, 0x8D, 0xED, 0x3B}, {0x20, 0x87, 0xFF, 0x8D, 0xED, 0x3B}},
};

static int find_bytes(const uint8_t *page, const uint8_t *bytes, int len)
{
    for (int i = 0; i + len <= 0x2000; i++)
        if (page[i] == bytes[0] && !memcmp(page + i, bytes, len)) return i;
    return -1;
}

/* Stage objects that act at a distance of their own from the 4:3 screen, inside the wider
 * picture (found by their code's bytes in the stage's banks, like the hit test's):
 * - Stage 4's swinging spiked balls on chains (bank $81; kinds $C4 chain, $C3 ball): each chain
 *   piece removes itself at screen X $160 or -$60, 96 px past the 4:3 screen, and the ball goes
 *   with it; with the picture reaching 128 px out (Level ends) and the ball swinging some 60 px
 *   from its anchor, it vanished in sight. Moved out to +-192 ($1C0 / -$C0).
 * - Stage 2's ship (bank $71, kind $BB, 71:D08C): the object that paints a girder's end into
 *   the background map does so once it is within 64 px of the screen's left (X >= -$40), which
 *   is the wide picture's left edge: the girder appeared in sight. From -$70 instead (from -$80
 *   it also painted where the 512 px map holds the room further on: girder tiles left under
 *   the next part's spiked chairs; -$70 keeps it clear and shows most of the girder early) (it runs at
 *   any distance: its flags leave out the game's distance gate, 70:A09D). */
static const struct { uint8_t bank, len, at_r, at_l; uint8_t orig[21]; uint8_t wide_r, wide_l; } FAR_SITES[] = {
    {0x81, 21, 4, 15, {0xBD, 0xC8, 0x2B, 0xC9, 0x60, 0x90, 0x03, 0x4C, 0x54, 0x40, 0x60,
                       0xBD, 0xC8, 0x2B, 0xC9, 0xA0, 0xB0, 0x03, 0x4C, 0x54, 0x40}, 0xC0, 0x40},
    {0x71, 16, 13, 13, {0xBD, 0x70, 0x2B, 0x10, 0x0B, 0xC9, 0xFF, 0xD0, 0xF3,
                        0xBD, 0xC8, 0x2B, 0xC9, 0xC0, 0x90, 0xEC}, 0x90, 0x90},
};
#define N_FAR (int)(sizeof FAR_SITES / sizeof FAR_SITES[0])

static void undo_far(Pce *p)
{
    for (int k = 0; k < N_FAR; k++) {
        const uint8_t *page = p->page[FAR_SITES[k].bank];
        if (!page) continue;
        uint8_t wide[21];
        memcpy(wide, FAR_SITES[k].orig, FAR_SITES[k].len);
        wide[FAR_SITES[k].at_r] = FAR_SITES[k].wide_r;
        wide[FAR_SITES[k].at_l] = FAR_SITES[k].wide_l;
        int place = find_bytes(page, wide, FAR_SITES[k].len);
        if (place >= 0) pce_patch(p, FAR_SITES[k].bank, place, FAR_SITES[k].orig, FAR_SITES[k].len);
    }
}

/* The game removes objects more than 128 px past its screen (70:A06C: X < -$80, 70:A079:
 * X >= $180). At a level's end the picture reaches that far (64 px a side, shifted 64 more:
 * Level ends), so things there vanished in sight (Stage 4's block switch). While the picture
 * is wide the line is moved 32 px further out, -$A0 / $1A0. (The bytes round each, checked.) */
static const uint8_t REMOVE_CODE[] = {0xBD, 0x70, 0x2B, 0xF0, 0x16, 0x10, 0x0D, 0xBD, 0xC8, 0x2B, 0xC9, 0x80, 0xB0, 0x0D,
                                      0x20, 0x54, 0x40, 0x4C, 0x15, 0xA1, 0xBD, 0xC8, 0x2B, 0xC9, 0x80, 0xB0, 0xF3};
#define REMOVE_AT 0x0065            /* bank $70 offset (70:A065) */
#define REMOVE_LEFT 11              /* ... its CMP's value: X's low byte below it (X < 0) */
#define REMOVE_RIGHT 24             /* ... and above it (X >= $100) */

static void undo_remove(Pce *p)
{
    const uint8_t *m = p->page[0x70];
    if (!m) return;
    m += REMOVE_AT;
    for (int i = 0; i < (int)sizeof REMOVE_CODE; i++)
        if (i != REMOVE_LEFT && i != REMOVE_RIGHT && m[i] != REMOVE_CODE[i]) return;   /* (not this code) */
    if (m[REMOVE_LEFT] == 0x60) pce_patch(p, 0x70, REMOVE_AT + REMOVE_LEFT, &REMOVE_CODE[REMOVE_LEFT], 1);
    if (m[REMOVE_RIGHT] == 0xA0) pce_patch(p, 0x70, REMOVE_AT + REMOVE_RIGHT, &REMOVE_CODE[REMOVE_RIGHT], 1);
}

static void undo_hits(Pce *p)
{
    const uint8_t *page = p->page[0x6B];
    if (!page) return;
    for (int k = 0; k < 4; k++) {
        int place = find_bytes(page, HIT_SITES[k].wide, HIT_SITES[k].len);
        if (place >= 0) pce_patch(p, 0x6B, place, HIT_SITES[k].orig, HIT_SITES[k].len);
    }
}

/* ---- objects ------------------------------------------------------------------------ */

/* Object arrays (88 slots, work RAM offsets): kind, flags, screen X low/high, type. */
#define OBJ_SLOTS 0x58
#define OBJ_KIND 0x0750      /* 0 = free slot */
#define OBJ_FLAGS 0x10F0     /* bit 0: fixed to the screen (does not scroll) */
#define OBJ_XL 0x0BC8
#define OBJ_XH 0x0B70
#define OBJ_TYPE 0x0A10
#define HUD_SLOT 0x57        /* the HUD (health, hearts, score): type 5, screen X 8 */
#define SUBWEAPON_SLOT 0x56  /* the sub-weapon icon hanging from the HUD: type 3, screen X 28 */

/* Some objects are generators fixed to the screen at the spawn edge (e.g. Stage 1's
 * skeleton generator sits at screen X 320 and drops skeletons there). They were moved out
 * with the edge, to REACH at most: back to where the game has them. */
enum { SPAWN_EDGE = 0x40, REACH = 0x78 };
static void undo_generators(Pce *p)
{
    uint8_t *r = p->wram;
    for (int i = 0; i < OBJ_SLOTS; i++) {
        if (!r[OBJ_KIND + i] || !(r[OBJ_FLAGS + i] & 1)) continue;
        int x = (int16_t)(r[OBJ_XL + i] | r[OBJ_XH + i] << 8), to = x;
        if (x > 0x100 + SPAWN_EDGE && x <= 0x100 + REACH) to = 0x100 + SPAWN_EDGE;
        else if (x < -SPAWN_EDGE && x >= -REACH) to = -SPAWN_EDGE;
        r[OBJ_XL + i] = (uint8_t)to;
        r[OBJ_XH + i] = (uint8_t)(to >> 8);
    }
}

/* The HUD (health, hearts, score) and the sub-weapon icon that hangs from it stood at the
 * wide picture's edge: back to the X the game gives them (home), if the object is the HUD's
 * (its type). */
static void undo_hud_object(Pce *p, int slot, uint8_t type, int home)
{
    uint8_t *r = p->wram;
    if (r[OBJ_TYPE + slot] != type) return;
    int x = (int16_t)(r[OBJ_XL + slot] | r[OBJ_XH + slot] << 8);
    if (x > home || x < home - 2 * WIDE_MAX) return;
    r[OBJ_XL + slot] = (uint8_t)home;
    r[OBJ_XH + slot] = (uint8_t)(home >> 8);
}

/* Arenas one screen wide were made walkable to the wide picture's edges: the left check in Richter's walk went to a
 * check against a limit of our own. */
static const uint8_t WALK_SITE[18] = {   /* 6A:6971: LDA $3E96 / CMP $3EBE / BNE / LDA $3E00 / ORA $3E08 / BNE / BRA */
    0xAD, 0x96, 0x3E, 0xCD, 0xBE, 0x3E, 0xD0, 0x0A, 0xAD, 0x00, 0x3E, 0x0D, 0x08, 0x3E, 0xD0, 0x09, 0x80, 0xCC};
static const uint8_t WALK_JUMP[18] = {   /* JMP $FA00 */
    0x4C, 0x00, 0xFA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA};

static void undo_walk(Pce *p)
{
    const uint8_t *page = p->page[0x6A];
    int place = page ? find_bytes(page, WALK_JUMP, sizeof WALK_JUMP) : -1;
    if (place >= 0) pce_patch(p, 0x6A, place, WALK_SITE, sizeof WALK_SITE);
}

/* Each frame, partway down it, the game works out a layer's speed as half the next layer
 * in's (6F:A12F: the whole byte, then the fraction, each shifted right) and adds the speeds
 * in. Set from outside the frame, the layers lagged the camera a frame and shook. So, while
 * an arena is walkable, the halving is taken out (the two RORs made NOPs): the layers get
 * the camera's own speed and the game moves them with it, in step. */
static const uint8_t HALVE_SITE[] = {0xBD, 0x86, 0x3E, 0x6A, 0x99, 0x86, 0x3E, 0xBD, 0x7E, 0x3E, 0x6A, 0x99, 0x7E, 0x3E, 0x60};
static const uint8_t HALVE_FLAT[] = {0xBD, 0x86, 0x3E, 0xEA, 0x99, 0x86, 0x3E, 0xBD, 0x7E, 0x3E, 0xEA, 0x99, 0x7E, 0x3E, 0x60};
static void undo_halving(Pce *p)
{
    const uint8_t *page = p->page[0x6F];
    int place = page ? find_bytes(page, HALVE_FLAT, sizeof HALVE_FLAT) : -1;
    if (place >= 0) pce_patch(p, 0x6F, place, HALVE_SITE, sizeof HALVE_SITE);
}

static void undo_all(Pce *p)
{
    undo_far(p);
    undo_remove(p);
    undo_walk(p);
    undo_hits(p);
    undo_patches(p, WORLD_PATCHES | OBJECT_PATCHES | DRAW_PATCHES);
    undo_halving(p);
    undo_generators(p);
    undo_hud_object(p, HUD_SLOT, 0x05, 8);
    undo_hud_object(p, SUBWEAPON_SLOT, 0x03, 28);
}

void wide_undo(Pce *p)
{
    layout_6f(p);
    undo_old_patches(p);
    for (int i = 0; i < N_PATCHES; i++) {
        const uint8_t *m = at(p, &patches[i]);
        if (m && is_in(m, &patches[i]) && memcmp(m, orig_of(&patches[i]), patches[i].len)) {
            undo_all(p);
            return;
        }
    }
}
