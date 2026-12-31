/* The ride down the river (stage 4', under the waterfall). The hero's raft falls into the picture, and then goes
 * down the rapids by itself: level stretches and slopes by turns, with the camera going along. Rocks make it hop.
 * First an eagle comes with a basket (eagles.c), then the second raft with a skeleton on it follows
 * (raft_skeleton.c). The river goes round: a long way down it jumps back twice, and only the third time comes the
 * end: another eagle with a signpost, and a waterfall. The hero has to jump off to the ground at the right there.
 * If they came over the first waterfall without a raft (rafts.c) there is none here either. */
#include "../hero/hero.h"
#include "../level/rooms.h"

enum { EAGLE = 0x2F, SECOND_RAFT = 0xAA };                   /* kinds */
enum { HEROS_RAFT = 0x11, SECOND_ONE = 0x13, COMPANY_END = 0x20, LAST_EAGLE = 0x39 };       /* slots */
enum { RIDES_X = 0x70, RIDES_Y = 0x9A };                     /* where in the picture the raft is */
enum { AT_START = 0, NEARLY_LAST = 0x11, LAST_SECTION = 0x13 };
enum { LAPS = 2 };                                           /* so many times it jumps back */
enum { SPEEDS_DOWN = 0xB61B, SECTION_ENDS = 0xB6CF };        /* for each section, the ends as places in the level */

#define hero_aboard obj.timer                                /* a bit for each frame, the last one in bit 0 */
#define raft_hopping obj.step
#define river_section obj.v5
#define river_laps obj.v6
#define raft_meets_rock obj.v7
#define skeleton_gone_for obj.v8                             /* see river_brings_enemies */

void river_raft_works(u8 x)
{
    /* 0 river_raft_set_up, 1 river_raft_falls_in, 2 river_raft_rides */
    run_nth(0xB39C, obj.state[x], x);
}

void river_raft_set_up(u8 x)
{
    enum { SHAPES = 0x9DFA, RIVER = 4 };                     /* the ground is as in another part of the stage */
    enum { FACES_LEFT = 1, ON_RAFT = 2 };                    /* hero.over_falls */
    u8 part = game.part;
    game.part = RIVER;
    shapes_set_up(SHAPES);
    game.part = part;

    object_set_up(x, NULL);
    if (!(hero.over_falls & ON_RAFT)) {
        object_clear(x);
        return;
    }
    obj.left[HERO] = hero.over_falls & FACES_LEFT;
    obj.speed_y[x] = 3;
    obj.speed_y[HERO] = 3;
}

void river_raft_falls_in(u8 x)
{
    raft_falls_faster(x);
    object_moves_y(x);
    if (obj.y[x] >= RIDES_Y) {
        river_raft_is_down(x);
        obj.state[x]++;
    }
    raft_has_hero(x);
}

void river_raft_rides(u8 x)
{
    if (obj.y_page[x] != 0 && obj.y[x] >= 0x40) return;      /* it has fallen down the last waterfall */
    river_brings_enemies(x);
    animate(x, 0xB42C);
    hero_aboard[x] = hero_aboard[x] << 1 | raft_has_hero(x);
    river_raft_bobs_or_hops(x);
    object_scrolls_with_room(x);
    river_raft_goes_across(x);
    river_raft_next_section(x);
    river_raft_goes_down(x);
}

static bool at_last_waterfall(u8 x)
{
    return layers.y_page[0] == layers.bottom_page || river_section[x] == LAST_SECTION;
}

/* Where it is not at its place in the picture the water is higher or lower than there; that was probably meant to
 * count as it comes down again. But the game adds the wrong byte: which screen the raft is on. */
void river_raft_bobs_or_hops(u8 x)
{
    if (!raft_hopping[x]) {
        if (at_last_waterfall(x)) return;
        if (raft_meets_rock[x]) raft_hops(x);
        else raft_bobs(x);
        return;
    }
    obj.picture[x] = 4;
    object_moves_y(x);
    gravity_to_limit(x);
    u8 page = obj.x_page[x];
    int water = RIDES_Y + page;
    if ((s8)obj.speed_y[x] >= 0 && ((u8)((page >> 1) + (water >> 8)) != 0 || obj.y[x] >= (u8)water)) {
        river_raft_is_down(x);
        return;
    }
    raft_lifts_hero(x);
}

