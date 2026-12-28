/* The mermen in the water under the docks (stage 5'; docks.c sends them, enemies/merman.c has what the stages share).
 * One swims up from below the picture, leaps out high onto the landing stage, stands for a moment, and walks towards
 * the hero. There it spits fire or throws itself forward on its belly; after a time it leaps back into the water.
 * Wet, it is violet; in the air it turns orange.
 *
 * And what the fish and the sender of them all (docks.c) are called by. */
#include "../level/status_bar.h"

enum { MERMAN_STANDS = 4, MERMAN_SPITS = 6, MERMAN_SLIDES }; /* its states */
enum { FIREBALL = 0x27 };                                    /* a kind */
enum { NAME_PICTURE = 4 };
enum { BELOW_PICTURE = 0xE0 };

#define merman_waits obj.v1                                  /* frames that it stands, or walks */
#define merman_stays_high obj.v2                             /* for so many frames of walking it stays on the ground */
#define merman_stays_low obj.v3                              /* (in the water: frames; see merman_s5x_swims) */
#define merman_drips obj.v4                                  /* frames for its colors to change, out of the water */
#define merman_bobs obj.v5                                   /* angles: under water it goes round in an ellipse */
#define merman_sways obj.v6
#define merman_hops obj.v7

static u8 chance(void)
{
    random_next(NULL);
    return game.random;
}

void merman_s5x_works(u8 x)
{
    merman_walks_so_long(x);
    merman_dies_when_beaten(x);
    /* 0 merman_s5x_set_up, 1 merman_s5x_swims_up, 2 merman_s5x_swims, 3 merman_s5x_is_in_the_air, 4 merman_s5x_lands,
     * 5 merman_s5x_walks, 6 merman_s5x_spits_fire, 7 merman_slides, 8 merman_s5x_leaps_back, 9 swimmer_burns_up */
    run_nth(0xB9B3, obj.state[x], x);
}

/* ---- in the water ---- */

void merman_s5x_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.palette[x] = 0x8F;
    merman_s5x_put_anywhere(x);
    merman_sways[x] = chance();
    merman_stays_low[x] = rd(0xBA49 + (chance() & 3));
    obj.left[x] = way_to_hero(x) & 1;
    set_speed_y(x, -0x00C0);
}

/* One of eight places, others where the camera goes to the left, stands or goes to the right; and one of four depths.
 * */
void merman_s5x_put_anywhere(u8 x)
{
    enum { PLACES = 0xBA8A, DEPTHS = 0xBABA };
    u8 moved = layers.moved_x[0];
    u8 way = moved == 0 ? 1 : (s8)moved < 0 ? 0 : 2;

    set_x(x, rd16(PLACES + way * 0x10 + ((chance() & 7) << 1)));
    from_the_edge(x);
    obj.y_page[x] = 0;
    obj.y[x] = rd(DEPTHS + (chance() & 3));
}

static void merman_sways_along(u8 x)
{
    SET16(tmp[0], 0x00A0);
    cosine_times(merman_sways[x]);
    set_speed_x(x, PTR(arg[4]));
    object_moves_x(x);
    merman_sways[x]++;
}

/* Up until it can be seen; not while the stage's name is there. */
void merman_s5x_swims_up(u8 x)
{
    if (obj.picture[STAGE_NAME] == NAME_PICTURE) return;
    merman_sways_along(x);
    object_moves(x);
    if (obj.y_page[x] == 0 && obj.y[x] < BELOW_PICTURE) obj.state[x]++;
}

/* It leaps out as soon as the hero is far enough away. (It was probably meant to swim until its time is over, but the
 * game only waits in the one frame in which that happens.) */
