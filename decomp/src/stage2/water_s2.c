/* What comes out of the water in the lower rooms of stage 2's castle: mermen and leaping fish, one after another
 * without end. The mermen swim about, leap high out of the water onto the ground and come after the hero there
 * (enemies/merman.c has what they share with those of other stages); the fish swim along from one side and leap at the
 * hero in an arc. */
#include "objects.h"

enum { MERMAN = 0x2D, LEAPING_FISH, FIREBALL };              /* kinds */
enum { DEAD_PALETTE = 0x8B };

/* ---- the water sends them: an invisible object ---- */

#define sends_every obj.param                                /* frames */
#define sent_so_far obj.v1

void water_s2_sends_enemies(u8 x)
{
    enum { AT_FIRST = 4, WATER_RASTER = 0x19, WATER_LINE = 0xC8 };       /* the screen's lines from the water on sway */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        game.raster = WATER_RASTER;
        game.raster_line = WATER_LINE;
        for (int n = 0; n < AT_FIRST; n++) water_s2_sends_swimmer(x);
        return;
    }
    if (obj.timer[x] != 0) {
        obj.timer[x]--;
    } else {
        water_s2_sends_swimmer(x);
    }
}

/* Two fish among eight. */
void water_s2_sends_swimmer(u8 x)
{
    u8 swimmer;

    sent_so_far[x]++;
    if (!free_slot_from_20_to_27(&swimmer)) return;
    object_make(rd(0xCAA9 + (sent_so_far[x] & 7)), x, swimmer);
    obj.timer[x] = sends_every[x];
}

/* ---- both kinds ---- */

void swimmer_s2_splashes(u8 x)
{
    play_sound_if_seen(0x23, x);
    hero_splash_drops(0, x);
}

/* While it comes through the surface. */
static void splashes_at_surface(u8 x)
{
    if ((obj.y[x] & 0xF0) == 0xD0) swimmer_s2_splashes(x);
}

void swimmer_s2_burns(u8 x)
{
    obj.palette[x] = DEAD_PALETTE;
    object_moves_y(x);
    if (animation_ended(x, 0xCF27)) object_clear(x);
}

/* ---- the merman ---- */

enum { MERMAN_STANDS = 4, MERMAN_SPITS = 6, MERMAN_SLIDES }; /* its states */

#define merman_waits obj.v1                                  /* frames that it stands, or walks */
#define merman_stays_high obj.v2                             /* for so many frames of walking it stays on the ground */
#define merman_stays_low obj.v3                              /* (in the water: frames; see merman_s2_swims) */
#define merman_drips obj.v4                                  /* frames for its colors to change, out of the water */
#define merman_bobs obj.v5                                   /* angles: under water it goes round in an ellipse */
#define merman_sways obj.v6
#define merman_hops obj.v7

void merman_s2_works(u8 x)
{
    merman_walks_so_long(x);
    merman_dies_when_beaten(x);
    /* 0 merman_set_up, 1 merman_swims_up, 2 merman_s2_swims, 3 merman_s2_is_in_the_air, 4 merman_s2_lands, 5
     * merman_s2_walks, 6 merman_s2_spits_fire, 7 merman_slides, 8 merman_s2_leaps_back, 9 swimmer_s2_burns */
    run_nth(0xCADC, obj.state[x], x);
}

/* It leaps out as soon as the hero is far enough away. (It was probably meant to swim until its time is over, but the
 * game only waits in the one frame in which that happens.) */
