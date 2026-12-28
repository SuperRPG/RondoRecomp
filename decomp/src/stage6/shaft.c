/* Shaft, the last of the bosses in Stage 6's hall (stage6.h). He comes down on a ledge, calls his two orbs in a shower of violet
 * glitter, and lets them fight (shaft_orbs.c): he himself only walks to keep away from the hero, and points at them. If the
 * hero hits him or stays close, he flies over their head to the other side, with images of himself behind him, or hops back.
 *
 * Beaten he breaks down on his knees, holds out until the orbs have fallen, sinks into the floor as he dissolves, and becomes
 * the orb that ends the stage (orb_s6.c). */
#include "shaft.h"
#include "../level/rooms.h"

enum { SHAFT = 0xBC, STAGE_ORB = 0x43 };                     /* kinds (bit 7 makes no difference to what he is) */
enum { COMES = 1, KEEPS_AWAY, GETS_AWAY, COMMANDS, DIES };   /* his states */
enum { HOPS_OFF = 4 };                                       /* a step of GETS_AWAY */
enum { HALL_PAGE = 3, HALL_END = 0x80 };                     /* where the hall is in the level, and how far the view goes */
enum { ON_FLOOR = 0xA8, FLOOR_FRONT = 0xBF, SHAFT_FEELS = 4 };
enum { ORB_COMES = 0x46 };                                   /* a sound */

#define shaft_clock obj.timer                                /* counts all frames */
#define shaft_waits obj.v1                                   /* frames, for this and that */
#define hero_near_for obj.v2                                 /* frames */
#define commands_in obj.v3                                   /* so many frames */
#define next_command obj.v4
#define walks_right obj.v6
#define hops_away obj.v7                                     /* 1: that; 0: he flies over the hero */
#define may_get_away obj.v8
#define dissolves obj.v9                                     /* 1: his picture isn't loaded any more */
#define dot_to_go obj.weapon                                 /* as he dissolves */

/* An object's place in the level, in pages and pixels. */
static u8 page_in_level(u8 x, u8 *pixels)
{
    int at = layers.x[0] + obj.x[x];
    *pixels = at;
    return layers.x_page[0] + obj.x_page[x] + (at >> 8);
}

/* His pictures are too big to be in video RAM all at once: each is loaded when it is seen. */
void shaft_works(u8 x)
{
    shaft_clock[x]++;
    shaft_meets_his_end(x);
    shaft_may_get_away(x);
    shaft_does_his_state(x);
    if (obj.kind[x] != SHAFT || dissolves[x] != 0) return;
    if (obj.picture[x] != 0) tiles_put(0x85 + obj.picture[x], 5);
}

void shaft_meets_his_end(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    may_get_away[x] = 0;
    changes_to(x, DIES);
}

/* When he is hit, or the hero has been near for a while. Only in the middle of the hall he may hop, half the time. */
void shaft_may_get_away(u8 x)
{
    if (may_get_away[x] == 0) return;
    if (obj.hit_by[x] == 0) {
        if (distance_x(x, NULL) >= 0x50) return;
        if (++hero_near_for[x] < 0x18) return;
    }
    commands_in[x] >>= 1;
    hops_away[x] = 0;
    if (chance(2)) {
        u8 pixels, page = page_in_level(x, &pixels);
        if (page == HALL_PAGE && pixels >= 0x80) hops_away[x] = 1;
    }
    animation_starts(x);
    hero_near_for[x] = 0;
    changes_to(x, GETS_AWAY);
}

void shaft_does_his_state(u8 x)
{
    /* 0 shaft_set_up, 1 shaft_comes, 2 shaft_keeps_away, 3 shaft_gets_away, 4 shaft_commands, 5 shaft_dies */
    run_nth(0xB378, obj.state[x], x);
}

void shaft_set_up(u8 x)
{
    object_set_up(x, NULL);
    set_y(x, -0x0040);
    commands_in[x] = 0x80;
    colors_animate(0x90, 4);
}

/* ---- how he comes ---- */

void shaft_comes(u8 x)
{
    /* 0 shaft_brings_ledge, 1 shaft_waits_for_hero, 2 shaft_waits_above, 3 shaft_comes_down, 4 shaft_calls_orbs */
    run_nth(0xB3B2, obj.step[x], x);
}

