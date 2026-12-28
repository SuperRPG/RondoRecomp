/* The bible. The open book leaves Richter's hand in a spiral, wider and wider, and ten pages trail after it on the
 * same way. In the item crash he holds the book up; then it flies off forward with seven pages, all in wide circles
 * round one place, which stops for a moment when they hit something. */
#include "crashes.h"

enum { BIBLE = 8, CRASH_PAGE = 0x14 };                       /* kinds */
enum { PAGE_FLIES = 6, BOOK_OPENS = 0x19 };                  /* acts */
enum { BOOK = SUBWEAPONS, PAGES = BOOK + 1, CRASH_PAGES_END = 0x0E };  /* slots */
enum { BOOK_SHEET = 3, PAGE_SHEET = 1, CLOSED_BOOK = 0x12, PAGE = 0x2C };

/* The way the book has gone: its speed in each frame, x and y. This is in the memory of the code, behind it. */
enum { BOOK_WAY = 0xD1DE };

#define starts_in obj.v5                                     /* frames until it sets off */
#define way_at obj.v6                                        /* how long the book has flown; how far behind a page is */

/* the crash. The place they circle round (the book's slot, which isn't seen): */
#define page_has_hit obj.v8
#define times_stopped obj.v9
/* and a page: */
#define page_angle obj.v1
#define page_down obj.v3                                     /* how far away it gets: down and up, */
#define page_down_part obj.v2
#define page_across obj.v5                                   /* to the sides */
#define page_across_part obj.v4

/* ---- the bible ---- */

static void bible_opens(u8 x)
{
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return;
    }
    if (!hero_throws_now()) return;
    if (x == BOOK) {
        for (int page = PAGES; page < WEAPONS_END; page++) obj.kind[page] = BIBLE;
    }
    weapon_faces(x);
    put_at_hero(x, 0, -0x18);
    set_pace(x, 0x0100);
    course[x] = 0xA4;
    obj.weapon[x] = AS_BIBLE;
    starts_in[x] = way_at[x] = rd(0xD133 + x);
    weapon_flickers(x);
    weapon_starts(PAGE_FLIES, x);
    weapon_strikes(x);
    if (x != BOOK) return;
    weapon_flickers_no_more(x);
    play_sound(9);
    obj.sheet[x] = BOOK_SHEET;
    weapon_act_start(BOOK_OPENS, x, RICHTER_WEAPON_ACTS);
}

void bible_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        bible_opens(x);
        return;
    }
    if (starts_in[x] != 0) {
        starts_in[x]--;
        weapon_moves(x);
        return;
    }
    if (x != BOOK) {
        if (obj.kind[x - 1] == 0) {
            object_clear(x);
            return;
        }
        u16 way = BOOK_WAY + (u8)((way_at[BOOK] - way_at[x]) << 2);
        set_speed_x(x, rd16(way));
        set_speed_y(x, rd16(way + 2));
        weapon_moves(x);
        return;
    }
    course[x] += rd(0xCF57 + obj.left[x]);
    add_pace(x, 0x0018);
    weapon_flies_round(x);
    u16 way = BOOK_WAY + (u8)(way_at[x] << 2);
    wr(way, obj.speed_x_part[x]);
    wr(way + 1, obj.speed_x[x]);
    wr(way + 2, obj.speed_y_part[x]);
    wr(way + 3, obj.speed_y[x]);
    way_at[x]++;
    if (obj.y_page[x] == 2 || outside_by(x, 0x60)) object_clear(x);
}

/* ---- the item crash ---- */

void bible_crash_works(void)
{
    /* 0 bible_crash_starts, 1 bible_crash_opens, 2 bible_crash_flies */
    run_state(0xD875);
}

void bible_crash_starts(void)
{
    u8 x = game.self;
    if (act_step[HERO] != 2) return;
    obj.picture[x] = CLOSED_BOOK;
    obj.sheet[x] = BOOK_SHEET;
    weapon_faces(x);
    object_next_state(x);
    bible_crash_in_hand(x);
}

void bible_crash_in_hand(u8 x)
{
    put_at_hero(x, -0x0E, -5);
}

void bible_crash_opens(void)
{
    u8 x = game.self;
    bible_crash_in_hand(x);
    if (obj.step[HERO] != 0) return;
    speed_x_nth(5, x, RICHTER_SPEEDS_X);
    weapon_speed_by_side(x);
    obj.picture[x] = 0;
    object_next_state(x);
    for (int page = PAGES; page < CRASH_PAGES_END; page++) {
        weapon_new_at(x, page);
        obj.kind[page] = CRASH_PAGE;
        obj.left[page] = obj.left[x];
        obj.behind[page] = obj.behind[x];
    }
}

/* Forward, faster and faster; from a standstill again when a page has hit an enemy, eight times at most. */
void bible_crash_flies(void)
{
    u8 x = game.self;
    if (times_stopped[x] < 8 && page_has_hit[x] != 0) {
        page_has_hit[x] = 0;
        set_speed_x(x, 0);
        times_stopped[x]++;
    }
    weapon_moves(x);
    add_speed_x(x, nth(0xD8D4, obj.left[x]));
    if (gone_past(x, (s8)SEEN_PAGE(x) < 0, 0x20)) object_clear(x);
}

/* The first of them is the book itself. */
void bible_page_works(void)
{
    u8 x = game.self;
    if (obj.kind[BOOK] == 0) {
        object_clear(x);
        return;
    }
    if (obj.state[x] == 0) {
        page_angle[x] = rd(0xDA2F + x);
        obj.picture[x] = PAGE;
        obj.sheet[x] = PAGE_SHEET;
        object_next_state(x);
        if (x == PAGES) {
            obj.picture[x] = CLOSED_BOOK;
            obj.sheet[x] = BOOK_SHEET;
            play_sound(9);
        }
        obj.weapon[x] = AS_BIBLE;
        weapon_strikes(x);
        return;
    }
    bible_page_strikes(x);
    if (page_down[x] < 0x60) page_down[x]++;
    if (page_across[x] < 0x18) add_pair(&page_across[x], &page_across_part[x], 0x0040);
    page_angle[x] += 4;
    tmp[0] = page_across_part[x];
    tmp[1] = page_across[x];
    cosine_times(page_angle[x]);
    set_x(x, AT_X(BOOK) + (s8)arg[5]);
    tmp[0] = page_down_part[x];
    tmp[1] = page_down[x];
    sine_times(page_angle[x]);
    s8 down = arg[5];
    tmp[0] = down < 0 ? 0xFF : 0;
    set_y(x, AT_Y(BOOK) + down);
}

void bible_page_strikes(u8 x)
{
    page_has_hit[BOOK] = 0;
    if (obj.side[obj.hit[x]] < AN_ENEMY) return;
    page_has_hit[BOOK] = 1;
    obj.hit[x] = 0;
}
