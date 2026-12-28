/* The giant flower in the water below the burning town, behind the breaking walls. Eight objects, slots 10 to 17, make
 * up its stem, from the root to the bud, each standing eight pixels from the one before it, at an angle; the angles go
 * to and fro, and the stem sways. The bud looks like a beast's skull. It spits seeds, which bounce off the ground once.
 * When half of its life is gone it opens: a red flower, which sways faster and sheds spores that float across the room.
 * The room is shut as long as it lives. */
#include "objects.h"

enum { PARTS = 8, ROOT = 0x10, BUD = ROOT + PARTS - 1 };     /* slots */
enum { FLOWER = 0x35, SEED = 0x3A, SPORE = 0x3B, EXPLOSION = 0x9E };       /* kinds */
enum { SWAYS = 1, DIES };                                    /* states of a part */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { STAYS_ON_SCREEN = 1 };                                /* obj.flags */
enum { BEHIND = 0x80 };                                      /* obj.behind: the background, with its falling water */
enum { SHAPES = 0x971A, FLOOR_OR_WALL = 3 };                 /* ground_shape_at */

/* a part of it */
#define part_angle obj.v1                                    /* where the next one is from here */
#define part_angle_part obj.timer
#define part_turns obj.v2                                    /* and how much it changes in a frame */
#define part_turns_part obj.v3
#define bud_opened obj.v4                                    /* which animation: the bud, the bud opening, the flower */
#define root_explosions obj.v5

static void animation_starts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* ---- the sides ---- */

void flower_shot_faces(u8 x, u8 y)
{
    obj.left[y] = obj.left[x];
}

/* Puts it so far in front of the bud: tmp[0] and tmp[1]. True if it is on the screen. */
bool flower_shot_is_put(u8 x, u8 y)
{
    s16 ahead = PTR(tmp[0]);
    if (obj.left[x] != 0) ahead = -ahead;
    set_x(y, AT_X(x) + ahead);
    return obj.x_page[y] == 0;
}

/* Its speed across is meant for one that faces right. */
void flower_speed_by_side(u8 x)
{
    if (obj.left[x] != 0) turn_speed_x(x);
}

void flower_faces_hero(u8 x)
{
    u8 page = obj.x_page[x];
    obj.left[x] = page == 0 ? obj.x[x] >= obj.x[HERO] : (s8)page > 0;
}

/* ---- the stem ---- */

/* One of them beaten, and all are; the way on is open. */
void flower_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    mark_gone(ROOT);
    for (u8 part = ROOT; part <= BUD; part++) {
        obj.state[part] = DIES;
        obj.step[part] = 0;
    }
    layers.last_page = 3;
}

static void part_set_up(u8 x)
{
    enum { ANGLES = 0xCE67, PICTURES = 0xCE6F };
    u8 n = x - ROOT;

    if (x == ROOT) {
        game.sprite_order = 3;
        for (u8 part = ROOT + 1; part <= BUD; part++) {
            object_clear(part);
            obj.kind[part] = FLOWER;
            set_x(part, AT_X(x));
            set_y(part, AT_Y(x));
        }
    }
    object_set_up(x, NULL);
    if (x == ROOT) {
        obj.box_w[x] = 0x10;
        obj.box_h[x] = 0x16;
        obj.box_y[x] = 0x10;                                 /* (the game first says -20 here) */
    }
    obj.behind[x] = BEHIND;
    flower_faces_hero(x);
    part_angle[x] = rd(ANGLES + n);
    set_pair(&part_turns[x], &part_turns_part[x], 0x0100);
    obj.picture[x] = rd(PICTURES + n);
    if (x == BUD) obj.life[x] = 0x10;
}