void merman_s2_swims(u8 x)
{
    enum { TIMES_ON_GROUND = 0xCC79 };
    animate(x, 0xCC89);
    SET16(tmp[0], 0x0080);
    sine_times(merman_bobs[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    SET16(tmp[0], 0x00A0);
    cosine_times(merman_sways[x]);
    set_speed_x(x, PTR(arg[4]));
    object_moves_x(x);
    merman_bobs[x]++;
    merman_sways[x]++;
    if (--merman_stays_low[x] == 0 || distance_x(x, NULL) < 0x38) return;
    set_speed_y(x, -0x0980);
    merman_drips[x] = 0x40;
    random_next(NULL);
    set_pair(&merman_stays_high[x], &merman_stays_low[x], rd16(TIMES_ON_GROUND + (game.random & 0x0E)));
    play_sound_if_seen(0x8F, x);
    obj.state[x]++;
}

void merman_s2_is_in_the_air(u8 x)
{
    if (merman_drips[x] != 0) {
        obj.palette[x] = (merman_drips[x] >> 4) + 0x8C;
        merman_drips[x]--;
    }
    splashes_at_surface(x);
    if (fall_and_probe(8, x, NULL)) {
        obj.step[x] = 0;
        obj.state[x]++;
    }
    merman_s2_picture_in_air(x);
}

void merman_s2_picture_in_air(u8 x)
{
    enum { FALLING = 0x79 };
    if ((s8)obj.speed_y[x] >= 0) {
        obj.picture[x] = FALLING;
    } else {
        animate(x, 0xCCD6);
    }
}

/* It has come down outside the picture, more than 64 pixels away. */
static bool is_far_outside(u8 x)
{
    u8 page = SEEN_PAGE(x);
    if (page == 0) return false;
    return (s8)page < 0 ? SEEN_LOW(x) < 0xC0 : SEEN_LOW(x) >= 0x40;
}

/* It stands for a moment, and turns to the hero. Far outside the picture it is gone. */
void merman_s2_lands(u8 x)
{
    if (obj.step[x] == 0) {
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        set_speed_x(x, 0);
        merman_waits[x] = 0x20;
        obj.step[x]++;
        if (is_far_outside(x)) object_clear(x);
        return;
    }
    animate(x, 0xCD4C);
    if (--merman_waits[x] == 0) {
        obj.left[x] = way_to_hero(x) & 1;
        merman_waits[x] = 0x40;
        obj.state[x]++;
        obj.step[x] = 0;
    }
    merman_leaves_floor(x);
}

/* For a while; then one of three things, by chance: nine times of sixteen it spits fire. */
void merman_s2_walks(u8 x)
{
    enum { SPITS, STANDS_AGAIN };                            /* anything else: throws itself on its belly */
    animate(x, 0xCD4C);
    if (--merman_waits[x] != 0) {
        merman_speed_by_side(x, 0xCD9B);
        object_moves_x(x);
        merman_leaves_floor(x);
        return;
    }
    obj.left[x] = way_to_hero(x) & 1;
    set_speed_x(x, 0);
    random_next(NULL);
    switch (rd(0xCE04 + (game.random >> 4))) {
    case SPITS:
        obj.state[x] = MERMAN_SPITS;
        return;
    case STANDS_AGAIN:
        obj.state[x] = MERMAN_STANDS;
        obj.step[x] = 0;
        return;
    }
    set_speed_y(x, -0x0200);
    obj.box_w[x] = 0x16;
    obj.box_h[x] = 8;
    obj.picture[x] = 0x74;
    merman_hops[x] = 0;
    obj.state[x] = MERMAN_SLIDES;
    obj.step[x] = 0;
    merman_speed_by_side(x, 0xCE14);
}

void merman_s2_spits_fire(u8 x)
{
    u8 fireball;

    if (animation_ended(x, 0xCE40)) {
        if (free_slot_from_30(&fireball, NULL)) {
            object_make(FIREBALL, x, fireball);
            obj.left[fireball] = obj.left[x];
        }
        obj.state[x] = MERMAN_STANDS;
        obj.step[x] = 0;
    }
    merman_leaves_floor(x);
}

void merman_s2_leaps_back(u8 x)
{
    if (obj.step[x] == 0) {
        set_speed_y(x, -0x0400);
        obj.step[x]++;
        return;
    }
    splashes_at_surface(x);
    gravity(x);
    object_moves(x);
    merman_s2_picture_in_air(x);
}

void merman_s2_fireball_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xCF91);
        object_moves_x(x);
        return;
    }
    play_sound_if_seen(0x25, x);
    object_set_up(x, NULL);
    obj.speed_y[x] = -11;                                    /* up to the mouth */
    object_moves_y(x);
    set_speed_x(x, nth(0xCF8D, obj.left[x]));
}

/* ---- the fish ---- */

void leaping_fish_s2_works(u8 x)
{
    leaping_fish_beaten(x);
    /* 0 leaping_fish_s2_set_up, 1 leaping_fish_s2_swims, 2 leaping_fish_s2_leaps, 3 swimmer_s2_burns */
    run_nth(0xCFAB, obj.state[x], x);
}

/* `at`: a place across the screen; the depth is one of four. */
void leaping_fish_s2_put_at(u8 at, u8 x)
{
    obj.x[x] = at;
    random_next(NULL);
    obj.y[x] = rd(0xD025 + (game.random & 3));
    obj.left[x] = way_to_hero(x) & 1;
}

/* Along under the surface, up and down a little; near the hero it leaps, sooner or later. */
void leaping_fish_s2_swims(u8 x)
{
    animate(x, 0xD08F);
    SET16(tmp[0], 0x0040);
    cosine_times(obj.timer[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    obj.timer[x]++;
    object_moves_x(x);
    if (distance_x(x, NULL) >= 0x60) return;
    random_next(NULL);
    if (game.random >= 2) return;
    random_next(NULL);
    u16 leap = 0xD098 + ((game.random & 7) << 2);
    set_speed_x(x, rd16(leap));
    set_speed_y(x, rd16(leap + 2));
    if (obj.left[x] != 0) turn_speed_x(x);
    obj.state[x]++;
}

void leaping_fish_s2_leaps(u8 x)
{
    animate(x, 0xD08F);
    splashes_at_surface(x);
    gravity(x);
    object_moves(x);
}
