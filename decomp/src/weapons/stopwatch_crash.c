/* The stopwatch's item crash. Twelve emblems close in to a ring, like the hours on a dial, as they do for the
 * stopwatch itself (stopwatch.c), and time stands still. Then one after another flies at an enemy and back, or just
 * goes out if there is none; when the last has, all rise and fade. They have the slots 4 to $0F. */
#include "crashes.h"

enum { CRASH_EMBLEM = 0x10 };                                /* the kind */
enum { EMBLEM_GOES_OUT = 0x0F, EMBLEM_TURNS = 0x16 };        /* acts */
enum { EMBLEMS = 4, STRIKE_TIME = 0x70 };
enum { EMBLEM_PLACES = 0xCA87, EMBLEM_COURSES = 0xD025 };    /* where they start, x and y each; and which way */

#define emblem_time obj.anim_wait

/* ---- the ring, the stopwatch's too ---- */

void stopwatch_ring_starts(u8 x)
{
    set_pace(x, 0x04E0);
    course[x] = rd(EMBLEM_COURSES + x);
    emblem_time[x] = 0x46;
}

void stopwatch_ring_flies(u8 x)
{
    if (emblem_time[x] == 0x73) return;
    object_moves_yx(x);
    course[x] += 2;
    set_speed_on_course(x);
    emblem_time[x]++;
}

/* ---- the crash ---- */

void stopwatch_crash_works(void)
{
    /* 0 stopwatch_crash_starts, 1 stopwatch_ring_closes, 2 stopwatch_ring_stands, 3 stopwatch_crash_aims,
       4 stopwatch_crash_strikes, 5 stopwatch_ring_runs_out, 6 stopwatch_ring_waits, 7 stopwatch_ring_rises */
    run_state(0xD5B3);
}

/* The first one, in the subweapon's slot, makes all the others. */
void stopwatch_crash_starts(void)
{
    u8 x = game.self;
    u8 place = (x - EMBLEMS) << 2;
    if (place == (SUBWEAPONS - EMBLEMS) << 2) {
        play_sound(0x5F);
        game.slowed = 2;
        game.music_pauses = 1;
        for (int n = EMBLEMS; n < WEAPONS_END; n++) obj.kind[n] = CRASH_EMBLEM;
    }
    set_x(x, rd16(EMBLEM_PLACES + place));
    set_y(x, rd16(EMBLEM_PLACES + 2 + place));
    obj.palette[x] = 0x85;
    stopwatch_ring_starts(x);
    weapon_starts(EMBLEM_TURNS, x);
}

/* Each waits for its turn (stopwatch_ring_stands has set how long). */
void stopwatch_crash_aims(void)
{
    u8 enemy;

    u8 x = game.self;
    if (--obj.wait[x] != 0) return;
    if (emblem_time[x] != 0) {
        emblem_time[x]--;
        return;
    }
    weapon_act_start(EMBLEM_TURNS, x, RICHTER_WEAPON_ACTS);
    if (!stopwatch_crash_finds_enemy(&enemy)) {
        weapon_act_start(EMBLEM_GOES_OUT, x, RICHTER_WEAPON_ACTS);
        emblem_time[x] = 0;
        object_next_state(x);
        return;
    }
    set_speed_at(x, weapon_angle_to(x, enemy), 0x0380);
    emblem_time[x] = STRIKE_TIME;
    obj.weapon[x] = AS_ANIMAL;
    weapon_strikes(x);
    object_next_state(x);
}

/* Through the enemy, and back the same way. */
void stopwatch_crash_strikes(void)
{
    u8 x = game.self;
    if (weapon_act_ended(x, RICHTER_WEAPON_ACTS)) {
        obj.side[x] = 0;
        obj.palette[x] = 0;
        object_next_state(x);
        return;
    }
    if (emblem_time[x] == 0) {
        weapon_stops(x);
        obj.side[x] = 0;
        obj.act[x] = EMBLEM_GOES_OUT;
        return;
    }
    if (emblem_time[x] == STRIKE_TIME / 2) {
        turn_speed_x(x);
        turn_speed_y(x);
    }
    emblem_time[x]--;
    object_moves_yx(x);
}

/* The first one on the screen that is still alive. */
bool stopwatch_crash_finds_enemy(u8 *r_enemy)
{
    u8 enemy = OBJECTS_START;
    while (enemy < SLOTS && !(obj.side[enemy] == AN_ENEMY && (s8)obj.life[enemy] >= 0
                              && (SEEN_PAGE(enemy) | obj.y_page[enemy]) == 0)) enemy++;
    if (r_enemy) *r_enemy = enemy;
    return enemy < SLOTS;
}
