/* The game's work RAM. Written by tools/draft.py --ram from config/ram.tsv: change that. */
#pragma once
#include "game.h"

/* the original's scratch bytes; some hand values over */
#define tmp at_ram(0x0000)
/* the same, mostly for what is handed to a routine */
#define arg at_ram(0x0010)
/* how the System Card plays a track: $41 over and over, $42 once */
#define music_mode (*at_ram(0x0018))
/* frames since the scene began, which its script's commands wait for; some count down with the first byte when it is over */
#define scene_clock at_ram(0x007A)
/* a pointer to what an object reads */
#define script at_ram(0x007E)
/* System Card's: which interrupts go to the game's own routines: 2 the video chip's, 4 the timer's */
#define own_interrupts (*at_ram(0x00F5))
/* System Card's: where in video RAM the sprites' table is */
#define sprite_table_at at_ram(0x0214)
/* what each of the five pads holds (System Card) */
#define pads_held at_ram(0x0228)
/* what each of the five pads has pressed anew (System Card): up $10, right $20, down $40, left $80, I 1, II 2, SELECT 4, RUN 8 */
#define pads_pressed at_ram(0x022D)
/* six more of these */
#define spare at_ram(0x06FF)
/* letters, tiles and dots on their way to video RAM */
#define buffer at_ram(0x1B40)
/* the hidden stage select: the stage chosen, 0 to 0x16 */
#define select_line (*at_ram(0x1B80))
/* the character chosen there */
#define select_character (*at_ram(0x1B81))
/* 16 colors on their way */
#define color_line at_ram(0x1C60)
/* the area's screens, 16 by 16: which picture of 256x256 each is */
#define level_grid at_ram(0x1D00)
/* what the save file remembers */
#define progress at_ram(0x1F40)
/* the last boss's room goes line by line: for each two lines (or eight) whether they are gone (bit 7), and how far they are to the side */
#define dissolve at_ram(0x1F90)

