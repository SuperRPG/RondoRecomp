/* The cross's item crash. Richter holds up a cross that flies to the middle of the screen and grows until its arms
 * reach all the way across: two beams of light, one down and one across, each in a slot (the subweapon's and the next)
 * with a box of its own. They flicker there, shoot up through the screen again and again, and dissolve at last. */
#include "crashes.h"

enum { CROSS_GROWS = 0x18 };                                 /* its act */
enum { MIDDLE_X = 0x80, MIDDLE_Y = 0x50 };
enum { DISSOLVED_PICTURE = 0x6C00, DISSOLVED_PARTS = 0x0B };  /* where its tiles are in the video RAM */

#define crash_wait obj.anim_wait
#define dissolves_for obj.timer
#define dissolve_step obj.v1

void cross_crash_works(void)
{
    /* 0 cross_crash_starts, 1 cross_crash_grows, 2 cross_crash_stands, 3 and 4 cross_crash_rises, 5 cross_crash_shows,
       6 cross_crash_dissolves */
    run_state(0xD6F2);
}

void cross_crash_starts(void)
{
    u8 x = game.self;
    if (act_step[HERO] != 2) return;
    weapon_faces(x);
    weapon_at_hero(x);
    set_speed_at(x, angle_to_place(x, MIDDLE_X, MIDDLE_Y), 0x0400);
    weapon_starts(CROSS_GROWS, x);
}

void cross_crash_grows(void)
{
    u8 x = game.self;
    u8 across = x + 1;
    object_moves_yx(x);
    if (obj.x[x] >= MIDDLE_X - 4 && obj.x[x] < MIDDLE_X + 4 && obj.y[x] >= MIDDLE_Y - 8 && obj.y[x] < MIDDLE_Y + 8)
        weapon_stops(x);
    if (weapon_act_goes_on(x, RICHTER_WEAPON_ACTS)) return;
    colors_flash(2, 3);
    set_box(x, 0x38, 0x18);
    set_box(across, 0x18, 0x38);
    strikes_as(x, AS_STRONG_CRASH);
    strikes_as(across, AS_STRONG_CRASH);
    crash_wait[x] = 0x10;
    obj.state[x]++;
    cross_crash_joins_beam(x);
}

/* The other beam's box goes with it. */
void cross_crash_joins_beam(u8 x)
{
    obj.x[x + 1] = obj.x[x];
    obj.y[x + 1] = obj.y[x];
}

void cross_crash_stands(void)
{
    u8 x = game.self;
    cross_crash_flickers(x);
    if (--crash_wait[x] != 0) return;
    speed_y_nth(6, x, RICHTER_SPEEDS_Y);
    crash_wait[x] = 0xFF;
    object_next_state(x);
}

/* Up, and in again from below, a quarter of the screen further to the right each time. */
void cross_crash_rises(void)
{
    u8 x = game.self;
    if (--crash_wait[x] == 0) {
        crash_wait[x] = 0x24;
        object_next_state(x);
        return;
    }
    object_moves_yx(x);
    cross_crash_joins_beam(x);
    if (crash_wait[x] >= 0x80) add_speed_y(x, -0x0010);
    if (obj.y_page[x] != 0) {
        obj.y_page[x] = 0;
        obj.x[x] += 0x40;
        play_sound(rd(0xD843 + (obj.x[x] >> 7)));            /* from the left or from the right */
        cross_crash_joins_beam(x);
    }
    cross_crash_flickers(x);
}

void cross_crash_flickers(u8 x)
{
    weapon_flickers(x);
}

void cross_crash_shows(void)
{
    u8 x = game.self;
    dissolves_for[x] = 0x40;
    dissolve_step[x] = 0;
    weapon_flickers_no_more(x);
    object_next_state(x);
}

/* The dots of its picture go, some in each frame (as Richter's do when he dies). */
void cross_crash_dissolves(void)
{
    bool last;

    u8 x = game.self;
    u8 parts = DISSOLVED_PARTS;
    SET16(tmp[8], DISSOLVED_PICTURE);
    do {
        tmp[0xF] = dissolve_step[x];
        parts = richter_dissolves_part(parts, &last);
    } while (!last);
    dissolve_step[x] = tmp[0xF];
    if (--dissolves_for[x] != 0) return;
    object_clear(x + 1);
    object_clear(x);
}
