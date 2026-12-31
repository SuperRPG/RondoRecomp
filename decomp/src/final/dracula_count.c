/* Dracula. He sits on his throne until the hero has come all the way, stands up, and vanishes in a pillar of light.
 * From then on he comes back in the light somewhere else, again and again, opens his cape and throws three balls of
 * fire or two dark balls. Only while the cape is open can he be hit; then he is gone again.
 *
 * Beaten, he is thrown back, his shadows come flying to him from the corners, he rises into the air and calls for
 * power: the hall goes, and he becomes the demon (dracula_demon.c). Both are the same object. */
#include "final.h"

enum { STANDS = 1, STRUCK = 0x11 };                          /* pictures */
enum { DEAD = 0x80 };                                        /* obj.traits: this form's life has run out */
enum { GIVE_ME_POWER = 0x93 };                               /* what he says */
enum { SHADOW_COUNT = 4 };

#define bobs_at obj.v3

void dracula_works(u8 x)
{
    enum { FIRST_WITH_TILES = 0x52 };                        /* the demon's pictures: each needs its own in video RAM */
    frames_seen[x]++;
    demon_beaten(x);
    dracula_does_state(x);
    if (keeps_tiles[x] != 0 || obj.picture[x] < FIRST_WITH_TILES) return;
    tiles_put(rd(0xB175 + obj.picture[x] - FIRST_WITH_TILES), 4);
}

void dracula_does_state(u8 x)
{
    /* 0 dracula_set_up, 1 dracula_receives_hero, 2 count_fights, 3 count_changes, 4 demon_arrives, 5 demon_stands,
       6 demon_leaps, 7 demon_attacks, 8 demon_dies */
    run_nth(0xB1C0, obj.state[x], x);
}

void dracula_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(BOXES);
    object_make(BOX, x, BOXES);
    colors_animate(0x82, 8);
}

/* The pillar of light around him. */
static void light_comes(u8 x)
{
    object_clear(LIGHT_SLOT);
    object_make(LIGHT_PILLAR, x, LIGHT_SLOT);
}

/* ---- on the throne ---- */

void dracula_receives_hero(u8 x)
{
    /* 0 dracula_waits_for_hero, 1 dracula_sits_on, 2 dracula_stands_up, 3 dracula_vanishes */
    run_nth(0xB1FB, obj.step[x], x);
}

/* Until the hall fills the screen; then there is no way back. */
void dracula_waits_for_hero(u8 x)
{
    if (layers.x_page[0] != 1 || layers.x[0] != 0) return;
    layers.last_page = 1;
    waits_for[x] = 0x60;
    obj.step[x]++;
}

void dracula_sits_on(u8 x)
{
    if (--waits_for[x] != 0) return;
    game.sprite_order = 4;
    obj.step[x]++;
}

void dracula_stands_up(u8 x)
{
    if (!animation_ended(x, 0xB24F)) return;
    light_comes(x);
    play_sound(0x91);
    obj.y[LIGHT_SLOT] = 0x5E;
    obj.step[x]++;
}

/* The fight begins. */
void dracula_vanishes(u8 x)
{
    u8 light = obj.anim_at[LIGHT_SLOT];
    if (light == 0) return;
    if (light != LIGHT_IS_WIDEST) {
        obj.palette[x] = EVERY_OTHER_SCREEN;
        return;
    }
    obj.picture[x] = 0;
    tiles_put(0x81, 5);
    game.flags |= MUSIC_IS_OVER;
    play_sound(CHIP_MUSIC_FADES);
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    game.flags |= BOSS_BAR_SHOWN;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* ---- the fight with the count ---- */

void count_fights(u8 x)
{
    face_hero(x);
    if (count_beaten(x)) return;
    /* 0 next_step_with_v1_40, 1 count_is_away, 2 count_appears, 3 count_picks_attack, 4 count_throws_fire,
       5 count_vanishes, 6 count_throws_dark_balls */
    run_nth(0xB2B6, obj.step[x], x);
}

bool count_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD)) return false;
    obj.state[x]++;
    obj.step[x] = 0;
    return true;
}

/* Gone for a while: then the pillar of light he comes back in, at one of eight places on the screen. */
void count_is_away(u8 x)
{
    enum { PLACES = 0xB305, STANDS_AT = 0x76 };

    if (--waits_for[x] != 0) return;
    random_next(NULL);
    obj.x[x] = rd(PLACES + (game.random & 7));
    if (view.arena) obj.x_page[x] = 0;               /* (4:3: he can't have left the screen) */
    obj.y[x] = STANDS_AT;
    object_clear_y(LIGHT_SLOT);
    object_make(LIGHT_PILLAR, x, LIGHT_SLOT);
    next_attack[x]++;
    obj.step[x]++;
}

void count_appears(u8 x)
{
    if (obj.anim_at[LIGHT_SLOT] != LIGHT_IS_WIDEST) return;
    obj.picture[x] = STANDS;
    obj.palette[x] = EVERY_OTHER_SCREEN;
    waits_for[x] = 0x10;
    obj.step[x]++;
}