typedef struct {
    u8 seed[3];                     /* 2020 */
    u8 random;                      /* 2023: a new one at each call of random_next */
    u8 score[3];                    /* 2024: decimal, the lowest digits first */
    u8 file;                        /* 2027: the save file in use: where it is in the backup RAM's table; bit 7: none */
    u8 at_2028[0x7];
    u8 other_banks;                 /* 202F: bit 0: pictures come from other banks; never set */
    u8 mode;                        /* 2030: 2 opening, 3 demo, 4 file menu, 5 play, 6 on to another area, 7 game over, 9 and 10 scenes */
    u8 phase;                       /* 2031: of the mode */
    u8 ticks;                       /* 2032: screens, counted by the interrupt */
    u8 busy;                        /* 2033: the frame's work isn't done yet */
    u8 sound_busy;                  /* 2034 */
    u8 demo;                        /* 2035: 1 while a demo plays */
    u8 at_2036[0x1];
    u8 step;                        /* 2037: of the phase */
    u8 leaving;                     /* 2038: how the play ends: what comes next */
    u8 dark_for;                    /* 2039: screens until the picture is turned on */
    u8 interrupts;                  /* 203A: the video chip's, as they came */
    u8 holds;                       /* 203B: bit 0: paused; bit 1: the panel with the score and the hearts turns around */
    u8 cannot_pause;                /* 203C: START does nothing */
    u8 at_203D[0x1];
    u8 next_demo;                   /* 203E: 0 the story, 1-4 a hero in a stage */
    u8 not_read;                    /* 203F */
    u8 not_read_either;             /* 2040 */
    u8 at_2041[0x4];
    u8 raster;                      /* 2045: which routine splits the screen; 0: none */
    u8 raster_line;                 /* 2046: where it starts */
    u8 screens;                     /* 2047: all of them, counted; game.ticks only those whose frame was done in time */
    u8 at_2048[0x2];
    u8 vdc_control;                 /* 204A: register 5 of the video chip */
    u8 vdc_control_high;            /* 204B: register 5's high byte: 0: video RAM is stepped through word by word */
    u8 width;                       /* 204C: of the picture: which of two; 0: 256 pixels, the only one used */
    u8 at_204D[0x2];
    u8 vdc_register;                /* 204F: the one selected */
    u8 at_2050[0x28];
    u8 countdown;                   /* 2078: frames until something: the logo's colors, a demo's end */
    u8 countdown_2;                 /* 2079: the logo's second one */
    u8 at_207A[0x2];
    u8 demo_buttons;                /* 207C: the pad as a demo's recording has it */
    u8 demo_frames;                 /* 207D: how much longer it stays so */
    u8 at_207E[0x2];
    u8 substep;                     /* 2080: of the phase, where one has steps of its own: menus, the end of a stage */
    u8 stage;                       /* 2081: two for each stage, the other route's with bit 0; $10 the last. bit 7: under way */
    u8 part;                        /* 2082: of the stage */
    u8 room;                        /* 2083 */
    u8 way_on;                      /* 2084: how the next part of the stage is reached: which of the routines in level/way_on.c */
    u8 way_step;                    /* 2085: which step of that; doors open at 2 */
    u8 room_before;                 /* 2086: the room before this one */
    u8 entrance;                    /* 2087 */
    u8 walk_step;                   /* 2088: of the walk through a door from room to room */
    u8 hero_is_down;                /* 2089: dead, and the fall or the blood is over */
    u8 arrival;                     /* 208A: how the hero comes in: which of the routines at A003 */
    u8 frame;                       /* 208B: counts the frames of play */
    u8 exit;                        /* 208C: the exit taken, from 1; 5 and more are another way out of the stage; bit 7: done with */
    u8 lives;                       /* 208D: decimal */
    u8 flags;                       /* 208E: 1: the stage's title has been shown; 4: the boss's bar is there */
    u8 switches;                    /* 208F: bits that objects set for each other */
    u8 life_taken;                  /* 2090: the stage's extra life has been taken: there is a big heart in its place */
    u8 not_read_too;                /* 2091 */
    u8 stage_flag;                  /* 2092: each stage's own use */
    u8 subweapon;                   /* 2093 */
    u8 hearts;                      /* 2094: decimal */
    u8 hearts_shown;                /* 2095: the number in the panel: goes after game.hearts */
    u8 gold[2];                     /* 2096: what has been picked up, decimal, the lowest digits first */
    u8 health;                      /* 2098 */
    u8 health_shown;                /* 2099: how long the bar is: goes after game.health, one a frame */
    u8 wants;                       /* 209A: what else is wanted of the mode: system/system.h, WANTS_... */
    u8 music_pauses;                /* 209B: 1: the disc's music has to stop for a while, 2: to go on */
    u8 tune;                        /* 209C: what the disc plays: number in the list of tracks */
    u8 chip_tune;                   /* 209D: what the sound chip plays instead of the disc */
    u8 sprite_order;                /* 209E: which slots' sprites come first */
    u8 character;                   /* 209F: 0 Richter, 1 Maria */
    u8 hero_loaded;                 /* 20A0: whose code and pictures are in memory; $FF: nobody's */
    u8 stage_asked;                 /* 20A1: game.stage as it was before the area was set up; bit 6: that very stage, not the one after it */
    u8 area;                        /* 20A2: whose data is loaded */
    u8 room_after;                  /* 20A3: where play goes on after a scene */
    u8 at_20A4[0x1C];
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
    u8 at_20DC[0x633];
    u8 flicker_turn;                /* 270F: which of its ten colors what flickers has */
    u8 at_2710[0x30];
    u8 wiped_out;                   /* 2740: all that it can kill dies: 1 the room is over, 2 the rosary */
    u8 rosary;                      /* 2741: one is at work */
    u8 boss_health_shown;           /* 2742: how long the boss's bar is: goes after the boss's health, one a frame */
    u8 doors_locked;                /* 2743: 1: no door lets the hero out */
    u8 room_starts;                 /* 2744: what is in the first picture is being made */
    u8 at_2745[0x1493];
    u8 slowed;                      /* 3BD8: in which frames others work: 0 all, 1 the stopwatch, 2 an item crash, 3 one of four */
    u8 at_3BD9[0x333];
    u8 kept_banks[3];               /* 3F0C: windows 4-6 as they were before the sound driver's */
    u8 at_3F0F[0x15];
    u8 choice;                      /* 3F24: GAME OVER's menu: 0 on with the stage, 1 to the title, 2 on as the other hero; the file menu: what is wrong with the backup RAM */
    u8 at_3F25[0xB];
    u8 vdc_control_now;             /* 3F30: game.vdc_control as this frame's picture has it */
    u8 raster_now;                  /* 3F31: game.raster, the same */
    u8 raster_line_now;             /* 3F32 */
    u8 split;                       /* 3F33: which part of the screen the raster routine is at */
    u8 at_3F34[0x4C];
    u8 narrow;                      /* 3F80: not 0: the picture is 8 pixels narrower; never set */
    u8 at_3F81[0x2];
    u8 can_skip;                    /* 3F83: RUN skips the opening: the title has been seen, or the backup RAM knows the player */
    u8 logo_seen;                   /* 3F84: 1 once the logo has been shown to its end: from then on RUN skips it */
} RamGame;
_Static_assert(sizeof(RamGame) == 0x1F65, "game");

