/* What Death on the ghost ship's masts sends out: the small sickles of both his forms, the skulls he throws from
 * behind the mast, and drops of his blood; and two small things that are seen when he casts off his cloak.
 * (death_s5.c) */
#include "death_s5.h"

/* ---- a small sickle ---- */

/* It comes out of him as a light, takes shape and flies off, toward the hero or not, faster and faster. */

#define flies_at obj.timer                                   /* an angle */
#define flies_for obj.v3                                     /* frames, as a light */
#define flight_speed obj.v1
#define flight_speed_part obj.v2
enum { WAY_TO_HERO = 0xC088 };                               /* the least of the angles to their left, to their right */

static void sickle_goes_on(u8 x)
{
    speed_by_angle(x, flies_at[x], flight_speed[x] << 8 | flight_speed_part[x]);
    object_moves(x);
}

static u8 about_to_hero(u8 x)
{
    u8 least = rd(WAY_TO_HERO + (way_to_hero(x) & 1));
    return chance_of(128) + least;
}

void sickle_s5_works(u8 x)
{
    /* 0 sickle_s5_set_up, 1 sickle_s5_drifts, 2 sickle_s5_takes_shape, 3 sickle_s5_flies, 4 sickle_s5_ends */
    run_nth(0xC02B, obj.state[x], x);
}

void sickle_s5_set_up(u8 x)
{
#define of_second_form obj.param
    object_set_up(x, NULL);
    if (of_second_form[x] == 0) {
        flies_at[x] = about_to_hero(x);
        flies_for[x] = rd(0xC08A + chance_of(4));
    } else {
        flies_at[x] = chance_of(64) + 0xA0;                  /* upward */
        flies_for[x] = rd(0xC08E + chance_of(4));
    }
    set_pair(&flight_speed[x], &flight_speed_part[x], nth(0xC092, chance_of(4)));
}

void sickle_s5_drifts(u8 x)
{
    sickle_goes_on(x);
    if (--flies_for[x] != 0) return;
    if ((SEEN_PAGE(x) | obj.y_page[x]) != 0) {
        object_clear(x);
        return;
    }
    play_sound(0x1D);
    obj.state[x]++;
}

/* Every other one goes straight for the hero, the others only somewhere to that side. */
void sickle_s5_takes_shape(u8 x)
{
    if (!animation_ended(x, 0xC103)) return;
    flies_at[x] = chance_of(2) == 0 ? angle_to_hero(x) : about_to_hero(x);
    flight_speed[x] = 0;
    flight_speed_part[x] = 0;
    obj.side[x] = 2;
    obj.state[x]++;
}

void sickle_s5_flies(u8 x)
{
    enum { BROKEN = 0x80 };                                  /* obj.traits */
    animate(x, 0xC170);
    sickle_goes_on(x);
    add_pair(&flight_speed[x], &flight_speed_part[x], 0x000C);
    if (obj.state[DEATH] < DYING && !(obj.traits[x] & BROKEN)) return;
    io_wr(0x0002 + x, 0);                                    /* (a slip: no field of an object, the video chip) */
    animation_restarts(x);
    obj.state[x]++;
}

void sickle_s5_ends(u8 x)
{
    if (animation_ended(x, 0xC192)) object_clear(x);
}

/* ---- a skull ---- */

/* It flies from far away toward the viewer, about where the hero is, and grows; it hurts only when it is there. */
void death_s5_skull_works(u8 x)
{
    enum { IT_IS_NEAR = 0x70 };                              /* a picture */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        u8 angle = angle_to_hero(x);
        u16 speed = nth(0xC1D0, chance_of(4));
        speed_by_angle(x, angle + chance_of(64) - 0x20, speed);
        return;
    }
    if (animation_ended(x, 0xC1F8)) {
        object_clear(x);
        return;
    }
    object_moves(x);
    if (obj.picture[x] == IT_IS_NEAR) obj.side[x] = 2;
}

/* ---- blood ---- */

/* A drop: out of a wound, the way he is thrown; or (obj.param 1) out of his neck, when he has lost his head. */
void death_s5_blood_works(u8 x)
{
#define from_neck obj.param
    if (obj.state[x] != 0) {
        if (animation_ended(x, 0xC008)) {
            object_clear(x);
            return;
        }
        gravity_to_limit(x);
        object_moves(x);
        return;
    }
    u8 way;
    object_set_up(x, NULL);
    if (from_neck[x] == 0) {
        way = obj.speed_x[DEATH] >> 7;
    } else {
        obj.speed_x[x] = rd(0xBFC9 + obj.left[x]);
        obj.speed_y[x] = -12;
        object_moves(x);
        way = (obj.left[DEATH] ^ 1) & 1;
    }
    u8 angle = rd(0xBFF0 + way) + chance_of(64) - 0x20;
    speed_by_angle(x, angle, 0x0440);
    obj.state[x]++;
}

/* ---- as the cloak comes off ---- */

/* Something as small as a spark falls to the right and is gone. (What it is meant for can't be told: it is hardly
 * seen.) */
void death_s5_speck_works(u8 x)
{
#define falls_for obj.v1
    enum { BLINKS = 0x10 };                                  /* a palette: seen every other screen only */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.layer[x] = WITH_FAR_MASTS & 0x0F;
        obj.picture[x] = 0x59;
        set_speed_x(x, 0x00C0);
        set_speed_y(x, 0x0030);
        falls_for[x] = 0x34;
        return;
    }
    add_speed_y(x, 8);
    object_moves(x);
    if (falls_for[x] < 0x10) obj.palette[x] = BLINKS;
    if (--falls_for[x] == 0) object_clear(x);
}

/* The skeleton that was under it, until his own picture is that. */
void death_s5_under_cloak_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.layer[x] = WITH_FAR_MASTS & 0x0F;
        obj.picture[x] = UNCLOAKED;
        return;
    }
    if (obj.picture[DEATH] == UNCLOAKED) object_clear(x);
    else tiles_put(0x9C, 4);
}
