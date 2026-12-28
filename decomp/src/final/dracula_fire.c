/* What Dracula throws (dracula_count.c, dracula_demon.c): the count's three balls of fire and two dark balls, the
 * demon's fire and lightning. And what is only to be seen: the pillar of light, glows, trails, the demon's green
 * sparks, and the shadows that fly to the count when he changes. */
#include "final.h"

static u8 chance(u8 of)
{
    random_next(NULL);
    return game.random & (of - 1);
}

/* faster and faster, the way it looks */
static void add_speed_ahead(u8 x, u16 speeds)
{
    add_speed_x(x, nth(speeds, obj.left[x]));
}
enum { DARK_BALL_GAINS = 0xBB6F, BOLT_GAINS = 0xBF3F };

static void leaves_trail(u8 x, u8 which)
{
    u8 trail;

    if (!free_slot_from_30(&trail, NULL)) return;
    object_make(BALL_TRAIL, x, trail);
    if (which != TRAIL_OF_DARK_BALL) obj.param[trail] = which;
    obj.left[trail] = obj.left[x];
}

/* ---- the count's two dark balls, one high and one low ---- */

void dark_ball_works(u8 x)
{
    frames_seen[x]++;
    /* 0 dark_ball_set_up, 1 dark_ball_grows, 2 dark_ball_flies */
    run_nth(0xBAE5, obj.state[x], x);
}

void dark_ball_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xBB0B + obj.left[x]);
    obj.speed_y[x] = rd(0xBB0D + (u8)(x - THROWN));
    object_moves(x);
    play_sound(0x4D);
}

void dark_ball_grows(u8 x)
{
    if (!animation_ended(x, 0xBB3C)) return;
    set_speed_x(x, nth(0xBB6B, obj.left[x]));
    set_speed_y(x, 0);
    obj.side[x] = ENEMY;
    obj.state[x]++;
}

void dark_ball_flies(u8 x)
{
    animate(x, 0xBBB1);
    object_moves(x);
    add_speed_ahead(x, DARK_BALL_GAINS);
    if ((frames_seen[x] & 3) == 0) leaves_trail(x, TRAIL_OF_DARK_BALL);
}

/* Small flames behind a dark ball, blue balls behind the demon's lightning: somewhere there, and then after it. */
void ball_trail_works(u8 x)
{
    bool of_bolt = obj.param[x] != TRAIL_OF_DARK_BALL;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = rd(0xBC05 + obj.left[x]);
        object_moves_x(x);
        obj.speed_x[x] = chance(16) - 8;
        obj.speed_y[x] = of_bolt ? chance(64) - 32 : chance(32) - 16;
        object_moves(x);
        obj.speed_x[x] = 0;
        return;
    }
    if (animation_ended(x, of_bolt ? 0xBC79 : 0xBC38)) {
        object_clear(x);
        return;
    }
    object_moves_x(x);
    add_speed_ahead(x, of_bolt ? BOLT_GAINS : DARK_BALL_GAINS);
}

/* ---- the count's three balls of fire ---- */

/* Each starts at its own angle and turns slowly until it flies straight ahead. */
void cape_fire_works(u8 x)
{
#define frames_flown obj.v1
#define course obj.timer                                     /* an angle */
#define flies_at obj.v2                                      /* its speed */
#define flies_at_part obj.v3
    enum { HERO_STANDS = 0xAA };                             /* on the floor */
    frames_flown[x]++;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        set_pair(&flies_at[x], &flies_at_part[x], 0x0240);
        obj.speed_x[x] = rd(0xBCDA + obj.left[x]);
        obj.speed_y[x] = 0x20;
        object_moves(x);
        u8 which = (obj.left[x] << 2) + (x - THROWN);
        if (distance_x(x, NULL) < 0x30 && obj.y[HERO] == HERO_STANDS) which += 8;      /* others for a hero close by */
        course[x] = rd(0xBCDC + which);
        return;
    }
    animate(x, 0xBD3C);
    tmp[0] = flies_at_part[x];
    tmp[1] = flies_at[x];
    set_speed_by_angle(course[x], x);
    object_moves(x);
    add_pair(&flies_at[x], &flies_at_part[x], 8);
    if ((frames_flown[x] & 7) != 0) return;
    tmp[2] = rd(0xBCEC + obj.left[x]);
    tmp[0] = 1;
    tmp[1] = course[x];
    course[x] = turn_angle_towards();
}

/* ---- the demon's ---- */

