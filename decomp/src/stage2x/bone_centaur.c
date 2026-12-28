/* The boss of stage 2', and its first form (bone_boss.h has the overview). In the last hall the floor is full of bones.
 * When the hero is there, sixteen of them jump out, fly up out of the picture, circle in from all sides, and are the
 * skeleton of a centaur. It walks up to the hero and away again and has two attacks: it breathes fire, which falls to
 * the floor before it, and it strikes with its long arm. When it has lost a part of its life, it falls to pieces again,
 * and they fly off.
 *
 * Its hind part with the legs and the tail is an object of its own, and so is the arm, which is only a box to hit
 * with. */
#include "bone_boss.h"

/* ---- the bones that become the boss: slots 0x10 to 0x1F, the first of which leads ---- */

enum { JUMPS_UP = 2, GATHERS = 4 };                          /* their states */
enum { BONE_PICTURES = 0x12 };
#define bone_number obj.param
#define circle_width obj.v1
#define circle_angle obj.v2
#define circle_shrinks obj.v3
#define circle_turns obj.v4
#define scripted_for obj.v1                                  /* so many frames a scene holds the hero's pad: */
#define scripted_pad obj.v2                                  /* like this */

void bone_swarm_works(u8 x)
{
    bone_swarm_acts(x);
    if (x != BOSS_SLOT || obj.state[x] < JUMPS_UP) return;
    bone_boss_shakes_room();
    hero.in_scene = 2;
    scripted_for[HERO] = 3;
    scripted_pad[HERO] = 0;
}

void bone_swarm_acts(u8 x)
{
    /* 0 set_up_and_gone, 1 bone_swarm_waits, 2 bone_swarm_jumps_up, 3 bone_swarm_flies_off, 4 bone_swarm_gathers,
       5 bone_swarm_takes_place, 6 bone_swarm_circles_in */
    run_nth(0xB54B, obj.state[x], x);
}

/* Until the hero is so far into the hall that the camera stands still. */
void bone_swarm_waits(u8 x)
{
    if (layers.x_page[0] != 2) return;
    obj.timer[x] = 0x40;
    obj.state[x]++;
    if (x == BOSS_SLOT) play_sound(0xA2);
}

void bone_swarm_jumps_up(u8 x)
{
    enum { SPEEDS = 0xB59B };
    if (--obj.timer[x] != 0) return;
    obj.picture[x] = bone_number[x] + BONE_PICTURES;
    u16 speed = SPEEDS + (u8)(bone_number[x] << 1);
    obj.speed_x[x] = rd(speed);
    obj.speed_y[x] = rd(speed + 1);
    obj.state[x]++;
}

void bone_swarm_flies_off(u8 x)
{
    if (flies_off_upward(x)) obj.state[x]++;
}

/* They wait for the first. */
void bone_swarm_gathers(u8 x)
{
    if (obj.state[BOSS_SLOT] < GATHERS) return;
    obj.timer[x] = 0x40;
    obj.state[x]++;
}

void bone_swarm_takes_place(u8 x)
{
    enum { CIRCLES = 0xB614 };
    if (--obj.timer[x] != 0) return;
    u16 its = CIRCLES + (u8)(bone_number[x] << 2);
    circle_width[x] = rd(its);
    circle_angle[x] = rd(its + 1);
    circle_shrinks[x] = rd(its + 2);
    circle_turns[x] = rd(its + 3);
    obj.state[x]++;
}

/* They get there together, and the first is the boss from then on. */
void bone_swarm_circles_in(u8 x)
{
    set_x(x, 0x00B0);
    set_y(x, 0x0098);
    SET16(tmp[0], circle_width[x] << 8);
    set_speed_by_angle(circle_angle[x], x);
    object_moves(x);
    circle_angle[x] += circle_turns[x];
    bool there = circle_width[x] < circle_shrinks[x];
    circle_width[x] -= circle_shrinks[x];
    if (!there) return;
    circle_width[x] = 0;
    if (x != BOSS_SLOT) return;
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    colors_flash(0, 3);
    play_sound(0xA1);
    obj.kind[x] = BONE_BOSS;
    obj.state[x] = 0;
    room_stands_still();
    layers.last_page = 2;                                    /* the hall ends here now */
    layers.last_x = 0x7E;
    obj.picture[x] = 1;
    for (u8 slot = BOSS_SLOT + 1; slot < BOSS_SLOT + 0x10; slot++) object_clear(slot);
}

void bone_boss_shakes_room(void)
{
    set_pair(&layers.shake_y_high, &layers.shake_y, nth(0xB531, game.frame & 3));
}

/* ---- the boss, in all its forms ---- */

void bone_boss_works(u8 x)
{
    frames_lived[x]++;
    bone_boss_faces_hero(x);
    bone_boss_takes_hit(x);
    bone_boss_changes_form(x);
    bone_boss_takes_box(x);
    bone_boss_acts(x);
}

