/* The second raft on the river (stage 4'; river_ride.c sends it whenever there is none), with a skeleton that holds
 * a long blade. It comes down behind the hero's raft, closer and closer, until it is right beside it; there it
 * sways to and fro, and the hero may step over to it. The skeleton stands at the back, comes forward, swings the
 * blade twice and strikes, and jumps back again. When it is beaten it falls to pieces and its raft is gone too. */
#include "../hero/hero.h"

enum { SKELETON = 0x35, BLADE = 0x36, BONE = 0x37 };         /* kinds */
enum { HEROS_RAFT = 0x11, SKELETON_SLOT = 0x14 };            /* slots; the raft's is 0x13, the blade's 0x15 */
enum { RIDES_X = 0x70, RIDES_Y = 0x9A };                     /* where in the picture the hero's raft is */

/* the hero's raft (river_ride.c) */
#define river_section obj.v5
#define skeleton_gone_for obj.v8

/* ---- the raft ---- */

enum { BESIDE = 0xC0 };                                      /* as near as it comes: -64 pixels */
enum { LAST_SECTION = 0x13 };                                /* of the river */
enum { DECK = 0x1620 };                                      /* for hero_lands_on */
enum { TIED_UP = 0xB42C };                                   /* the animation of a raft */

#define raft_behind obj.timer                                /* how far, signed: always to the left of the hero's */
#define raft_hopping obj.step
#define raft_sway obj.v1                                     /* an angle */
#define raft_meets_rock obj.v7
#define hop_height_part obj.v8                               /* how high it is over the water, in 256ths too */
#define hop_height obj.v9
#define hop_height_page obj.weapon
#define hero_aboard obj.hit                                  /* a bit for each frame, the last one in bit 0 */

void second_raft_works(u8 x)
{
    u8 page = SEEN_PAGE(x);
    bool below = obj.y_page[x] == 1 || obj.y[x] >= 0xE0;
    if (below || (page != 0 && !(page & 0x80) && SEEN_LOW(x) >= 0x18)) {
        object_clear(x);
        return;
    }
    /* 0 second_raft_set_up, 1 second_raft_comes_closer, 2 second_raft_sways, 3 second_raft_catches_up */
    run_nth(0xBBB3, obj.state[x], x);
}

void second_raft_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.sheet[x] = 6;
    animate(x, TIED_UP);
    set_x(x, -0x0010);
    from_the_edge(x);
    object_clear(SKELETON_SLOT);
    object_make(SKELETON, x, SKELETON_SLOT);
    second_raft_is_placed(x);
}

void second_raft_comes_closer(u8 x)
{
    animate(x, TIED_UP);
    second_raft_is_placed(x);
    second_raft_bobs_or_hops(x);
    if (!raft_hopping[x]) raft_sprays(x);
    if (raft_behind[x] == BESIDE) {
        obj.state[x]++;
        return;
    }
    if (game.frame & 1) return;
    raft_behind[x]++;
}

/* Twelve pixels to each side. */
void second_raft_sways(u8 x)
{
    animate(x, TIED_UP);
    second_raft_is_placed(x);
    second_raft_bobs_or_hops(x);
    if (!raft_hopping[x]) raft_sprays(x);
    hero_aboard[x] = hero_aboard[x] << 1 | second_raft_has_hero(x);
    if (river_section[HEROS_RAFT] == LAST_SECTION) {
        obj.state[x]++;
        return;
    }
    SET16(tmp[0], 0x0C00);
    sine_times(raft_sway[x]);
    u8 before = raft_behind[x];
    raft_behind[x] = arg[5] + BESIDE;
    if (hero_aboard[x] & 1) obj.x[HERO] += raft_behind[x] - before;
    raft_sway[x] += 2;
}

/* The hero's raft falls down the last waterfall now, and this one comes after it. */
void second_raft_catches_up(u8 x)
{
    animate(x, TIED_UP);
    second_raft_is_placed(x);
    raft_bobs(x);
    raft_sprays(x);
    hero_aboard[x] = hero_aboard[x] << 1 | second_raft_has_hero(x);
    if (raft_behind[x] >= 0xFC) return;
    raft_behind[x] += 4;
    if (hero_aboard[x] & 1) {
        obj.x[HERO] += 4;
        obj.y[HERO] += 2;
    }
}

/* As raft_has_hero (rafts.c), but the hero's raft is what the camera goes by. */
bool second_raft_has_hero(u8 x)
{
    if (game.hero_flags & ON_OBJECT) return false;
    SET16(tmp[8], DECK);
    if (!hero_lands_on(x)) {
        game.hero_flags = 0;
        return false;
    }
    game.hero_flags &= ~(OBJECT_LEFT | OBJECT_RIGHT);
    return true;
}