/* (It is in the first orb's slot, as long as that isn't there.) */
void shaft_brings_ledge(u8 x)
{
    make_in(ORB_1_SLOT, SHAFT_LEDGE, x);
    obj.step[x]++;
}

void shaft_waits_for_hero(u8 x)
{
    if (layers.x_page[0] != HALL_PAGE) return;
    shaft_waits[x] = 0x40;
    obj.step[x]++;
}

void shaft_waits_above(u8 x)
{
    layers.last_page = HALL_PAGE;
    layers.last_x = HALL_END;
    if (--shaft_waits[x] != 0) return;
    floor_hides_from(FLOOR_FRONT);
    set_speed_y(x, 0x0100);
    obj.step[x]++;
}

void shaft_comes_down(u8 x)
{
    object_moves_y(x);
    if (obj.y_page[x] != 0 || obj.y[x] < ON_FLOOR) return;
    play_sound(0x72);
    obj.y[x] = ON_FLOOR;
    floor_hides_nothing();
    obj.step[x]++;
}

/* Then his music starts, and he can be hit. */
void shaft_calls_orbs(u8 x)
{
    enum { SHAFTS_MUSIC = 3 };
    shaft_glitters_when_done(x);
    shaft_brings_orbs(x);
    if (!animation_ended(x, 0xB455)) return;
    game.flags |= MUSIC_IS_OVER;
    play_sound(CHIP_MUSIC_FADES);
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play(SHAFTS_MUSIC);
    game.flags |= BOSS_BAR_SHOWN;
    obj.side[x] = 2;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* In one picture, while he holds his arms up. */
void shaft_glitters_when_done(u8 x)
{
    if (obj.anim_at[x] == 0x12) shaft_sheds_glitter(x, NULL);
    else answers_no();
}

/* In every other frame, if a slot is free: which is in r_slot (not in the frames between). */
bool shaft_sheds_glitter(u8 x, u8 *r_slot)
{
    u8 slot;

    if (game.frame & 1) return answers_no();
    bool is_free = free_slot_from_30(&slot, NULL);
    if (is_free) object_make(SHAFT_GLITTER, x, slot);
    if (r_slot) *r_slot = slot;
    return is_free ? true : answers_no();
}

/* In the next picture, one after the other. */
void shaft_brings_orbs(u8 x)
{
    if (obj.anim_at[x] != 0x13) return;
    if (obj.anim_wait[x] == 0x10) {
        play_sound(ORB_COMES);
        make_in(ORB_1_SLOT, SHAFT_ORB_1, x);
    } else if (obj.anim_wait[x] == 0x30) {
        play_sound(ORB_COMES);
        make_in(ORB_2_SLOT, SHAFT_ORB_2, x);
    }
}

/* ---- keeping away ---- */

/* He walks from the hero if they are near, to them if they are a screen away, and in between he stands. */
void shaft_keeps_away(u8 x)
{
    may_get_away[x] = 1;
    walks_right[x] = obj.left[x];
    u8 distance = distance_x(x, NULL);
    if (distance >= 0xFF) walks_right[x] ^= 1;
    if (distance >= 0xFF || distance < 0x60) shaft_walks(x);
    turns_to_hero(x);
    if (obj.state[ORB_1_SLOT] == ORB_ATTACKS) return;
    if (commands_in[x] != 0) {
        commands_in[x]--;
        return;
    }
    may_get_away[x] = 0;
    commands_in[x] = 0x40;
    changes_to(x, COMMANDS);
}

/* A step whenever the picture changes. */
void shaft_walks(u8 x)
{
    if (!animate(x, 0xB56C)) return;
    set_speed_x(x, nth(0xB579, walks_right[x]));
    moves_to_wall(x, SHAFT_FEELS);
}

/* ---- getting away ---- */

void shaft_gets_away(u8 x)
{
    may_get_away[x] = 0;
    /* 0 shaft_chooses_way_out; 1 shaft_takes_off, 2 shaft_flies_over, 3 shaft_has_landed; 4 shaft_hops_off, 5 shaft_is_in_hop,
       6 shaft_ends_hop */
    run_nth(0xB592, obj.step[x], x);
}

void shaft_chooses_way_out(u8 x)
{
    if (hops_away[x] != 0) obj.step[x] = HOPS_OFF;
    else obj.step[x]++;
}

void shaft_takes_off(u8 x)
{
    if (!animation_ended(x, 0xB5DC)) return;
    obj.side[x] = 0;
    set_speed_x(x, nth(0xB5EB, obj.left[x]));
    set_speed_y(x, -0x0900);
    obj.step[x]++;
}

void shaft_flies_over(u8 x)
{
    animate(x, 0xB63A);
    shaft_leaves_image(x);
    object_moves(x);
    arg[4] = SHAFT_FEELS;
    probe_level(WALLS | KEEP_OUT, x);
    add_speed_y(x, 0x0080);
    if ((s8)obj.speed_y[x] < 0 || obj.y[x] < ON_FLOOR) return;
    obj.side[x] = 2;
    obj.left[x] ^= 1;
    animation_starts(x);
    obj.step[x]++;
}

void shaft_leaves_image(u8 x)
{
    u8 image;
    if ((shaft_clock[x] & 1) == 0 && free_slot_from_30(&image, NULL)) object_make(SHAFT_IMAGE, x, image);
}

void shaft_has_landed(u8 x)
{
    if (animation_ended(x, 0xB667)) changes_to(x, KEEPS_AWAY);
}

void shaft_hops_off(u8 x)
{
    if (!animation_ended(x, 0xB6A2)) return;
    set_speed_x(x, nth(0xB6A7, obj.left[x]));
    set_speed_y(x, -0x0400);
    obj.step[x]++;
}

void shaft_is_in_hop(u8 x)
{
    animate(x, 0xB6C5);
    if (!shaft_falls_to_floor(x)) return;
    animation_starts(x);
    obj.step[x]++;
}

bool shaft_falls_to_floor(u8 x)
{
    object_moves(x);
    gravity_to_limit(x);
    arg[4] = SHAFT_FEELS;
    probe_level(WALLS | KEEP_OUT, x);
    if (obj.y[x] < ON_FLOOR) return false;
    obj.y[x] = ON_FLOOR;
    set_speed_y(x, 0);
    return true;
}

void shaft_ends_hop(u8 x)
{
    if (animation_ended(x, 0xB706)) changes_to(x, KEEPS_AWAY);
}

/* ---- telling the orbs what to do ---- */

void shaft_commands(u8 x)
{
    /* 0 shaft_chooses_command, 1 shaft_gives_command */
    run_nth(0xB721, obj.step[x], x);
}

/* From a list of eight. The orbs see it at once. */
void shaft_chooses_command(u8 x)
{
    shaft_command[x] = rd(0xB746 + (next_command[x] & 7));
    if (shaft_command[x] == ORBS_CIRCLE) make_in(RING_SLOT, SHAFT_RING, x);
    next_command[x]++;
    obj.step[x]++;
}

void shaft_gives_command(u8 x)
{
    enum { VOICES = 0xB7AC };
    bool ended;

    bool changes = animate_and_tell(x, 0xB787, &ended);
    if (ended) {
        changes_to(x, KEEPS_AWAY);
        return;
    }
    if (!changes) return;
    if (obj.anim_at[x] == 0x0A) play_sound(rd(VOICES + (u8)(shaft_command[x] - 1)));
    if (obj.anim_at[x] != 0x0B) return;
    shaft_command[x] = 0;
    may_get_away[x] = 1;
}

/* ---- his end ---- */

void shaft_dies(u8 x)
{
    shaft_is_kept_in_room(x);
    /* 0 shaft_is_beaten, 1 shaft_breaks_down, 2 shaft_holds_out, 3 shaft_sinks_down, 4 shaft_dissolves */
    run_nth(0xB7C4, obj.step[x], x);
}

/* Half a pixel a frame, if he is too close to one of the hall's ends. */
void shaft_is_kept_in_room(u8 x)
{
    enum { LEFT_END = 0x3D, RIGHT_END = 0x44 };              /* in this page, and in the next */
    u8 pixels, page = page_in_level(x, &pixels);
    if (page == HALL_PAGE && pixels < LEFT_END) {
        set_speed_x(x, 0x0080);
        object_moves_x(x);
    } else if (page != HALL_PAGE && pixels >= RIGHT_END) {
        set_speed_x(x, -0x0080);
        object_moves_x(x);
    }
    set_speed_x(x, 0);
}

/* A ring for the orbs to die in comes over the hero. */
void shaft_is_beaten(u8 x)
{
    make_in(RING_SLOT, SHAFT_RING, x);
    obj.x_page[RING_SLOT] = obj.x_page[HERO];
    obj.x[RING_SLOT] = obj.x[HERO];
    set_y(RING_SLOT, 0x30);
    obj.param[RING_SLOT] = 1;
    obj.side[x] = 0;
    stands_still(x);
    animation_starts(x);
    obj.step[x]++;
}

void shaft_breaks_down(u8 x)
{
    shaft_falls_to_floor(x);
    if (animation_ended(x, 0xB85F)) obj.step[x]++;
}

void shaft_holds_out(u8 x)
{
    u8 glitter;

    shaft_falls_to_floor(x);
    if (shaft_sheds_glitter(x, &glitter)) obj.param[glitter] = 1;
    animate(x, 0xB89A);
    if (obj.kind[ORB_1_SLOT] != 0 || obj.kind[ORB_2_SLOT] != 0) return;
    animation_starts(x);
    obj.step[x]++;
}

void shaft_sinks_down(u8 x)
{
    if (!animation_ended(x, 0xB8C2)) return;
    floor_hides_from(FLOOR_FRONT);
    shaft_waits[x] = 0xC0;
    obj.speed_y_part[x] = 0x10;
    obj.step[x]++;
}

/* of his picture in video RAM */
#define cells_from spare[0]
#define cells_to spare[1]

void shaft_dissolves(u8 x)
{
    dissolves[x] = 1;
    cells_from = 0;
    cells_to = 6;
    shaft_loses_dots(x);
    object_moves_y(x);
    if (--shaft_waits[x] != 0) return;
    obj.kind[x] = STAGE_ORB;
    obj.state[x] = 0;
}

/* One of 64 in every fourth frame: 0x13 at a time gets to each of them once.
 * takes spare[0], spare[1] */
void shaft_loses_dots(u8 x)
{
    if ((shaft_clock[x] & 3) != 0) return;
    cells_lose_dot(dot_to_go[x], 0xB91E, cells_from, cells_to);
    dot_to_go[x] = (dot_to_go[x] + 0x13) & 0x3F;
}

/* ---- the ledge he comes down on ---- */

void shaft_ledge_works(u8 x)
{
    enum { LEDGE = 0x7B };                                   /* a picture */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = LEDGE;
        return;
    }
    copy_place(BOSS, x);
    if (obj.y_page[x] == 0 && obj.y[x] >= ON_FLOOR) object_clear(x);
}

