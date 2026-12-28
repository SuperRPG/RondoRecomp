/* The mermen of stage 4' (enemies/merman.c has what the stages share). Along the river, under the hanging bridges, one
 * swims up from below the picture, leaps out high onto the ground, stands for a moment, and walks towards the hero.
 * There it spits fire or throws itself forward on its belly; after a time it leaps back into the water. Wet, it is
 * violet; in the air it turns orange. Others only swim along near the surface, lying flat, and leap out of the water
 * past the hero: that is what the docks (stage 5') have fish for.
 *
 * And who sends them all, as well as the skeletons that climb along the bridges (skeletons_s4x.c). */
#include "../level/status_bar.h"

enum { MERMAN_IN_THE_AIR = 3, MERMAN_STANDS, MERMAN_SPITS = 6, MERMAN_SLIDES };         /* its states */
enum { SKELETON = 0x38, FIREBALL = 0x41 };                   /* kinds */
enum { FEET = 0x0A, BELLY = 0x0C };                          /* where it feels the floor: objects/probing.c */
enum { ON_FLOOR = 1 };                                       /* probe_level, fall_to_floor */

#define merman_waits obj.v1                                  /* frames that it stands, or walks */
#define merman_stays_high obj.v2                             /* for so many frames of walking it stays on the ground */
#define merman_stays_low obj.v3                              /* (in the water: frames; see merman_s4x_swims) */
#define merman_drips obj.v4                                  /* frames for its colors to change, out of the water */
#define merman_bobs obj.v5                                   /* angles: under water it goes round in an ellipse */
#define merman_sways obj.v6
#define merman_hops obj.v7

static u8 chance(void)
{
    random_next(NULL);
    return game.random;
}

/* ---- who sends them ---- */

#define sends_skeletons obj.param
#define next_in obj.timer
#define sent_so_far obj.v1

/* Mermen: four at once as the room starts, then one every 128 frames. */
void bridge_sender_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        for (u8 n = 0; n < 4; n++) bridge_sender_sends(x);
        return;
    }
    if (next_in[x] != 0) next_in[x]--;
    else bridge_sender_sends(x);
}

/* The mermen in a fixed order: two of eight only swim along. Skeletons: up to three, and none near the room's end. */
void bridge_sender_sends(u8 x)
{
    enum { MERMEN = 0xD542 };                                /* eight kinds */
    enum { FIRST = 0x10, END = 0x13 };                       /* slots */
    u8 slot;

    if (!sends_skeletons[x]) {
        sent_so_far[x]++;
        if (!free_slot_from_20_to_27(&slot)) return;
        object_make(rd(MERMEN + (sent_so_far[x] & 7)), x, slot);
        next_in[x] = 0x80;
        return;
    }
    u8 screens_left = layers.last_page - layers.x_page[0];
    if (screens_left == 0 || (screens_left == 1 && layers.x[0] >= 0xC0)) return;
    for (slot = FIRST; obj.kind[slot] != 0;) {
        if (++slot >= END) return;
    }
    object_clear(slot);
    object_make(SKELETON, x, slot);
    next_in[x] = 0xF8;
}

/* ---- in the water ---- */

void merman_s4x_works(u8 x)
{
    merman_walks_so_long(x);
    merman_dies_when_beaten(x);
    /* 0 merman_set_up, 1 merman_swims_up, 2 merman_s4x_swims, 3 merman_s4x_is_in_the_air, 4 merman_s4x_lands,
     * 5 merman_s4x_walks, 6 merman_s4x_spits_fire, 7 merman_s4x_slides, 8 merman_s4x_leaps_back,
     * 9 swimmer_s4x_burns_up */
    run_nth(0xD5AA, obj.state[x], x);
}

/* It leaps out as soon as the hero is far enough away. (It was probably meant to swim until its time is over, but
 * the game only waits in the one frame in which that happens.) */