/* ---- where the raft is: on the river, so far behind the hero's ---- */

/* As river_raft_goes_alone, from this one. */
bool second_raft_goes_alone(u8 x)
{
    return !raft_hopping[x] && !raft_hopping[x - 2] && river_hero_is_lost();
}

void second_raft_is_placed(u8 x)
{
    enum { HEROS_RAFT_FALLS = 0x68 };                        /* so far to the right it only is at the river's end */
    river_height_from_raft(raft_behind[x]);
    u8 water = obj.y[HEROS_RAFT];
    if (!second_raft_goes_alone(x)) {
        if (obj.x_page[x] == 0 && obj.x[x] >= HEROS_RAFT_FALLS) {
            obj.speed_y[x] = 4;
            object_moves_y(x);
            return;
        }
        water = RIDES_Y;                                     /* the hero's may be hopping just now */
    }
    set_y(x, (obj.y_page[HEROS_RAFT] << 8 | water) + PTR(arg[0]));
    set_x(x, AT_X(HEROS_RAFT) + (s8)raft_behind[x]);
}

enum { SPEEDS_DOWN = 0xB61B, SECTION_ENDS = 0xB6CF };        /* for each section of the river (river_ride.c) */
enum { STEEP = 4 };                                          /* as many pixels down as across; else it is half of it */

/* How much higher the river is there than at the hero's raft, in arg[0] and arg[1]: `behind` is how far back,
 * signed. By the slope the hero's raft is on, and where that one has only just begun, by the one before for the
 * rest of the way. */
void river_height_from_raft(u8 behind)
{
    arg[0] = behind;
    u16 camera = layers.x_page[0] << 8 | layers.x[0];
    u16 at = camera + (behind - 0x100) + (AT_X(HEROS_RAFT) - RIDES_X);
    if (layers.x_page[0] == 3 && layers.x[0] < 0x80) {       /* the river has just jumped back to here */
        arg[1] = 0xFF;
        return;
    }
    u8 before = (river_section[HEROS_RAFT] - 1) << 1;
    u16 begins = rd16(SECTION_ENDS + before);
    if (at >= begins) {
        river_height_by_slope(before);
        return;
    }
    u16 rest = (u16)(begins - at) >> 1;
    u8 now = river_height_by_slope(before);
    bool steep = rd(SPEEDS_DOWN + 1 + now) == STEEP;
    SET16(arg[0], PTR(arg[0]) + (steep ? rest : -rest));
}

/* The first part of it: arg[0] as it is, or half of it. `before` is the place of the section before in the tables;
 * gives back that of the section itself. */
u8 river_height_by_slope(u8 before)
{
    u8 now = before + 2;
    s16 height = arg[0] - 0x100;
    if (rd(SPEEDS_DOWN + 1 + now) != STEEP) height >>= 1;
    SET16(arg[0], height);
    return now;
}

/* In a hop its height over the water is worked out by itself, as the river goes on under it. */
void second_raft_bobs_or_hops(u8 x)
{
    if (!raft_hopping[x]) {
        if (!raft_meets_rock[x]) {
            raft_bobs(x);
            return;
        }
        hop_height_part[x] = 0;
        hop_height[x] = 0;
        hop_height_page[x] = 0;
        raft_hops(x);
        return;
    }
    obj.picture[x] = 4;
    int part = hop_height_part[x] + obj.speed_y_part[x];
    hop_height_part[x] = part;
    add_pair(&hop_height_page[x], &hop_height[x], (s8)obj.speed_y[x] + (part >> 8));
    u8 y_part = hop_height_part[x] + obj.y_part[x];
    bool one_more = y_part + obj.y_part[x] > 0xFF;           /* (added a second time: a mistake of the game's) */
    add_y(x, (hop_height_page[x] << 8 | hop_height[x]) + one_more);
    gravity_to_limit(x);
    if (!(obj.speed_y[x] & 0x80) && !(hop_height[x] & 0x80)) raft_splashes_down(x);
}

/* ---- the skeleton ---- */

enum { WAITS = 1, JUMPS_BACK, GOES_FORWARD, STRIKES, FALLS_APART = 6 };                 /* its states */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { JUMP = 2 };                                           /* game.pressed */
enum { FEET = 0x12 };                                        /* above the raft's place */
enum { LEFT_END = 0xEE, RIGHT_END = 0x18 };                  /* of the raft: -18 and 24 pixels from its middle */

