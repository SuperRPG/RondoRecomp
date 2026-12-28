/* The ways through stage 4': statues that sink into the ground when they are struck, and let a beam down; the iron
 * gates between its parts; the cell where Iris is held captive, with its door and grate; and the exit where the river
 * ends.
 *
 * And what has its code in another bank: the hanging bridges and the ferryman's words. */
#include "../hero/hero.h"
#include "../system/system.h"

enum { THROUGH_A_DOOR = 3 };                                 /* game.leaving */
enum { EXIT_DONE_WITH = 0x80 };                              /* game.exit */
enum { DOORS_OPEN = 2 };                                     /* game.way_step */
enum { FADE_MUSIC = 0x0C };                                  /* for the CD */
enum { HERO_BODY = 1, HERO_BODY_END = 3, HERO_WEAPONS = 5 }; /* obj.hit_by */
enum { BEAM = 2, IS_DOWN = 0x14 };                           /* a place in level_grid, and what is there then */

static bool hero_goes_in(u8 x)
{
    bool may_go = (game.doors_locked ^ 1) & hero.goes_out;
    return may_go && obj.hit_by[x] >= HERO_BODY && obj.hit_by[x] < HERO_BODY_END;
}

/* ---- the statues ---- */

/* Of stone. When both of a pair have been struck the beam that hangs behind them comes down, and is the way up. The
 * one in the first room is alone, and nothing comes of it. */
#define other_statue obj.param                               /* its slot */
void sinking_statue_works(u8 x)
{
    enum { SET_UP, STANDS, SINKS };
    enum { STATUE = 0xA1 };                                  /* the kind */
    u8 other;

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.speed_y_part[x] = 0x20;
        return;
    case STANDS:
        if (obj.hit_by[x] < HERO_WEAPONS) return;
        play_sound(0x3A);
        mark_gone(x);
        obj.timer[x] = 0xC0;
        other = other_statue[x];
        if (obj.kind[other] == STATUE && obj.state[other] >= SINKS) {
            level_grid[BEAM] = IS_DOWN;
            play_sound(0xCC);
        }
        obj.state[x]++;
        return;
    case SINKS:
        if (--obj.timer[x] != 0) object_moves_y(x);
        else obj.state[x]++;
        return;
    }
}

/* ---- the iron gates ---- */

/* Between two parts of the stage. The hero walks up to one; it opens once the next part is loaded: down into the
 * ground, or up, for the one at the end of the forest, which needs the key besides. */
#define gate_leads_to obj.param                              /* low four bits: the exit; others: which tiles change, */
enum { NO_TILES = 0xF0 };                                    /* or this; 0: the music fades */
#define gate_is_unlocked obj.v2
enum { FOREST = 3 };                                         /* game.part */

static bool other_music_there(u8 exit)
{
    return exit >= 2 && exit < 6;
}

void iron_gate_works(u8 x)
{
    /* 0 iron_gate_set_up, 1 iron_gate_waits, 2 iron_gate_starts, 3 iron_gate_moves, 4 iron_gate_stays_open,
     * 5 object_next_state, 6 does_nothing */
    run_nth(0xB075, obj.state[x], x);
}

void iron_gate_set_up(u8 x)
{
    enum { PICTURES = 0xB094 };                              /* for each part */
    object_set_up(x, NULL);
    obj.picture[x] = rd(PICTURES + game.part);
    obj.sheet[x] = 6;
}

void iron_gate_waits(u8 x)
{
    enum { WEAPON_SLOT = 5, KEY = 7 };                       /* a slot, and its kind */

    if (game.part == FOREST && !gate_is_unlocked[x]) {
        if (obj.kind[WEAPON_SLOT] != KEY) return;
        hero.key_used = 1;
        gate_is_unlocked[x]++;
        return;
    }
    if (!hero_goes_in(x)) return;
    game.exit = (gate_leads_to[x] & 0x0F) + 1;
    game.leaving = THROUGH_A_DOOR;
    obj.state[x]++;
    obj.timer[x] = 0x40;
    u8 change = gate_leads_to[x] & 0xF0;
    if (change == NO_TILES) return;
    if (change != 0) tiles_put(change >> 4 | 0x80, 6);
    else if (other_music_there(gate_leads_to[x])) card_15(FADE_MUSIC);
}

void iron_gate_starts(u8 x)
{
    if (game.way_step != DOORS_OPEN) return;
    play_sound(0xC8);
    obj.state[x]++;
}