void count_picks_attack(u8 x)
{
    if (--waits_for[x] != 0) return;
    play_sound(0x91);
    obj.step[x] = rd(0xB33E + (next_attack[x] & 0x0F));
}

/* The next step of an attack's animation. True when it is over, and the light comes for him. */
static bool attack_is_over(u8 x, u16 pictures, bool *changes)
{
    bool ended;

    SET16(arg[0], pictures);
    *changes = animate_step(x, NULL, &ended);
    if (!ended) return false;
    light_comes(x);
    obj.param[LIGHT_SLOT] = 1;                               /* after a moment */
    return true;
}

void count_throws_fire(u8 x)
{
    bool changes;

    if (attack_is_over(x, 0xB377, &changes)) {
        obj.step[x]++;
    } else if (changes) {
        count_sets_guard(x);
        count_makes_fire(x);
    }
}

/* With the cape open he can be hit; before and after he flickers, and nothing hurts him. */
void count_sets_guard(u8 x)
{
    enum { OPENS = 6, CLOSES = 0x0C };                       /* so far in the animation */
    bool open = obj.anim_at[x] >= OPENS && obj.anim_at[x] < CLOSES;
    obj.side[x] = open ? ENEMY : 0;
    obj.palette[x] = open ? 0 : EVERY_OTHER_SCREEN;
}

/* A glow in the cape first, then three at once. */
void count_makes_fire(u8 x)
{
    if (obj.anim_at[x] == 7) {
        dracula_makes(GLOW, GLOW_SLOT, x);
    } else if (obj.anim_at[x] == 8) {
        play_sound(0x26);
        for (int n = 0; n < 3; n++) dracula_makes(CAPE_FIRE, THROWN + n, x);
    }
}

void count_vanishes(u8 x)
{
    if (obj.anim_at[LIGHT_SLOT] != LIGHT_IS_WIDEST) return;
    obj.picture[x] = 0;
    obj.step[x] = 0;
}

void count_throws_dark_balls(u8 x)
{
    bool changes;

    if (attack_is_over(x, 0xB422, &changes)) {
        obj.step[x]--;                                       /* count_vanishes */
    } else if (changes) {
        count_sets_guard(x);
        count_makes_dark_ball(x);
    }
}

/* One after the other. */
void count_makes_dark_ball(u8 x)
{
    if (obj.anim_at[x] != 7 && obj.anim_at[x] != 8) return;
    dracula_makes(DARK_BALL, THROWN + obj.anim_at[x] - 7, x);
    play_sound(0x4D);
}

/* ---- the count is beaten ---- */

void count_changes(u8 x)
{
    /* 0 count_is_struck_back, 1 count_slides_back, 2 count_gathers_himself, 3 count_rises, 4 count_calls_power,
       5 count_floats, 6 count_turns_white */
    run_nth(0xB475, obj.step[x], x);
}

void count_is_struck_back(u8 x)
{
    obj.side[x] = 0;
    animation_restarts(x);
    obj.picture[x] = STRUCK;
    waits_for[x] = 0x20;
    set_speed_x(x, nth(0xB4AB, obj.left[x]));
    obj.step[x]++;
}

void count_slides_back(u8 x)
{
    object_moves_x(x);
    if (--waits_for[x] != 0) return;
    for (int n = 0; n < SHADOW_COUNT; n++) {
        object_clear(SHADOWS + n);
        object_make(SHADOW, x, SHADOWS + n);
    }
    obj.step[x]++;
}

void count_gathers_himself(u8 x)
{
    if (!animation_ended(x, 0xB4E0)) return;
    waits_for[x] = 0x30;
    obj.step[x]++;
}

/* Up into the air, faster and then slower; */
void count_rises(u8 x)
{
    object_moves_y(x);
    add_speed_y(x, -0x000C);
    if (obj.y[x] < 0x4C) obj.step[x]++;
}

/* and when he stands still there the hall goes. */
void count_calls_power(u8 x)
{
    object_moves_y(x);
    add_speed_y(x, 0x0018);
    if ((s8)obj.speed_y[x] < 0) return;
    play_sound(GIVE_ME_POWER);
    obj.state[THRONE_HALL] = HALL_GOES;
    waits_for[x] = 0x80;
    bobs_at[x] = 0;
    obj.step[x]++;
}

/* Up and down a little. True after waits_for frames. */
static bool has_floated(u8 x)
{
    SET16(tmp[0], 0x00E0);
    cosine_times(bobs_at[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    bobs_at[x] += 4;
    return --waits_for[x] == 0;
}

void count_floats(u8 x)
{
    if (!has_floated(x)) return;
    colors_animate(0x83, 4);
    waits_for[x] = 0x80;
    obj.step[x]++;
}

void count_turns_white(u8 x)
{
    if (!has_floated(x)) return;
    tiles_put(0x82, 5);
    obj.picture[x] = 0;
    obj.state[x]++;
    obj.step[x] = 0;
}
