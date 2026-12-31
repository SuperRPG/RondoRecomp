/* What each of Symphony's heroes does, by the pictures that show it (symphony_act): in the order in which
 * symphony_disc.c has their places on the disc. */
#pragma once
#include <stdint.h>

/* The number a hero's picture has in that game, and the one it is kept with (1 to 255; 0: it isn't): some are for what
 * the hero doesn't do here, and there has to be room for the pictures of what they strike with. */
static inline uint8_t richters_picture(int n) { return (uint8_t)(n <= 212 ? n : 0); }
enum RichterAct {
    SY_LOOKS_UP, SY_STOPS_RUNNING, SY_STANDS, SY_WALKS, SY_LANDS_LOW, SY_CROUCHES, SY_LANDS, SY_GOES_DOWN, SY_GETS_UP,
    SY_JUMPS_UP, SY_JUMPS, SY_COMES_DOWN, SY_FALLS, SY_FLIPS, SY_RUNS, SY_SLIDES, SY_KICKS, SY_TURNS_AWAY, SY_RISES,
    SY_DASHES, SY_RICHTER_ACTS
};

/* Maria, and behind her pictures those of what she shoots */
#define MA(n) ((n) >= 12 && (n) <= 207 ? (n) - 11 : (n) == 216 ? 197 : (n) >= 219 && (n) <= 221 ? (n) - 21 : (n) == 235 ? 201 : \
               (n) >= 253 && (n) <= 265 ? (n) - 51 : (n) == 302 || (n) == 303 ? (n) - 87 : (n) == 353 || (n) == 354 ? (n) - 136 : \
               (n) >= 371 && (n) <= 381 ? (n) - 152 : 0)
static inline uint8_t marias_picture(int n) { return (uint8_t)MA(n); }
enum { MA_SHOT = 229 };                                      /* the first is one further on */
enum { MA_SHOT_BALL = 1, MA_SHOT_SLANTING = 5, MA_SHOT_BIG = 9, MA_SHOT_DISC = 17, MA_SHOT_GREEN = 21, MA_SHOTS = 21 };
enum MariaAct {
    MA_STANDS, MA_WALKS, MA_RUNS, MA_STOPS_RUNNING, MA_GOES_DOWN, MA_CROUCHES, MA_GETS_UP, MA_JUMPS_UP, MA_JUMPS, MA_FALLS,
    MA_FLIES_UP, MA_FLIES, MA_SLIDES, MA_ROLLS, MA_KICKS_FLYING, MA_TURNS_AWAY, MA_BOUNCES, MA_BACKDASHES, MA_BACKDASHED,
    MA_STEADIES, MA_KICKS, MA_KICKED, MA_KICKS_LOW, MA_KICKED_LOW, MA_KICKS_RISING, MA_KICKS_FALLING, MA_DIVES, MA_STOMPS,
    MA_SHOOTS, MA_HAS_SHOT, MA_SHOOTS_LOW, MA_SHOOTS_IN_AIR, MA_SHOOTS_SLANTING,
    MA_BALL, MA_BALL_SLANTING, MA_BIG_BALL, MA_DISC, SY_MARIA_ACTS
};

/* Alucard, and behind his pictures those of his sword */
#define AL(n) ((n) <= 85 ? (n) : (n) >= 91 && (n) <= 123 ? (n) - 5 : (n) >= 142 && (n) <= 163 ? (n) - 23 : \
               (n) >= 165 && (n) <= 168 ? (n) - 24 : (n) == 176 ? 145 : (n) >= 180 && (n) <= 216 ? (n) - 34 : 0)
static inline uint8_t alucards_picture(int n) { return (uint8_t)AL(n); }
enum { AL_SWORD = 182, AL_SWORDS = 62 };                     /* the first is one further on */
enum AlucardAct {
    AL_LOOKS_UP, AL_STANDS, AL_STILL, AL_TURNS_AWAY, AL_WAITS, AL_STARTS_WALKING, AL_WALKS_IN, AL_WALKS, AL_TURNS,
    AL_TURNED, AL_STOPS, AL_GOES_DOWN, AL_GETS_UP, AL_LANDS_HARD, AL_JUMPS_UP, AL_RISES, AL_LEANS, AL_JUMPS,
    AL_STRAIGHTENS, AL_STARTS_TO_FALL, AL_FALLS, AL_LANDS, AL_FALLS_ON, AL_JUMPS_AGAIN, AL_DIVES, AL_LANDS_LOW,
    AL_LETS_GO, AL_BACKDASHES, AL_SWINGS, AL_SWINGS_LOW, AL_SWINGS_SLANTING, AL_SWINGS_RISING, AL_SWINGS_FALLING,
    AL_SWINGS_DOWN, SY_ALUCARD_ACTS
};

/* What the heroes say. Not each of them has all of it. */
enum SymphonyVoice {
    SV_ATTACK_A, SV_ATTACK_B, SV_ATTACK_C, SV_ATTACK_D,      /* grunts, with a blow or a move */
    SV_CRASH, SV_CRASH_WATER, SV_CRASH_CROSS,                /* an item crash (without one of its own: the first) */
    SV_HURT_A, SV_HURT_B, SV_HURT_C, SV_HURT_D, SV_HURT_E, SV_THROWN, SV_DEATH,
    SV_DIVE, SV_CURSED, SV_VOICES
};