void bone_boss_faces_hero(u8 x)
{
    if (layers.moved_x[0] != 0 || rd(0xAD70 + obj.state[x]) == 0) return;
    obj.left[x] = way_to_hero(x) & 1;
}

/* In some states a hit makes it flinch: the centaur, and the heap. */
void bone_boss_takes_hit(u8 x)
{
    enum { FLINCHING = 0xADB0, STATES = 0xADC8 };
    u8 flinching = rd(FLINCHING + obj.state[x]);
    if (flinching == 0) return;
    object_harm_by_hit(x, 0xAB9F);
    if (tmp[0] == 0) return;
    obj.state[x] = rd(STATES + flinching);
    play_sound(0x9F);
    obj.step[x] = 0;
    animates_anew(x);
}

/* The first two forms end when there is so much life left, the last one when there is none. */
void bone_boss_changes_form(u8 x)
{
    enum { LIFE_LEFT = 0xAE09, NEXT_STATES = 0xAE0B, LAST_FORM = 2, WORKS_AT_ANY_SPEED = 0x87 };
    if (obj.state[x] == 0) return;
    u8 form = its_form[x];
    bool ends = form == LAST_FORM ? (s8)obj.life[x] < 0 : obj.life[x] < rd(LIFE_LEFT + form);
    if (!ends) return;
    obj.state[x] = rd(NEXT_STATES + form);
    its_form[x]++;
    animates_anew(x);
    obj.step[x] = 0;
    if (its_form[x] >= LAST_FORM) obj.class[x] &= WORKS_AT_ANY_SPEED;
}

/* Boxes by picture: for the boss, and for the centaur's arm. */
enum { BOSS_BOXES = 0xBC13, ARM_BOXES = 0xBC8B, FIRST_WITH_BOX = 5 };