void merman_s5x_swims(u8 x)
{
    enum { TIMES_ON_GROUND = 0xBB73 };

    animate(x, 0xBB83);
    SET16(tmp[0], 0x0080);
    sine_times(merman_bobs[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    merman_sways_along(x);
    merman_bobs[x]++;
    if (--merman_stays_low[x] == 0 || distance_x(x, NULL) < 0x38) return;
    set_speed_y(x, -0x0980);
    merman_drips[x] = 0x40;
    set_pair(&merman_stays_high[x], &merman_stays_low[x], rd16(TIMES_ON_GROUND + (chance() & 0x0E)));
    play_sound(0xE3);
    obj.state[x]++;
}

/* Where the water's surface is: a sound, and drops that fly up. */
void swimmer_splashes(u8 x)
{
    if ((obj.y[x] & 0xF0) != 0xD0) return;
    play_sound(0x23);
    hero_splash_drops(0, x);
}

/* ---- on the ground ---- */

void merman_s5x_is_in_the_air(u8 x)
{
    if (merman_drips[x] != 0) {
        obj.palette[x] = (merman_drips[x] >> 4) + 0x8C;
        merman_drips[x]--;
    }
    swimmer_splashes(x);
    if (fall_and_probe(8, x, NULL)) {
        obj.step[x] = 0;
        obj.state[x]++;
    }
    merman_s5x_picture_in_air(x);
}

void merman_s5x_picture_in_air(u8 x)
{
    enum { FALLING = 0x1B };

    if ((s8)obj.speed_y[x] >= 0) {
        obj.picture[x] = FALLING;
    } else {
        animate(x, 0xBBC7);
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
void merman_s5x_lands(u8 x)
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
    animate(x, 0xBC47);
    if (--merman_waits[x] == 0) {
        obj.left[x] = way_to_hero(x) & 1;
        merman_waits[x] = 0x40;
        obj.state[x]++;
        obj.step[x] = 0;
    }
    merman_leaves_floor(x);
}

/* For a while; then one of three things, by chance. */
void merman_s5x_walks(u8 x)
{
    enum { SPITS, STANDS_AGAIN };                            /* anything else: it throws itself on its belly */

    animate(x, 0xBC47);
    if (--merman_waits[x] != 0) {
        set_speed_x(x, nth(0xBC96, obj.left[x]));
        object_moves_x(x);
        merman_leaves_floor(x);
        return;
    }
    obj.left[x] = way_to_hero(x) & 1;
    set_speed_x(x, 0);
    switch (rd(0xBCFF + (chance() >> 4))) {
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
    obj.picture[x] = 0x16;
    merman_hops[x] = 0;
    obj.state[x] = MERMAN_SLIDES;
    obj.step[x] = 0;
    merman_speed_by_side(x, 0xBD0F);
}

void merman_s5x_spits_fire(u8 x)
{
    u8 fireball;

    if (animation_ended(x, 0xBD3B)) {
        if (free_slot_from_30(&fireball, NULL)) {
            object_make(FIREBALL, x, fireball);
            obj.left[fireball] = obj.left[x];
        }
        obj.state[x] = MERMAN_STANDS;
        obj.step[x] = 0;
    }
    merman_leaves_floor(x);
}

void merman_s5x_leaps_back(u8 x)
{
    if (obj.step[x] == 0) {
        set_speed_y(x, -0x0400);
        obj.step[x]++;
        return;
    }
    swimmer_splashes(x);
    gravity(x);
    object_moves(x);
    merman_s5x_picture_in_air(x);
}

/* Beaten, a merman or a fish goes up in flames. */
void swimmer_burns_up(u8 x)
{
    obj.palette[x] = 0x8B;
    object_moves_y(x);
    if (animation_ended(x, 0xBE22)) object_clear(x);
}

void merman_s5x_fireball_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xB996);
        object_moves_x(x);
        return;
    }
    play_sound(0x25);
    object_set_up(x, NULL);
    obj.speed_y[x] = -11;                                    /* up to the mouth */
    object_moves_y(x);
    set_speed_x(x, nth(0xB992, obj.left[x]));
}

/* ---- the fish, and who sends them: their code is in another bank ---- */

static void bank_in_their_code(void)
{
    set_bank(4, game.first_bank + 4);
}

void leaping_fish_s5x_works(u8 x)
{
    bank_in_their_code();
    leaping_fish_works(x);
    bank_in_tables();
}

void docks_sender_works(u8 x)
{
    bank_in_their_code();
    docks_send_enemies(x);
    bank_in_tables();
}
