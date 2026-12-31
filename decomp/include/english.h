/* The English patch's changes to the game's code (src/system/english.c). */
#pragma once
#include "game.h"

typedef enum { ENGLISH_OPENING, ENGLISH_FERRY_2X, ENGLISH_FERRY_4X } EnglishFont;
bool english_letters(EnglishFont which);
u8 english_picture(u16 piece);