static void part_sways(u8 x)
{
    enum { HIGHEST = 0xF0, LOWEST = 0xA0 };                  /* angles: nearly level, and leaning half back */

    if (x == BUD) flower_bud_works(x);
    flower_speed_by_side(x);
    object_moves(x);
    SET16(tmp[0], 0x0800);
    set_speed_by_angle(part_angle[x], x + 1);
    copy_place(x, x + 1);
    add_x(x + 1, (s8)layers.moved_x[0]);                     /* it will be moved with the background before its turn */
    add_y(x + 1, (s8)layers.moved_y[0]);

    /* (the carry from the low byte is forgotten: when it sways faster, only one way is, and that twice as fast) */
    part_angle_part[x] += part_turns_part[x];
    part_angle[x] += part_turns[x];
    if ((s8)part_turns[x] < 0) {
        if (part_angle[x] >= LOWEST) return;
        part_angle[x] = LOWEST;
    } else {
        if (part_angle[x] < HIGHEST) return;
        part_angle[x] = HIGHEST;
    }
    part_angle_part[x] = 0;
    set_pair(&part_turns[x], &part_turns_part[x], -(part_turns[x] << 8 | part_turns_part[x]));
}

/* From the bud down, one after another. The root goes last, in eight explosions. */
static void part_dies(u8 x)
{
    enum { WAITS = 0xD2A6, BECOMES = 0xD2AE, PLACES = 0xD2B6, SOUNDS = 0xD2D6, EXPLOSIONS = 8 };
    u8 n = x - ROOT;
    u8 explosion;

    if (obj.step[x] == 0) {
        obj.side[x] = 0;
        obj.flags[x] &= ~STAYS_ON_SCREEN;
        obj.anim_wait[x] = rd(WAITS + n);
        obj.palette[x] |= 0x10;
        obj.step[x]++;
        return;
    }
    if (obj.anim_wait[x] != 0 && --obj.anim_wait[x] != 0) return;
    if (x != ROOT) {
        if (obj.x_page[x] == 0) play_sound(rd(SOUNDS + n));
        int at_x = AT_X(x), at_y = AT_Y(x);
        object_clear(x);
        set_x(x, at_x);
        set_y(x, at_y);
        obj.kind[x] = rd(BECOMES + n);
        obj.behind[x] = BEHIND;
        return;
    }
    if (root_explosions[x] == EXPLOSIONS) {
        object_clear(x);
        return;
    }
    if ((game.frame & 3) != 0 || !free_slot_from_30(&explosion, NULL)) return;
    obj.kind[explosion] = EXPLOSION;
    obj.behind[explosion] = BEHIND;
    u8 place = root_explosions[x] << 2;
    set_x(explosion, AT_X(x) + rd16(PLACES + place));
    set_y(explosion, AT_Y(x) + rd16(PLACES + 2 + place));
    play_sound(0x15);
    root_explosions[x]++;
}

void flower_works(u8 x)
{
    flower_dies_when_beaten(x);
    switch (obj.state[x]) {
    case 0:
        part_set_up(x);
        return;
    case SWAYS:
        part_sways(x);
        return;
    }
    part_dies(x);
}

/* ---- the bud ---- */

void flower_bud_works(u8 x)
{
    enum { SPITS, OPENS };                                   /* obj.step; then it is open */
    enum { NEW_PICTURE = 7 };                                /* obj.anim_wait: each stays for 8 frames */

    switch (obj.step[x]) {
    case SPITS:
        flower_bud_box(x);
        if (flower_bud_animates(x)) flower_spits_seed(x);
        if (obj.life[x] >= 8) return;
        break;
    case OPENS:
        if (!flower_bud_animates(x)) return;
        break;
    default:
        flower_blossom_box(x);
        flower_bud_animates(x);
        if (obj.anim_wait[x] == NEW_PICTURE) flower_sheds_spore(x);
        return;
    }
    bud_opened[x]++;
    animation_starts(x);
    if (obj.step[x] == OPENS) flower_sways_faster();
    obj.step[x]++;
}

/* True at the end. */
bool flower_bud_animates(u8 x)
{
    return animation_ended(x, nth(0xCEBB, bud_opened[x]));
}

