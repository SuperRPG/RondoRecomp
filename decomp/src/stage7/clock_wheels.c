/* The wheels of the clock tower (stage 7) and how they carry the hero: the great ones, on whose rim one is taken
 * along; the cogwheels that climb up and down on chains; the ones lying flat, seen from the edge, on which one goes
 * round; those that turn towards us, on which one sinks; and the cogwheel by the way out, which holds a shutter until
 * the whip has turned it far enough. */
#include "objects.h"
#include "../hero/hero.h"

enum { HERO_IS_RIGHT = 1, HERO_IS_BELOW = 2 };               /* way_to_hero */
enum { SHEET = 6 };                                          /* of pictures */
enum { COG_FIRST = 0x31, COG_LAST = 0x36 };                  /* the cogwheel's six pictures, a tooth in all */

bool cogwheel_turns(u8 x)
{
    return animate(x, 0xD045);
}

void cogwheel_turns_back(u8 x)
{
    animate(x, 0xD05D);
}

/* ---- the great wheel. obj.param: which way it turns ---- */

#define hero_height obj.timer                                /* over its middle, when they stood on it last */
#define hero_was_on obj.v1

void great_wheel_works(u8 x)
{
    enum { REACH = 0x3B, STEEP = 0x28 };                     /* pixels from the middle */
    /* of the rim: by distance; for each way, near the top and where it is steep */
    enum { HEIGHTS = 0xD17D, SPEEDS = 0xD0EF };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = SHEET;
        obj.picture[x] = 0x0D;
        return;
    }
    bool is_on = false;
    if (!(way_to_hero(x) & HERO_IS_BELOW)) {
        u8 distance = distance_x(x, NULL);
        if (distance < REACH) {
            bios.al = distance;
            tmp[9] = rd(HEIGHTS + distance);
            tmp[8] = 0x40;
            if (hero_lands_on(x)) {
                is_on = true;
                u16 speed = SPEEDS + (u8)(obj.param[x] << 1) + (distance >= STEEP ? 4 : 0);
                game.carried_x_part = rd(speed);
                game.carried_x = rd(speed + 1);
                game.hero_flags |= CARRIED_ACROSS;
                if (hero_was_on[x] != 0) {
                    game.hero_flags |= CARRIED_DOWN;
                    game.carried_y = hero_height[x] - tmp[9];
                }
                hero_height[x] = tmp[9];
            }
        }
    }
    hero_was_on[x] = is_on;
    animate(x, nth(0xD0F7, obj.param[x]));
}

/* ---- the cogwheel that climbs up and down on a chain. obj.param: which way it turns ---- */

#define chain_way obj.timer                                  /* where its speed is in the table: */
enum { GOES_UP = 0, GOES_DOWN = 2 };
#define chain_place obj.v1
#define chain_waits obj.v2                                   /* goes on every other frame */

void chain_wheel_works(u8 x)
{
    enum { TOP = 0, MIDDLE = 0x50, BOTTOM = 0xA0 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        chain_place[x] = MIDDLE;
    } else {
        object_moves_y(x);
        chain_wheel_carries_hero(x);
        if (obj.param[x] == 0) cogwheel_turns_back(x);
        else cogwheel_turns(x);

        chain_waits[x] ^= 0x80;
        if (chain_waits[x] == 0) return;
        if (chain_way[x] == GOES_UP) {
            if (--chain_place[x] != TOP) return;
            chain_way[x] = GOES_DOWN;
        } else {
            if (++chain_place[x] != BOTTOM) return;
            chain_way[x] = GOES_UP;
        }
    }
    set_speed_y(x, rd16(0xCEB4 + chain_way[x]));
}

void chain_wheel_carries_hero(u8 x)
{
    enum { HALF_WIDTH = 0x14, HEIGHTS = 0xCEEC, SPEEDS = 0xCEEA };

    u8 distance = distance_x(x, NULL);
    if (distance >= HALF_WIDTH) return;
    tmp[9] = rd(HEIGHTS + distance) + 0x12;
    tmp[8] = 0x17;
    if (!hero_lands_on(x)) return;
    game.hero_flags |= CARRIED_ACROSS | CARRIED_DOWN;
    game.carried_x = rd(SPEEDS + obj.param[x]);
    game.carried_y = obj.speed_y[x];
    game.carried_y_part = obj.speed_y_part[x];
}

/* ---- the wheel that lies flat. The hero stands on the level's own ground there; the wheel takes them to its rim,
 * round, and back over to the other side ---- */

/* obj.param: its right side is free (1), its left side (2); where something is beside it the hero turns back sooner */
#define flat_way obj.timer                                   /* where the speed is in the table, or: */
enum { NOBODY_ON_IT = 0, FROM_LEFT = 2, FROM_RIGHT = 4 };

static u8 way_over(u8 x)
{
    return way_to_hero(x) & HERO_IS_RIGHT ? FROM_RIGHT : FROM_LEFT;
}

