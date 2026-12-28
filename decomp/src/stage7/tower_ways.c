/* Ways through the clock tower (stage 7): the door that the raven's key opens (key_raven.c), behind which Annette is
 * held, and what the exits need here. */
#include "objects.h"
#include "../hero/hero.h"

enum { SHEET = 6 };                                          /* of pictures */

/* ---- the door to Annette ---- */

enum { ANNETTE_IS_FREE = 8 };                                /* progress[0] */
enum { WANTS_RESCUE = 2 };                                   /* game.continued: this scene comes next */
enum { THROUGH_A_DOOR = 3 };                                 /* game.leaving */
enum { EXIT_DONE_WITH = 0x80 };                              /* game.exit */
enum { FADE_MUSIC = 0x0C };                                  /* card_15 */
enum { SOUND_DOOR = 0x85 };

#define door_leads_to obj.param                              /* the room, and in the low four bits where in it */
#define door_is_unlocked obj.v2

void annette_door_works(u8 x)
{
    /* 0 object_set_up, 1 annette_door_is_locked, 2 key_door_waits, 3 key_door_opens, 4 annette_door_stays_open,
       5 does_nothing */
    run_nth(0xD5D2, obj.state[x], x);
}

/* The hero strikes it with the key, and then has to walk into it. */
void annette_door_is_locked(u8 x)
{
    enum { WEAPON_SLOT = 5, KEY = 7, HERO_TOUCHES = 1, HERO_TOUCHES_END = 3 };       /* a slot, its kind, obj.hit_by */

    if (!door_is_unlocked[x]) {
        if (obj.hit_by[x] == 0 || obj.kind[WEAPON_SLOT] != KEY) return;
        hero.key_used = 1;
        door_is_unlocked[x]++;
    }
    if (!((game.doors_locked ^ 1) & hero.goes_out)) return;
    if (obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
    game.exit = (door_leads_to[x] & 0x0F) + 1;
    game.leaving = THROUGH_A_DOOR;
    play_sound(SOUND_DOOR);
    obj.state[x]++;
    obj.v1[x] = 0;                                           /* for key_door_opens */
    obj.timer[x] = 4;
}

/* When the hero has gone through. Once Annette is free it leads to another room: the same one, without her. */
void annette_door_stays_open(u8 x)
{
    enum { ROOM_WITHOUT_ANNETTE = 0xC0 };
    if (game.exit & EXIT_DONE_WITH) return;
    obj.state[x]++;
    obj.timer[x] = 4;
    if (progress[0] & ANNETTE_IS_FREE) door_leads_to[x] = (door_leads_to[x] & 0x0F) | ROOM_WITHOUT_ANNETTE;
    game.exit = door_leads_to[x] + 1;
}

/* The grate before it goes up as soon as it opens. */
void annette_door_bars_work(u8 x)
{
    enum { SET_UP, ARE_DOWN };
    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.sheet[x] = SHEET;
        obj.picture[x] = 0x44;
        return;
    case ARE_DOWN:
        if (game.exit != 0) obj.state[x]++;
        return;
    }
    obj.y[x] -= 2;
    if (obj.y[x] >= 0x80) object_clear(x);                   /* past the top of the screen */
}

/* She stands there. When the hero comes near the music fades; two seconds later the scene of the rescue comes, after
 * which play goes on outside the door. */
void captive_annette_works(u8 x)
{
    enum { SET_UP, WAITS };
    enum { ROOM_AFTER_RESCUE = 8 };
    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.sheet[x] = SHEET;
        obj.picture[x] = 0x37;
        return;
    case WAITS:
        if (distance_x(x, NULL) >= 0x78) return;
        card_15(FADE_MUSIC);
        obj.state[x]++;
        return;
    }
    obj.timer[x] -= 2;
    if (obj.timer[x] != 0) return;
    room_list.gone[0x1C] &= ~7;                              /* what the first three bits stand for comes again there */
    game.continued |= WANTS_RESCUE;
    game.room_after = ROOM_AFTER_RESCUE;
}

/* ---- exits ---- */

/* A way out over stairs into one of the rooms from $10 on, for which obj.param has no bits left (see
 * stairs_exit_works in level/room_change.c): this only sets it up and then turns into the usual exit. */
void stairs_exit_s7_set_up(u8 x)
{
    enum { STAIRS_EXIT = 0xA5, ROOMS_FROM = 0x10 };

    object_set_up(x, NULL);
    obj.side[x] += 0x80;
    obj.v1[x] = ROOMS_FROM | (obj.param[x] & 0x0F);          /* the room */
    obj.timer[x] = obj.param[x] >> 4 & 3;                    /* the way on the stairs */
    obj.v2[x] = obj.param[x] >> 6;                           /* the entrance there */
    obj.kind[x] = STAIRS_EXIT;
}

/* At the door after the pendulums: as soon as it is taken, obj.param is the room to go on in. */
void next_area_room_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (game.exit == 0) return;
    game.room = obj.param[x];
    object_gone_for_good(x);
}

/* ---- the wall far behind the halls ---- */

/* Its pattern moves by an eighth slower than the bricks before it. Its cells all show the same few tiles, and one of
 * sixteen sets is copied over these, whichever is right for the camera's place. */

void far_wall_s7_works(u8 x)
{
    if (obj.state[x] == 0) object_set_up(x, NULL);
    else tiles_copy((layers.x[0] >> 3 & 0x0F) + 3, 4);
}