static void takes_box(u8 x, u16 boxes, u8 picture)
{
    u16 box = boxes + (u8)((picture - FIRST_WITH_BOX) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

void bone_boss_takes_box(u8 x)
{
    takes_box(x, BOSS_BOXES, obj.picture[x]);
}

void bone_boss_acts(u8 x)
{
    /* 0 bone_centaur_set_up, 1 bone_centaur_advances, 2 bone_centaur_backs_off, 3 bone_centaur_breathes_fire,
       4 bone_centaur_strikes, 5 bone_centaur_flinches, 6 bone_centaur_falls_apart, 7 bone_centaur_is_gone,
       8 at B0B7, which isn't in C yet: the next form comes down from above,
       9 bone_flier_flies, 10 bone_flier_falls_apart, 11 skull_heap_starts, 12 skull_heap_rises, 13 skull_heap_slides,
       14 skull_heap_flinches, 15 skull_heap_dies */
    run_nth(0xAE42, obj.state[x], x);
}

/* ---- the centaur ---- */

void bone_centaur_set_up(u8 x)
{
    enum { BOSS_BAR = 4 };                                   /* game.flags */
    object_set_up(x, NULL);
    its_form[x] = 0;
    attacks_in[x] = 0x60;
    game.flags |= BOSS_BAR;
    object_clear(HIND_SLOT);
    object_make(HIND_PART, x, HIND_SLOT);
    object_clear(ARM_SLOT);
    object_make(ARM, x, ARM_SLOT);
}

void bone_centaur_advances(u8 x)
{
    bone_centaur_chooses(x);
    bone_centaur_walks(x);
    walks_right[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x40) obj.state[x] = BACKS_OFF;
}

void bone_centaur_backs_off(u8 x)
{
    bone_centaur_walks(x);
    walks_right[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x80) obj.state[x] = ADVANCES;
    bone_centaur_chooses(x);
}

void bone_centaur_walks(u8 x)
{
    animate(x, 0xAEC3);
    set_speed_x(x, -0x0040);
    if (walks_right[x]) turn_speed_x(x);
    bone_centaur_steps(x);
}

/* It stays between two places of the hall, 0x248 and 0x330. */
void bone_centaur_steps(u8 x)
{
    object_moves_x(x);
    u16 at = AT_X(x) + (layers.x_page[0] << 8 | layers.x[0]);
    bool inside = at >> 8 == 3 ? (u8)at < 0x30 : (u8)at >= 0x48;
    if (inside) return;
    turn_speed_x(x);
    object_moves_x(x);
}

/* Fire or a blow, whichever chance has it. */
void bone_centaur_chooses(u8 x)
{
    enum { WAITS = 0xAF24, ATTACKS = 0xAF28 };               /* an attack's state, and its sound */
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    random_next(NULL);
    u16 attack = ATTACKS + ((game.random & 1) << 1);
    obj.state[x] = rd(attack);
    play_sound(rd(attack + 1));
    animates_anew(x);
    random_next(NULL);
    attacks_in[x] = rd(WAITS + (game.random & 3));
}

void bone_centaur_breathes_fire(u8 x)
{
    enum { FIRE_IS_OUT = 0x0A };                             /* the picture with its mouth wide open */
    bool over;
    u8 flame;

    SET16(arg[0], 0xAF89);
    bool next_picture = animate_step(x, NULL, &over);
    if (over) {
        obj.state[x] = BACKS_OFF;
        return;
    }
    if (next_picture && obj.anim_at[x] == 3) play_sound(0x26);
    bone_centaur_glows(x);
    if (obj.picture[x] != FIRE_IS_OUT || (frames_lived[x] & 7) != 0) return;
    if (!free_slot_from_30(&flame, NULL)) return;
    object_make(FLAME, x, flame);
    obj.left[flame] = obj.left[x];
}

/* The fire lights up its bones: other colors at some of the frames of two pictures, as it comes and as it goes. */
void bone_centaur_glows(u8 x)
{
    enum { FRAMES = 0xAFB9, FIRE_COMES = 8, FIRE_IS_OUT = 0x0A };
    u8 n, end;
    if (obj.picture[x] == FIRE_COMES) {
        n = 0;
        end = 8;
    } else if (obj.picture[x] == FIRE_IS_OUT) {
        n = 8;
        end = 0x16;
    } else {
        return;
    }
    while (n < end && rd(FRAMES + n) != obj.anim_wait[x]) n++;
    if (n < end) colors_set_one(n + 0x80, 5);
}

void bone_centaur_strikes(u8 x)
{
    bool over;
    SET16(arg[0], 0xAFFE);
    bool next_picture = animate_step(x, NULL, &over);
    if (over) obj.state[x] = BACKS_OFF;
    else if (next_picture && obj.anim_at[x] == 0x1A) play_sound(0x1A);
}

/* The next attack comes the sooner for it. */
void bone_centaur_flinches(u8 x)
{
    if (!animation_ended(x, 0xB060)) return;
    attacks_in[x] >>= 2;
    obj.state[x] = BACKS_OFF;
    hit_is_over(x);
}

/* ---- it falls to pieces ---- */

enum { PIECES_SLOT = 0x18, PIECES_SLOT_END = 0x28, LAST_TO_GO = 0x26 };

void bone_centaur_falls_apart(u8 x)
{
    object_clear(HIND_SLOT);
    object_clear(ARM_SLOT);
    for (u8 slot = PIECES_SLOT; slot < PIECES_SLOT_END; slot++) {
        object_clear(slot);
        object_make(CENTAUR_PIECE, x, slot);
        obj.left[slot] = obj.left[x];
    }
    animates_anew(x);
    goes_to_middle(x);
    set_y(x, -0x0040);
    set_speed_y(x, 0);
    obj.picture[x] = 0;
    obj.state[x]++;
}

void bone_centaur_is_gone(u8 x)
{
    if (obj.kind[LAST_TO_GO] == 0) obj.state[x]++;
}

void bone_centaur_piece_works(u8 x)
{
    /* 0 bone_centaur_piece_set_up, 1 next_state_after_timer, 2 bone_centaur_piece_flies_off */
    run_nth(0xB7E5, obj.state[x], x);
}

void bone_centaur_piece_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 number = x - PIECES_SLOT;
    obj.timer[x] = rd(0xB801 + number);
    obj.picture[x] = number + BONE_PICTURES;
}

void bone_centaur_piece_flies_off(u8 x)
{
    if (flies_off_upward(x)) object_clear(x);
}

/* ---- its hind part, its arm, its fire ---- */

void bone_centaur_hind_works(u8 x)
{
    enum { WHICH = 0xB6FF, ANIMATIONS = 0xB707 };            /* by the boss's state */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_x[x] = 0x15;
        obj.box_y[x] = 0x14;
        return;
    }
    copy_place(BOSS_SLOT, x);
    obj.left[x] = obj.left[BOSS_SLOT];
    animate(x, rd16(ANIMATIONS + rd(WHICH + obj.state[BOSS_SLOT])));
}

void bone_centaur_arm_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place(BOSS_SLOT, x);
    takes_box(x, ARM_BOXES, obj.picture[BOSS_SLOT]);
}

/* Down from its mouth to the floor, where it burns out and doesn't hurt any more. */
void bone_centaur_flame_works(u8 x)
{
    enum { BURNS_OUT = 0x10 };                               /* a picture */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.box_x[x] = -0x20;
        obj.box_y[x] = -8;
        set_speed_x(x, nth(0xB74E, obj.left[x]));
        obj.speed_y[x] = 3;
        return;
    }
    if (animation_ended(x, 0xB781)) {
        object_clear(x);
        return;
    }
    object_moves(x);
    add_speed_y(x, -0x0018);
    if (obj.picture[x] >= BURNS_OUT) obj.side[x] = 0;
}
