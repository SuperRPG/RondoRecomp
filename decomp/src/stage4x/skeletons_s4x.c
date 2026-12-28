/* The skeletons of stage 4'. Along the river they come from above: hand over hand they climb along the ropes and
 * the hanging bridges, let go over the hero, and are on the ground what they are elsewhere: they keep at a
 * distance, throw bones, and leap where the floor ends (enemies/fleaman_skeleton.c has what the stages share). One
 * climbs to and fro and never comes down. In the forest others stand behind the trees, peek out, hide when the hero
 * comes near, and jump out behind their back. */
#include "../level/rooms.h"

enum { SKELETON = 0x38, BONE, SKELETON_PART };               /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, THROWS, LEAPS, FALLS_APART };                       /* its states */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { CAN_BE_HURT = 2 };                                    /* obj.side */
enum { TO_THE_RIGHT = 1 };                                   /* way_to_hero */
enum { FIRST_HANGING = 0x41 };                               /* its four pictures on the rope begin with this one */

#define only_climbs obj.param
#define goes_right obj.v1                                    /* it may walk backwards */
#define has_thrown obj.v2                                    /* bones: the wait for the next is one of four */
#define throws_in obj.timer
/* one that only climbs */
#define pulls_made obj.v3
#define rope_place obj.v4                                    /* in the table of how the rope sags */

void skeleton_s4x_works(u8 x)
{
    skeleton_dies(x);
    /* 0 skeleton_s4x_set_up, 1 skeleton_s4x_hangs, 2 skeleton_s4x_comes_closer, 3 skeleton_s4x_backs_off,
     * 4 skeleton_s4x_throws, 5 skeleton_leaps, 6 skeleton_s4x_falls_apart */
    run_nth(0xC993, obj.state[x], x);
}

/* It comes in at the top of the picture, mostly from the right; not where the room begins. */
void skeleton_s4x_set_up(u8 x)
{
    enum { PLACES = 0xC9E7 };                                /* four */
    object_set_up(x, NULL);
    throws_in[x] = 0x50;
    if (only_climbs[x]) return;
    random_next(NULL);
    set_x(x, nth(PLACES, game.random & 3));
    from_the_edge(x);
    set_y(x, 2);
    if (skeleton_s4x_near_start(x)) {
        object_clear(x);
        return;
    }
    obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
}

/* Within a screen and a little more. */
bool skeleton_s4x_near_start(u8 x)
{
    enum { ENOUGH = 0x150 };
    s16 at = (layers.x_page[0] << 8 | layers.x[0]) + AT_X(x);
    return at < ENOUGH;
}

/* ---- hanging ---- */

void skeleton_s4x_hangs(u8 x)
{
    /* 0 skeleton_s4x_climbs_along, 1 skeleton_s4x_drops */
    run_nth(0xCA22, obj.step[x], x);
}

/* Four pictures, then it has pulled itself on by 40 pixels. The one that only climbs goes down and up with the
 * rope, and turns round after five times. */
static void climbs_on(u8 x)
{
    enum { ONLY_CLIMBING = 0xCB20, CLIMBING = 0xCB29 };      /* animations */
    enum { PULLS = 0xCB32, TURNS = 0xCB34, SAGS = 0xCB36 };  /* pixels: by the side it faces, and for each picture */
    enum { ENDS_AT = 0x78 };
    bool ended;

    SET16(arg[0], only_climbs[x] ? ONLY_CLIMBING : CLIMBING);
    if (animate_step(x, NULL, &ended)) {
        if (!only_climbs[x]) return;
        obj.speed_y[x] = rd(SAGS + rope_place[x]);
        object_moves_y(x);
        rope_place[x]++;
        return;
    }
    if (!ended) return;
    obj.picture[x] = FIRST_HANGING;
    u8 side = obj.left[x];
    obj.speed_x[x] = rd(PULLS + side);
    object_moves_x(x);
    if (!only_climbs[x] || ++pulls_made[x] < 5) return;
    obj.speed_x[x] = rd(TURNS + side);
    object_moves_x(x);
    obj.y[x] = ENDS_AT;
    pulls_made[x] = 0;
    rope_place[x] = 0;
    obj.left[x] ^= 1;
}

