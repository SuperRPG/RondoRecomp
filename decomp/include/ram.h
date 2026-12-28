/* The game's work RAM. Written by tools/draft.py --ram from config/ram.tsv: change that. */
#pragma once
#include "game.h"

/* the original's scratch bytes; some hand values over */
#define tmp at_ram(0x0000)
/* the same, mostly for what is handed to a routine */
#define arg at_ram(0x0010)
/* a pointer to what an object reads */
#define script at_ram(0x007E)
/* 16 colors on their way */
#define color_line at_ram(0x1C60)
/* the area's screens, 16 by 16: which picture of 256x256 each is */
#define level_grid at_ram(0x1D00)
/* what the save file remembers */
#define progress at_ram(0x1F40)

typedef struct {
    u8 seed[3];                     /* 2020 */
    u8 random;                      /* 2023: a new one at each call of random_next */
    u8 score[3];                    /* 2024: decimal, the lowest digits first */
    u8 file;                        /* 2027: the save file in use: where it is in the backup RAM's table; bit 7: none */
    u8 at_2028[0x8];
    u8 mode;                        /* 2030: 2 opening, 3 demo, 4 file menu, 5 play, 6 on to another area, 7 game over, 9 and 10 scenes */
    u8 phase;                       /* 2031: of the mode */
    u8 ticks;                       /* 2032: screens, counted by the interrupt */
    u8 busy;                        /* 2033: the frame's work isn't done yet */
    u8 sound_busy;                  /* 2034 */
    u8 at_2035[0x2];
    u8 step;                        /* 2037: of the phase */
    u8 leaving;                     /* 2038: how the play ends: what comes next */
    u8 at_2039[0x1];
    u8 interrupts;                  /* 203A: the video chip's, as they came */
    u8 at_203B[0xA];
    u8 raster;                      /* 2045: which routine splits the screen; 0: none */
    u8 raster_line;                 /* 2046: where it starts */
    u8 at_2047[0x3];
    u8 vdc_control;                 /* 204A: register 5 of the video chip */
    u8 at_204B[0x4];
    u8 vdc_register;                /* 204F: the one selected */
    u8 at_2050[0x31];
    u8 stage;                       /* 2081: two for each stage, the other route's with bit 0; $10 the last. bit 7: under way */
    u8 part;                        /* 2082: of the stage */
    u8 room;                        /* 2083 */
    u8 at_2084[0x3];
    u8 entrance;                    /* 2087 */
    u8 at_2088[0x3];
    u8 frame;                       /* 208B: counts the frames of play */
    u8 at_208C[0x1];
    u8 lives;                       /* 208D: decimal */
    u8 flags;                       /* 208E */
    u8 switches;                    /* 208F: bits that objects set for each other */
    u8 at_2090[0x3];
    u8 subweapon;                   /* 2093 */
    u8 hearts;                      /* 2094: decimal */
    u8 at_2095[0x3];
    u8 health;                      /* 2098 */
    u8 at_2099[0x1];
    u8 continued;                   /* 209A */
    u8 at_209B[0x3];
    u8 sprite_order;                /* 209E: which slots' sprites come first */
    u8 character;                   /* 209F: 0 Richter, 1 Maria */
    u8 at_20A0[0x2];
    u8 area;                        /* 20A2: whose data is loaded */
    u8 at_20A3[0x1D];
    u8 pad;                         /* 20C0: what the hero's pad holds: up $10, right $20, down $40, left $80, I 1, II 2, SELECT 4, RUN 8 */
    u8 pressed;                     /* 20C1: what it has pressed anew */
    u8 pad_before;                  /* 20C2 */
    u8 at_20C3[0x6];
    u8 hero_flags;                  /* 20C9 */
    u8 at_20CA[0x2];
    u8 carried_x_part;              /* 20CC: what the hero stands on takes them along */
    u8 carried_x;                   /* 20CD */
    u8 carried_y_part;              /* 20CE */
    u8 carried_y;                   /* 20CF */
    u8 at_20D0[0x9];
    u8 self;                        /* 20D9: the slot at work, kept */
    u8 other;                       /* 20DA: another slot or value, kept */
    u8 first_bank;                  /* 20DB: of the area's data */
    u8 at_20DC[0x1E57];
    u8 split;                       /* 3F33: which part of the screen the raster routine is at */
} RamGame;
_Static_assert(sizeof(RamGame) == 0x1F14, "game");

