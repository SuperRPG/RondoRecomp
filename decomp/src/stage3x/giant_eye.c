/* The giant eye, the boss of stage 3'. The staircase the hero came by crumbles behind them; red runes circle the middle
 * of the cave, wider and wider, and there, between two images of itself that come together, is a huge red eyeball with
 * a mouth.
 *
 * It glides about, toward the hero or anywhere, and after a while casts a spell; which, goes by a list for how much
 * life it has left. A rune before its mouth shows what comes: three green arrows, fire that rains from it while it
 * rises, or stones out of the ground that circle it and then fly at the hero. Or it vanishes in sparkles and is
 * elsewhere. A blow drives it back; who strikes again right then finds a shield, but does it three times as much harm
 * from then on. When the hero has been hurt it is pleased.
 *
 * In its death it flies a circle and leaves eight runes there, which close in on it in the middle; it becomes a seal
 * that rushes over the hero, takes fire and falls. What it casts is in giant_eye_spells.c. */
#include "giant_eye.h"

/* its states */
enum { DRIFTS = 3, ATTACKS, GLOATS, RECOILS, DIES };
enum { RAISES_SHIELD = 9 };                                  /* a step of ATTACKS */

/* its pictures */
enum { NOTHING, LOOKS };

enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { WEAKENED = 2, SHIELDED };                             /* obj.act: weapons do three times the harm, or none */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { HERO_IS_RIGHT = 1 };                                  /* way_to_hero */
enum { HERO_IS_HURT = 9 };                                   /* obj.state[HERO] */

/* where animations are */
enum { OPENS_MOUTH = 0xB582, DYING_LOOK = 0xB8AB };

#define eye_angle obj.v1                                     /* which way it glides, or where in its circle it is */
#define eye_speed obj.v2                                     /* or, as it appears, how far the two images are apart */
#define eye_speed_part obj.v3
#define clock obj.v4                                         /* counts its frames */
#define glides obj.v5
#define attacks_in obj.v6                                    /* frames */
#define attacks_done obj.v7
#define fires_made obj.v8

static void starts_animation(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void drifts_again(u8 x)
{
    obj.picture[x] = LOOKS;
    obj.state[x] = DRIFTS;
    obj.step[x] = 0;
}

static void flies_at_angle(u8 x, u8 angle, u16 speed)
{
    SET16(tmp[0], speed);
    set_speed_by_angle(angle, x);
}

/* The way from it to a place: x as page and pixels, y on the screen. */
static u8 angle_to_place(u8 x, u8 page, u8 to_x, u8 to_y)
{
    tmp[9] = page;
    tmp[8] = to_x;
    tmp[0xB] = 0;
    tmp[0xA] = to_y;
    return angle_to_point(x);
}

/* ---- the staircase behind the hero: a piece of it, which obj.param numbers from the first to go ---- */

enum { STAIRS_BEGIN_TO_GO = 6 };                             /* draw_picture: then one for each piece */

void crumbling_stair_works(u8 x)
{
    /* 0 crumbling_stair_set_up, 1 crumbling_stair_waits, 2 crumbling_stair_falls */
    run_nth(0xB141, obj.state[x], x);
}

void crumbling_stair_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 piece = obj.param[x];
    obj.timer[x] = rd(0xB15D + piece);
    if (piece == 0) draw_picture(STAIRS_BEGIN_TO_GO, 0);
}

void crumbling_stair_waits(u8 x)
{
    if (--obj.timer[x] != 0) return;
    draw_picture(STAIRS_BEGIN_TO_GO + 1 + obj.param[x], 0);
    obj.state[x]++;
}

void crumbling_stair_falls(u8 x)
{
    animate(x, 0xB187);
    gravity(x);
    object_moves(x);
}

/* ---- the eye ---- */

void giant_eye_works(u8 x)
{
    clock[x]++;
    giant_eye_is_struck(x);
    giant_eye_is_beaten(x);
    giant_eye_sees_hero_hurt(x);
    giant_eye_box(x);
    sword_or_giant_eye_works(x);                             /* what it does in its state */
    u8 tiles_wanted = rd(0xB1B3 + obj.picture[x]);
    if (tiles_wanted != 0) tiles_put(tiles_wanted + 0x81, 5);
}

