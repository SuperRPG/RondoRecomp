/* The skeleton archers of the ship's hold. They face the hero, back off when they come near, and between a wait and the
 * next shoot high, low, or low and right after it high. The hero can strike an arrow down; one that has hit them stays
 * stuck in them for half a second. Beaten, an archer falls into the same eight burning pieces as the skeleton with the
 * mace (mace_skeleton.c).
 *
 * In the room with the shields three of them come one after another, and the room is locked until all are beaten: one
 * is there already, the others stand high up on both sides and jump down when the one before them is gone. */
#include "../level/rooms.h"
#include "objects.h"

enum { BONE = 0x25, ARROW = 0x30, FLAMES = 0x9B };           /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FLICKERS = 0x10 };                                    /* obj.palette */
enum { WATCHES = 1, SHOOTS = 3, FALLS_APART };               /* an archer's states */
enum { CHOOSES_SHOT = 0 };                                   /* the first step of SHOOTS */
enum { STANDS = 0x74, JUMPS = 0x81 };                        /* pictures */

#define shoots_in obj.v2                                     /* frames */
#define shots_made obj.v4                                    /* where it is in its list of eight */

static void animation_from_start(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void starts_shooting(u8 x)
{
    obj.state[x] = SHOOTS;
    obj.step[x] = CHOOSES_SHOT;
}

static void turns_to_hero(u8 x)
{
    obj.left[x] = way_to_hero(x) & 1;
}

/* ---- an archer ---- */

void archer_works(u8 x)
{
    obj.timer[x]++;
    archer_dies_when_beaten(x);
    archer_box_by_picture(x);
    /* 0 archer_set_up, 1 archer_watches, 2 archer_backs_off, 3 archer_shoots, 4 archer_falls_apart */
    run_nth(0xBAA4, obj.state[x], x);
}

void archer_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD)) return;
    play_sound(0xDD);
    obj.state[x] = FALLS_APART;
}

void archer_box_by_picture(u8 x)
{
    enum { WHICH_BOX = 0xBAD9, BOXES = 0xBB01 };             /* for each picture; how wide and how high each is */

    u16 box = BOXES + (u8)(rd(WHICH_BOX + (u8)(obj.picture[x] - STANDS)) << 1);
    obj.box_w[x] = rd(box);
    obj.box_h[x] = rd(box + 1);
}

void archer_set_up(u8 x)
{
    object_set_up(x, NULL);
    shoots_in[x] = 0x40;
}

void archer_watches(u8 x)
{
    turns_to_hero(x);
    if (distance_x(x, NULL) < 0x50) {
        obj.state[x]++;                                      /* it backs off */
    } else if (shoots_in[x] != 0) {
        shoots_in[x]--;
    } else {
        starts_shooting(x);
    }
}

/* Step by step, until it is far enough away. With its back to a wall it shoots. */
void archer_backs_off(u8 x)
{
    if (!animate(x, 0xBB62)) return;
    set_speed_x(x, rd16(0xBB6B + (u8)(obj.left[x] << 1)));
    arg[4] = 6;
    if (walks_until_wall(x)) {
        starts_shooting(x);
        return;
    }
    if (distance_x(x, NULL) < 0x5C) return;
    obj.picture[x] = STANDS;
    shoots_in[x] = 0x10;
    obj.state[x]--;                                          /* watches again */
}

void archer_shoots(u8 x)
{
    /* 0 archer_chooses_shot, 1 archer_shoots_low_and_high, 2 archer_shoots_high, 3 archer_shoots_low */
    run_nth(0xBB93, obj.step[x], x);
}

/* The next of its list, which also has how long it waits afterwards. Stopped in the middle of a step back, it shoots
 * low and high. Outside the screen it doesn't shoot. */
void archer_chooses_shot(u8 x)
{
    enum { SHOTS = 0xBBCA, WAITS = 0xBBD2 };                 /* eight of each */

    animation_from_start(x);
    if (SEEN_PAGE(x) != 0) {
        archer_watches_again(x);
        return;
    }
    if (obj.picture[x] != STANDS) {
        obj.step[x]++;
        return;
    }
    u8 n = shots_made[x] & 7;
    obj.step[x] = rd(SHOTS + n);
    shoots_in[x] = rd(WAITS + n);
    shots_made[x]++;
}

/* ---- its shots: arrow_leaves_at is where in the animation it looses the arrow, arrow_param which one that is ---- */