/* obj.param: which of the three; each has its own angle. */
void demon_fire_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = rd(0xBED4 + obj.left[x]);
        obj.speed_y[x] = 4;
        object_moves(x);
        SET16(tmp[0], 0x0700);
        set_speed_by_angle(rd(0xBED6 + (u8)((obj.left[x] << 2) + obj.param[x])), x);
        return;
    }
    animate(x, 0xBEFF);
    object_moves(x);
    tiles_put(0x88 + ((u8)(obj.picture[x] - 0x6B) >> 2), 5);
}

void lightning_bolt_works(u8 x)
{
    frames_seen[x]++;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = rd(0xBF39 + obj.left[x]);
        object_moves_x(x);
        set_speed_x(x, nth(0xBF3B, obj.left[x]));
        return;
    }
    animate(x, 0xBF8F);
    object_moves(x);
    add_speed_ahead(x, BOLT_GAINS);
    tiles_put(0x8E, 5);
    if ((frames_seen[x] & 1) == 0) leaves_trail(x, TRAIL_OF_BOLT);
}

/* From somewhere over the demon, down past it. */
void demon_glitter_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = chance(64) - 32;
        obj.speed_y[x] = -32;
        object_moves(x);
        u8 way = obj.left[x] << 3;
        set_speed_x(x, rd16(0xBFD5 + (u8)(way + (chance(4) << 1))));
        obj.speed_y[x] = 0x0C;
        return;
    }
    if (animation_ended(x, 0xC00A)) {
        object_clear(x);
        return;
    }
    object_moves(x);
    obj.speed_y[x]--;
}

/* ---- glows ---- */

/* The lightning at the demon's mouth is dangerous in its last pictures, each with a box of its own. */
static void lightning_hurts(u8 x)
{
    enum { FIRST = 0x7F, PICTURES = 5 };
    obj.side[x] = 0;
    u8 n = obj.picture[x] - FIRST;
    if (n >= PICTURES) return;
    u16 box = 0xBE08 + (n << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
    obj.side[x] = ENEMY;
    obj.harm[x] = 2;
    obj.score[x] = 0x14;
}

/* What is to be seen before he throws something. */
void dracula_glow_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    switch (obj.param[x]) {
    case IN_HIS_CAPE:
        if (animation_ended(x, 0xBD6B)) object_clear(x);
        return;
    case AT_ITS_MOUTH:
        obj.palette[x] = EVERY_OTHER_SCREEN;
        if (animation_ended(x, 0xBD98)) object_clear(x);
        else tiles_put(0x87, 5);
        return;
    default:
        if (animation_ended(x, 0xBE2C)) {
            object_clear(x);
            return;
        }
        tiles_put(rd(0xBE1C + (u8)(obj.picture[x] - 0x73)), 5);
        lightning_hurts(x);
    }
}

/* The light in which the count comes and goes: a thin one that flickers for a while, then it opens and closes. */
void light_pillar_works(u8 x)
{
#define flickers_for obj.timer
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        play_sound(0x4B);
        obj.picture[x] = 0x41;
        obj.palette[x] = EVERY_OTHER_SCREEN;
        flickers_for[x] = rd(0xBE6C + obj.param[x]);
        return;
    }
    if (flickers_for[x] != 0) {
        flickers_for[x]--;
        return;
    }
    obj.palette[x] = 0;
    if (animation_ended(x, 0xBE8B)) object_clear(x);
}

/* ---- the shadows, when the count changes ---- */

/* Four of himself, each from a corner in a curve to him. They are gone when they have reached him. */
void dracula_shadow_works(u8 x)
{
#define shadow_speed obj.v1
#define shadow_speed_part obj.v2
    u8 which = x - SHADOWS;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        course[x] = rd(0xC054 + which);
        set_x(x, rd(0xC058 + (u8)(which << 1)));
        set_y(x, rd(0xC059 + (u8)(which << 1)));
        shadow_speed_part[x] = 0;
        shadow_speed[x] = 0;
        obj.palette[x] = EVERY_OTHER_SCREEN;
        obj.picture[x] = 0x12;
        return;
    }
    tmp[0] = shadow_speed_part[x];
    tmp[1] = shadow_speed[x];
    set_speed_by_angle(course[x], x);
    object_moves(x);
    add_pair(&shadow_speed[x], &shadow_speed_part[x], 8);
    SET16(tmp[8], obj.x_page[DRACULA] << 8 | obj.x[DRACULA]);
    SET16(tmp[0xA], obj.y_page[DRACULA] << 8 | obj.y[DRACULA]);
    tmp[2] = angle_to_point(x) & 0xF8;
    tmp[0] = 8;
    tmp[1] = course[x];
    course[x] = turn_angle_towards();
    if (dracula_shadow_side(x) != rd(0xC0C1 + which)) object_clear(x);
}

/* 1: it is on his left. */
u8 dracula_shadow_side(u8 x)
{
    return obj.x[x] < obj.x[DRACULA];
}
