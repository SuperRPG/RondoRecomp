/* What comes flying at the hero in stage 7, one after another for as long as they are there: over the crumbling
 * bridge the big bats, one in four of which carries a sword and lets it fall when it is beaten, and in the clock
 * tower, between the wheels, the medusa heads. */
#include "objects.h"

enum { SWORD_BAT = 0x2C, BAT_SWORD, MEDUSA_HEAD = 0x55 };    /* kinds */
enum { PAST_RIGHT = 0x0110, PAST_LEFT = -0x0010 };           /* where they come in, just past the screen */

/* Up and down in waves on its way: `height` is the speed in the middle of a wave. */
static void sways(u8 x, u16 height, u8 angle)
{
    SET16(tmp[0], height);
    cosine_times(angle);
    set_speed_y(x, PTR(arg[4]));
}

/* ---- who sends them: an invisible object, on the bridge (obj.param 0) and in the tower ---- */

#define next_in obj.timer                                    /* frames */
#define bats_sent obj.v1

/* The bridge is crossed from right to left. At its left end the hero can't get past the door. */
void bridge_end_holds_hero(void)
{
    enum { AT_THE_DOOR = 0x36 };
    if (layers.x_page[0] == 1 && obj.x[HERO] < AT_THE_DOOR) obj.x[HERO] = AT_THE_DOOR;
}

static bool free_slot(u8 first, u8 *slot)
{
    enum { END = 0x20 };
    for (*slot = first; *slot < END; ++*slot) {
        if (obj.kind[*slot] == 0) return true;
    }
    return false;
}

/* (In the tower too there has to be room for another bat.) */
void bats_or_medusas_come(u8 x)
{
    enum { BATS = 0x1A, MEDUSA_HEADS = 0x11 };               /* slots */
    enum { BRIDGE_ENDS = 0x01A0, BRIDGE_STARTS = 0x0920 };   /* no bats at either end */
    enum { TWO_SCREENS = 2, LOW_IN_SCREEN = 0xD0 };          /* where in the tower there are no medusa heads */
    enum { MEDUSA_TILES = 0x8D };
    bool in_tower = obj.param[x] != 0;
    u8 bat, head;

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        return;
    case 1:
        if (in_tower) tiles_put(MEDUSA_TILES, 3);
        obj.state[x]++;
        return;
    }
    if (!in_tower) bridge_end_holds_hero();
    if (next_in[x] != 0) {
        next_in[x]--;
        return;
    }
    if (!free_slot(BATS, &bat)) return;
    if (in_tower) {
        if (layers.y_page[0] >= TWO_SCREENS || layers.y[0] >= LOW_IN_SCREEN) return;
        if (!free_slot(MEDUSA_HEADS, &head)) return;
        object_clear(head);
        object_make(MEDUSA_HEAD, x, head);
        next_in[x] = 0xD0;
        return;
    }
    u16 camera = layers.x_page[0] << 8 | layers.x[0];
    if (camera < BRIDGE_ENDS || camera >= BRIDGE_STARTS) return;
    object_make(SWORD_BAT, x, bat);
    obj.param[bat] = bats_sent[x]++;
    random_next(NULL);
    next_in[x] = (game.random & 0x3F) + 0x80;
}

/* ---- the bat: it flies in waves, and now and then stays where it is for a moment ---- */

#define bat_wave obj.timer
#define hovers_for obj.v1                                    /* frames */

void sword_bat_works(u8 x)
{
    /* 0 sword_bat_set_up, 1 sword_bat_flies, 2 sword_bat_hovers */
    run_nth(0xB1D8, obj.state[x], x);
}

/* Most come from behind, faster than the hero runs. Three in four of every fourth one wait ahead, nearly still, and
 * the hero runs into them. */
void sword_bat_set_up(u8 x)
{
    u8 sword;

    object_set_up(x, NULL);
    obj.box_y[x] = 4;
    obj.v2[x] = 0xF0;
    bool ahead = false;
    if ((obj.param[x] & 3) == 0) {
        random_next(NULL);
        ahead = (game.random & 3) != 0;
    }
    if (ahead) obj.left[x] = 1;
    set_x(x, ahead ? PAST_LEFT : PAST_RIGHT);
    from_the_edge(x);
    set_speed_x(x, ahead ? 0x0010 : -0x01C0);
    set_y(x, AT_Y(HERO) - 16);

    random_next(NULL);
    if ((game.random & 3) != 0 || !free_slot_from_30(&sword, NULL)) return;
    object_make(BAT_SWORD, x, sword);
    obj.left[sword] = obj.left[x];
    obj.timer[sword] = x;
}

void sword_bat_flies(u8 x)
{
    bool now;

    animate(x, 0xB298);
    sways(x, 0x0100, bat_wave[x]);
    object_moves(x);
    bat_wave[x] += 2;
    random_next(&now);
    if (!now) return;
    random_next(NULL);
    hovers_for[x] = (game.random & 0x1F) + 8;
    obj.state[x]++;
}

void sword_bat_hovers(u8 x)
{
    animate(x, 0xB2D9);
    sways(x, 0x0100, bat_wave[x]);
    object_moves_y(x);
    bat_wave[x] += 2;
    if (--hovers_for[x] == 0) obj.state[x]--;
}

/* ---- the sword ---- */

#define carried_by obj.timer                                 /* the bat's slot */

/* The same instructions at the same address are the giant eye's of stage 3' (giant_eye.c), whose table has other
 * states. */
void sword_or_giant_eye_works(u8 x)
{
    /* 0 bat_sword_set_up, 1 bat_sword_hangs, 2 bat_sword_falls; the eye: 0 giant_eye_set_up and seven more */
    run_nth(0xB2F4, obj.state[x], x);
}

void bat_sword_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.box_y[x] = 0x23;
}

/* It is gone with a bat that has left the screen; one that has been beaten has turned into something else. */
void bat_sword_hangs(u8 x)
{
    u8 bat = carried_by[x];
    copy_place(bat, x);
    if (obj.kind[bat] == 0) object_clear(x);
    else if (obj.kind[bat] != SWORD_BAT) obj.state[x]++;
}

void bat_sword_falls(u8 x)
{
    gravity_to_limit(x);
    object_moves_y(x);
}

/* ---- the medusa head: across the screen in high waves, from the side the hero is further from ---- */

#define head_wave obj.timer
#define head_wave_part obj.v1

void medusa_head_s7_works(u8 x)
{
    enum { PICTURES = 0xCA52, LOOKS_UP = 2 };                /* what is added to a picture on the way up */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        set_y(x, AT_Y(HERO) + 12);
        bool from_right = obj.x[HERO] < 0x80;
        if (!from_right) obj.left[x] = 1;
        set_x(x, from_right ? PAST_RIGHT : PAST_LEFT);
        from_the_edge(x);
        set_speed_x(x, from_right ? -0x0120 : 0x0120);
        return;
    }
    if (animate(x, PICTURES) && (s8)obj.speed_y[x] < 0) obj.picture[x] += LOOKS_UP;
    object_moves_x(x);
    sways(x, 0x0240, head_wave[x]);
    object_moves_y(x);
    add_pair(&head_wave[x], &head_wave_part[x], 0x0280);
}
