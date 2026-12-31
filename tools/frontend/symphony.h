/* Heroes as they are in Symphony of the Night, with their pictures and their moves, to play beside this game's Richter and
 * Maria: Richter, the grown Maria and Alucard. They are at PLAYER SELECT and PLAYER CHANGE (Gameplay page, each with an
 * option of their own; the decompiled game only).
 *
 * The player gives a disc image of their own copy of Symphony of the Night, once: the hero's pictures, their colors and
 * how long each is shown are read from it and kept in a file in the profile folder. The Saturn's disc has all three, the
 * PlayStation's (the American version) Richter and Alucard: Maria could not be played there.
 * Their voices come from it as well: the Saturn's are the Japanese ones, the American PlayStation's the English ones.
 * Nothing of that game comes with the port. symphony_disc.c reads the disc, symphony.c draws, symphony_page.c has them to
 * choose from, symphony_moves.c with a file for each of them moves them, and symphony_voice.c lets them speak. */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "pce/pce.h"
#include "symphony_heroes.h"

typedef struct {
    const char *file;                                        /* in the profile folder */
    const char *name;                                        /* in the port's menus */
    const char *plate;                                       /* in the game's: 8 letters at most, A to Z */
} SymphonyHero;
extern const SymphonyHero SYMPHONY[SY_HEROES];

/* Reads the disc image (.cue, .chd) and writes the file of each hero it has into `dir` (with its slash at the end).
 * The heroes, a bit each; `err` says why `wanted` isn't one of them. */
unsigned symphony_read_disc(const char *disc, const char *dir, int wanted, char *err, int err_len);
/* A hero's pictures from the file there; false: it isn't there, or isn't one. */
bool symphony_load(int hero, const char *dir);
bool symphony_loaded(int hero);
/* Has the hero a voice of their own? Not from a file that version 2.0 wrote. */
bool symphony_speaks(int hero);
/* What they say, over the game's sound: after every pce_audio_render, 44.1 kHz stereo as that is. */
enum { SYMPHONY_VOICE_RATE = 44100 };
void symphony_voice_mix(int16_t *out, int frames);

/* Before every frame: who can be chosen (a bit each), and is the Run control held? Whoever plays as one who can't is this
 * game's Richter. */
void symphony_frame(Pce *p, unsigned ready, bool run_held);

/* Players: 0 Richter, 1 Maria, from SY_PLAYERS on Symphony's. PLAYER CHANGE: who can come next when there is a choice. */
enum { SY_PLAYERS = 2 };
bool symphony_can_be_chosen(void);                           /* one of them at least */
int symphony_who_plays(const Pce *p);
int symphony_next(int player, bool maria, int way);
const char *symphony_player(int player);                     /* the name in the game's letters */
/* The one the game's own GAME OVER menu has at PLAYER CHANGE just now; -1: it isn't there. */
int symphony_at_game_over(const Pce *p);
/* PLAYER CHANGE, from the menu on the port's pause screen: the game changes to `player` when its next frame begins, and
 * starts the stage again (-1: it doesn't after all). Has it still to? */
void symphony_change(int player);
bool symphony_changing(void);
/* At the start: what this keeps goes with the save states. After view_start (widescreen.h). */
void symphony_start(void);

/* ---- between the files ---- */

/* A picture of a hero's: how far its left edge and top are from the hero's middle, facing right */
typedef struct { int x, y, w, h; } SymphonyPicture;
const SymphonyPicture *symphony_picture(int hero, int n);    /* NULL: none */
/* its number for the video chip (vdc_set_paint), and a plate's */
static inline uint16_t symphony_painting(int hero, int n) { return (uint16_t)(hero << 8 | n); }
enum { SYMPHONY_PLATES = 3 };                                /* straight, tilted away, tilted towards us */
enum { SYMPHONY_FIRST_PLATE = SY_HEROES << 8, SYMPHONY_PAINTINGS = SYMPHONY_FIRST_PLATE + SY_HEROES * SYMPHONY_PLATES };

/* What a hero does, picture by picture: so many frames, which picture. Behind the last one frames is 0: it starts over at
 * `picture`; or STAYS. */
typedef struct { uint16_t frames, picture; } SymphonyStep;
enum { SYMPHONY_STAYS = 0xFFFF };
const SymphonyStep *symphony_act(int hero, int act);         /* symphony_acts.h */

/* symphony_page.c: on a file's page. The picture for so many frames after the hero has been chosen (-1: they aren't), and
 * a plate with the name from what is in video RAM: 64 by 16, in the page's colors. */
uint8_t symphony_stands(int hero, int frames);
const uint8_t *symphony_plate(const Pce *p, int hero, int which);

/* symphony_voice.c: a hero's voices, from behind the pictures in the open file (NULL: none); nothing more is said just now */
void symphony_voices_load(int hero, FILE *f);
void symphony_quiet(void);

/* symphony_moves.c: puts what the game's code asks for in place, or takes it away */
void symphony_moves_on(Pce *p, unsigned ready, bool run_held);
void symphony_moves_go_with_states(void);
/* A state is back: one from a version in which Symphony's Richter was no hero of his own, played as he was, is his. */
void symphony_state_loaded(Pce *p);
