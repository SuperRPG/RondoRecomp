/* The bone pillar: dragon skulls stacked on each other, two to a side or more, each an object of its own. A skull
 * looks to one side, turns around from time to time, and spits at the hero when they are in front of it. The hero
 * can't walk through it. Four stages have it (2', 3, 3', 4); each sets it up and makes its shots with its own tables,
 * and what they share is here.
 *
 * Its shots: fireballs, a row of flames, and fireballs that fall. Each glows at the mouth first. */
#include "objects.h"

/* a skull */
#define pillar_turns_low obj.v1                              /* frames until it turns; high byte: obj.timer */
#define pillar_shoots_high obj.v2                            /* frames until it shoots */
#define pillar_shoots_low obj.v3
#define pillar_turned obj.v4                                 /* how often: when odd it looks the other way */
#define pillar_shot obj.v5                                   /* which of the three */
#define pillar_animation obj.v6                              /* 0 or 2: the animations for the side it looks to */
#define pillar_shots_left obj.v7
enum { PILLAR_WAITS = 1, PILLAR_TURNS, PILLAR_SHOOTS, PILLAR_DIES };         /* its states */
/* a shot */
#define shot_pillar obj.v2                                   /* the slot of the skull it comes from */
enum { DEAD = 0x80 };                                        /* obj.traits */

/* ---- the skull ---- */

void bone_pillar_stops_hero(u8 x)
{
    SET16(tmp[8], 0x2014);
    hero_lands_on(x);
}

void bone_pillar_dies_when_beaten(u8 x)
{
    if (obj.state[x] == PILLAR_DIES || !(obj.traits[x] & DEAD)) return;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = PILLAR_DIES;
}

/* The slowed game (game.slowed), which it sees to itself: the hero has to be stopped in every frame. True: not this
 * frame. */
bool bone_pillar_skips_frame(u8 x)
{
    if (obj.state[x] == 0 || obj.state[x] == PILLAR_DIES) return false;
    switch (game.slowed) {
    case 0: return false;
    case 2: return rd(0xA17E + (game.frame & 7)) != 0;
    default: return rd(0xA15E + (game.frame & 7)) != 0;
    }
}

/* From where the room's list puts the pillar: up by 16 for each skull under it, and to the left or right. */
void bone_pillar_takes_place(u8 x, u16 sides)
{
    obj.speed_x[x] = rd(sides + (obj.param[x] & 1));
    obj.speed_y[x] = -(obj.param[x] << 4);
    object_moves(x);
    obj.speed_x[x] = 0;
    obj.speed_y[x] = 0;
}

void bone_pillar_waits_to_turn(u8 x, u16 times)
{
    random_next(NULL);
    u8 which = (game.random & 3) << 1;
    pillar_turns_low[x] = rd(times + which);
    obj.timer[x] = rd(times + 1 + which);
}

void bone_pillar_waits_to_shoot(u8 x, u16 times)
{
    random_next(NULL);
    u8 which = (game.random & 3) << 1;
    pillar_shoots_low[x] = rd(times + which);
    pillar_shoots_high[x] = rd(times + 1 + which);
}

void bone_pillar_waits(u8 x, u16 times)
{
    enum { TIMES_TO_SHOOT = 0x1C };                          /* in the same table */
    bone_pillar_turns_in_time(x, times);
    bone_pillar_shoots_in_time(x, times + TIMES_TO_SHOOT);
}

/* Counts one frame less; false when there was none left. */
static bool counts_down(u8 *high, u8 *low)
{
    if ((*high | *low) == 0) return false;
    add_pair(high, low, -1);
    return true;
}

void bone_pillar_turns_in_time(u8 x, u16 times)
{
    if (counts_down(&obj.timer[x], &pillar_turns_low[x])) return;
    bone_pillar_waits_to_turn(x, times);
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = PILLAR_TURNS;
}

void bone_pillar_shoots_in_time(u8 x, u16 times)
{
    if (SEEN_PAGE(x) != 0) return;
    if (counts_down(&pillar_shoots_high[x], &pillar_shoots_low[x])) return;
    bone_pillar_waits_to_shoot(x, times);
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = 0;
    obj.state[x] = PILLAR_SHOOTS;
}

void bone_pillar_turns(u8 x, u16 animations)
{
    if (!animation_ended(x, nth(animations, pillar_turned[x] & 1))) return;
    pillar_turned[x]++;
    obj.state[x] = PILLAR_WAITS;
}

/* Only when the hero is on the side it looks to. `chances`: 16 shots to choose from, then for each of the three how
 * many of them (four to choose from), then the animations of the two sides. */
void bone_pillar_chooses_shot(u8 x, u16 chances)
{
    u8 looks_right = (obj.left[x] ^ pillar_turned[x]) & 1;
    if ((way_to_hero(x) & 1) != looks_right) {
        obj.state[x] = PILLAR_WAITS;
        return;
    }
    random_next(NULL);
    pillar_shot[x] = rd(chances + (game.random & 0x0F));
    random_next(NULL);
    pillar_shots_left[x] = rd(chances + 0x10 + (u8)((pillar_shot[x] << 2) + (game.random & 3)));
    pillar_animation[x] = rd(chances + 0x1C + (pillar_turned[x] & 1));
    obj.step[x]++;
}

/* The mouth opens, or closes again. */
void bone_pillar_spits(u8 x, u16 animations)
{
    u8 which = pillar_shot[x] * 2 + pillar_animation[x];
    if (animation_ended(x, rd16(animations + which))) obj.step[x]++;
}

/* ---- the shots ---- */

/* It goes with the skull as that falls with the pillar, and is gone when it dies. */
void bone_pillar_shot_follows(u8 x)
{
    u8 pillar = shot_pillar[x];
    obj.y[x] = obj.y[pillar];
    if (obj.state[pillar] == PILLAR_DIES) object_clear(x);
}

/* The light at the mouth before the shot comes out. */
void bone_pillar_glow_works(u8 x, u16 animations)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = obj.timer[x] + 3;
        obj.v1[x] = 0x28;
        return;
    }
    animate(x, nth(animations, obj.timer[x]));
    if (--obj.v1[x] == 0) {
        object_clear(x);
    } else {
        bone_pillar_shot_follows(x);
    }
}

void bone_pillar_fireball_waits(u8 x)
{
    if (--obj.v1[x] == 0) {
        play_sound(0x25);
        obj.side[x] = 2;
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.state[x]++;
    }
    bone_pillar_shot_follows(x);
}

void bone_pillar_fireball_flies(u8 x, u16 animations)
{
    enum { FALLS = 1 };
    animate(x, nth(animations, obj.timer[x]));
    object_moves(x);
    if (obj.timer[x] == FALLS) add_speed_y(x, 0x0018);
}

void bone_pillar_flame_waits(u8 x)
{
    if (--obj.v1[x] != 0) return;
    play_sound(0x26);
    obj.v1[x] = 0x40;
    obj.side[x] = 2;
    obj.state[x]++;
}