/* where the raft is, worked out every frame */
#define deck_y obj.timer
#define deck_y_page obj.v1
#define deck_x obj.v2
#define deck_x_page obj.v3
/* and where on it the skeleton is */
#define own_y_part obj.v4
#define own_y obj.v5
#define own_y_page obj.v6
#define own_x_part obj.v7
#define own_x obj.v8
#define own_x_page obj.v9
#define waits_for obj.weapon

void raft_skeleton_works(u8 x)
{
    if (obj.kind[x - 1] == 0) {                              /* its raft is gone */
        obj.speed_y[x] = 4;
        object_moves_y(x);
        return;
    }
    raft_skeleton_dies(x);
    /* 0 raft_skeleton_set_up, 1 raft_skeleton_waits, 2 raft_skeleton_jumps_back,
     * 3 raft_skeleton_comes_forward, 4 raft_skeleton_strikes, 5 does_nothing, 6 raft_skeleton_falls_apart */
    run_nth(0xBE41, obj.state[x], x);
}

/* Beaten, or more than half a screen above or below the picture. */
void raft_skeleton_dies(u8 x)
{
    if (!(obj.traits[x] & DEAD)) {
        u8 page = obj.y_page[x];
        if (page == 0) return;
        bool lower_half = obj.y[x] & 0x80;
        if (page & 0x80 ? lower_half : !lower_half) return;
    }
    obj.state[x] = FALLS_APART;
}

void raft_skeleton_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(x + 1);
    obj.kind[x + 1] = BLADE;
    raft_skeleton_is_placed(x, raft_skeleton_finds_raft(x));
    raft_skeleton_gets_ready(x);
}

void raft_skeleton_gets_ready(u8 x)
{
    animate(x, 0xC14B);
    waits_for[x] = 0x10;
}

/* (What it gives back goes into raft_skeleton_is_placed, where it only makes a difference of one pixel: a carry of
 * the processor's that nobody has cleared. The other `lower` below are the same.) */
bool raft_skeleton_finds_raft(u8 x)
{
    u8 raft = x - 1;
    int y = (obj.y_page[raft] << 8 | obj.y[raft]) + (0x10000 - FEET);
    set_pair(&deck_y_page[x], &deck_y[x], y);
    deck_x[x] = obj.x[raft];
    deck_x_page[x] = obj.x_page[raft];
    return y > 0xFFFF;
}

void raft_skeleton_is_placed(u8 x, bool lower)
{
    set_y(x, (deck_y_page[x] << 8 | deck_y[x]) + (own_y_page[x] << 8 | own_y[x]) + lower);
    set_x(x, (deck_x_page[x] << 8 | deck_x[x]) + (own_x_page[x] << 8 | own_x[x]));
}

/* No further than to the raft's ends. */
bool raft_skeleton_moves_across(u8 x)
{
    int part = own_x_part[x] + obj.speed_x_part[x];
    own_x_part[x] = part;
    add_pair(&own_x_page[x], &own_x[x], (s8)obj.speed_x[x] + (part >> 8));
    if (own_x[x] & 0x80) {
        if (own_x[x] >= LEFT_END) return true;
        own_x[x] = LEFT_END;
        return false;
    }
    if (own_x[x] < RIGHT_END) return false;
    own_x[x] = RIGHT_END;
    return true;
}

/* At the back, until it is well in the picture and its time has come. */
void raft_skeleton_waits(u8 x)
{
    raft_skeleton_is_placed(x, raft_skeleton_finds_raft(x));
    animate(x, 0xC14B);
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) < 0x20) return;
    if (--waits_for[x] == 0) raft_skeleton_goes_forward(x);
}

static void raft_skeleton_starts_back(u8 x)
{
    obj.state[x] = JUMPS_BACK;
    set_speed_y(x, -0x0480);
    set_speed_x(x, -0x0080);
}