void flat_wheel_works(u8 x)
{
    enum { HERO_STANDS = 0x1E };                             /* pixels over its middle */
    enum { RIMS = 0xCF6B, SPEEDS = 0xCF6D };                 /* the right one, then if free; the left one, if free */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
    } else if (distance_y(x) == HERO_STANDS) {
        if (flat_way[x] == NOBODY_ON_IT) flat_way[x] = way_over(x);
        bool right = way_to_hero(x) & HERO_IS_RIGHT;
        bios.al = right ? obj.param[x] : obj.param[x] >> 1;
        u16 rim = RIMS + (right ? 0 : 2) + (bios.al & 1);
        u8 distance = distance_x(x, NULL) + 2 * game.character;                /* Maria is slimmer */
        if (distance <= rd(rim)) {
            if (distance == rd(rim)) flat_way[x] = way_over(x);
            game.hero_flags |= CARRIED_ACROSS;
            game.carried_x_part = rd(SPEEDS + flat_way[x]);
            game.carried_x = rd(SPEEDS + 1 + flat_way[x]);
            return;
        }
    }
    flat_way[x] = NOBODY_ON_IT;
}

/* ---- the wheel that turns towards us: who stands on it goes down with it, a pixel in two frames ---- */

#define rolling_top obj.timer                                /* how high over its middle the hero stands */

void rolling_wheel_works(u8 x)
{
    enum { TOP = 0x26 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        rolling_top[x] = TOP;
        return;
    }
    tmp[8] = 0x11;
    tmp[9] = rolling_top[x];
    if (!hero_lands_on(x)) {
        /* from below nobody is pushed aside */
        if (way_to_hero(x) & HERO_IS_BELOW) game.hero_flags &= ~(OBJECT_RIGHT | OBJECT_LEFT);
        rolling_top[x] = TOP;
        hero_was_on[x] = 0;
        return;
    }
    hero_was_on[x] = 1;
    game.hero_flags |= CARRIED_DOWN;
    if (game.frame & 1) return;
    game.carried_y = 1;
    rolling_top[x]--;
}

/* ---- the cogwheel that holds the shutter, at the end of the first room of wheels ---- */

#define rows_open obj.timer                                  /* of the shutter */
#define cannot_be_hit obj.v11                                /* for so many frames */
enum { LOOSE_WHEEL = 0xC0 };                                 /* a kind, made only once */
enum { SOUND_SHUTTER = 0x85 };

static void doorway_is_drawn(void)
{
    draw_picture(0x0F, 0);
}

static void shutter_row_opens(u8 x)
{
    enum { PLACES = 0xD02C, NOTHING = 0x0111 };              /* on the background's map: two cells for a row */

    vdc_select_write();
    u16 place = PLACES + (u8)(rows_open[x] << 1);
    io_wr(0x0002, rd(place));
    io_wr(0x0003, rd(place + 1));
    vdc_select_data();
    for (int cell = 0; cell < 2; cell++) {
        io_wr(0x0002, (u8)NOTHING);
        io_wr(0x0003, NOTHING >> 8);
    }
    rows_open[x]++;
}

/* Each blow of the whip turns it a little. After six it turns by itself, the shutter goes up row by row, and the
 * wheel falls off. From then on the doorway is drawn open again whenever it is about to come back onto the screen
 * from above. */
void shutter_wheel_works(u8 x)
{
    enum { SET_UP, WAITS, OPENS };
    enum { HIT_BY_WHIP = 5, ROWS = 7 };
    u8 wheel;

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        return;
    case WAITS:
        if (obj.hit_by[x] != HIT_BY_WHIP) return;
        cannot_be_hit[x] = 0x10;
        obj.picture[x]--;
        if (obj.picture[x] == COG_FIRST) {
            play_sound(SOUND_SHUTTER);
            obj.state[x]++;
        } else if (obj.picture[x] < COG_FIRST) {
            obj.picture[x] = COG_LAST;
        }
        return;
    case OPENS:
        if (!cogwheel_turns(x)) return;
        if (rows_open[x] != ROWS) {
            shutter_row_opens(x);
            return;
        }
        if (free_slot_from_30(&wheel, NULL)) {
            object_make(LOOSE_WHEEL, x, wheel);
            obj.sheet[wheel] = SHEET;
            obj.picture[wheel] = COG_LAST;
            obj.picture[x] = 0;
        }
        obj.state[x]++;
        doorway_is_drawn();
        return;
    }
    if (AT_Y(x) >= -0x80 && AT_Y(x) < 0) doorway_is_drawn();
}

/* It hops off to the left and falls, still turning. */
void loose_wheel_works(u8 x)
{
    if (obj.state[x] != 0) {
        gravity_to_limit(x);
        object_moves(x);
        cogwheel_turns(x);
        return;
    }
    object_set_up(x, NULL);
    obj.sheet[x] = SHEET;
    obj.picture[x] = COG_LAST;
    obj.speed_x[x] = -2;
    obj.speed_y[x] = -2;
}
