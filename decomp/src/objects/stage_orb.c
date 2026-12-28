/* The orb a beaten boss leaves: it shines up near the top of the screen, sheds eight sparks, drops to the floor,
 * and the stage is over when the hero takes it: it dissolves, and the points are counted.
 *
 * Every boss has an orb of its own, its states in its stage's code; here is what they share. The two kinds of
 * place are the right of the room and its middle. */
#include "objects.h"

enum { TAKEN = 6 };                                          /* a state */
enum { SPARK = 0x22, SPARK_IN_MIDDLE, SPARK_2A = 0x2A };     /* kinds, all the same thing */
enum { SPARKS = 8, SHADES = 8 };
enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 5 };             /* obj.hit_by */
enum { STAGE_CLEAR = 0x5C };                                 /* the tune */
enum { ORB_IS_THERE = 8 };                                   /* game.flags: the tune is the sound chip's */
enum { POINTS_ARE_COUNTED = 6 };                             /* game.leaving */

#define orb_shade obj.v1
#define spark_orb obj.timer                                  /* the slot of its orb */

/* ---- the orb ---- */

static void orb_is_set_up_at(u8 x, u8 place)
{
    object_set_up(x, NULL);
    obj.timer[x] = 0xC0;
    obj.x_page[x] = 0;
    obj.y_page[x] = 0;
    obj.x[x] = place - layers.x[0];
    obj.y[x] = 0x30;
    tiles_put(0x81, 5);
    colors_animate(0x82, 5);
    card_15(0x0C);                                           /* the disc's music fades */
    game.flags |= ORB_IS_THERE;
    game.chip_tune = STAGE_CLEAR;
    if (game.slowed != 0) return;
    sounds_stop();
    play_sound(STAGE_CLEAR);
}

void orb_set_up(u8 x)
{
    orb_is_set_up_at(x, 0xC0);
}

void orb_set_up_in_middle(u8 x)
{
    orb_is_set_up_at(x, 0x80);
}

/* It gets brighter every fourth frame, in eight shades. True after the last. */
static bool orb_gets_brighter(u8 x)
{
    if ((game.frame & 3) != 0) return false;
    colors_animate(orb_shade[x] + 0x89, 5);
    return ++orb_shade[x] >= SHADES;
}

/* From then on it can be taken. */
static void orb_is_ready(u8 x)
{
    obj.side[x] = 1;
    obj.state[x]++;
}

void orb_appears(u8 x)
{
    if (!orb_gets_brighter(x)) return;
    orb_sheds_sparks(x);
    orb_is_ready(x);
}

void orb_appears_in_middle(u8 x)
{
    if (!orb_gets_brighter(x)) return;
    orb_sheds_sparks_in_middle(x);
    orb_is_ready(x);
}

void orb_may_be_taken(u8 x)
{
    if (obj.state[x] >= TAKEN || obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
    play_sound(0x0B);
    obj.timer[x] = 0x10;
    obj.state[x] = TAKEN;
}

void orb_dissolves(u8 x, u16 cells)
{
    orb_picture_dissolves(cells);
    if (--obj.timer[x] != 0) return;
    game.leaving = POINTS_ARE_COUNTED;
    object_clear(x);
}

/* ---- its sparks ---- */

/* (They are put where slots 0 to 7 are, which means nothing: spark_starts_off puts them at the orb.) */
static void sparks_come(u8 orb, u8 kind)
{
    u8 spark;
    for (u8 n = 0; n < SPARKS && free_slot_from_20(&spark); n++) {
        object_make(kind, n, spark);
        spark_orb[spark] = orb;
    }
}

void orb_sheds_sparks(u8 x)
{
    sparks_come(x, SPARK);
}

void orb_sheds_sparks_in_middle(u8 x)
{
    sparks_come(x, SPARK_IN_MIDDLE);
}

void orb_sheds_sparks_2a(u8 x)
{
    sparks_come(x, SPARK_2A);
}

static u8 chance(u8 of)
{
    random_next(NULL);
    return game.random & (of - 1);
}

/* From somewhere around the orb, at one of four speeds across and one of four up or down. */
void spark_starts_off(u8 x, u16 speeds)
{
    copy_place_from(x, spark_orb[x]);
    obj.speed_x[x] = chance(32) - 16;
    obj.speed_y[x] = chance(32) - 24;
    object_moves(x);
    obj.v1[x] = chance(4) + 1;
    set_speed_x(x, rd16(speeds + chance(4) * 2));
    set_speed_y(x, rd16(speeds + 8 + chance(4) * 2));
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x]++;
}