/* On the rope its place is where its hands began; this puts it to where it really hangs. */
static void leaves_rope(u8 x)
{
    enum { MOVES = 0xCB53 };                                 /* for each picture */
    obj.speed_x[x] = rd(MOVES + (u8)(obj.picture[x] - FIRST_HANGING));
    obj.speed_y[x] = 0x20;
    if (obj.left[x]) turn_speed_x(x);
    object_moves(x);
}

/* It lets go near the hero, sooner or later; at once, if it has come to where the room begins. */
void skeleton_s4x_climbs_along(u8 x)
{
    enum { BOXES = 0xCB0A };                                 /* the middle, for each picture */
    enum { FALLING = 0x22 };                                 /* a picture */

    climbs_on(x);
    u16 box = BOXES + (u8)((obj.picture[x] - FIRST_HANGING) << 1);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = 4;
    obj.box_h[x] = 0x0F;
    if (only_climbs[x]) return;
    if (!skeleton_s4x_near_start(x) && (distance_x(x, NULL) >= 0x30 || random_next(NULL))) return;
    leaves_rope(x);
    obj.box_x[x] = 0;
    obj.box_y[x] = 0;
    obj.box_w[x] = 8;
    obj.box_h[x] = 0x12;
    obj.picture[x] = FALLING;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.step[x]++;
}