void merman_s4x_swims(u8 x)
{
    enum { TIMES_ON_GROUND = 0xD747 };

    animate(x, 0xD757);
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
    set_pair(&merman_stays_high[x], &merman_stays_low[x], rd16(TIMES_ON_GROUND + (chance() & 0x0E)));
    play_sound(0xCB);
    obj.state[x]++;
}

void swimmer_s4x_splashes(u8 x)
{
    play_sound(0x23);
    hero_splash_drops(0, x);
}

/* Where the water's surface is, on the way out and on the way in. */
static void splashes_at_surface(u8 x)
{
    if ((obj.y[x] & 0xF0) == 0xD0) swimmer_s4x_splashes(x);
}

/* ---- on the ground ---- */

void merman_s4x_is_in_the_air(u8 x)
{
    if (merman_drips[x] != 0) {
        obj.palette[x] = (merman_drips[x] >> 4) + 0x8C;
        merman_drips[x]--;
    }
    splashes_at_surface(x);
    if (fall_and_probe(FEET, x, NULL)) {
        obj.step[x] = 0;
        obj.state[x]++;
    }
    merman_s4x_picture_in_air(x);
}

void merman_s4x_picture_in_air(u8 x)
{
    enum { FALLING = 0x66 };
    if ((s8)obj.speed_y[x] >= 0) obj.picture[x] = FALLING;
    else animate(x, 0xD7A4);
}

/* It has come down outside the picture, more than 64 pixels away. */
static bool is_far_outside(u8 x)
{
    u8 page = SEEN_PAGE(x);
    if (page == 0) return false;
    return (s8)page < 0 ? SEEN_LOW(x) < 0xC0 : SEEN_LOW(x) >= 0x40;
}

/* It stands for a moment, and turns to the hero. Far outside the picture it is gone. */
void merman_s4x_lands(u8 x)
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
    animate(x, 0xD81A);
    if (--merman_waits[x] == 0) {
        obj.left[x] = way_to_hero(x) & 1;
        merman_waits[x] = 0x40;
        obj.state[x]++;
        obj.step[x] = 0;
    }
    merman_s4x_leaves_floor(x);
}

/* Past an edge: it falls. */
void merman_s4x_leaves_floor(u8 x)
{
    arg[4] = FEET;
    probe_level(0x2B, x);
    if (arg[3] & ON_FLOOR) return;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.state[x] = MERMAN_IN_THE_AIR;
}

/* For a while; then one of three things, by chance. */
void merman_s4x_walks(u8 x)
{
    enum { SPITS, STANDS_AGAIN };                            /* anything else: it throws itself on its belly */
    enum { SPEEDS = 0xD869, CHOICES = 0xD8D2 };

    animate(x, 0xD81A);
    if (--merman_waits[x] != 0) {
        merman_speed_by_side(x, SPEEDS);
        object_moves_x(x);
        merman_s4x_leaves_floor(x);
        return;
    }
    obj.left[x] = way_to_hero(x) & 1;
    set_speed_x(x, 0);
    switch (rd(CHOICES + (chance() >> 4))) {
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
    obj.picture[x] = 0x61;
    merman_hops[x] = 0;
    obj.state[x] = MERMAN_SLIDES;
    obj.step[x] = 0;
    merman_speed_by_side(x, 0xD8E2);
}

void merman_s4x_spits_fire(u8 x)
{
    u8 fireball;

    if (animation_ended(x, 0xD90E)) {
        if (free_slot_from_30(&fireball, NULL)) {
            object_make(FIREBALL, x, fireball);
            obj.left[fireball] = obj.left[x];
        }
        obj.state[x] = MERMAN_STANDS;
        obj.step[x] = 0;
    }
    merman_s4x_leaves_floor(x);
}

void merman_s4x_fireball_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xDA5F);
        object_moves_x(x);
        return;
    }
    play_sound(0x25);
    object_set_up(x, NULL);
    obj.speed_y[x] = -11;                                    /* up to the mouth */
    object_moves_y(x);
    merman_speed_by_side(x, 0xDA5B);
}

