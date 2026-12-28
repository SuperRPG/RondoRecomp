/* What floats and glides in stage 4': the log rafts that drift along the pool in the cave to the waterfall and go over
 * it, the spray at its foot, small plates in the water that sink a little under the hero, and stone platforms that
 * glide to and fro. Who goes over the falls on a raft lands with it in the river (river_ride.c); without one the river
 * is the end.
 *
 * And what all rafts have in common, those in the river too: they bob, hop, splash and carry the hero. */
#include "../hero/hero.h"

enum { RAFT = 0xA3, DROP = 0x9A, SPRAY = 0xA9 };             /* kinds, made by hand */
enum { TO_ANOTHER_ROOM = 2 };                                /* game.leaving */
enum { STAYS_IN_PICTURE = 1, KEPT_OUTSIDE = 2 };             /* obj.flags */
enum { EVERY_OTHER_FRAME = 0x10 };                           /* obj.palette: it is only drawn then */
enum { DECK = 0x1620 };                                      /* for hero_lands_on: 0x20 to each side, 0x16 up */

/* a raft, or a gliding platform */
#define hero_aboard obj.timer                                /* a bit for each frame, the last one in bit 0 */
#define frames_low obj.v2                                    /* how long it has been there */
#define frames_high obj.v3
/* a raft */
#define raft_bob obj.v4                                      /* its place in the table */
#define raft_meets_rock obj.v7

/* ---- what they have in common ---- */

void raft_counts_frames(u8 x)
{
    if (++frames_low[x] == 0) frames_high[x]++;
}

/* Every eight frames a pixel up or down, or none. */
void raft_bobs(u8 x)
{
    enum { BOBS = 0xB94F };
    if ((game.frame & 7) != 0) return;
    add_y(x, nth(BOBS, raft_bob[x] & 0x0F));
    raft_bob[x]++;
}

/* Over a rock. */
void raft_hops(u8 x)
{
    obj.step[x] = 1;
    set_speed_y(x, -0x0300);
}

void raft_falls_faster(u8 x)
{
    enum { FASTEST = 7 };
    if ((s8)obj.speed_y[x] < FASTEST) add_speed_y(x, 0x0048);
}

/* It is on the water again. The drops come up from a little below. */
void raft_splashes_down(u8 x)
{
    u8 y = obj.y[x];
    obj.y[x] = y + 8;
    play_sound(0x23);
    hero_splash_drops(0, x);
    obj.y[x] = y;
    set_speed_y(x, 0);
    obj.step[x] = 0;
    raft_meets_rock[x] = 0;
}

/* The spray behind it. */
void raft_sprays(u8 x)
{
    u8 spray;

    if (!free_slot_from_20(&spray)) return;
    object_make(SPRAY, x, spray);
    random_next(NULL);
    obj.v1[spray] = game.random & 7;
    obj.palette[spray] = EVERY_OTHER_FRAME;
    random_next(NULL);
    obj.x[spray] += game.random & 0x0F;
}

/* Is the hero standing on it? It carries them along then. */
bool raft_has_hero(u8 x)
{
    if (game.hero_flags & ON_OBJECT) return false;           /* on another one already */
    SET16(tmp[8], DECK);
    if (!hero_lands_on(x)) {
        game.hero_flags = 0;
        return false;
    }
    game.hero_flags = (game.hero_flags | CARRIED_ACROSS) & ~(OBJECT_LEFT | OBJECT_RIGHT);
    return true;
}

/* Up and down the hero goes with it as well. */
void raft_lifts_hero(u8 x)
{
    if (hero_aboard[x] & 1) add_pair(&obj.y[HERO], &obj.y_part[HERO], obj.speed_y[x] << 8 | obj.speed_y_part[x]);
}

/* While the hero stands still the camera is what moves, and the raft stays where it is in the picture. */
void raft_takes_hero_along(u8 x)
{
    if ((obj.speed_x_part[HERO] | obj.speed_x[HERO]) != 0) {
        raft_moves_in_room(x);
        return;
    }
    game.hero_flags |= CARRIED_ACROSS;
    game.carried_x_part = obj.speed_x_part[x];
    game.carried_x = obj.speed_x[x];
    object_stays_in_picture(x);
}

void raft_moves_in_room(u8 x)
{
    object_scrolls_with_room(x);
    object_moves_x(x);
}

void object_stays_in_picture(u8 x)
{
    obj.flags[x] |= STAYS_IN_PICTURE;
}

void object_scrolls_with_room(u8 x)
{
    obj.flags[x] &= ~STAYS_IN_PICTURE;
}

/* ---- the pool above the waterfall ---- */

/* Sends a raft every 128 frames. */
#define next_raft_in obj.timer
void raft_sender_works(u8 x)
{
    enum { SURFACE = 0xB8 };
    u8 raft;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    raft_sender_ripples_pool(x);
    if (next_raft_in[x] != 0) {
        next_raft_in[x]--;
        return;
    }
    if (!free_slot_from_30(&raft, NULL)) return;
    object_clear(raft);
    object_make(RAFT, x, raft);
    obj.y[raft] = SURFACE;
    add_x(raft, -0x40);
    next_raft_in[x] = 0x80;
}

/* The water of the pool is drawn line by line, until the camera has gone past where the rafts come from. */
void raft_sender_ripples_pool(u8 x)
{
    enum { POOL = 0x17 };                                    /* game.raster */
    game.raster = (s8)SEEN_PAGE(x) >= 0 ? POOL : 0;
}