typedef struct {
    u8 b[0x10];                     /* 2050: the sound driver's */
} RamDriver;
_Static_assert(sizeof(RamDriver) == 0x10, "driver");

typedef struct {
    u8 al;                          /* 20F8: what a System Card call is given */
    u8 ah;                          /* 20F9 */
    u8 bl;                          /* 20FA */
    u8 bh;                          /* 20FB */
    u8 cl;                          /* 20FC */
    u8 ch;                          /* 20FD */
    u8 dl;                          /* 20FE */
    u8 dh;                          /* 20FF */
} RamBios;
_Static_assert(sizeof(RamBios) == 0x8, "bios");

typedef struct {
    u8 at[2];                       /* 26D0: the room's list of what appears (objects/spawn.c) */
    u8 way;                         /* 26D2: 0 across, 1 down */
    u8 gone[0x20];                  /* 26D3: a bit for each that isn't to be made again */
} RamRoomList;
_Static_assert(sizeof(RamRoomList) == 0x23, "room_list");

typedef struct {
    u8 kind[4];                     /* 26F3: what the level has at the places asked for */
    u8 x[4];                        /* 26F7 */
    u8 y[4];                        /* 26FB */
} RamProbes;
_Static_assert(sizeof(RamProbes) == 0xC, "probes");

typedef struct {
    u8 x[0x10];                     /* 2710: the middles of the hero's and the weapons' boxes (objects/hits.c) */
    u8 y[0x10];                     /* 2720 */
    u8 outside[0x10];               /* 2730 */
} RamWeapons;
_Static_assert(sizeof(RamWeapons) == 0x30, "weapons");

typedef struct {
    u8 kind[0x58];                  /* 2750: 0: a free slot. The area's table has the routine (bit 7 doesn't count) */
    u8 state[0x58];                 /* 27A8: 0: not set up yet */
    u8 step[0x58];                  /* 2800: of the state */
    u8 at_2858[0x1B8];
    u8 sheet[0x58];                 /* 2A10: which set of pictures */
    u8 picture[0x58];               /* 2A68: 0: not drawn */
    u8 left[0x58];                  /* 2AC0: it faces left: drawn mirrored */
    u8 palette[0x58];               /* 2B18: $80: this one (low 4 bits) for all of it; $40: added; $10: every other screen only */
    u8 x_page[0x58];                /* 2B70: place on the screen: whole screens, pixels, 256ths */
    u8 x[0x58];                     /* 2BC8 */
    u8 x_part[0x58];                /* 2C20 */
    u8 y_page[0x58];                /* 2C78 */
    u8 y[0x58];                     /* 2CD0 */
    u8 y_part[0x58];                /* 2D28 */
    u8 speed_x[0x58];               /* 2D80: pixels a frame, and 256ths */
    u8 speed_x_part[0x58];          /* 2DD8 */
    u8 speed_y[0x58];               /* 2E30 */
    u8 speed_y_part[0x58];          /* 2E88 */
    u8 act[0x58];                   /* 2EE0: the hero's: what they do */
    u8 layer[0x58];                 /* 2F38: the scroll layer it goes with; bit 7: made only once */
    u8 wait[0x58];                  /* 2F90: frames until it goes on */
    u8 behind[0x58];                /* 2FE8: $80: behind the background */
    u8 param[0x58];                 /* 3040: from the room's list */
    u8 number[0x58];                /* 3098: its bit in room_list.gone */
    u8 flags[0x58];                 /* 30F0: 1 doesn't scroll, 2 isn't removed far outside, 4 sleeps outside the screen */
    u8 class[0x58];                 /* 3148: which weapons it stops; in which frames the slowed game lets it work */
    u8 traits[0x58];                /* 31A0 */
    u8 traits2[0x58];               /* 31F8 */
    u8 side[0x58];                  /* 3250: 0 hits nothing; the hero's weapons 1-$7F, what they hit $80 */
    u8 life[0x58];                  /* 32A8 */
    u8 score[0x58];                 /* 3300: or what it does to the hero, by where it is used */
    u8 harm[0x58];                  /* 3358 */
    u8 hit_by[0x58];                /* 33B0: the kind of what has hit it; 0: nothing */
    u8 anim_at[0x58];               /* 3408: place in the animation */
    u8 anim_wait[0x58];             /* 3460: frames until its next picture */
    u8 timer[0x58];                 /* 34B8 */
    u8 v1[0x58];                    /* 3510: what each kind of object has for itself */
    u8 v2[0x58];                    /* 3568 */
    u8 v3[0x58];                    /* 35C0 */
    u8 v4[0x58];                    /* 3618 */
    u8 v5[0x58];                    /* 3670 */
    u8 v6[0x58];                    /* 36C8 */
    u8 v7[0x58];                    /* 3720 */
    u8 v8[0x58];                    /* 3778 */
    u8 v9[0x58];                    /* 37D0 */
    u8 weapon[0x58];                /* 3828: what kind of weapon it is; for others their own */
    u8 hit[0x58];                   /* 3880: the slot it has hit; for others their own */
    u8 v10[0x58];                   /* 38D8 */
    u8 box_x[0x58];                 /* 3930: its box: the middle, from its place */
    u8 box_w[0x58];                 /* 3988: half its width; 0: none */
    u8 box_y[0x58];                 /* 39E0 */
    u8 box_h[0x58];                 /* 3A38 */
    u8 v11[0x58];                   /* 3A90 */
    u8 palette_kept[0x58];          /* 3AE8 */
} RamObj;
_Static_assert(sizeof(RamObj) == 0x13F0, "obj");

