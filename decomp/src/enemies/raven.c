/* What the ravens of several stages (2, 2', 4', 5') share. A raven sits until the hero comes near, then flies
 * about them in swoops: it backs off a little, dives past the hero and climbs again. Dead, it leaves six feathers
 * that sway down. The stages have its states and tables. */
#include "objects.h"

enum { FLIES_BACK = 3, DIVES = 4 };                          /* states of the raven */
enum { FEATHER_ENDS = 4 };                                   /* and of a feather */
enum { DOWN = 0x40 };                                        /* an angle */
enum { FULL_SPEED = 0x0100 };

/* the raven */
#define raven_was_left obj.v7
#define raven_dive obj.v5                                    /* which of 16: how fast across and down */
#define raven_dives obj.v1
#define raven_ticks obj.v4
/* a feather */
#define feather_lasts obj.v1
#define feather_angle obj.v2

/* ---- the raven ---- */

/* What it does next: outside the picture it comes back, else it is chance. */
void raven_chooses(u8 x, bool c, u16 states)
{
    obj.step[x] = 0;
    if (SEEN_PAGE(x) != 0) obj.state[x] = FLIES_BACK;
    else if (obj.y_page[x] != 0) obj.state[x] = DIVES;
    else obj.state[x] = rd(states + (chance_from_objects(x, c) & 15));
}

/* Half as fast as it will dive, and the other way. */
void raven_backs_off(u8 x, bool c, u16 dives)
{
    raven_was_left[x] = obj.left[x];
    raven_dive[x] = chance_from_objects(x, c) & 15;
    raven_aims_dive(x, dives);
    turn_speed_x(x);
    turn_speed_y(x);
    menu_flame_half_speed(x);
    obj.timer[x] = 12;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

/* Toward the hero, whatever side they are on. */
bool raven_aims_dive(u8 x, u16 dives)
{
    u8 dive = raven_dive[x] << 2;
    set_speed_x(x, rd16(dives + dive));
    set_speed_y(x, rd16(dives + 2 + dive));
    raven_dives[x]++;
    if (!(way_to_hero(x) & 1)) return LEFTOVER(c);
    return turn_speed_x(x);
}

/* At most 3 pixels a frame up; over 2 it is 3 at once. */
void raven_climbs_no_faster(u8 x)
{
    if (obj.speed_y[x] < 0xFE) set_speed_y(x, -0x0300);
}

/* At most 2 pixels a frame across. */
void raven_flies_no_faster(u8 x)
{
    if ((s8)obj.speed_x[x] < 0) {
        if (obj.speed_x[x] < 0xFE) set_speed_x(x, -0x0200);
    } else if (obj.speed_x[x] >= 2) {
        set_speed_x(x, 0x0200);
    }
}

void raven_flaps(u8 x)
{
    if ((raven_ticks[x] & 3) == 0) play_sound(0x22);
}

/* ---- its feathers ---- */

void feather_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_moves(x);
    feather_angle[x] = DOWN;
}

void feather_lasts_v1(u8 x)
{
    if (--feather_lasts[x] == 0) obj.state[x] = FEATHER_ENDS;
}

/* It swings in quarter circles, from straight down out to one side and then to the other. */
static bool swung(u8 x, s8 turn, u8 until)
{
    SET16(tmp[0], FULL_SPEED);
    set_speed_by_angle(feather_angle[x], x);
    object_moves(x);
    feather_angle[x] += turn;
    if (feather_angle[x] != until) return false;
    feather_angle[x] = DOWN;
    return true;
}

void feather_swings(u8 x)
{
    if (swung(x, -4, 0xE0)) obj.state[x]++;
}

void feather_swings_back(u8 x)
{
    if (swung(x, 4, 0xA0)) obj.state[x]--;
}