void river_raft_is_down(u8 x)
{
    obj.y[x] = RIDES_Y;
    raft_splashes_down(x);
}

/* ---- the camera goes along ---- */

/* The hero is dying, or has left the picture. */
static bool hero_is_out(void)
{
    return game.phase == PLAY_HERO_DIES || obj.y[HERO] == 1 || obj.y_page[HERO] != 0;
}

/* Then the camera stops, as soon as it is about at the beginning of a screen. */
bool river_hero_is_lost(void)
{
    return layers.x[0] < 0x10 && hero_is_out();
}

/* And from then on the raft goes on without it; but not in the middle of a hop, its own or the second raft's. */
bool river_raft_goes_alone(u8 x)
{
    return !raft_hopping[x] && !raft_hopping[x + (SECOND_ONE - HEROS_RAFT)] && river_hero_is_lost();
}

static void camera_stops(void)
{
    game.carried_x_part = 0;
    game.carried_x = 0;
    game.carried_y_part = 0;
    game.carried_y = 0;
}

/* What the camera is carried by; at the room's last screen it stops, exactly where that begins. */
static void carries_camera(u8 *by, u8 *by_part, u8 page, u8 at, u8 part, u8 last_page)
{
    int now = at << 8 | part;
    int next = now + (*by << 8 | *by_part);
    if ((u8)(page + (next >> 16)) == last_page) set_pair(by, by_part, -now);
}

/* Four pixels a frame, which the camera makes. Only until the raft is at its place it moves in the picture too. */
void river_raft_goes_across(u8 x)
{
    if (layers.x_page[0] == layers.last_page) {
        game.hero_flags &= ~CARRIED_ACROSS;
        set_speed_x(x, 0);
        game.carried_x_part = 0;
        game.carried_x = 0;
        return;
    }
    set_speed_x(x, 0x0400);
    if (river_raft_goes_alone(x)) {
        camera_stops();
        object_moves_x(x);
        return;
    }
    if (obj.x[x] < RIDES_X) {
        set_speed_x(x, 0x00E0);
        if ((obj.speed_x_part[HERO] | obj.speed_x[HERO]) != 0) {
            raft_moves_in_room(x);
            return;
        }
        game.hero_flags |= CARRIED_ACROSS;
        object_moves_x(x);
        river_raft_moves_camera(x);
        return;
    }
    game.hero_flags &= ~CARRIED_ACROSS;
    river_raft_moves_camera(x);
    carries_camera(&game.carried_x, &game.carried_x_part,
                   layers.x_page[0], layers.x[0], layers.x_part[0], layers.last_page);
}

void river_raft_moves_camera(u8 x)
{
    game.carried_x_part = obj.speed_x_part[x];
    game.carried_x = obj.speed_x[x];
    object_stays_in_picture(x);
}

void river_raft_goes_down(u8 x)
{
    if (game.hero_flags & OBJECT_LEFT) return;
    if (at_last_waterfall(x)) {
        set_speed_y(x, 0x0380);
        object_moves_y(x);
        return;
    }
    u16 speed = nth(SPEEDS_DOWN, river_section[x]);
    if (river_raft_goes_alone(x)) {
        int y = (obj.y_page[x] << 16 | obj.y[x] << 8 | obj.y_part[x]) + speed;
        obj.y_part[x] = y;
        obj.y[x] = y >> 8;
        obj.y_page[x] = y >> 16;
        camera_stops();
        return;
    }
    set_pair(&game.carried_y, &game.carried_y_part, speed);
    carries_camera(&game.carried_y, &game.carried_y_part,
                   layers.y_page[0], layers.y[0], layers.y_part[0], layers.bottom_page);
}

/* ---- the river's course ---- */

void river_raft_next_section(u8 x)
{
    bool alone = river_raft_goes_alone(x);
    if (river_section[x] == AT_START) {
        if (obj.x[x] >= RIDES_X) river_section[x]++;
        return;
    }
    if (river_section[x] == LAST_SECTION) return;
    if (!raft_hopping[x]) raft_sprays(x);
    river_course_repeats(x);
    u16 at = layers.x_page[0] << 8 | layers.x[0];
    if (alone) at += (u8)(obj.x[x] - RIDES_X);
    u16 end = nth(SECTION_ENDS, river_section[x]);
    if (at >> 8 == end >> 8 && (u8)at >= (u8)end) river_section[x]++;
}