typedef struct {
    u8 bit;                         /* 2050: the bit of the channel at work */
    u8 playing;                     /* 2051: a bit for each channel with something to play: 0-5 the music's, 6 and 7 the effects' */
    u8 at_work;                     /* 2052: that channel */
    u8 next[2];                     /* 2053: where its next command is */
    u8 value[2];                    /* 2055: what is being worked out: a product, a pitch, an address */
    u8 rest[2];                     /* 2057: of a division; and what the pitch needs on the way (sound/pitch.c, psg.c) */
    u8 divisor;                     /* 2059 */
    u8 quotient[2];                 /* 205A */
    u8 entry[2];                    /* 205C: a sound's entry in its table */
    u8 at_205E[0x13];
    u8 stereo;                      /* 2071: 0: mono */
    u8 at_2072[0x25E];
    u8 sound;                       /* 22D0: the one asked for last */
    u8 at_22D1[0x9];
    u8 fade;                        /* 22DA: the music fades out: what is off its volume by now; 0: it doesn't */
    u8 fade_wait;                   /* 22DB */
    u8 at_22DC[0x4];
    u8 busy;                        /* 22E0: starting a sound: the interrupt leaves it alone */
    u8 paused;                      /* 22E1: what it knows of the game's pause */
    u8 command;                     /* 22E2 */
    u8 args[3];                     /* 22E3: of the command */
    u8 fast;                        /* 22E6: bit 0: a tick in nearly every frame, whatever the tempo; nobody sets it */
    u8 transfer;                    /* 22E7: a block transfer, written as an instruction: a waveform goes to the sound chip */
    u8 transfer_from[2];            /* 22E8 */
    u8 transfer_to[2];              /* 22EA */
    u8 transfer_size[2];            /* 22EC */
    u8 transfer_end;                /* 22EE */
    u8 at_22EF[0x309];
    u8 voice_priority;              /* 25F8 */
    u8 voice_flags;                 /* 25F9: 1 it waits for the one before it to stop, $80 it is in the table for stages 6 and 7 */
    u8 at_25FA[0x1];
    u8 samples_pending;             /* 25FB */
    u8 voice;                       /* 25FC: which one */
} RamDriver;
_Static_assert(sizeof(RamDriver) == 0x5AD, "driver");