/* On its belly: it bounces twice, slides until it has lost its speed or is at a wall, and jumps up again. (As
 * merman_slides in enemies/merman.c.) */
void merman_s4x_slides(u8 x)
{
    enum { HOPS = 0xD94A, BRAKES = 0xD9B0 };
    u8 meets;

    if (obj.step[x] == 0) {
        if (!fall_and_probe(BELLY, x, NULL)) return;
        merman_speed_by_side(x, 0xD8E2);
        if (merman_hops[x] >= 2) {
            obj.step[x]++;
            return;
        }
        set_speed_y(x, nth(HOPS, merman_hops[x]));
        merman_hops[x]++;
        return;
    }
    add_speed_x(x, nth(BRAKES, obj.left[x]));
    if ((obj.speed_x[x] | obj.speed_x_part[x]) != 0 && !fall_to_floor(BELLY, x, &meets)) {
        if (meets & ON_FLOOR) return;
        set_speed_x(x, 0);
        set_speed_y(x, 0);
        obj.state[x] = MERMAN_IN_THE_AIR;
        obj.step[x] = 0;
        return;
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, -0x0300);
    obj.box_w[x] = 0x0C;
    obj.box_h[x] = 0x10;
    obj.state[x] = MERMAN_IN_THE_AIR;
}

void merman_s4x_leaps_back(u8 x)
{
    if (obj.step[x] == 0) {
        set_speed_y(x, -0x0400);
        obj.step[x]++;
        return;
    }
    splashes_at_surface(x);
    gravity(x);
    object_moves(x);
    merman_s4x_picture_in_air(x);
}

/* ---- those that only swim along ---- */

#define fish_angle obj.timer                                 /* it goes up and down a little */

void leaping_fish_s4x_works(u8 x)
{
    leaping_fish_beaten(x);
    /* 0 leaping_fish_s4x_set_up, 1 leaping_fish_s4x_swims, 2 leaping_fish_s4x_leaps, 3 swimmer_s4x_burns_up */
    run_nth(0xDA79, obj.state[x], x);
}

/* From one side or the other, in one of four depths. */
void leaping_fish_s4x_set_up(u8 x)
{
    enum { SIDES = 0xDAEB, DEPTHS = 0xDAF3 };                /* a speed and a place for each side */
    object_set_up(x, NULL);
    fish_angle[x] = chance();
    u8 side = (fish_angle[x] & 1) << 1;
    set_speed_x(x, nth(SIDES, side));
    set_x(x, nth(SIDES, side + 1));
    from_the_edge(x);
    obj.y[x] = rd(DEPTHS + (chance() & 3));
    obj.left[x] = way_to_hero(x) & 1;
}

/* When the hero is near it leaps, sooner or later, one of eight ways. */
void leaping_fish_s4x_swims(u8 x)
{
    enum { LEAPS = 0xDB66 };                                 /* two speeds for each */

    animate(x, 0xDB5D);
    SET16(tmp[0], 0x0040);
    cosine_times(fish_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    fish_angle[x]++;
    object_moves_x(x);
    if (distance_x(x, NULL) >= 0x60 || chance() >= 2) return;
    u8 leap = (chance() & 7) << 1;
    set_speed_x(x, nth(LEAPS, leap));
    set_speed_y(x, nth(LEAPS, leap + 1));
    if (obj.left[x]) turn_speed_x(x);
    obj.state[x]++;
}

void leaping_fish_s4x_leaps(u8 x)
{
    animate(x, 0xDB5D);
    splashes_at_surface(x);
    gravity(x);
    object_moves(x);
}

/* Beaten, all of them go up in flames. */
void swimmer_s4x_burns_up(u8 x)
{
    obj.palette[x] = 0x8B;
    object_moves_y(x);
    if (animation_ended(x, 0xD9F5)) object_clear(x);
}