/* ---- violet glitter: it goes up from somewhere around him, or from where he kneels (its param is 1 then) ---- */

void shaft_glitter_works(u8 x)
{
    enum { KNEELS_AT = 0xB99E, SPEEDS = 0xB9A0 };
    if (obj.state[x] != 0) {
        if (animation_ended(x, 0xB9BB)) object_clear(x);
        else object_moves_y(x);
        return;
    }
    object_set_up(x, NULL);
    if (obj.param[x] != 0) {
        obj.speed_x[x] = rd(KNEELS_AT + obj.left[BOSS]);
        obj.speed_y[x] = 0x20;
        object_moves(x);
    }
    obj.speed_x[x] = chance(32) - 16;
    obj.speed_y[x] = chance(16) - 32;
    object_moves(x);
    set_speed_y(x, nth(SPEEDS, chance(4)));
    animation_starts(x);
}

/* ---- an image he leaves behind in the air: it shows his picture in every fourth frame ---- */

void shaft_image_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.timer[x] = 0x18;
        return;
    }
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    obj.picture[x] = 0;
    if ((obj.timer[x] & 3) != 0) return;
    obj.left[x] = obj.left[BOSS];
    obj.picture[x] = obj.picture[BOSS];
}

/* ---- the ring the orbs circle in: around the hero, or down at his end (its param is 1 then) ---- */