/* It drifts to the right, and the hero may stand on it. When they leave the room over the falls it is kept whether
 * they were on a raft and where they looked. */
void pool_raft_works(u8 x)
{
    enum { FACES_LEFT = 1, ON_RAFT = 2 };                    /* hero.over_falls */

    raft_counts_frames(x);
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        set_speed_x(x, 0x0100);
        return;
    }
    bool aboard = raft_has_hero(x);
    hero_aboard[x] = hero_aboard[x] << 1 | aboard;
    if (game.leaving == TO_ANOTHER_ROOM) {
        hero.over_falls |= obj.left[HERO] & FACES_LEFT;
        if (aboard) hero.over_falls |= ON_RAFT;
    }
    raft_bobs(x);
    object_scrolls_with_room(x);
    pool_raft_goes_over(x);
    object_moves_y(x);
    raft_lifts_hero(x);
    if (aboard) raft_takes_hero_along(x);
    else object_moves_x(x);
}

/* The falls are so many frames away from where the rafts come from. */
void pool_raft_goes_over(u8 x)
{
    if (frames_high[x] == 0 && frames_low[x] >= 0xB8) raft_falls_faster(x);
}

/* At the foot of the waterfall: it roars, and drops fly up in every frame. */
void waterfall_spray_works(u8 x)
{
    u8 drop;

    if (obj.state[x] == 0) {
        play_sound(0x59);
        object_set_up(x, NULL);
        return;
    }
    if (!free_slot_from_20(&drop)) return;
    object_make(DROP, x, drop);
    obj.v1[drop] = obj.timer[x] & 7;
    obj.palette[drop] = EVERY_OTHER_FRAME;
    obj.timer[x]++;
    random_next(NULL);
    add_x(drop, game.random & 0x0F);
}

/* ---- plates and platforms ---- */

/* A small blue plate on the water. As the hero lands on it it dips, and comes up again. */
#define floats_at obj.param
#define plate_has_hero obj.timer
void floating_plate_works(u8 x)
{
    enum { TOP = 0x1D18 };                                   /* for hero_lands_on */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.picture[x] = 6;
        obj.v1[x] = obj.y[x];                                /* (nobody asks for it) */
        return;
    }
    floats_up_to(floats_at[x], x);
    SET16(tmp[8], TOP);
    if (!hero_lands_on(x)) {
        plate_has_hero[x] = 0;
        return;
    }
    if (!plate_has_hero[x] && obj.y[x] == floats_at[x]) set_speed_y(x, 0x01C0);
    plate_has_hero[x] = 1;
}

/* A platform of stone in the air that glides to and fro, slowly at the ends of its way, and dips when the hero
 * lands on it. There are two: one goes to the right first, the other to the left, more slowly. */
#define goes_left_first obj.param
#define platform_dip obj.v1                                  /* bit 7: it dips; and how far that has come */
#define angle_high obj.v7
#define angle_low obj.v8
#define home_page obj.v9                                     /* where in the level it began */
#define home_x obj.weapon

void gliding_platform_works(u8 x)
{
    raft_counts_frames(x);
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = 0x18;
        obj.flags[x] |= KEPT_OUTSIDE;
        set_pair(&home_page[x], &home_x[x], (layers.x_page[0] << 8 | layers.x[0]) + AT_X(x));
        if (goes_left_first[x]) set_pair(&angle_high[x], &angle_low[x], 0x8000);
        return;
    }
    bool aboard = raft_has_hero(x);
    hero_aboard[x] = hero_aboard[x] << 1 | aboard;
    gliding_platform_glides(x);
    if ((hero_aboard[x] & 3) == 1 && !(platform_dip[x] & 0x80)) platform_dip[x] = 0x80;
    gliding_platform_dips(x);
    object_scrolls_with_room(x);
    if (aboard) raft_takes_hero_along(x);
    else object_moves_x(x);
}

void gliding_platform_dips(u8 x)
{
    enum { MOVES = 0xB91C, MOVES_END = 0x10 };               /* pixels, a frame each */
    if (!(platform_dip[x] & 0x80)) return;
    u8 n = platform_dip[x] & 0x7F;
    if (n == MOVES_END) {
        platform_dip[x] = 0;
        return;
    }
    obj.y[x] += rd(MOVES + n);
    platform_dip[x]++;
}

/* Each time round it is put back to exactly where it began: what the fractions have added up to is gone then. */
void gliding_platform_glides(u8 x)
{
    enum { FASTEST = 0xBAB6, TURNS = 0xBABA };               /* tables: its speed, and 256ths of an angle a frame */
    enum { HALF_ROUND = 0x8000 };                            /* where the one that goes to the left first starts */

    SET16(tmp[0], nth(FASTEST, goes_left_first[x]));
    cosine_times(angle_high[x]);
    set_speed_x(x, PTR(arg[4]));
    u16 before = angle_high[x] << 8 | angle_low[x];
    u16 now = before + nth(TURNS, goes_left_first[x]);
    bool is_round = goes_left_first[x] ? before < HALF_ROUND && now >= HALF_ROUND : now < before;
    if (is_round) now = goes_left_first[x] ? HALF_ROUND : 0;
    set_pair(&angle_high[x], &angle_low[x], now);
    if (!is_round) return;
    obj.x_part[x] = 0;
    obj.speed_x[x] = home_x[x] - (u8)(layers.x[0] + obj.x[x]);
    obj.speed_x_part[x] = 0;
}