#define arrow_leaves_at tmp[0]
#define arrow_param tmp[1]
enum { HIGH_ARROW, LOW_ARROW };

static void looses_arrow_at(u8 x, u8 at, u8 which)
{
    arrow_leaves_at = at;
    arrow_param = which;
    archer_looses_arrow(x);
}

void archer_shoots_low_and_high(u8 x)
{
    if (!animate(x, 0xBBFC)) return;
    looses_arrow_at(x, 3, LOW_ARROW);
    looses_arrow_at(x, 0x18, HIGH_ARROW);
}

void archer_looses_arrow(u8 x)
{
    u8 arrow;

    if (obj.anim_at[x] != arrow_leaves_at) return;
    play_sound(6);
    if (!free_slot_from_30(&arrow, NULL)) return;
    object_make(ARROW, x, arrow);
    obj.left[arrow] = obj.left[x];
    obj.param[arrow] = arrow_param;
}

static void shoots_once(u8 x, u16 pictures, u8 at, u8 which)
{
    bool ended;

    SET16(arg[0], pictures);
    bool next_picture = animate_step(x, NULL, &ended);
    if (ended) archer_watches_again(x);
    else if (next_picture) looses_arrow_at(x, at, which);
}

void archer_shoots_high(u8 x)
{
    shoots_once(x, 0xBC95, 8, HIGH_ARROW);
}

void archer_watches_again(u8 x)
{
    obj.picture[x] = STANDS;
    obj.state[x] = WATCHES;
    obj.step[x] = 0;
}

void archer_shoots_low(u8 x)
{
    shoots_once(x, 0xBCE1, 3, LOW_ARROW);
}

/* ---- its end: eight pieces, or as many as there are free slots for ---- */

enum { BONES = 8, FIRST_BONE = 0x8C };                       /* a picture */
#define bone_number tmp[0]

static void sheds_bones(u8 x, u8 n)
{
    u8 bone;

    while (free_slot_from_30(&bone, NULL)) {
        object_make(BONE, x, bone);
        obj.left[bone] = obj.left[x];
        obj.param[bone] = n;
        obj.v1[bone] = FIRST_BONE;
        if (++n >= BONES) break;
    }
    object_clear(x);
}

void archer_falls_apart(u8 x)
{
    sheds_bones(x, 0);
}

/* The loop's two parts, from the piece bone_number on. */
void archer_sheds_bone(u8 x)
{
    sheds_bones(x, bone_number);
}

void archer_sheds_next_bone(u8 first_picture, u8 x, u8 bone)
{
    obj.v1[bone] = first_picture;
    if (++bone_number < BONES) sheds_bones(x, bone_number);
    else object_clear(x);
}

/* ---- the arrow: obj.param says whether it is the high or the low one ---- */

enum { ARROW_FALLS = 3 };                                    /* its last state */

void arrow_works(u8 x)
{
    /* 0 arrow_set_up, 1 arrow_flies, 2 arrow_sticks_in_hero, 3 arrow_falls_burning */
    run_nth(0xBD3D, obj.state[x], x);
}

void arrow_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.box_x[x] = -0x0C;
    obj.speed_x[x] = rd(0xBD74 + obj.left[x]);               /* from the archer's middle to the bow */
    obj.speed_y[x] = rd(0xBD76 + obj.param[x]);
    object_moves(x);
    set_speed_x(x, rd16(0xBD78 + (u8)(obj.left[x] << 1)));
}

void arrow_flies(u8 x)
{
    object_moves_x(x);
    if (obj.traits[x] & DEAD) {                              /* struck down */
        set_speed_x(x, rd16(0xBD7C + (u8)(obj.left[x] << 1)));
        obj.side[x] = 0;
        set_speed_y(x, 0);
        obj.palette[x] |= FLICKERS;
        obj.state[x] = ARROW_FALLS;
    } else if (obj.hit_by[x] != 0) {                         /* it has hit: its speed now says where it is stuck */
        obj.speed_x[x] = obj.x[x] - obj.x[HERO];
        obj.speed_y[x] = obj.y[x] - obj.y[HERO];
        obj.side[x] = 0;
        obj.timer[x] = 0x20;
        obj.palette[x] |= FLICKERS;
        obj.state[x]++;
    }
}

void arrow_sticks_in_hero(u8 x)
{
    if (game.phase == PLAY_HERO_DIES) {
        object_clear(x);
        return;
    }
    copy_place(HERO, x);
    object_moves(x);
    if (--obj.timer[x] == 0) object_clear(x);
}