#define ring_waits_high obj.timer                            /* frames, together with the next */
#define ring_waits obj.v1
#define ring_angle obj.v6                                    /* the way it goes */
#define ring_breath obj.v7                                   /* the angle that its getting wider and narrower is at */
enum { RING_TURNS = 4 };                                     /* a frame */

static bool ring_has_waited(u8 x)
{
    add_pair(&ring_waits_high[x], &ring_waits[x], -1);
    return ring_waits_high[x] == 0 && ring_waits[x] == 0;
}

static void ring_goes_on(u8 x)
{
    set_speed_at(x, ring_angle[x], 0x01C0);
    object_moves(x);
}

void shaft_ring_works(u8 x)
{
    /* 0 shaft_ring_set_up; 1 shaft_ring_waits_for_orbs, 2 shaft_ring_chases_hero; 3 shaft_ring_hovers, 4 shaft_ring_widens,
       5 shaft_ring_falls */
    run_nth(0xC2C8, obj.state[x], x);
}

void shaft_ring_set_up(u8 x)
{
    enum { HOVERS = 3 };
    object_set_up(x, NULL);
    if (obj.param[x] != 0) obj.state[x] = HOVERS;
    else set_y(x, 0x70);
}

void shaft_ring_waits_for_orbs(u8 x)
{
    if (obj.step[ORB_1_SLOT] != ORB_CIRCLES || obj.step[ORB_2_SLOT] != ORB_CIRCLES) return;
    ring_angle[x] = angle_to_hero(x);
    ring_waits_high[x] = 1;
    ring_waits[x] = 0x40;
    obj.state[x]++;
}