void skeleton_s4x_drops(u8 x)
{
    if (!fall_and_probe(4, x, NULL)) return;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* ---- on the ground ---- */

enum { STEPS = 0xCB84, ANIMATIONS = 0xCB9B };
enum { THROWING = 2 };                                       /* where that is in the table of its animations */

void skeleton_s4x_comes_closer(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = way_to_hero(x) & TO_THE_RIGHT;
    if (distance_x(x, NULL) < 0x4C) obj.state[x] = BACKS_OFF;
    skeleton_s4x_minds_edge(x);
}

void skeleton_s4x_backs_off(u8 x)
{
    skeleton_walks(x, STEPS, ANIMATIONS);
    goes_right[x] = (way_to_hero(x) & TO_THE_RIGHT) ^ 1;
    if (distance_x(x, NULL) >= 0x6C) obj.state[x] = COMES_CLOSER;
    skeleton_s4x_minds_edge(x);
}

/* Where the floor ends, or at a wall, it leaps. Otherwise it throws when it is time to. */
void skeleton_s4x_minds_edge(u8 x)
{
    enum { STANDS = 9, KEEPS_OUT_OF_WALLS = 0x22 };          /* for probe_level */
    enum { FLOOR = 1, AT_WALL = 2 };                         /* probes.kind; arg[3] */

    arg[4] = 4;
    probe_level(STANDS, x);
    if (!(probes.kind[0] & probes.kind[1] & probes.kind[2] & FLOOR)) {
        skeleton_s4x_goes_to_leap(x);
        return;
    }
    arg[4] = 4;
    probe_level(KEEPS_OUT_OF_WALLS, x);
    if (arg[3] & AT_WALL) {
        skeleton_s4x_goes_to_leap(x);
        return;
    }
    if (--throws_in[x] != 0) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = THROWS;
}

void skeleton_s4x_goes_to_leap(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = 0;
    obj.state[x] = LEAPS;
}

/* Not when it is above the picture, or below. */
void skeleton_s4x_throws(u8 x)
{
    enum { ARM_IS_FORWARD = 0x2C };                          /* a picture */
    enum { THROW_TIMES = 0xCC9A };
    u8 bone;

    if (obj.y_page[x] == 0) {
        bool ended;
        bool changes = faces_hero_and_animates(x, THROWING, ANIMATIONS, &ended);
        if (!ended) {
            if (!changes || obj.picture[x] != ARM_IS_FORWARD) return;
            if (free_slot_from_30(&bone, NULL)) object_make(BONE, x, bone);
            return;
        }
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = BACKS_OFF;
    has_thrown[x]++;
    throws_in[x] = rd(THROW_TIMES + (has_thrown[x] & 3));
}

/* Into its bones, which fly about and burn (enemies/bones.c). */
void skeleton_s4x_falls_apart(u8 x)
{
    enum { PARTS = 6, SPEEDS = 0xCD74 };                     /* eight bytes for each: which, how long, two speeds */
    u8 part;

    if (obj.picture[x] >= FIRST_HANGING) leaves_rope(x);
    for (u8 n = 0; n < PARTS; n++) {
        game.other = n;
        if (!free_slot_from_30(&part, NULL)) break;
        object_make(SKELETON_PART, x, part);
        obj.left[part] = obj.left[x];
        game.self = x;
        u16 its = SPEEDS + (n << 3);
        obj.timer[part] = rd(its);
        obj.v1[part] = rd(its + 1);
        set_speed_x(part, rd16_high_first(its + 2));
        set_speed_y(part, rd16_high_first(its + 4));
    }
    object_clear(x);
}

/* It flies in an arc, as far as the hero is away. */
void skeleton_s4x_bone_works(u8 x)
{
    enum { SPEEDS = 0xCDDF };                                /* for every 32 pixels */

    if (obj.state[x] != 0) {
        animate(x, 0xCBD1);
        add_speed_y(x, 0x0024);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = -16;                                    /* up to its hand */
    object_moves_y(x);
    set_speed_x(x, nth(SPEEDS, distance_x(x, NULL) >> 5));
    set_speed_y(x, -0x0380);
    if (way_to_hero(x) & TO_THE_RIGHT) turn_speed_x(x);
}

/* ---- behind the trees ---- */

/* The tree is in the slot before the skeleton's. Beaten or jumping out, it is one of the other kind from then on. */
#define tree_stays_for obj.timer

void forest_skeleton_works(u8 x)
{
    forest_skeleton_dies(x);
    /* 0 forest_skeleton_set_up, 1 forest_skeleton_peeks, 2 forest_skeleton_hides */
    run_nth(0xC18B, obj.state[x], x);
}

/* (Its slot is empty already when forest_skeleton_works goes on, and is set up once more, for nobody.) */
void forest_skeleton_dies(u8 x)
{
    u8 tree = x - 1;
    if (!(obj.traits[x] & DEAD)) return;
    mark_gone(tree);
    object_clear(tree);
    obj.kind[x] = SKELETON;
    obj.state[x] = FALLS_APART;
    obj.picture[x] = 0;
    skeleton_s4x_works(x);
}

enum { PEEKING = 0xC223 };                                   /* the animation */

void forest_skeleton_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.sheet[x] = 4;
    obj.box_w[x] = 4;
    obj.box_h[x] = 0x0F;
    animate(x, PEEKING);
}

/* Again and again, as long as the hero is far enough away. */
void forest_skeleton_peeks(u8 x)
{
    if (game.phase == PLAY_GOES_ON) return;
    obj.side[x] = CAN_BE_HURT;
    obj.flags[x] = 0;
    if (!animation_ended(x, PEEKING) || distance_x(x, NULL) >= 0x70) return;
    obj.state[x]++;
    obj.side[x] = 0;
}

/* Until the hero has gone away again: back to the left, and it peeks; on to the right, and it jumps out. */
void forest_skeleton_hides(u8 x)
{
    if (game.phase == PLAY_GOES_ON) return;
    bool gone_past = way_to_hero(x) & TO_THE_RIGHT;
    if (distance_x(x, NULL) < 0x78) return;
    if (!gone_past) {
        obj.state[x]--;
        return;
    }
    tree_stays_for[x - 1] = 0x10;
    obj.kind[x] = SKELETON;
    obj.state[x] = 0;
    add_x(x, 0x34);
    obj.side[x] = CAN_BE_HURT;
    obj.flags[x] = 0x60;
    skeleton_s4x_goes_to_leap(x);
}

/* The tree's trunk, in front of the skeleton. When that has jumped out it goes too, a moment later. */
void forest_tree_works(u8 x)
{
    scenery_stands(x);
    if (tree_stays_for[x] == 0 || --tree_stays_for[x] != 0) return;
    mark_gone(x);
    object_clear(x);
}