typedef struct {
    u8 turn_wait;                   /* 20C4: on stairs: how long the pad has pointed the other way, up to 7 frames */
    u8 at_20C5[0x1];
    u8 has_turned;                  /* 20C6: in the air: once is all they can turn around */
    u8 at_20C7[0x3];
    u8 sunk_in_object;              /* 20CA: how far the feet are in the object they stand on (hero_lands_on) */
    u8 pushed;                      /* 20CB: how far an object pushes them aside */
    u8 at_20CC[0x4];
    u8 crash;                       /* 20D0: Maria's item crash: 0 phoenix, 1 tiger, 2 turtle, 3 dragon, 4 egg, 5 key, 6 song */
    u8 crash_step;                  /* 20D1 */
    u8 crash_sign;                  /* 20D2: between Maria and the animal of her crash: 1 it is where she is, 2 she is on it */
    u8 not_read;                    /* 20D3 */
    u8 at_20D4[0x1];
    u8 over_falls;                  /* 20D5: from the pool over the waterfall into the river (stage 4'): bit 0: they face left, bit 1: they are on a raft */
    u8 at_20D6[0x1AED];
    u8 ground[5];                   /* 3BC3: what the level has below the hero's middle, front, back, and further in front (15 and 23 pixels) */
    u8 sunk[5];                     /* 3BC8: how far down in their cells those places are: to come up by */
    u8 cell_x[5];                   /* 3BCD: and how far across */
    u8 to_stairs;                   /* 3BD2: pixels to walk to the foot of the stairs, signed */
    u8 on_stairs;                   /* 3BD3: 1: on stairs, or on the animal of an item crash: walls and floors don't count */
    u8 past_flight;                 /* 3BD4: where stairs caught in a fall end: do they face left there? */
    u8 attack;                      /* 3BD5: what they strike with: 0 the whip or the doves, 1 to 3 the subweapon and how it is thrown, $FF Maria's fist */
    u8 subweapon_unloaded;          /* 3BD6: the subweapon's pictures have to be loaded before it is thrown */
    u8 goes_out;                    /* 3BD7: they stand or walk facing the nearer side of the screen: doors let them out */
    u8 at_3BD8[0x1];
    u8 on_flight[4];                /* 3BD9: 1 while they are on stairs in the state of 5 to 8: exits on stairs ask for it */
    u8 kept_select;                 /* 3BDD: SELECT, pressed too early and kept until it can be done */
    u8 invisible;                   /* 3BDE: the potion: counts down, a step in four frames */
    u8 kept_buttons;                /* 3BDF: I and II, the same */
    u8 crash_affordable;            /* 3BE0: $0F: there are hearts for an item crash; their number flashes */
    u8 whip_has_hit;                /* 3BE1 */
    u8 petrified;                   /* 3BE2: turned to stone, until buttons are pressed often enough */
    u8 shaken;                      /* 3BE3: those presses, 8 */
    u8 under_ceiling;               /* 3BE4: Maria has no room to stand up */
    u8 fist_step;                   /* 3BE5: how much of the pad's way for Maria's fist is in */
    u8 fist_wait;                   /* 3BE6: frames for the next of it */
    u8 fist_ready;                  /* 3BE7 */
    u8 slowed;                      /* 3BE8: they work every other frame only, so many frames */
    u8 slowed_rounds;               /* 3BE9: and as many times 256 */
    u8 kept_sprite_order;           /* 3BEA: game.sprite_order from before Richter's rain or Maria's phoenix */
    u8 whip_hit_x;                  /* 3BEB: the middle of what the whip hit last */
    u8 whip_hit_y;                  /* 3BEC */
    u8 whip_tip_x;                  /* 3BED: and the whip's tip then */
    u8 whip_tip_y;                  /* 3BEE */
    u8 key_used;                    /* 3BEF: the subweapon key has opened a door: it is gone */
    u8 in_scene;                    /* 3BF0: a scene has them stand still, looking */
    u8 backflip;                    /* 3BF1: Richter's: $80 not from this jump, 1 under way */
    u8 jumped_from[2];              /* 3BF2: Maria's jump: where in the level; nobody reads it */
    u8 fell_out;                    /* 3BF4: out of the room's bottom: dead */
    u8 fell_out_wait;               /* 3BF5 */
    u8 carrier;                     /* 3BF6: slot of the object they stand on */
    u8 cannot_die;                  /* 3BF7: the last bit of health stays: a boss is dying */
    u8 pad_was[4];                  /* 3BF8: Richter's: the pad in the last four frames */
} RamHero;
_Static_assert(sizeof(RamHero) == 0x1B38, "hero");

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
    u8 at_low[8];                   /* 22F0: where its next command is */
    u8 at_high[8];                  /* 22F8 */
    u8 tempo_speed[8];              /* 2300: the tempo slides: 256ths a tick */
    u8 tempo_part[8];               /* 2308 */
    u8 tempo_target[8];             /* 2310 */
    u8 tick_part[8];                /* 2318: how much of a tick has gone by */
    u8 tempo[8];                    /* 2320: 256ths of a tick in a frame */
    u8 ticks_left[8];               /* 2328: until the next note */
    u8 held_for[8];                 /* 2330: ticks until the note is let go */
    u8 length[8];                   /* 2338: of the note, in ticks */
    u8 gate[8];                     /* 2340: how much of its length the note is held, in 16ths; 0: all */
    u8 loop_count[0x10];            /* 2348: two loops, one inside the other: the second one's are 8 further on */
    u8 loop_volume[0x10];           /* 2358: what each time round has added */
    u8 loop_pitch_part[0x10];       /* 2368 */
    u8 loop_pitch[0x10];            /* 2378 */
    u8 loop_low[0x10];              /* 2388: where it starts */
    u8 loop_high[0x10];             /* 2398 */
    u8 ending[8];                   /* 23A8: a part with two endings: 0 the first time, 1 at the first ending, 2 the second time */
    u8 repeat_low[8];               /* 23B0: where that part starts */
    u8 repeat_high[8];              /* 23B8 */
    u8 ending_low[8];               /* 23C0: where the second ending starts */
    u8 ending_high[8];              /* 23C8 */
    u8 quieter_speed_part[8];       /* 23D0: the volume slides */
    u8 quieter_speed[8];            /* 23D8 */
    u8 quieter_part[8];             /* 23E0 */
    u8 quieter[8];                  /* 23E8: the channel's volume: how much is off (0-15) */
    u8 quieter_target[8];           /* 23F0 */
    u8 volume[8];                   /* 23F8: the note's: $10-$1F; 0 a rest */
    u8 pan_speed_part[8];           /* 2400 */
    u8 pan_speed[8];                /* 2408 */
    u8 pan_part[8];                 /* 2410 */
    u8 pan[8];                      /* 2418: 1 right, 8 the middle, 15 left */
    u8 pan_target[8];               /* 2420 */
    u8 pan_set[8];                  /* 2428: where it was put last, without the slides */
    u8 spare1[8];                   /* 2430: set, but never read */
    u8 bend_left[8];                /* 2438: ticks until the pitch gets where it slides to */
    u8 bend_wait[8];                /* 2440: ticks until it starts to */
    u8 pitch_part[8];               /* 2448: 256ths of a semitone */
    u8 pitch[8];                    /* 2450: the note */
    u8 bend_step_part[8];           /* 2458: a tick */
    u8 bend_step[8];                /* 2460 */
    u8 bend_target_part[8];         /* 2468 */
    u8 bend_target[8];              /* 2470 */
    u8 bend_in[8];                  /* 2478: ticks each note takes to slide to its pitch; 0: it starts there */
    u8 bend_in_wait[8];             /* 2480 */
    u8 bend_in_from_last[8];        /* 2488: 1 from the last note, 0 from so far below: */
    u8 bend_in_below_part[8];       /* 2490 */
    u8 bend_in_below[8];            /* 2498 */
    u8 vibrato_waited[8];           /* 24A0 */
    u8 vibrato_at[8];               /* 24A8: its angle: 128 a turn */
    u8 vibrato_part[8];             /* 24B0 */
    u8 vibrato[8];                  /* 24B8: how deep it is by now */
    u8 vibrato_depth[8];            /* 24C0: how deep it gets; 0: none */
    u8 vibrato_wait[8];             /* 24C8: ticks into the note */
    u8 vibrato_speed[8];            /* 24D0 */
    u8 vibrato_swell_part[8];       /* 24D8: deeper by this much each tick */
    u8 vibrato_swell[8];            /* 24E0 */
    u8 jitter_at_part[8];           /* 24E8 */
    u8 jitter_at[8];                /* 24F0: the pitch jumps about: place in the random numbers */
    u8 jitter_speed[8];             /* 24F8: 0: it doesn't */
    u8 jitter_mask_part[8];         /* 2500: how far */
    u8 jitter_mask[8];              /* 2508 */
    u8 tremolo_at[8];               /* 2510 */
    u8 tremolo_waited[8];           /* 2518 */
    u8 tremolo_depth[8];            /* 2520: no sound of the game has any */
    u8 tremolo_speed[8];            /* 2528 */
    u8 tremolo_wait[8];             /* 2530 */
    u8 instrument[8];               /* 2538: its waveform; $FF noise */
    u8 transpose[8];                /* 2540: semitones */
    u8 detune[8];                   /* 2548: 256ths of one */
    u8 rests[8];                    /* 2550 */
    u8 release[8];                  /* 2558: how fast a note let go dies away; 0: at once */
    u8 released_part[8];            /* 2560 */
    u8 released[8];                 /* 2568: volume it has lost since */
    u8 attack_time[8];              /* 2570: the envelope: frames for each step up to full volume */
    u8 attack_from[8];              /* 2578: how much is off at first */
    u8 decay_time[8];               /* 2580: frames for each step down to: */
    u8 fade_time[8];                /* 2588: and from there on */
    u8 sustain[8];                  /* 2590: how much is off then */
    u8 envelope[8];                 /* 2598: 1 starts, 2 rises, 3 falls, 4 fades; 0 none */
    u8 envelope_wait[8];            /* 25A0 */
    u8 envelope_off[8];             /* 25A8: what it takes off the volume */
    u8 spare2[8];                   /* 25B0 */
    u8 sound[8];                    /* 25B8: which one it plays; for 6 and 7: 0 none, and the music has the sound chip's channel */
    u8 usual_gate[8];               /* 25C0: for the notes to come */
    u8 usual_volume[8];             /* 25C8 */
    u8 back_low[8];                 /* 25D0: where a part played by a call goes back to */
    u8 back_high[8];                /* 25D8 */
    u8 spare3[8];                   /* 25E0 */
    u8 at_25E8[0x8];
    u8 priority[8];                 /* 25F0: of its sound: one with less doesn't get it */
} RamChannel;
_Static_assert(sizeof(RamChannel) == 0x308, "channel");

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
    u8 shown_x_part[9];             /* 3E30 */
    u8 shown_x[9];                  /* 3E39: as this frame's picture has them */
    u8 shown_x_high[9];             /* 3E42 */
    u8 shown_y_part[9];             /* 3E4B */
    u8 shown_y[9];                  /* 3E54 */
    u8 shown_y_high[9];             /* 3E5D */
    u8 squares[8];                  /* 3E66: how many squares of 32 pixels a layer's new column or row has; bit 7: from two before the picture's edge on */
    u8 speed_y_part[8];             /* 3E6E */
    u8 speed_y[8];                  /* 3E76 */
    u8 speed_x_part[8];             /* 3E7E */
    u8 speed_x[8];                  /* 3E86 */
    u8 y_page[8];                   /* 3E8E */
    u8 x_page[8];                   /* 3E96 */
    u8 moved_x[8];                  /* 3E9E: pixels in this frame */
    u8 moved_y[8];                  /* 3EA6 */
    u8 screen;                      /* 3EAE: the picture of level_grid that layer 0's corner is in; nobody reads it */
    u8 at_3EAF[0x7];
    u8 background;                  /* 3EB6: what the room's background does: which of the routines in level/backgrounds.c */
    u8 at_3EB7[0x1];
    u8 shake_y;                     /* 3EB8: layer 0's height while the picture shakes or the ship rocks */
    u8 shake_y_high;                /* 3EB9 */
    u8 draws_near;                  /* 3EBA: not 0: new columns and rows come 32 pixels outside the screen, not 64. Nobody sets it */
    u8 list_y;                      /* 3EBB: layer 0's height for the heights in the room's list */
    u8 shown_shake_y;               /* 3EBC */
    u8 rocking;                     /* 3EBD: the angle of the ship's rocking */
    u8 first_page[8];               /* 3EBE: how far the room goes */
    u8 last_page;                   /* 3EC6 */
    u8 last_x;                      /* 3EC7 */
    u8 at_3EC8[0x6];
    u8 top_page;                    /* 3ECE: how high the camera goes: this page's beginning */
    u8 at_3ECF[0x7];
    u8 bottom_page;                 /* 3ED6: and how low: this page */
    u8 bottom_y;                    /* 3ED7: at this height */
    u8 at_3ED8[0xE];
    u8 moved_y_part[8];             /* 3EE6: kept, but nobody reads it */
} RamLayers;
_Static_assert(sizeof(RamLayers) == 0xEE, "layers");

#define game (*(RamGame *)at_ram(0x0020))
#define driver (*(RamDriver *)at_ram(0x0050))
#define hero (*(RamHero *)at_ram(0x00C4))
#define bios (*(RamBios *)at_ram(0x00F8))
#define channel (*(RamChannel *)at_ram(0x02F0))
#define room_list (*(RamRoomList *)at_ram(0x06D0))
#define probes (*(RamProbes *)at_ram(0x06F3))
#define weapons (*(RamWeapons *)at_ram(0x0710))
#define obj (*(RamObj *)at_ram(0x0750))
#define colors (*(RamColors *)at_ram(0x1C00))
#define tiles (*(RamTiles *)at_ram(0x1C80))
#define layers (*(RamLayers *)at_ram(0x1E00))