/* For 320 frames, while the circle breathes in and out. */
void shaft_ring_chases_hero(u8 x)
{
    enum { MIDDLE_RADIUS = 0x0B00, MORE_OR_LESS = 0x0A00 };
    ring_goes_on(x);
    ring_angle[x] = turned(ring_angle[x], angle_to_hero(x), 1);
    if (ring_has_waited(x)) {
        object_clear(x);
        return;
    }
    ring_orbs_angle[x] += RING_TURNS;
    SET16(tmp[0], MORE_OR_LESS);
    sine_times(ring_breath[x]);
    set_pair(&ring_radius[x], &ring_radius_part[x], PTR(arg[4]) + MIDDLE_RADIUS);
    ring_breath[x] += 2;
    if (ring_breath[x] < 2) play_sound(0x46);                /* once round */
}

void shaft_ring_hovers(u8 x)
{
    shaft_ring_follows_hero(x);
    if (obj.step[ORB_1_SLOT] != ORB_FALLS_WITH_RING || obj.step[ORB_2_SLOT] != ORB_FALLS_WITH_RING) return;
    ring_waits_high[x] = 0;
    ring_waits[x] = 0x80;
    obj.state[x]++;
}

/* High above them. */
void shaft_ring_follows_hero(u8 x)
{
    ring_goes_on(x);
    u8 to = angle_to_place(x, obj.x_page[HERO] << 8 | obj.x[HERO], 0x30);
    ring_angle[x] = turned(ring_angle[x], to, 8) & 0xF8;
}

void shaft_ring_widens(u8 x)
{
    shaft_ring_turns(x);
    if (ring_has_waited(x)) obj.state[x]++;
}

/* It is seen from the side now: half the time one orb is before the other, half the time behind it. */
void shaft_ring_turns(u8 x)
{
    enum { WIDEST = 0x18, ORDERS = 0xC41E };
    ring_orbs_angle[x] += RING_TURNS;
    game.sprite_order = rd(ORDERS + (ring_orbs_angle[x] >> 7));
    if (ring_radius[x] < WIDEST) add_pair(&ring_radius[x], &ring_radius_part[x], 0x0080);
}

void shaft_ring_falls(u8 x)
{
    shaft_ring_turns(x);
    add_speed_y(x, 0x000C);
    object_moves_y(x);
    if (obj.y[x] < 0xBC) return;
    game.sprite_order = 0;
    object_clear(x);
}
