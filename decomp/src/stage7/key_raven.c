/* The giant raven outside the clock tower (stage 7). It sits on a pillar at the wall's end with a key in its claws
 * and wakes when the hero comes. Then it flies about over the wall, from one to another of eight places, and now and
 * then stops, screams and sheds sharp feathers at the hero. When it is beaten the key falls to the ground: it opens
 * the door in the tower that leads to Annette (tower_ways.c). */
#include "objects.h"

enum { RAVEN_FEATHER = 0x2F, KEY = 0x92 };                   /* kinds */
enum { DIES = 4 };                                           /* its last state */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { DEAD_RAVEN = 9 };                                     /* a picture */
enum { SOUND_FEATHER = 7, SOUND_SCREAM = 0x89 };

#define raven_ticks obj.v1                                   /* counts its frames */
#define raven_course obj.v2                                  /* the angle it flies at */
#define raven_speed obj.v3
#define raven_speed_part obj.v4
#define raven_goal obj.v5                                    /* which of the eight places */
#define new_goal_in obj.v6                                   /* frames */
#define sheds_in obj.v7
#define key_cannot_be_taken obj.v11                          /* for so many frames */

void key_raven_works(u8 x)
{
    raven_ticks[x]++;
    key_raven_dies_when_beaten(x);
    /* 0 key_raven_set_up, 1 key_raven_wakes, 2 key_raven_flies, 3 key_raven_sheds_feathers, 4 falls_in_flames */
    run_nth(0xB337, obj.state[x], x);
}

void key_raven_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    u8 key = x + 1;
    object_clear(key);
    object_make(KEY, x, key);
    set_speed_y(key, -0x0400);
    key_cannot_be_taken[key] = 0x16;
    obj.picture[x] = DEAD_RAVEN;
    set_speed_y(x, 0);
    obj.state[x] = DIES;
    obj.step[x] = 0;
    obj.side[x] = 0;
}

void key_raven_set_up(u8 x)
{
    object_set_up(x, NULL);
    sheds_in[x] = 0x80;
}

void key_raven_wakes(u8 x)
{
    if (animation_ended(x, 0xB399)) obj.state[x]++;
}

static void looks_at_hero_at_times(u8 x)
{
    if ((raven_ticks[x] & 0x1F) == 0) obj.left[x] = way_to_hero(x) & 1;
}

/* It turns towards its place slowly, in wide curves: slower as long as that isn't ahead, faster when it is. */
void key_raven_flies(u8 x)
{
    enum { PLACES = 0xB49E };                                /* across and down, on the screen */
    enum { SLOWEST = 0x0080, FASTEST = 0x01C0 };

    if (--sheds_in[x] == 0) {
        random_next(NULL);
        sheds_in[x] = (game.random & 0x3F) + 0x60;
        obj.timer[x] = 0x30;
        obj.state[x]++;
        obj.step[x] = 0;
        return;
    }
    looks_at_hero_at_times(x);
    animate(x, 0xB52A);
    if (new_goal_in[x] == 0) {
        random_next(NULL);
        new_goal_in[x] = (game.random & 0x3F) + 0x30;
        random_next(NULL);
        raven_goal[x] = game.random & 7;
    }
    new_goal_in[x]--;

    u16 speed = raven_speed[x] << 8 | raven_speed_part[x];
    SET16(tmp[0], speed);
    set_speed_by_angle(raven_course[x], x);
    object_moves(x);

    u16 place = PLACES + (u8)(raven_goal[x] << 2);
    SET16(tmp[8], rd16(place));
    SET16(tmp[0xA], rd16(place + 2));
    u8 wanted = angle_to_point(x);
    tmp[0] = 2;
    tmp[1] = raven_course[x];
    tmp[2] = wanted;
    raven_course[x] = turn_angle_towards() & 0xFE;
    bool ahead = (u8)(raven_course[x] - wanted + 4) < 8;
    if (!ahead) {
        if (speed >= SLOWEST) speed -= 0x10;
    } else if (raven_speed[x] != 0 && raven_speed_part[x] >= (FASTEST & 0xFF)) {
        speed = FASTEST;
    } else {
        speed += 0x10;
    }
    set_pair(&raven_speed[x], &raven_speed_part[x], speed);
}

/* First it hovers, then with a scream one feather after another comes. */
void key_raven_sheds_feathers(u8 x)
{
    enum { HOVERING = 0xB3AE };
    u8 feather;

    if (obj.step[x] == 0) {
        looks_at_hero_at_times(x);
        animate(x, HOVERING);
        if (--obj.timer[x] != 0) return;
        play_sound(SOUND_SCREAM);
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.timer[x] = 0x40;
        obj.step[x]++;
        return;
    }
    animate(x, HOVERING);
    if (--obj.timer[x] == 0) {
        obj.state[x]--;
        obj.step[x] = 0;
        return;
    }
    if ((raven_ticks[x] & 7) != 0 || !free_slot_from_30(&feather, NULL)) return;
    play_sound(SOUND_FEATHER);
    object_make(RAVEN_FEATHER, x, feather);
    obj.left[feather] = obj.left[x];
}

/* It starts at some spot of the wing, up to 32 pixels along it, and flies slantwise down. */
void key_raven_feather_works(u8 x)
{
    /* one for each way the raven faces: across to the wing, the wing's angle, and the feather's */
    enum { TO_WING = 0xB58D, WING = 0xB58F, COURSE = 0xB591 };

    if (obj.state[x] != 0) {
        animate(x, 0xB5A2);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    u8 way = obj.left[x];
    obj.speed_x[x] = rd(TO_WING + way);
    object_moves_x(x);
    random_next(NULL);
    SET16(tmp[0], (game.random & 0x1F) << 8);
    set_speed_by_angle(rd(WING + way), x);
    object_moves(x);
    SET16(tmp[0], 0x0400);
    set_speed_by_angle(rd(COURSE + way), x);
}