typedef struct {
    u8 effect[0xC];                 /* 3C00: twelve color effects at a time: 1 an animation, 2 fades to black, 3 comes from black, 4 sets one color, 5 the whole screen flashes */
    u8 number[0xC];                 /* 3C0C: which one */
    u8 at[0xC];                     /* 3C18: its step */
    u8 rounds[0xC];                 /* 3C24 */
    u8 wait[0xC];                   /* 3C30: frames until its next step */
    u8 b3c[0xC];                    /* 3C3C */
    u8 b48[0xC];                    /* 3C48 */
    u8 b54[0xC];                    /* 3C54 */
} RamColors;
_Static_assert(sizeof(RamColors) == 0x60, "colors");

typedef struct {
    u8 effect[8];                   /* 3C80: eight changes of tiles in the video RAM at a time: 1 an animation, 2 puts some there once, 3 copies by a script */
    u8 number[8];                   /* 3C88: which one */
    u8 at[8];                       /* 3C90: its step */
    u8 wait[8];                     /* 3C98 */
    u8 list[8];                     /* 3CA0: where its list of steps is */
    u8 list_high[8];                /* 3CA8 */
} RamTiles;
_Static_assert(sizeof(RamTiles) == 0x30, "tiles");

typedef struct {
    u8 x_part[8];                   /* 3E00: the eight scroll layers: places in the level (x_page), as the video chip gets them (x_high) */
    u8 x[8];                        /* 3E08 */
    u8 x_high[8];                   /* 3E10 */
    u8 y_part[8];                   /* 3E18 */
    u8 y[8];                        /* 3E20 */
    u8 y_high[8];                   /* 3E28 */
    u8 at_3E30[0x9];
    u8 shown_x[9];                  /* 3E39: as this frame's picture has them */
    u8 shown_x_high[9];             /* 3E42 */
    u8 at_3E4B[0x9];
    u8 shown_y[9];                  /* 3E54 */
    u8 shown_y_high[9];             /* 3E5D */
    u8 at_3E66[0x8];
    u8 speed_y_part[8];             /* 3E6E */
    u8 speed_y[8];                  /* 3E76 */
    u8 speed_x_part[8];             /* 3E7E */
    u8 speed_x[8];                  /* 3E86 */
    u8 y_page[8];                   /* 3E8E */
    u8 x_page[8];                   /* 3E96 */
    u8 moved_x[8];                  /* 3E9E: pixels in this frame */
    u8 moved_y[8];                  /* 3EA6 */
    u8 at_3EAE[0x10];
    u8 first_page[8];               /* 3EBE: how far the room goes */
    u8 last_page;                   /* 3EC6 */
    u8 last_x;                      /* 3EC7 */
} RamLayers;
_Static_assert(sizeof(RamLayers) == 0xC8, "layers");

#define game (*(RamGame *)at_ram(0x0020))
#define driver (*(RamDriver *)at_ram(0x0050))
#define bios (*(RamBios *)at_ram(0x00F8))
#define room_list (*(RamRoomList *)at_ram(0x06D0))
#define probes (*(RamProbes *)at_ram(0x06F3))
#define weapons (*(RamWeapons *)at_ram(0x0710))
#define obj (*(RamObj *)at_ram(0x0750))
#define colors (*(RamColors *)at_ram(0x1C00))
#define tiles (*(RamTiles *)at_ram(0x1C80))
#define layers (*(RamLayers *)at_ram(0x1E00))
