/* The second form of the boss of stage 2' (bone_boss.h): a skeleton with wings of long bones, and a tail that hangs
 * down and swings. It flies through the hall from one end to the other and out of it, and comes in again: high up and
 * in waves, or lower and dropping skulls on the hero. When it has lost another part of its life, it falls to pieces. */
#include "bone_boss.h"

/* ---- it comes ---- */

/* From above, and then it gets its tail. */
void bone_flier_comes_down(u8 x)
{
    animate(x, 0xB101);
    gravity(x);
    object_moves_y(x);
    if (obj.y_page[x] != 0 || obj.y[x] < 0x40) return;
    play_sound(0xA1);
    colors_flash(0, 3);
    for (int link = TAIL_SLOT; link < TAIL_SLOT_END; link++) object_make(TAIL, x, link);
    set_speed_x(x, 0x0140);
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}

/* ---- it flies ---- */

/* It always looks where it flies. */
void bone_flier_flies(u8 x)
{
    enum { WAYS_TO_FLY = 0xB131 };
    animate(x, 0xB13B);
    obj.left[x] = (obj.speed_x[x] >> 7) ^ 1;
    /* 0 bone_flier_passes, 1 bone_flier_starts_wave, 2 bone_flier_waves, 3 bone_flier_starts_raid, 4 bone_flier_raids;
       1 and 3 ask for chance with the carry of the step, which is never set */
    u8 step = obj.step[x];
    call_at_xc(go(nth(WAYS_TO_FLY, step)), x, step >> 7);
}

void bone_flier_passes(u8 x)
{
    object_moves_x(x);
    bone_flier_comes_again(x);
}

void bone_flier_comes_again(u8 x)
{
    enum { CHOICES = 0xB15F };
    if (!bone_flier_is_outside(x)) return;
    random_next(NULL);
    obj.step[x] = rd(CHOICES + (game.random & 0x0F));
}

/* Out of the hall: to the left of 0x1C0, or to the right of 0x3C0. */
bool bone_flier_is_outside(u8 x)
{
    u16 at = AT_X(x) + (layers.x_page[0] << 8 | layers.x[0]);
    if (at >> 8 >= 3) return (u8)at >= 0xC0;
    return at >> 8 == 1 && (u8)at < 0xC0;
}

/* From there toward the hero, at one of four speeds. */
static void comes_in(u8 x, bool carry, u8 y)
{
    u8 number = chance_from_objects(x, carry) & 3;
    set_speed_x(x, nth(0xB1BF, number));
    obj.y[x] = y;
    its_angle[x] = 0;
    obj.step[x]++;
    if (way_to_hero(x) & 1) turn_speed_x(x);
}

void bone_flier_starts_wave(u8 x, bool carry)
{
    comes_in(x, carry, 0x48);
}

void bone_flier_waves(u8 x)
{
    SET16(tmp[0], 0x0150);
    cosine_times(its_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves(x);
    its_angle[x]++;
    bone_flier_comes_again(x);
}

void bone_flier_starts_raid(u8 x, bool carry)
{
    comes_in(x, carry, 0x58);
}

void bone_flier_raids(u8 x)
{
    bone_flier_drops_skulls(x);
    object_moves_x(x);
    bone_flier_comes_again(x);
}

/* Every 32 frames, three times out of four. */
void bone_flier_drops_skulls(u8 x)
{
    u8 skull;
    if ((frames_lived[x] & 0x1F) != 0) return;
    random_next(NULL);
    if ((game.random & 3) == 0 || !free_slot_from_30(&skull, NULL)) return;
    object_make(DROPPED_SKULL, x, skull);
    obj.left[skull] = obj.left[x];
}

/* ---- the skulls ---- */

void bone_flier_skull_works(u8 x)
{
    /* 0 bone_flier_skull_set_up, 1 bone_flier_skull_falls, 2 bone_flier_skull_breaks */
    run_nth(0xB99F, obj.state[x], x);
}

void bone_flier_skull_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xB9BD + obj.left[x]);
    obj.speed_y[x] = 0x10;
    object_moves(x);
    obj.speed_y[x] = 0;
}

void bone_flier_skull_falls(u8 x)
{
    animate(x, 0xB9F2);
    add_speed_y(x, 0x0010);
    object_moves_y(x);
    if (obj.y[x] < 0xC0) return;
    obj.side[x] = 0;
    animates_anew(x);
    obj.state[x]++;
}

void bone_flier_skull_breaks(u8 x)
{
    if (animation_ended(x, 0xBA14)) object_clear(x);
}

/* ---- the tail: eight links, each of which hangs from the one before it ---- */

enum { TAIL_FALLS = 3 };                                     /* a state */
/* the angle at which it hangs, and how that swings: both with 256ths */
#define link_angle obj.v1
#define link_angle_part obj.v2
#define link_swing obj.v3
#define link_swing_part obj.v4
#define link_swings obj.v5                                   /* so many full ones */