void giant_eye_is_struck(u8 x)
{
    if (obj.state[x] != DRIFTS || obj.hit_by[x] < HIT_BY_WEAPON) return;
    starts_animation(x);
    obj.state[x] = RECOILS;
    obj.step[x] = 0;
}

void giant_eye_is_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= DIES) return;
    obj.left[x] = 0;
    starts_animation(x);
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

void giant_eye_sees_hero_hurt(u8 x)
{
    if (obj.state[HERO] != HERO_IS_HURT || obj.state[x] != DRIFTS) return;
    obj.left[x] = 0;
    starts_animation(x);
    obj.state[x] = GLOATS;
    obj.step[x] = 0;
}

/* Where it can be hit, by its picture. */
void giant_eye_box(u8 x)
{
    u8 picture = obj.picture[x];
    u8 which = picture == NOTHING ? 0 : rd(0xB292 + (u8)(picture - 1));
    if (which == 0) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    u16 box = 0xBA2E + (u8)((which - 1) << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

/* ---- it appears ---- */

void giant_eye_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(PUPIL_SLOT);
    object_make(PUPIL, x, PUPIL_SLOT);
    obj.timer[x] = 0xE0;
    obj.timer[x] = 0x80;
}

void giant_eye_waits(u8 x)
{
    if (--obj.timer[x] != 0) return;
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    play_sound(0xBF);
    eye_speed[x] = 0x80;
    eye_speed_part[x] = 0;
    obj.state[x]++;
}

/* It is above the middle in one frame and below it in the next, and so seems to be two. */
void giant_eye_appears(u8 x)
{
    animate(x, 0xB3E0);
    set_y(x, MIDDLE_Y);
    tmp[0] = eye_speed_part[x];
    tmp[1] = eye_speed[x];
    cosine_times(eye_angle[x]);
    obj.speed_y[x] = arg[5];
    obj.speed_y_part[x] = arg[4];
    object_moves_y(x);
    eye_angle[x] ^= 0x80;
    /* 0 giant_eye_images_meet, 1 giant_eye_images_part, 2 giant_eye_images_join */
    run_nth(0xB383, obj.step[x], x);
}

void giant_eye_images_meet(u8 x)
{
    if (--eye_speed[x] == 0) obj.step[x]++;
}

void giant_eye_images_part(u8 x)
{
    add_pair(&eye_speed[x], &eye_speed_part[x], 0x00C0);
    if (eye_speed[x] >= 0x10) obj.step[x]++;
}

void giant_eye_images_join(u8 x)
{
    int apart = (eye_speed[x] << 8 | eye_speed_part[x]) - 0x0080;
    set_pair(&eye_speed[x], &eye_speed_part[x], apart);
    if (apart >= 0) return;
    game.flags |= BOSS_BAR_SHOWN;
    obj.picture[x] = LOOKS;
    obj.side[x] = 2;
    obj.state[x]++;
}

/* ---- it glides about ---- */

void giant_eye_drifts(u8 x)
{
    giant_eye_glide(x);
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    random_next(NULL);
    attacks_in[x] = rd(0xB406 + (game.random & 3));
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
}

void giant_eye_glide(u8 x)
{
    /* 0 giant_eye_picks_way, 1 giant_eye_glides, 2 giant_eye_rests */
    run_nth(0xB41C, obj.step[x], x);
}

/* Every fourth time toward the hero, else anywhere. */
void giant_eye_picks_way(u8 x)
{
    eye_angle[x] = angle_to_hero(x);
    u8 turn = glides[x] & 3;
    if (turn != 0) {
        random_next(NULL);
        eye_angle[x] = game.random;
    }
    set_pair(&eye_speed[x], &eye_speed_part[x], rd16(0xB44F + (turn << 1)));
    glides[x]++;
    obj.step[x]++;
}

/* Slower and slower. At the edge of the screen it turns to the hero. */
void giant_eye_glides(u8 x)
{
    flies_at_angle(x, eye_angle[x], eye_speed[x] << 8 | eye_speed_part[x]);
    object_moves(x);
    if (giant_eye_is_at_edge(x)) {
        glides[x] = 0;
        obj.step[x] = 0;
        return;
    }
    int slower = (eye_speed[x] << 8 | eye_speed_part[x]) - rd(0xB4A0 + (glides[x] & 7));
    set_pair(&eye_speed[x], &eye_speed_part[x], slower);
    if (slower >= 0) return;
    random_next(NULL);
    obj.timer[x] = rd(0xB4A8 + (game.random & 3));
    obj.step[x]++;
}

bool giant_eye_is_at_edge(u8 x)
{
    if ((SEEN_PAGE(x) | obj.y_page[x]) != 0) return true;
    return SEEN_LOW(x) < 0x20 || SEEN_LOW(x) >= 0xE0 || obj.y[x] < 0x20 || obj.y[x] >= 0xC0;
}

void giant_eye_rests(u8 x)
{
    if (--obj.timer[x] == 0) obj.step[x] = 0;
}

/* ---- its spells ---- */

void giant_eye_attacks(u8 x)
{
    /* 0 giant_eye_chooses,
       1 giant_eye_calls_arrows, 2 giant_eye_shoots_arrows,
       3 giant_eye_vanishes, 4 giant_eye_is_elsewhere, 5 giant_eye_comes_back,
       6 giant_eye_calls_fire, 7 giant_eye_starts_fire, 8 giant_eye_spits_fire,
       9 next_step, 10 giant_eye_raises_shield, 11 giant_eye_shield_flashes,
       12 giant_eye_calls_stones, 13 giant_eye_starts_stones, 14 giant_eye_lifts_stones, 15 giant_eye_drifts_again */
    run_nth(0xB4E9, obj.step[x], x);
}

/* A list of sixteen for each quarter of its life, one after the other. */
void giant_eye_chooses(u8 x)
{
    obj.left[x] = way_to_hero(x) & HERO_IS_RIGHT;
    u8 list = (obj.life[x] >> 1) & 0xF0;
    obj.step[x] = rd(0xB52C + (u8)((attacks_done[x] & 0x0F) + list));
    attacks_done[x]++;
}

/* Its mouth is open: the rune comes, which tells of the spell. */
static void rune_comes(u8 x)
{
    object_clear(RUNE_SLOT);
    object_make(SPELL_RUNE, x, RUNE_SLOT);
}

void giant_eye_calls_arrows(u8 x)
{
    if (!animation_ended(x, OPENS_MOUTH)) return;
    rune_comes(x);
    obj.timer[RUNE_SLOT] = FOR_ARROWS;
    obj.left[RUNE_SLOT] = obj.left[x];
    obj.step[x]++;
}

void giant_eye_shoots_arrows(u8 x)
{
    if (obj.kind[RUNE_SLOT] == SPELL_RUNE) return;
    giant_eye_makes_arrows(x);
    play_sound(0x2E);
    giant_eye_drifts_again(x);
}

void giant_eye_drifts_again(u8 x)
{
    drifts_again(x);
}

void giant_eye_makes_arrows(u8 x)
{
    enum { ARROWS = 3 };
    for (u8 n = 0; n < ARROWS; n++) {
        u8 arrow = ARROW_SLOT + n;
        object_clear(arrow);
        object_make(ARROW, x, arrow);
        obj.left[arrow] = obj.left[x];
        obj.timer[arrow] = n;
    }
}

void giant_eye_vanishes(u8 x)
{
    if (!animation_ended(x, 0xB5E6)) return;
    obj.picture[x] = NOTHING;
    obj.timer[x] = 0x30;
    obj.step[x]++;
}

/* Halfway through, it goes to one of 8 by 8 places, and the sparkles are there. */
void giant_eye_is_elsewhere(u8 x)
{
    if (--obj.timer[x] == 0) {
        obj.step[x]++;
        return;
    }
    giant_eye_sparkles(x);
    if (obj.timer[x] != 0x18) return;
    random_next(NULL);
    set_x(x, rd(0xB623 + (game.random & 7)));
    random_next(NULL);
    set_y(x, rd(0xB623 + (game.random & 7)));
}

void giant_eye_sparkles(u8 x)
{
    u8 star;
    for (int n = 0; n < 2 && free_slot_from_20(&star); n++) object_make(STAR, x, star);
}

void giant_eye_comes_back(u8 x)
{
    if (animation_ended(x, 0xB65B)) drifts_again(x);
}

void giant_eye_calls_fire(u8 x)
{
    if (!animation_ended(x, OPENS_MOUTH)) return;
    rune_comes(x);                                           /* its timer is FOR_FIRE as it is */
    obj.left[RUNE_SLOT] = obj.left[x];
    obj.step[x]++;
}

void giant_eye_starts_fire(u8 x)
{
    if (obj.kind[RUNE_SLOT] == SPELL_RUNE) return;
    giant_eye_goes_up(x);
    obj.timer[x] = 0x30;
    obj.step[x]++;
}

void giant_eye_goes_up(u8 x)
{
    if (obj.y[x] >= 0x30) obj.y[x] -= 3;
}

void giant_eye_spits_fire(u8 x)
{
    giant_eye_makes_fire(x);
    giant_eye_goes_up(x);
    if (--obj.timer[x] == 0) drifts_again(x);
}

/* Every fourth frame, unless it is still too low; each flies another way. */
void giant_eye_makes_fire(u8 x)
{
    u8 fire;

    if ((clock[x] & 3) != 0 || obj.y[x] >= 0xA0 || !free_slot_from_20(&fire)) return;
    play_sound(0x26);
    object_make(FIRE, x, fire);
    obj.left[fire] = obj.left[x];
    obj.param[fire] = fires_made[x] & 7;
    fires_made[x]++;
}

void giant_eye_calls_stones(u8 x)
{
    if (!animation_ended(x, OPENS_MOUTH)) return;
    rune_comes(x);
    obj.timer[RUNE_SLOT] = FOR_STONES;
    obj.left[RUNE_SLOT] = obj.left[x];
    obj.step[x]++;
}

void giant_eye_starts_stones(u8 x)
{
    obj.timer[x] = 0x40;
    obj.step[x]++;
}

void giant_eye_lifts_stones(u8 x)
{
    giant_eye_makes_stone(x);
    if (--obj.timer[x] == 0) drifts_again(x);
}

/* Every sixteenth frame, but never more than six at a time. */
void giant_eye_makes_stone(u8 x)
{
    enum { STONES = 6 };
    if ((clock[x] & 0x0F) != 0) return;
    u8 stone = STONE_SLOT;
    while (obj.kind[stone] != 0) {
        if (++stone >= STONE_SLOT + STONES) return;
    }
    object_clear(stone);
    object_make(SPELL_STONE, x, stone);
}

/* A blue shield flashes around it. */
void giant_eye_raises_shield(u8 x)
{
    play_sound(0x11);
    starts_animation(x);
    obj.step[x]++;
}

void giant_eye_shield_flashes(u8 x)
{
    if (!animation_ended(x, nth(0xB78F, obj.left[x]))) return;
    obj.act[x] = WEAKENED;
    drifts_again(x);
}

/* ---- it has hurt, or was ---- */

void giant_eye_gloats(u8 x)
{
    if (animation_ended(x, 0xB7C4)) drifts_again(x);
}

/* Away from the hero, with a cry. It attacks sooner now. */
void giant_eye_recoils(u8 x)
{
    if (obj.step[x] == 0) {
        play_sound(0xC0);
        attacks_in[x] >>= 2;
        u8 to_hero = angle_to_hero(x);
        flies_at_angle(x, to_hero + 0x80, 0x0080);
        obj.step[x]++;
        return;
    }
    if (obj.hit_by[x] >= HIT_BY_WEAPON) {
        obj.act[x] = SHIELDED;
        obj.state[x] = ATTACKS;
        obj.step[x] = RAISES_SHIELD;
        return;
    }
    object_moves(x);
    if (animation_ended(x, 0xB829)) drifts_again(x);
}

/* ---- its end ---- */

void giant_eye_dies(u8 x)
{
    hero.cannot_die = 1;
    /* 0 giant_eye_dies_first, 1 giant_eye_goes_to_top, 2 giant_eye_draws_circle, 3 giant_eye_goes_to_middle,
       4 giant_eye_awaits_runes, 5 giant_eye_becomes_seal, 6 giant_eye_seal_rushes, 7 giant_eye_falls_burning */
    run_nth(0xB849, obj.step[x], x);
}

void giant_eye_dies_first(u8 x)
{
    if (animation_ended(x, 0xB86A)) obj.step[x]++;
}

void giant_eye_goes_to_top(u8 x)
{
    animate(x, DYING_LOOK);
    u8 there = angle_to_place(x, 0, MIDDLE_X, 0x20);
    flies_at_angle(x, there, 0x0100);
    object_moves(x);
    if (!giant_eye_is_at_top(x)) return;
    eye_angle[x] = 0xC0;                                     /* up: there its circle begins */
    obj.step[x]++;
}

bool giant_eye_is_at_top(u8 x)
{
    return obj.x[x] >= 0x7F && obj.x[x] < 0x82 && obj.y[x] >= 0x1F && obj.y[x] < 0x22;
}

void giant_eye_draws_circle(u8 x)
{
    animate(x, DYING_LOOK);
    set_x(x, MIDDLE_X);
    set_y(x, MIDDLE_Y);
    flies_at_angle(x, eye_angle[x], 0x5000);                 /* 80 pixels from the middle */
    object_moves(x);
    eye_angle[x]++;
    giant_eye_leaves_rune(x);
    if (eye_angle[x] == 0xC0) obj.step[x]++;
}

/* At eight places of the circle. */
void giant_eye_leaves_rune(u8 x)
{
    enum { RUNES = 8 };
    u8 n = 0;
    while (eye_angle[x] != rd(0xB939 + n)) {
        if (++n >= RUNES) return;
    }
    play_sound(rd(0xB941 + (n & 3)));
    game.other = n;
    u8 rune = LAST_RUNE_SLOT + n;
    object_clear(rune);
    object_make(LAST_RUNE, x, rune);
    obj.timer[rune] = game.other;
}

void giant_eye_goes_to_middle(u8 x)
{
    animate(x, DYING_LOOK);
    if (++obj.y[x] >= MIDDLE_Y) obj.step[x]++;
}

void giant_eye_awaits_runes(u8 x)
{
    animate(x, DYING_LOOK);
    if (obj.kind[LAST_RUNE_SLOT] != 0) return;
    starts_animation(x);
    obj.step[x]++;
}

void giant_eye_becomes_seal(u8 x)
{
    if (animation_ended(x, 0xB989)) obj.step[x]++;
}

/* To the top of the screen above the hero. */
void giant_eye_seal_rushes(u8 x)
{
    u8 there = angle_to_place(x, obj.x_page[HERO], obj.x[HERO], 0x20);
    flies_at_angle(x, there, 0x0300);
    object_moves(x);
    if (obj.y[x] >= 0x28) return;
    play_sound(0xBE);
    starts_animation(x);
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.step[x]++;
}

/* Far below the screen it turns into the orb. */
void giant_eye_falls_burning(u8 x)
{
    animate(x, 0xBA0D);
    giant_eye_sheds_flames(x);
    gravity_to_limit(x);
    object_moves_y(x);
    if (obj.y_page[x] < 5) return;
    object_clear(x);
    obj.kind[x] = ORB;
    obj.state[x] = 0;
    object_clear(PUPIL_SLOT);
}

void giant_eye_sheds_flames(u8 x)
{
    u8 flames;
    if (!free_slot_from_20(&flames)) return;
    play_sound(0x18);
    object_make(BURST, x, flames);
}
