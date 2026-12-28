/* Where Maria is held captive (stage 2): a cell behind a gate that only the key opens. She floats there in a column of
 * blue light behind an altar with a green fire, and a robed figure with raised arms stands before it (who it is, the
 * game doesn't say). When the hero strikes for the first time the figure vanishes, the music fades, and the scene of
 * the rescue comes. Once Maria has been set free, the gate leads to another room. */
#include "../hero/hero.h"

/* ---- the gate ---- */

enum { WANTS_RESCUE = 2 };                                   /* game.continued: this scene comes next */
enum { MARIA_IS_FREE = 1 };                                  /* progress[0] */
enum { THROUGH_A_DOOR = 3 };                                 /* game.leaving */

#define gate_leads_to obj.param                              /* the room, and in the low four bits where in it */
#define gate_is_unlocked obj.v2

void cell_gate_works(u8 x)
{
    /* 0 object_set_up, 1 cell_gate_is_locked, 2 key_door_waits, 3 key_door_opens, 4 cell_gate_stays_open, 5
     * does_nothing */
    run_nth(0xD93B, obj.state[x], x);
}

/* The hero strikes it with the key, and then has to walk into it. */
void cell_gate_is_locked(u8 x)
{
    enum { WEAPON_SLOT = 5, KEY = 7, HERO_TOUCHES = 1, HERO_TOUCHES_END = 3 };       /* a slot, its kind, obj.hit_by */

    if (!gate_is_unlocked[x]) {
        if (obj.hit_by[x] == 0 || obj.kind[WEAPON_SLOT] != KEY) return;
        hero.key_used = 1;
        gate_is_unlocked[x]++;
    }
    if (!((game.doors_locked ^ 1) & hero.goes_out)) return;
    if (obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
    game.exit = (gate_leads_to[x] & 0x0F) + 1;
    game.leaving = THROUGH_A_DOOR;
    play_sound(0x90);
    obj.state[x]++;
    obj.v1[x] = 0;                                           /* for key_door_opens */
    obj.timer[x] = 4;
}

/* When the hero has gone through. */
void cell_gate_stays_open(u8 x)
{
    enum { EXIT_DONE_WITH = 0x80, ROOM_WITHOUT_MARIA = 0xA0 };
    if (game.exit & EXIT_DONE_WITH) return;
    obj.state[x]++;
    obj.timer[x] = 4;
    if (progress[0] & MARIA_IS_FREE) gate_leads_to[x] = (gate_leads_to[x] & 0x0F) | ROOM_WITHOUT_MARIA;
    game.exit = gate_leads_to[x] + 1;
}

/* Its bars go up as soon as it opens. */
void cell_gate_bars_work(u8 x)
{
    enum { SET_UP, ARE_DOWN };
    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.picture[x] = 0x1D;
        return;
    case ARE_DOWN:
        if (game.exit != 0) obj.state[x]++;
        return;
    }
    obj.y[x] -= 2;
    if (obj.y[x] >= 0x80) object_clear(x);                   /* past the top of the screen */
}

/* ---- in the cell ---- */

void captive_maria_works(u8 x)
{
    /* 0 object_set_up, 1 captive_maria_floats, 2 captive_maria_sinks, 3 does_nothing */
    run_nth(0xB202, obj.state[x], x);
}

void captive_maria_floats(u8 x)
{
    animate(x, 0xB234);
    SET16(tmp[0], 0x0080);
    cosine_times(obj.timer[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    obj.timer[x]++;
}

/* To the ground. (Nothing is known that would bring her into this state: the rescue is a scene of its own.) */
void captive_maria_sinks(u8 x)
{
    enum { GROUND = 0xBC };
    animate(x, 0xB234);
    set_speed_y(x, 0x0140);
    object_moves_y(x);
    if (obj.y[x] < GROUND) return;
    obj.y[x] = GROUND;
    obj.state[x]++;
}

void worshiper_works(u8 x)
{
    /* 0 object_set_up, 1 worshiper_prays, 2 worshiper_vanishes, 3 worshiper_is_gone */
    run_nth(0xB273, obj.state[x], x);
}

void worshiper_prays(u8 x)
{
    enum { STRIKES = 1 };                                    /* the hero's step */
    animate(x, 0xB297);
    if (obj.step[HERO] != STRIKES) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}

void worshiper_vanishes(u8 x)
{
    enum { MUSIC_FADES = 0x0C };
    if (!animation_ended(x, 0xB2CC)) return;
    card_15(MUSIC_FADES);
    obj.state[x]++;
}

/* Two seconds; then the scene, after which play goes on in the room with the water. */
void worshiper_is_gone(u8 x)
{
    enum { ROOM_AFTER_RESCUE = 9 };
    obj.timer[x] -= 2;
    if (obj.timer[x] != 0) return;
    game.continued |= WANTS_RESCUE;
    game.room_after = ROOM_AFTER_RESCUE;
    object_clear(x);
}

/* The fire lights the altar: a set of colors, of which it goes through two. */
void altar_fire_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        return;
    }
    u8 set = obj.param[x];
    if (colors.effect[set] == 0) colors_animate(rd(0xD8EA + (game.frame >> 2 & 1)), set);
    animate(x, 0xD8DF);
}