void arrow_falls_burning(u8 x)
{
    u8 flames;

    gravity_to_limit(x);
    object_moves(x);
    if ((game.frame & 3) != 0 || !free_slot_from_30(&flames, NULL)) return;
    object_make(FLAMES, x, flames);
    random_next(NULL);
    obj.speed_x[flames] = (game.random & 0x0F) - 8;
    object_moves_x(flames);
}

/* ---- the three of the room with the shields ---- */

enum { FIRST_GUARD = 0x18, SECOND_GUARD = 0x1A, THIRD_GUARD = 0x1C };                  /* their slots */

/* Nobody sees it: it keeps the hero in the room until the three are gone. */
void archer_guards_lock_room(u8 x)
{
    enum { ROOM_PAGE = 6 };

    if (obj.state[x] == 0) {
        if (layers.x_page[0] != ROOM_PAGE) return;
        layers.first_page[0] = ROOM_PAGE;
        obj.state[x]++;
        return;
    }
    if ((obj.kind[FIRST_GUARD] | obj.kind[SECOND_GUARD] | obj.kind[THIRD_GUARD]) != 0) return;
    layers.last_page = 8;
    mark_gone(x);
    object_clear(x);
}

/* obj.param: the slot of the one before it; bit 7: there is none, it fights from the start */
#define guard_fights obj.v8

void archer_guard_works(u8 x)
{
    obj.timer[x]++;
    archer_dies_when_beaten(x);
    archer_box_by_picture(x);
    /* 0 archer_guard_set_up, 1 archer_guard_waits, 2 archer_guard_backs_off, 3 archer_shoots, 4 archer_falls_apart */
    run_nth(0xBE66, obj.state[x], x);
}

void archer_guard_set_up(u8 x)
{
    archer_set_up(x);
    guard_fights[x] = guard_fights[x] << 1 | obj.param[x] >> 7;
    obj.param[x] &= 0x7F;
    if (x == SECOND_GUARD) obj.left[x] = 1;                  /* the one on the left */
}

void archer_guard_waits(u8 x)
{
    if (guard_fights[x] != 0) {
        archer_watches(x);
        return;
    }
    /* 0 archer_guard_waits_for_first, 1 archer_guard_jumps_down, 2 archer_guard_lands, 3 archer_guard_joins_in */
    run_nth(0xBEA0, obj.step[x], x);
}

/* The second might be there before the first is: it waits until that one has been beaten. */
void archer_guard_waits_for_first(u8 x)
{
    enum { FIRST_GUARDS_NUMBER = 0x2A };                     /* in the room's list */

    if (obj.param[x] == FIRST_GUARD) {
        u8 byte;
        u8 bit = bit_of_number(FIRST_GUARDS_NUMBER, &byte);
        if (!(room_list.gone[byte] & bit)) return;
    }
    obj.step[x]++;
}

static void jumps_forward(u8 x, int speed_x, int speed_y)
{
    set_speed_y(x, speed_y);
    set_speed_x(x, -speed_x);
    if (obj.left[x] != 0) turn_speed_x(x);
    obj.picture[x] = JUMPS;
    obj.step[x]++;
}

void archer_guard_jumps_down(u8 x)
{
    if (obj.kind[obj.param[x]] == 0) jumps_forward(x, 0x0100, -0x0200);
}

void archer_guard_lands(u8 x)
{
    if (!fall_and_probe(6, x, NULL)) return;
    obj.picture[x] = STANDS;
    obj.step[x]++;
    obj.anim_wait[x] = 6;
}

void archer_guard_joins_in(u8 x)
{
    if (--obj.anim_wait[x] != 0) return;
    guard_fights[x] = 1;
    obj.state[x]++;
    obj.step[x] = 0;
    animation_from_start(x);
}

/* Near the sides of the screen, where the others would shoot with their backs to the wall, it leaps over the hero. */
void archer_guard_backs_off(u8 x)
{
    switch (obj.step[x]) {
    case 0:
        if (obj.x[x] >= 0x18 && obj.x[x] < 0xE8) {
            turns_to_hero(x);
            archer_backs_off(x);
        } else {
            jumps_forward(x, 0x01C0, -0x0600);
        }
        return;
    case 1:
        archer_guard_lands(x);
        return;
    default:
        if (--obj.anim_wait[x] != 0) return;
        obj.step[x] = 0;
        animation_from_start(x);
    }
}
