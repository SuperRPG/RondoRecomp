/* The third form of the boss of stage 2' (bone_boss.h): the hall shakes, bones fly up, and a heap of skulls comes out
 * of the floor. From the middle it slides to the right and to the left and back, in four ways that take turns: farther,
 * or faster. It hurts whoever is beside it, but the hero can stand on top. Beaten, it sinks back into the floor with
 * explosions, and leaves the orb. */
#include "bone_boss.h"

#define slide_angle its_angle                                /* once around: to the right, to the left and back */
#define slide_angle_part obj.v6
#define slide_number obj.v7                                  /* 0 to 3 */
#define rumbles_at obj.v8                                    /* the angle; 0: no more this time */

static bool hero_stands_on_it(u8 x)
{
    tmp[8] = 0x20;                                           /* half as wide as it is, and how high */
    tmp[9] = 0x2C;
    return hero_lands_on(x);
}

/* It isn't in the hero's way: they go into it. */
static void hero_goes_through(void)
{
    enum { BESIDE_OBJECT = 6 };                              /* on either side */
    game.hero_flags &= ~BESIDE_OBJECT;
}

/* ---- it comes out of the floor ---- */

void skull_heap_starts(u8 x)
{
    if (--obj.timer[x] != 0) return;
    object_clear(HEAP_LEGS_SLOT);
    object_make(HEAP_LEGS, x, HEAP_LEGS_SLOT);
    play_sound(0xA2);
    set_speed_y(x, -0x0080);
    obj.picture[x] = 0;
    floor_hides_heap();
    obj.state[x]++;
}

void skull_heap_rises(u8 x)
{
    enum { UP = 0xA4 };
    u8 bone;

    if (hero_stands_on_it(x)) obj.y[HERO] -= 2;
    hero_goes_through();
    bone_boss_shakes_room();
    animate(x, 0xB31C);
    skull_heap_puffs(x);
    object_moves_y(x);
    if (!(frames_lived[x] & 1) && free_slot_from_30(&bone, NULL)) object_make(HEAP_BONE, x, bone);
    if (obj.y_page[x] != 0 || obj.y[x] >= UP) return;
    rumbles_at[x] = 0x40;
    play_sound(0xA3);
    obj.y[x] = UP;
    obj.harm[x] = 3;
    room_stands_still();
    floor_hides_nothing();
    slide_angle[x] = 0;
    obj.state[x]++;
}

/* ---- it slides ---- */

void skull_heap_slides(u8 x)
{
    enum { SLIDES = 0xB3B4 };                                /* for each: how fast, and how fast the angle grows */
    animate(x, 0xB31C);
    obj.y[x] = 0xA4;
    hero_stands_on_it(x);
    hero_goes_through();
    skull_heap_puffs(x);
    u16 slide = SLIDES + (u8)(slide_number[x] << 2);
    SET16(tmp[0], rd16(slide));
    cosine_times(slide_angle[x]);
    set_speed_x(x, PTR(arg[4]));
    object_moves_x(x);
    int angle = (slide_angle[x] << 8 | slide_angle_part[x]) + rd16(slide + 2);
    set_pair(&slide_angle[x], &slide_angle_part[x], angle);
    skull_heap_rumbles(x);
    if (angle <= 0xFFFF) return;
    rumbles_at[x] = 0x40;
    play_sound(0xA3);
    slide_angle[x] = 0;
    slide_angle_part[x] = 0;
    goes_to_middle(x);
    slide_number[x] = (slide_number[x] + 1) & 3;
}

/* At each quarter. */
void skull_heap_rumbles(u8 x)
{
    if (rumbles_at[x] == 0 || slide_angle[x] < rumbles_at[x]) return;
    play_sound(0xA3);
    rumbles_at[x] += 0x40;
}

void skull_heap_flinches(u8 x)
{
    hero_stands_on_it(x);
    if (!animation_ended(x, 0xB41C)) return;
    obj.state[x] = HEAP_SLIDES;
    hit_is_over(x);
}

/* ---- it dies ---- */

void skull_heap_dies(u8 x)
{
    /* 0 skull_heap_gives_way, 1 skull_heap_sinks, 2 does_nothing */
    run_nth(0xB443, obj.step[x], x);
}

void skull_heap_gives_way(u8 x)
{
    play_sound(0xA0);
    obj.side[x] = 0;
    set_speed_y(x, 0x0080);
    floor_hides_heap();
    obj.step[x]++;
}

void skull_heap_sinks(u8 x)
{
    obj.palette[x] = 0x8D;
    animate(x, 0xB31C);
    hero_stands_on_it(x);
    hero_goes_through();
    bone_boss_shakes_room();
    skull_heap_explodes(x);
    skull_heap_puffs(x);
    object_moves_y(x);
    if (obj.y_page[x] == 0) return;
    object_clear(ORB_SLOT);
    object_make(ORB, x, ORB_SLOT);
    room_stands_still();
    object_clear(x);
}

/* Eight times in 32 frames, each time at another place. */
void skull_heap_explodes(u8 x)
{
    enum { FRAMES = 0xB4E7, PLACES = 0xB4EF, EXPLOSIONS = 8 };
    u8 explosion;
    u8 n = 0;
    while (n < EXPLOSIONS && rd(FRAMES + n) != (frames_lived[x] & 0x1F)) n++;
    if (n == EXPLOSIONS) return;
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&explosion, NULL)) return;
    object_make(EXPLOSION, x, explosion);
    play_sound(0x18);
    u16 place = PLACES + (n << 1);
    obj.speed_x[explosion] = rd(place);
    obj.speed_y[explosion] = rd(place + 1);
    object_moves(explosion);
}

/* ---- what belongs to it: its lowest row, pale puffs that go up from it, and the bones that fly up as it comes ---- */

void skull_heap_legs_work(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place(BOSS_SLOT, x);
    animate(x, 0xBB33);
}

void skull_heap_puffs(u8 x)
{
    u8 puff;
    if ((frames_lived[x] & 0x3F) != 0) return;
    if (free_slot_from_30(&puff, NULL)) object_make(HEAP_PUFF, x, puff);
}

void skull_heap_puff_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        random_next(NULL);
        obj.left[x] = game.random & 1;
        return;
    }
    copy_place(BOSS_SLOT, x);
    if (animation_ended(x, 0xBC00)) object_clear(x);
}

static u8 chance(u8 of)
{
    random_next(NULL);
    return game.random & (of - 1);
}

void skull_heap_bone_works(u8 x)
{
    enum { SPEEDS = 0xBB99, PICTURES = 0x46 };
    if (obj.state[x] != 0) {
        gravity(x);
        object_moves(x);
        if (obj.y_page[x] != 0) object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = chance(32) - 16;
    object_moves_x(x);
    set_y(x, 0x00C0);
    u16 speeds = SPEEDS + (chance(16) << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    obj.picture[x] = chance(8) + PICTURES;
}
