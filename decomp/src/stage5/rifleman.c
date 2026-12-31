/* The skeleton in a purple robe that kneels at the end of a corridor with a rifle. Once the hero has come near it
 * shoots, again and again. A shot is there for two frames only, a line across the screen that hits at once. */
#include "objects.h"

enum { SMALL_FLAMES = 0x9C, SHOT = 0xBA };                   /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FLICKERS = 0x10 };                                    /* obj.palette */
enum { BURNS = 3 };                                          /* its last state */

/* ---- the rifleman; obj.param: 1 if it faces right ---- */

void rifleman_works(u8 x)
{
    rifleman_dies_when_beaten(x);
    /* 0 rifleman_set_up, 1 rifleman_waits, 2 rifleman_shoots, 3 rifleman_burns */
    run_nth(0xC29A, obj.state[x], x);
}

void rifleman_dies_when_beaten(u8 x)
{
    enum { COLLAPSED = 0xAA };                               /* a picture */

    if (!(obj.traits[x] & DEAD) || obj.state[x] >= BURNS) return;
    obj.timer[x] = 0x40;
    obj.picture[x] = COLLAPSED;
    obj.state[x] = BURNS;
    obj.side[x] = 0;
}

void rifleman_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = obj.param[x];
}

void rifleman_waits(u8 x)
{
    if (distance_x(x, NULL) < 0x70 && distance_y(x) < 0x30) obj.state[x]++;
}

/* For good: it never stops. The shot goes into the slot behind its own. */
void rifleman_shoots(u8 x)
{
    enum { FIRES = 0xAB };                                   /* a picture */

    if (!animate(x, 0xC30A) || obj.picture[x] != FIRES) return;
    play_sound(0x27);
    u8 shot = x + 1;
    object_clear(shot);
    object_make(SHOT, x, shot);
    obj.left[shot] = obj.left[x];
}

void rifleman_burns(u8 x)
{
    u8 flames;

    obj.palette[x] = FLICKERS;
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    if ((game.frame & 0x0F) != 0 || !free_slot_from_30(&flames, NULL)) return;
    object_make(SMALL_FLAMES, x, flames);
    random_next(NULL);
    obj.speed_x[flames] = (game.random & 0x0F) - 8;
    random_next(NULL);
    obj.speed_y[flames] = (game.random & 0x0F) - 0x10;
    object_moves(flames);
}

/* ---- the shot: none if the hero is behind the rifleman ---- */

void rifle_shot_works(u8 x)
{
    if (obj.state[x] != 0) {
        if (--obj.timer[x] == 0) object_clear(x);
        return;
    }
    if ((way_to_hero(x) & 1) != obj.left[x]) {
        object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xC3E0 + obj.left[x]);               /* from the rifleman to the shot's middle */
    obj.speed_y[x] = -10;
    object_moves(x);
    obj.timer[x] = 2;
}
