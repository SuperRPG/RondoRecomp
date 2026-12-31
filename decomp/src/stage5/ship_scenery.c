/* What belongs to the rooms of stage 5 themselves: the ships far out in the harbor, the thorns on the door behind the
 * living painting, hatches, and objects nobody sees that load pictures, change the floor or stop the ship's rocking. */
#include "objects.h"

/* ---- in the harbor ---- */

/* A ship far out. obj.param is its picture. */
void distant_ship_works(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    obj.picture[x] = obj.param[x];
}

/* ---- the ways from room to room ---- */

/* A way out through the floor: an exit with a flat box. */
void low_exit_works(u8 x)
{
    exit_works(x);
    obj.box_h[x] = 4;
}

/* At the bow, where the way goes from the hold up to the deck: 64 tiles of the background become solid (obj.param says
 * how) on deck, with the hero behind the background from there on, and empty in the room below. */
void ship_tiles_set(u8 x)
{
    enum { SHAPES = 0x7E00, TILES = 0x40 };                  /* what the hero and all others find at each tile */
    enum { BEHIND_WITH_WEAPONS = 0xC0 };                     /* obj.behind[HERO] */

    u8 shape = obj.param[x];
    if (shape != 0) obj.behind[HERO] = BEHIND_WITH_WEAPONS;
    for (int n = 0; n < TILES; n++) wr(SHAPES + n, shape);
    mark_gone(x);
    object_clear(x);
}

/* At the way out behind the thorns: as the hero goes, the ship comes to rest when it is level, and stays so while the
 * next room comes. */
void ship_stops_rocking(u8 x)
{
    enum { WORKS_ON = 0x80 };                                /* obj.kind: the change of rooms doesn't wait for it */

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        return;
    case 1:
        if (game.exit == 0 || layers.rocking != 0) return;
        obj.kind[x] |= WORKS_ON;
        obj.state[x]++;
        tiles_put(0x83, 6);
        colors_animate(0x87, 5);
    }
    layers.rocking = 0;
}

/* In the bow: its tiles and colors are loaded anew when the hero comes back down from the deck, or starts there. */
void hold_pictures_come_back(u8 x)
{
    enum { ROOM_STARTS = 0 };                                /* game.phase */

    if (game.stage_flag == 0 && game.phase != ROOM_STARTS) return;
    tiles_put(0x88, 6);
    colors_animate(0x82, 5);
    object_clear(x);
}

/* On deck, for hold_pictures_come_back. */
void deck_is_reached(u8 x)
{
    game.stage_flag = 1;
    object_clear(x);
}

/* ---- the thorns: they burn when the painting (living_painting.c) is beaten and the hero comes ---- */

void thorns_work(u8 x)
{
    /* 0 scenery_stands, 1 thorns_wait_for_painting, 2 thorns_wait_for_hero, 3 thorns_burn */
    run_nth(0xD687, obj.state[x], x);
}

void thorns_wait_for_painting(u8 x)
{
    enum { PAINTING = 0x1E };                                /* its slot */
    if (obj.kind[PAINTING] == 0) obj.state[x]++;
}

void thorns_wait_for_hero(u8 x)
{
    enum { FLICKERS = 0x10 };                                /* obj.palette */

    if (distance_x(x, NULL) >= 0x50) return;
    obj.state[x]++;
    obj.timer[x] = 0x80;
    obj.palette[x] = FLICKERS;
}

/* In flames all over; then the door can be opened. */
void thorns_burn(u8 x)
{
    enum { FLAMES = 0x9B };                                  /* a kind */
    u8 flames;

    if (--obj.timer[x] == 0) {
        colors_animate(0x81, 5);
        mark_gone(x);
        game.doors_locked = 0;
        object_clear(x);
        return;
    }
    if ((game.frame & 7) == 0) play_sound(0x15);
    if (!free_slot_from_30(&flames, NULL)) return;
    object_make(FLAMES, x, flames);
    random_next(NULL);
    obj.speed_y[flames] = (game.random & 0x3F) - 0x20;
    random_next(NULL);
    obj.speed_x[flames] = (game.random & 0x0F) - 0x18;
    object_moves_y(flames);
    object_moves_x(flames);
}
