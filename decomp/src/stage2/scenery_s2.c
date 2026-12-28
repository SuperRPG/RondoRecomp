/* What there is in stage 2 besides enemies: rain and lightning over the garden, candles and bowls of fire that things
 * fall out of when they are hit, and two items buried in the floor. */
#include "objects.h"

enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, it is the hero */

/* ---- the weather ---- */

#define rain_sort obj.param                                  /* 0 to 3 */
#define rain_row obj.timer                                   /* where its sort is in the table */
#define rain_starts_x obj.v1
#define rain_starts_y obj.v2

/* Back to where it comes from, above the screen. */
static void rain_starts(u8 x)
{
    set_x(x, rain_starts_x[x]);
    set_y(x, 0xFF00 | rain_starts_y[x]);
}

/* A streak of rain that falls to the left again and again, faster and faster. In every fourth frame it isn't seen, each
 * sort in another one. In the castle it is behind the windows. */
void garden_rain_works(u8 x)
{
    enum { STARTS = 0xAF05, ROWS = 0xAF0D, FASTER_DOWN = 4, FASTER_LEFT, FASTEST };    /* (after the two speeds) */
    enum { GARDEN = 0, STREAK = 0x29 };                      /* a room, a picture */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        mark_gone(x);
        rain_row[x] = rain_sort[x] << 3;
        set_speed_x(x, rd16(ROWS + rain_row[x]));
        set_speed_y(x, rd16(ROWS + 2 + rain_row[x]));
        u8 place = rain_sort[x] << 1;
        rain_starts_x[x] = rd(STARTS + place);
        rain_starts_y[x] = rd(STARTS + 1 + place);
        rain_starts(x);
        if (game.room != GARDEN) obj.behind[x] = 0x80;
        return;
    }
    obj.picture[x] = (game.frame & 3) == rain_sort[x] ? 0 : STREAK;
    u16 row = ROWS + rain_row[x];
    if (obj.speed_y[x] < rd(row + FASTEST)) {
        add_speed_y(x, rd(row + FASTER_DOWN));
        add_speed_x(x, -rd(row + FASTER_LEFT));
    }
    object_moves(x);
    if (obj.y_page[x] == 1 && obj.y[x] >= 0x20) rain_starts(x);
}

/* The wet edge of the garden's wall: one color of the background, which changes to and fro every three frames. */
void wet_wall_glitters(u8 x)
{
    enum { EVERY = 3, GLITTER = 0x80 };                      /* sets of colors: this one and the next */
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.timer[x] = EVERY;
        return;
    }
    colors_set_one(GLITTER + (obj.v1[x] & 1), 4);
    if (--obj.timer[x] != 0) return;
    obj.timer[x] = EVERY;
    obj.v1[x] ^= 1;
}

/* When its place comes by the edge of the screen: lightning after a moment that differs, and 16 frames later the
 * thunder. */
void garden_lightning_works(u8 x)
{
    enum { SET_UP, WAITS_FOR_PLACE, WAITS, HAS_FLASHED };
    enum { FLASH = 0x82, THUNDER = 0x4F };

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        return;
    case WAITS_FOR_PLACE:
        if (obj.x[x] != 0) return;
        obj.timer[x] = (game.frame & 0x1F) + 0x20;
        obj.state[x]++;
        return;
    case WAITS:
        if (--obj.timer[x] != 0) return;
        colors_animate(FLASH, obj.param[x]);
        obj.timer[x] = 0x10;
        obj.state[x]++;
        return;
    default:
        if (--obj.timer[x] != 0) return;
        obj.state[x] = WAITS_FOR_PLACE;
        play_sound(THUNDER);
        return;
    }
}

/* ---- candles and bowls of fire ---- */

enum { FIRE_BOWL = 0x38, FLAMES = 0x9B, SMALL_FLAMES };      /* kinds */
#define holds_item obj.param                                 /* the kind of it */

void candle_s2_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = 1;
        return;
    }
    animate(x, 0xD344);
    candle_s2_breaks(x);
}

/* Bigger, of stone, in the garden. */
void fire_bowl_s2_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        obj.box_h[x] = 0x14;
        return;
    }
    animate(x, 0xD38E);
    candle_s2_breaks(x);
}

/* Hit by a weapon, or run over by the behemoth: it becomes the item, in flames. */
void candle_s2_breaks(u8 x)
{
    u8 flames;

    if (!behemoth_is_near(0x50, x) && obj.hit_by[x] < HIT_BY_WEAPON) return;
    mark_gone(x);
    u8 was = obj.kind[x];
    obj.kind[x] = holds_item[x];
    obj.v11[x] = 0x10;
    obj.state[x] = 0;
    if (!free_slot_from_50(&flames)) return;
    if (was != FIRE_BOWL) {
        object_make(FLAMES, x, flames);
        return;
    }
    object_make(SMALL_FLAMES, x, flames);
    obj.speed_y[flames] = -16;                               /* from the foot of the bowl up to its fire */
    object_moves_y(flames);
    obj.speed_y[flames] = 0;
}

/* ---- the two items in the floor: they come up when the hero crouches on the place for long enough (stage 4 has more
 * of them, stage4/buried_items.c) ---- */

enum { ITEMS = 0xD3F0 };                                     /* the kind of each */
#define item_number obj.param
#define stays_for obj.timer                                  /* so many frames */
#define frames_left obj.v1

void buried_item_s2_works(u8 x)
{
    /* 0 buried_item_set_up, 1 buried_item_s2_waits, 2 buried_item_s2_goes_on */
    run_nth(0xD414, obj.state[x], x);
}

void buried_item_s2_waits(u8 x)
{
    if (!buried_item_s2_hero_right(x)) {
        frames_left[x] = stays_for[x];
    } else if (frames_left[x] == 0) {
        obj.state[x]++;
    } else {
        frames_left[x]--;
    }
}

/* The hero is in the place, and does what this one is for. */
bool buried_item_s2_hero_right(u8 x)
{
    obj.v11[x] = 0;
    if (obj.hit_by[x] == 0 || obj.hit_by[x] >= HIT_BY_WEAPON) return false;
    /* both hero_is_crouching */
    return call_regs(go(nth(0xD3FE, item_number[x])), (Regs){0}).c;
}

void buried_item_s2_goes_on(u8 x)
{
    /* both buried_item_s2_comes_up */
    run_nth(0xD3FA, item_number[x], x);
}

void buried_item_s2_comes_up(u8 x)
{
    /* 0 buried_item_comes_out, 1 buried_item_s2_rises */
    run_nth(0xD489, obj.step[x], x);
}

/* From here on it is the item. */
void buried_item_s2_rises(u8 x)
{
    enum { GLITTERING_MONEY = 0x88 };
    u8 item = rd(ITEMS + item_number[x]);
    if (item == GLITTERING_MONEY) animate(x, 0xD524);
    obj.y[x]--;
    if (--frames_left[x] != 0) return;
    mark_gone(x);
    obj.kind[x] = item;
    obj.state[x] = 0;
    obj.step[x] = 0;
    obj.box_x[x] = 0;
    obj.box_y[x] = 0;
    set_speed_y(x, 0);
}

/* ---- the ground ---- */

/* Invisible, at the start of the rooms of red brick. It loads the shapes of the last part's tiles, but the part stays
 * the third: probably for the way there by which a hero who dies still has to start over in the third part. */
void last_part_ground_comes(u8 x)
{
    enum { THIS_PART = 2, LAST_PART, SHAPE_LISTS = 0x9CDA };
    game.part = LAST_PART;
    shapes_set_up(SHAPE_LISTS);
    game.part = THIS_PART;
    object_clear(x);
}