void raft_skeleton_goes_forward(u8 x)
{
    obj.state[x] = GOES_FORWARD;
    set_speed_x(x, 0x0080);
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* It strikes when it has come to the raft's front end, or already a bit before the middle, by chance. When the hero
 * jumps it jumps back. */
void raft_skeleton_comes_forward(u8 x)
{
    enum { BEFORE_MIDDLE = 0xFE };

    if (game.pressed & JUMP) {
        raft_skeleton_starts_back(x);
        return;
    }
    if (own_x[x] != RIGHT_END) {
        random_next(NULL);
        if ((game.random & 1) || own_x[x] != BEFORE_MIDDLE) {
            raft_skeleton_moves_across(x);
            raft_skeleton_is_placed(x, raft_skeleton_finds_raft(x));
            animate(x, 0xC16A);
            return;
        }
    }
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = STRIKES;
}

/* Then it jumps back, or if it still was in the raft's left half, goes on forward. */
void raft_skeleton_strikes(u8 x)
{
    raft_skeleton_is_placed(x, raft_skeleton_finds_raft(x));
    if (!animation_ended(x, 0xC150)) return;
    if (own_x[x] & 0x80) {
        raft_skeleton_goes_forward(x);
        return;
    }
    raft_skeleton_starts_back(x);
}

void raft_skeleton_jumps_back(u8 x)
{
    raft_skeleton_finds_raft(x);
    obj.picture[x] = 0x0F;
    int part = own_y_part[x] + obj.speed_y_part[x];
    own_y_part[x] = part;
    add_pair(&own_y_page[x], &own_y[x], (s8)obj.speed_y[x] + (part >> 8));
    bool lower = gravity_to_limit(x);
    if ((obj.speed_y[x] & 0x80) || (own_y[x] & 0x80)) {
        raft_skeleton_is_placed(x, raft_skeleton_moves_across(x));
        return;
    }
    own_y_part[x] = 0;
    own_y[x] = 0;
    own_y_page[x] = 0;
    raft_skeleton_is_placed(x, lower);
    obj.state[x] = WAITS;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    raft_skeleton_gets_ready(x);
}

/* Eleven bones fly, the raft and the blade are gone, and what is left goes up in flames. */
void raft_skeleton_falls_apart(u8 x)
{
    enum { BONES = 11, SPEEDS = 0xC065, FLAMES = 0x9C };     /* six bytes for each bone: which, how long, two speeds */
    u8 bone;

    object_clear(x + 1);
    object_clear(x - 1);
    for (u8 n = 0; n < BONES; n++) {
        game.other = n;
        if (!free_slot_from_15_to_1f(&bone)) break;
        object_make(BONE, x, bone);
        game.self = x;
        u16 its = SPEEDS + n * 6;
        obj.left[bone] = obj.left[x];
        obj.timer[bone] = rd(its);
        obj.v1[bone] = rd(its + 1);
        set_speed_x(bone, rd16_high_first(its + 2));
        set_speed_y(bone, rd16_high_first(its + 4));
    }
    skeleton_gone_for[HEROS_RAFT] = 0x30;
    obj.kind[x] = FLAMES;
    obj.state[x] = 0;
}

/* A free slot, emptied: true, and which. */
bool free_slot_from_15_to_1f(u8 *r_y)
{
    enum { FROM = 0x15, END = 0x20 };
    u8 slot = FROM;
    while (slot < END && obj.kind[slot] != 0) slot++;
    if (r_y) *r_y = slot;
    if (slot == END) return false;
    object_clear(slot);
    return true;
}

/* ---- its bones and its blade ---- */

void raft_skeleton_bone_works(u8 x)
{
    raft_skeleton_bone_flies(x, obj.state[x] == 0);
}

/* It doesn't go by with the river, and ends in flames. (The eagles' last state is this one too, but isn't used.) */
void raft_skeleton_bone_flies(u8 x, bool starts)
{
    enum { PICTURES = 0xC0CE, FLAMES = 0x9B };
    if (starts) {
        object_set_up(x, NULL);
        obj.picture[x] = rd(PICTURES + obj.timer[x]);
        object_stays_in_picture(x);
        return;
    }
    if (--obj.v1[x] != 0) {
        gravity(x);
        object_moves(x);
        return;
    }
    obj.kind[x] = FLAMES;
    obj.state[x] = 0;
}

/* What hurts: in front of the skeleton, and as it strikes lower and further out.
 * Weapons clang on it. */
void raft_skeleton_blade_works(u8 x)
{
    enum { STRIKES_PICTURE = 0x13, HERO_WEAPONS = 5 };       /* the skeleton's; obj.hit_by from there on */
    u8 skeleton = x - 1;

    if (obj.kind[skeleton] == 0) {
        object_clear(x);
        return;
    }
    if (obj.state[x] == 0) object_set_up(x, NULL);
    if (obj.hit_by[x] >= HERO_WEAPONS) play_sound(0x12);
    bool strikes = obj.picture[skeleton] == STRIKES_PICTURE;
    set_x(x, AT_X(skeleton) + (strikes ? 0x24 : 0x16));
    set_y(x, AT_Y(skeleton) + (strikes ? 0x14 : 0x04));
}