void bone_flier_tail_works(u8 x)
{
    bone_flier_tail_is_beaten(x);
    /* 0 bone_flier_tail_set_up, 1 bone_flier_tail_waits, 2 bone_flier_tail_swings, 3 bone_flier_tail_falls */
    run_nth(0xB851, obj.state[x], x);
}

void bone_flier_tail_is_beaten(u8 x)
{
    if (obj.state[BOSS_SLOT] >= FLIER_FALLS_APART && obj.state[x] < TAIL_FALLS) obj.state[x] = TAIL_FALLS;
}

void bone_flier_tail_set_up(u8 x)
{
    object_set_up(x, NULL);
    link_angle[x] = 0x41;
    obj.timer[x] = rd(0xB888 + (u8)(x - TAIL_SLOT));
    if (x == TAIL_SLOT_END - 1) obj.picture[x]++;            /* its tip */
}

/* The farther down, the later it begins to swing. */
void bone_flier_tail_waits(u8 x)
{
    bone_flier_tail_hangs(x);
    if (--obj.timer[x] == 0) obj.state[x]++;
}

void bone_flier_tail_swings(u8 x)
{
    bone_flier_tail_hangs(x);
    obj.left[x] = obj.left[BOSS_SLOT];
    SET16(tmp[0], 0x0200);
    bone_flier_tail_bends(x);
}

/* takes tmp[0..1]: how far it swings */
void bone_flier_tail_bends(u8 x)
{
    enum { PACES = 0xB8E4 };                                 /* eight, one for each swing */
    cosine_times(link_swing[x]);
    add_pair(&link_angle[x], &link_angle_part[x], PTR(arg[4]));
    int swing = (link_swing[x] << 8 | link_swing_part[x]) + nth(PACES, link_swings[x] & 7);
    set_pair(&link_swing[x], &link_swing_part[x], swing);
    if (swing > 0xFFFF) link_swings[x]++;
}

void bone_flier_tail_hangs(u8 x)
{
    if (x == TAIL_SLOT) {
        copy_place(BOSS_SLOT, x);
        obj.speed_x[x] = rd(0xB923 + obj.left[BOSS_SLOT]);
        obj.speed_y[x] = 8;
    } else {
        copy_place_from(x, x - 1);
        SET16(tmp[0], 0x0A00);
        set_speed_by_angle(link_angle[x], x);
    }
    object_moves(x);
}

void bone_flier_tail_falls(u8 x)
{
    enum { SPEEDS = 0xB950 };
    if (obj.step[x] != 0) {
        falls_off(x);
        return;
    }
    u16 speeds = SPEEDS + (u8)((x - TAIL_SLOT) << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    obj.side[x] = 0;
    obj.step[x]++;
}

/* ---- it falls to pieces: five of its body, which wait a little, and eight long bones of the wings ---- */

enum { PIECES_SLOT = 0x20, WINGS_SLOT = 0x25, WINGS_SLOT_END = 0x2D };

void bone_flier_falls_apart(u8 x)
{
    for (u8 slot = PIECES_SLOT; slot < WINGS_SLOT; slot++) {
        object_clear(slot);
        object_make(FLIER_PIECE, x, slot);
        obj.left[slot] = obj.left[x];
    }
    for (u8 slot = WINGS_SLOT; slot < WINGS_SLOT_END; slot++) {
        object_clear(slot);
        object_make(WING_BONE, x, slot);
    }
    animates_anew(x);
    goes_to_middle(x);
    set_y(x, 0x0180);
    obj.timer[x] = 0xE0;                                     /* until the heap rises */
    obj.state[x]++;
}

void bone_flier_piece_works(u8 x)
{
    /* 0 bone_flier_piece_set_up, 1 next_state_after_timer, 2 bone_flier_piece_falls */
    run_nth(0xBA35, obj.state[x], x);
}

void bone_flier_piece_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 number = x - PIECES_SLOT;
    obj.timer[x] = rd(0xBA51 + number);
    obj.picture[x] = number + 0x38;
}

void bone_flier_piece_falls(u8 x)
{
    falls_off(x);
}

void bone_flier_wing_works(u8 x)
{
    enum { PLACES = 0xBAB5, SPEEDS = 0xBAC5 };
    if (obj.state[x] != 0) {
        animate(x, 0xBB0D);
        falls_off(x);
        return;
    }
    object_set_up(x, NULL);
    u8 number = x - WINGS_SLOT;
    u16 place = PLACES + (u8)(number << 1), speeds = SPEEDS + (u8)(number << 2);
    obj.speed_x[x] = rd(place);
    obj.speed_y[x] = rd(place + 1);
    object_moves(x);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
}
