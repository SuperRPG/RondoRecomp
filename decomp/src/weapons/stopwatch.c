/* Richter's stopwatch. Twelve emblems close in from all around the screen to a ring, like the hours on a dial. They
 * go out one after the other, and until the last has, everything else moves slowly and the music waits. Then all rise
 * and fade. */
#include "crashes.h"

enum { FIRST = 4, STOPWATCH = 6 };                           /* the first emblem's slot; the kind */
enum { EMBLEM_CLOSES = 0x16, EMBLEM_STANDS = 0x0E, EMBLEM_GOES_OUT, EMBLEM_RISES };      /* acts */
enum { ALL_OUT = 5, RISES = 6 };                             /* states: stopwatch_ring_waits, stopwatch_ring_rises */

/* How long until an emblem's turn: `turn_wait` frames, and `turn_waits` more times 256. */
#define turn_wait obj.wait
#define turn_waits obj.anim_wait

void stopwatch_works(void)
{
    /* 0 stopwatch_starts, 1 stopwatch_ring_closes, 2 stopwatch_ring_stands, 3 stopwatch_ring_ticks, 4
       stopwatch_ring_runs_out, 5 stopwatch_ring_waits, 6 stopwatch_ring_rises */
    run_state(0xC997);
}

/* The one in slot 5, where the hero's throw puts it, makes the others (4 has its first turn in the next frame). */
void stopwatch_starts(void)
{
    u8 x = game.self;
    u8 place = 4 * (x - FIRST);
    if (place == 4 * (SUBWEAPONS - FIRST)) {
        play_sound(0x5F);
        game.slowed = 1;
        game.music_pauses = 1;
        game.cannot_pause = 1;
        for (u8 y = FIRST; y != WEAPONS_END; y++) obj.kind[y] = STOPWATCH;
    }
    set_x(x, rd16(0xCA87 + place));
    set_y(x, rd16(0xCA89 + place));
    weapon_act_start(EMBLEM_CLOSES, x, RICHTER_WEAPON_ACTS);
    obj.sheet[x] = 1;
    stopwatch_ring_starts(x);
    object_next_state(x);
}

void stopwatch_ring_closes(void)
{
    u8 x = game.self;
    stopwatch_ring_flies(x);
    weapon_act_step(x, RICHTER_WEAPON_ACTS);
    if (obj.anim_wait[x] != 0x73) return;
    obj.act[x] = EMBLEM_STANDS;
    object_next_state(x);
}

void stopwatch_ring_stands(void)
{
    u8 x = game.self;
    if (weapon_act_goes_on(x, RICHTER_WEAPON_ACTS)) return;
    u8 turn = 2 * (x - FIRST);
    turn_wait[x] = rd(0xCAB7 + turn);
    turn_waits[x] = rd(0xCAB8 + turn);
    object_next_state(x);
}

void stopwatch_ring_ticks(void)
{
    u8 x = game.self;
    if (--turn_wait[x] != 0) return;
    if (turn_waits[x] != 0) {
        turn_waits[x]--;
        return;
    }
    weapon_act_start(EMBLEM_GOES_OUT, x, RICHTER_WEAPON_ACTS);
    object_next_state(x);
}

void stopwatch_ring_runs_out(void)
{
    u8 x = game.self;
    if (!weapon_act_goes_on(x, RICHTER_WEAPON_ACTS)) object_next_state(x);
}

/* The last slot's looks whether all are out. */
void stopwatch_ring_waits(void)
{
    if (game.self != WEAPONS_END - 1) return;
    for (u8 x = FIRST; x != WEAPONS_END; x++)
        if (obj.state[x] != ALL_OUT) return;
    for (u8 x = FIRST; x != WEAPONS_END; x++) {
        obj.state[x] = RISES;
        weapon_act_start(EMBLEM_RISES, x, RICHTER_WEAPON_ACTS);
        obj.sheet[x] = 3;
    }
}

void stopwatch_ring_rises(void)
{
    u8 x = game.self;
    obj.y[x]--;
    if (weapon_act_goes_on(x, RICHTER_WEAPON_ACTS)) return;
    game.music_pauses = 2;
    game.slowed = 0;
    object_clear(x);
}
