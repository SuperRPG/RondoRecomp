/* What the hero sets off in stage 4 by standing on it, or by hitting it: the buttons, the floor switches over the
 * pits, and the stone that hides a flight of stairs. What is pressed is remembered as a number that is gone from the
 * room, and what waits for it looks for that number: the sliding block (traps_s4.c), the falling stairs, the fleamen
 * from above. */
#include "objects.h"

enum { SWITCH_SHEET = 6 };
enum { CLICKS = 0xC5, SLIDES = 0x3A };                       /* sounds */
enum { BUTTON_SIZE = 0x1512, FLOOR_SWITCH_SIZE = 0x1518 };   /* for hero_lands_on */
enum { SINKS_BY = 8 };                                       /* pixels, one a frame */

static bool hero_is_on(u8 x, u16 size)
{
    SET16(tmp[8], size);
    return hero_lands_on(x);
}

/* With both feet: nothing of the level is under them. */
static bool hero_steps_on(u8 x, u16 size)
{
    return hero_is_on(x, size) && (hero.ground[0] | hero.ground[1] | hero.ground[2]) == 0;
}

/* ---- the buttons ----
 *
 * One alone goes down for good and is gone. Of the three before the last bone dragon only one can be down: the next
 * one pressed lets it come up again. Each has a kind of thing as its parameter, and the one that is down gives it to
 * the dragon: that is what the bones will turn into. */

enum { PICKS_REWARD_1 = 0x33, PICKS_REWARD_2, PICKS_REWARD_3 };              /* the slots of the three */
enum { BUTTON_IS_UP = 1, BUTTON_IS_DOWN };                   /* states */
enum { DRAGON_FROM = 0x10, DRAGON_END = 0x1B };              /* slots: the skull and its bones */

#define button_down_at obj.timer                             /* obj.y of it when it is down */
#define button_reward obj.param                              /* 0: it is one alone */

void button_s4_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.sheet[x] = SWITCH_SHEET;
    obj.picture[x] = 0x0C;
}

void button_s4_works(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        button_down_at[x] = obj.y[x] + SINKS_BY;
        button_s4_set_up(x);
        return;
    case BUTTON_IS_UP:
        button_s4_sets_reward(x);
        if (obj.step[x] == 0) {
            if (hero_steps_on(x, BUTTON_SIZE)) obj.step[x]++;
            return;
        }
        hero_is_on(x, BUTTON_SIZE);
        if (++obj.y[x] != button_down_at[x]) return;
        play_sound(CLICKS);
        if (button_reward[x] != 0) {
            obj.state[x]++;
            return;
        }
        mark_gone(x);
        object_clear(x);
        return;
    case BUTTON_IS_DOWN:
        if (button_s4_other_is_down(x)) obj.state[x]++;
        button_s4_sets_reward(x);
        return;
    default:                                                 /* it comes up */
        button_s4_sets_reward(x);
        hero_is_on(x, BUTTON_SIZE);
        obj.y[x]--;
        if ((u8)(obj.y[x] + SINKS_BY) != button_down_at[x]) return;
        obj.state[x] = BUTTON_IS_UP;
        obj.step[x] = 0;
    }
}

bool button_s4_other_is_down(u8 x)
{
    for (u8 other = PICKS_REWARD_1; other <= PICKS_REWARD_3; other++) {
        if (other != x && obj.state[other] == BUTTON_IS_DOWN) return true;
    }
    return false;
}

/* The last of the three does it for all. */
void button_s4_sets_reward(u8 x)
{
    if (x != PICKS_REWARD_3 || button_reward[x] == 0) return;
    u8 down = PICKS_REWARD_1;
    while (obj.state[down] != BUTTON_IS_DOWN) {
        if (++down > PICKS_REWARD_3) return;
    }
    for (u8 bone = DRAGON_FROM; bone != DRAGON_END && obj.kind[bone] != 0; bone++) {
        obj.param[bone] = button_reward[down];
    }
}

/* ---- the hidden one: a fleaman sits on it. Struck by a weapon it slides up, and is then the stairs that fall there
 * ---- */

void button_s4_hidden_works(u8 x)
{
    enum { HIT_BY_WEAPON = 5, UP_AT = 0x58, FALLING_STAIRS = 0xAF };

    switch (obj.state[x]) {
    case 0:
        button_s4_set_up(x);
        obj.box_y[x] = -16;
        return;
    case 1:
        if (obj.hit_by[x] < HIT_BY_WEAPON) return;
        play_sound(SLIDES);
        obj.state[x]++;
        return;
    }
    if ((game.frame & 3) != 0) return;
    if (obj.y[x] != UP_AT) {
        obj.y[x]--;
        return;
    }
    obj.kind[x] = FALLING_STAIRS;
    obj.state[x] = 0;
    obj.step[x] = 0;
}

/* ---- the floor switches: once down they stay so, also when the hero comes back ---- */

enum { FLOOR_SWITCH_SINKS = 2 };                             /* a state; 1: it waits, 3: it is down */

#define switch_starts obj.param                              /* the slot of what it sets off (an arrow), or 0 */
#define switch_down_at obj.timer
#define switch_sinks_for obj.v1                              /* frames */

void floor_switch_s4_works(u8 x)
{
    u8 byte;

    switch (obj.state[x]) {
    case 0: {
        object_set_up(x, NULL);
        switch_down_at[x] = obj.y[x] + SINKS_BY;
        obj.sheet[x] = SWITCH_SHEET;
        obj.picture[x] = 0x34;
        switch_sinks_for[x] = SINKS_BY;
        u8 bit = bit_of_number(obj.number[x] + 1, &byte);
        if (!(room_list.gone[byte] & bit)) return;
        obj.y[x] = switch_down_at[x];
        obj.state[x] += 2;
        return;
    }
    case 1:
        floor_switch_s4_waits(x);
        return;
    case FLOOR_SWITCH_SINKS:
        if ((s8)--switch_sinks_for[x] >= 0) {
            floor_switch_s4_sinks(x);
            return;
        }
        if (switch_starts[x] != 0) obj.state[switch_starts[x]]++;
        obj.state[x]++;
        play_sound(CLICKS);
        floor_switch_s4_stays_down(x);
    }
}

void floor_switch_s4_waits(u8 x)
{
    if (hero_steps_on(x, FLOOR_SWITCH_SIZE)) obj.state[x]++;
}

void floor_switch_s4_sinks(u8 x)
{
    obj.y[x]++;
    hero_is_on(x, FLOOR_SWITCH_SIZE);
}

/* Its own number is still there, or the switch itself would be gone. */
void floor_switch_s4_stays_down(u8 x)
{
    mark_number_gone(obj.number[x] + 1);
}