/* Far enough down it goes on further up, where everything looks the same, and the room's list starts there again.
 * The last time the waterfall is put into the level instead. */
void river_course_repeats(u8 x)
{
    enum { JUMPS_FROM = 0x0D, JUMPS_TO = 3, LIST_FROM_THERE = 0xBB9E };                  /* screens; an address */
    if (river_laps[x] >= LAPS) {
        level_grid[0xBD] = 0x23;
        level_grid[0xBE] = 0x24;
        return;
    }
    if (layers.x_page[0] != JUMPS_FROM) return;
    layers.x_page[0] = JUMPS_TO;
    layers.y_page[0] = JUMPS_TO;
    SET16(room_list.at[0], LIST_FROM_THERE);
    river_laps[x]++;
}

/* ---- who comes ---- */

/* On the second to fourth screen the eagle with the basket; from the sixth on the second raft, whenever there is
 * none. (After its skeleton is beaten it was probably meant to stay away for a while: that is counted, but the raft
 * comes anyway.) */
void river_brings_enemies(u8 x)
{
    enum { SIGNPOST_SCREEN = 0x0C, SIGNPOST = 1 };           /* what the last eagle carries */
    enum { FAR_BEHIND = 0x80 };                              /* the second raft: -128 pixels */
    u8 screen = layers.x_page[0];

    if ((SEEN_LOW(x) & 0x80) || SEEN_PAGE(x) != 0) return;
    if (river_section[x] == LAST_SECTION || river_section[x] == LAST_SECTION - 1) return;
    if (screen < 5) {
        if (screen != 0 && screen != 4) river_brings_eagle(x, SECOND_ONE);
        return;
    }
    if (river_laps[x] >= LAPS && screen == SIGNPOST_SCREEN) {
        river_brings_eagle(x, LAST_EAGLE);
        obj.param[LAST_EAGLE] = SIGNPOST;
    }
    if (river_section[x] >= NEARLY_LAST) return;
    for (u8 slot = SECOND_ONE; slot < COMPANY_END; slot++) {
        if (obj.kind[slot] != 0) return;
    }
    if (skeleton_gone_for[x] != 0) skeleton_gone_for[x]--;
    object_clear(SECOND_ONE);
    object_make(SECOND_RAFT, x, SECOND_ONE);
    obj.timer[SECOND_ONE] = FAR_BEHIND;
}

void river_brings_eagle(u8 x, u8 slot)
{
    if (obj.kind[slot] != 0) return;
    object_clear(slot);
    object_make(EAGLE, x, slot);
}

/* ---- what else there is in the river ---- */

/* A rock, over which the rafts hop: the hero's as its place in the picture comes to it, the second one wherever it
 * is. */
void river_rock_works(u8 x)
{
    scenery_stands(x);
    if (hero_is_out()) return;
    bool in_picture = (obj.x_page[x] | obj.y_page[x]) == 0;
    if (!in_picture) return;
    if (!raft_meets_rock[HEROS_RAFT] && obj.x[x] >= RIDES_X - 8 && obj.x[x] < RIDES_X) raft_meets_rock[HEROS_RAFT]++;
    if (raft_meets_rock[SECOND_ONE] || obj.x_page[SECOND_ONE] != 0) return;
    if ((u8)(obj.x[x] - obj.x[SECOND_ONE] + 8) < 0x10) raft_meets_rock[SECOND_ONE]++;
}

/* The spray behind a raft: drops as the hero's splashes have them, but they fly less far, and not for long. */
#define spray_stays_for obj.v8
void raft_spray_works(u8 x)
{
    if (obj.state[x] != 0) {
        if (--spray_stays_for[x] != 0) chip_works(x);
        else object_clear(x);
        return;
    }
    chip_works(x);                                           /* sets it up */
    obj.side[x] = 0;
    obj.speed_y[x] += 3;
    set_speed_x(x, (s16)(obj.speed_x[x] << 8 | obj.speed_x_part[x]) >> 1);
    spray_stays_for[x] = 0x18;
}

/* The land far behind goes up a pixel for every 64 that the river goes down. */
void river_backdrop_works(u8 x)
{
    scenery_stands(x);
    if ((layers.y[0] ^ layers.shown_y[0]) & 0x40) obj.y[x]--;
}