void flower_sways_faster(void)
{
    for (u8 part = ROOT; part <= BUD; part++)
        set_pair(&part_turns[part], &part_turns_part[part], (s8)part_turns[part] < 0 ? -0x01C0 : 0x01C0);
}

void flower_spits_seed(u8 x)
{
    u8 seed;

    if (!free_slot_from_30(&seed, NULL)) return;
    flower_shot_faces(x, seed);
    SET16(tmp[0], 0x28);
    if (!flower_shot_is_put(x, seed)) return;
    set_y(seed, AT_Y(x) - 6);
    if (obj.y_page[seed] == 0) obj.kind[seed] = SEED;
}

void flower_sheds_spore(u8 x)
{
    enum { FIRST = 0x19, END = 0x29 };                       /* slots */

    u8 spore = FIRST;
    while (obj.kind[spore] != 0) {
        if (++spore == END) return;
    }
    object_clear(spore);
    flower_shot_faces(x, spore);
    SET16(tmp[0], 0x0C);
    if (!flower_shot_is_put(x, spore)) return;
    set_y(spore, AT_Y(x));
    if (obj.y_page[spore] == 0) obj.kind[spore] = SPORE;
}

void flower_bud_box(u8 x)
{
    obj.box_w[x] = 0x14;
    obj.box_h[x] = 0x0C;
    obj.box_x[x] = 0x14;
    obj.box_y[x] = 0;
}

void flower_blossom_box(u8 x)
{
    obj.box_w[x] = 0x14;
    obj.box_h[x] = 0x14;
    obj.box_x[x] = 0x14;
    obj.box_y[x] = 0;
}

/* ---- what it sends out ---- */

void flower_shot_ends_outside(u8 x)
{
    if ((obj.y_page[x] | SEEN_PAGE(x)) != 0) object_clear(x);
}

static bool meets_level(u8 x)
{
    SET16(tmp[0], AT_X(x));
    SET16(tmp[2], AT_Y(x));
    return (ground_shape_at(SHAPES, NULL) & FLOOR_OR_WALL) != 0;
}

bool flower_seed_hits_level(u8 x)
{
    return meets_level(x);
}

static void seed_flies(u8 x, int falls_by)
{
    object_moves(x);
    add_speed_y(x, falls_by);
    flower_shot_ends_outside(x);
}

void flower_seed_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        obj.behind[x] = BEHIND;
        obj.picture[x] = 0x19;
        set_speed_x(x, 0x0400);
        flower_speed_by_side(x);
        set_speed_y(x, 0);
        return;
    case 1:
        if (!flower_seed_hits_level(x)) {
            seed_flies(x, 9);
            return;
        }
        set_speed_x(x, -0x0100);                             /* it bounces back */
        flower_speed_by_side(x);
        set_speed_y(x, -0x0100);
        obj.state[x]++;
        return;
    }
    seed_flies(x, 0x18);
}

/* A little up or down on its way, by its slot, and bobbing. */
#define spore_drift obj.v1
#define spore_drift_part obj.timer
#define spore_angle_part obj.v2
#define spore_angle obj.v3                                   /* of the bobbing */

static void spore_drifts(u8 x)
{
    int part = obj.y_part[x] + spore_drift_part[x];
    obj.y_part[x] = part;
    add_y(x, (s8)spore_drift[x] + (part >> 8));
}

void flower_spore_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.behind[x] = BEHIND;
        set_speed_x(x, 0x0100);
        flower_speed_by_side(x);
        set_pair(&spore_drift[x], &spore_drift_part[x], nth(0xD386, x & 3));
        random_next(NULL);
        spore_angle[x] = game.random;
        return;
    }
    animate(x, 0xCE9F);
    object_moves_x(x);
    spore_drifts(x);
    object_moves_y(x);
    SET16(tmp[0], 0x0030);
    sine_times(spore_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    spore_angle_part[x] += 0x80;                             /* (its carry is forgotten too) */
    spore_angle[x] += 2;
    if (meets_level(x)) {
        object_clear(x);
        return;
    }
    flower_shot_ends_outside(x);
}