void iron_gate_moves(u8 x)
{
    if (game.part == FOREST) obj.y[x]--;
    else obj.y[x]++;
    if (--obj.timer[x] != 0) return;
    obj.state[x]++;
    game.exit |= EXIT_DONE_WITH;
}

/* Until the hero has gone through. */
void iron_gate_stays_open(u8 x)
{
    if (game.exit & EXIT_DONE_WITH) return;
    obj.state[x]++;
    obj.timer[x] = 0x40;
    if (other_music_there(gate_leads_to[x] & 0x0F)) obj.state[x]++;
}

/* ---- Iris's cell ---- */

enum { IRIS_IS_FREE = 4 };                                   /* progress[0] */

#define door_leads_to obj.param                              /* the room, and in the low four bits where in it */

/* The door, in the cave behind the pool. */
void iris_cell_door_works(u8 x)
{
    /* 0 object_set_up, 1 iris_cell_door_waits, 2 key_door_waits, 3 key_door_opens, 4 iris_cell_door_stays_open,
     * 5 does_nothing */
    run_nth(0xB166, obj.state[x], x);
}

void iris_cell_door_waits(u8 x)
{
    if (!hero_goes_in(x)) return;
    game.exit = (door_leads_to[x] & 0x0F) + 1;
    game.leaving = THROUGH_A_DOOR;
    obj.state[x]++;
    obj.v1[x] = 0;                                           /* for key_door_opens */
    obj.timer[x] = 4;
}

/* When the hero has gone through. Once Iris is free it leads to another room: the same cell, empty. */
void iris_cell_door_stays_open(u8 x)
{
    enum { ROOM_WITHOUT_IRIS = 0xA0 };
    if (game.exit & EXIT_DONE_WITH) return;
    obj.state[x]++;
    obj.timer[x] = 4;
    if (progress[0] & IRIS_IS_FREE) door_leads_to[x] = (door_leads_to[x] & 0x0F) | ROOM_WITHOUT_IRIS;
    game.exit = door_leads_to[x] + 1;
}

/* The grate in front of it goes down as soon as the door opens. (Who has come this far has the beam lowered; when
 * they come back out it has to be so again.) */
void iris_cell_grate_works(u8 x)
{
    enum { SET_UP, WAITS };
    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        level_grid[BEAM] = IS_DOWN;
        obj.timer[x] = 0x20;
        obj.sheet[x] = 6;
        obj.picture[x] = 5;
        obj.palette[x] = 0x88;
        return;
    case WAITS:
        if (game.exit == 0) return;
        play_sound(0xC8);
        obj.state[x]++;
        return;
    }
    obj.y[x] += 2;
    if ((s8)--obj.timer[x] < 0) object_clear(x);
}

/* She lies on the bed. When the hero comes near the music fades; two seconds later the scene of the rescue comes,
 * after which play goes on in the cave. */
void captive_iris_works(u8 x)
{
    enum { SET_UP, WAITS };
    enum { ROOM_AFTER_RESCUE = 9 };
    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.picture[x] = 3;
        return;
    case WAITS:
        if (distance_x(x, NULL) >= 0x60) return;
        card_15(FADE_MUSIC);
        obj.state[x]++;
        return;
    }
    obj.timer[x] -= 2;
    if (obj.timer[x] != 0) return;
    room_list.gone[0x1C] &= ~3;                              /* what the first two bits stand for comes again there */
    game.continued |= WANTS_RESCUE;
    game.room_after = ROOM_AFTER_RESCUE;
}

/* ---- the end of the river ---- */

/* Where the hero walks off to the right, on to the forest. */
void river_exit_works(u8 x)
{
    enum { RIVER = 2 };                                      /* game.part */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (!hero_goes_in(x)) return;
    game.exit = obj.param[x] | EXIT_DONE_WITH;
    game.part = RIVER;
    game.leaving = THROUGH_A_DOOR;
}

/* ---- whose code is in another bank ---- */

static void bank_in_their_code(void)
{
    set_bank(6, game.first_bank + 0x0C);
}

static void bank_in_ours(void)
{
    set_bank(6, game.first_bank + 9);
}

void hanging_bridge_s4x_works(u8 x)
{
    bank_in_their_code();
    hanging_bridge_works(x);
    bank_in_ours();
}

void hanging_bridge_short_s4x_works(u8 x)
{
    bank_in_their_code();
    hanging_bridge_short_works(x);
    bank_in_ours();
}

void ferryman_words_s4x_appear(u8 x)
{
    bank_in_their_code();
    ferryman_words_appear(x);
    bank_in_ours();
}
