/* The status bar's figures: slots of their own, with other things in their fields than objects have. */
#pragma once

#include "objects.h"

enum { STAGE_NAME = 0x54, STAGE_NUMBER = 0x55, BOSS_BAR = 0x55, SUBWEAPON_SHOWN = 0x56, PANEL = 0x57 };

/* The panel has two sides: the score, or the gold and the lives. It turns over between them. */
#define panel_turn obj.timer[PANEL]                          /* how far, while it does */
#define panel_side obj.v2[PANEL]
#define panel_back_in obj.v3[PANEL]                          /* frames until it goes back to the score; 0: it doesn't */
#define panel_shows obj.v4[PANEL]                            /* the side whose digits are written */
#define panel_banks_kept(n) (&obj.v5[PANEL])[(n) * SLOTS]
enum { GOLD_AND_LIVES, SCORE };

/* what the digits on it say */
#define score_shown(n) (&obj.timer[SUBWEAPON_SHOWN])[(n) * SLOTS]      /* like game.score */
#define lives_shown obj.v3[SUBWEAPON_SHOWN]
#define digits_roll obj.v4[SUBWEAPON_SHOWN]                  /* the score's do when they change, the others don't */
#define digits_rolled obj.v5[SUBWEAPON_SHOWN]                /* by how many lines */
#define score_rolled_to(n) (&obj.v6[SUBWEAPON_SHOWN])[(n) * SLOTS]     /* nobody asks */

/* game.holds */
enum { PAUSED = 1, PANEL_TURNS = 2 };
