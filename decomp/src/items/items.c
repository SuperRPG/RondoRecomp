/* Candles, and what comes out of them and of beaten enemies: hearts, money bags, food, the rosary, subweapons and
 * extra lives; and the small numbers that show what a money bag was worth.
 *
 * An item can't be taken for the first moment, falls to the floor (a small heart sways down like a leaf), lies there
 * for a few seconds, flickers and is gone. What each does for the hero who takes it is item_is_taken's. */
#include "objects.h"

enum { BIG_HEART = 0x84, GLITTERING_MONEY = 0x88, EXTRA_LIFE = 0x93, FLAME = 0x9B };
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on; below, the hero */
enum { WHITE = 0x86 };                                       /* colors all white */
enum { ON_FLOOR = 1, IN_WATER = 0x10 };                       /* arg[3], from probe_level */
enum { ROSARY = 2 };                                         /* game.wiped_out */

#define cannot_be_hit obj.v11                                /* for so many frames */
#define item_picture obj.v1                                  /* obj.picture is 0 while it flickers */
#define heart_angle obj.v2
#define heart_angle_part obj.v3

/* It turns into the item in it (its parameter), and a flame goes up in its place. */
void candle_works(u8 x)
{
    u8 flame;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = 1;
        return;
    }
    animate(x, 0xA365);
    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    mark_gone(x);
    obj.kind[x] = obj.param[x];
    cannot_be_hit[x] = 0x10;
    obj.state[x] = 0;
    if (free_slot_from_50(&flame)) object_make(FLAME, x, flame);
}

/* The last frames: shown two frames of four, then gone. */
static void flickers(u8 x)
{
    if (--obj.timer[x] == 0) {
        object_clear(x);
        return;
    }
    obj.picture[x] = obj.timer[x] & 2 ? item_picture[x] : 0;
}

/* ---- the small heart ---- */

void heart_works(u8 x)
{
    item_may_be_taken(x);
    /* 0 heart_set_up, 1 item_comes_out, 2 heart_sways_down, 3 heart_lies, 4 heart_flickers, 5 item_is_taken */
    run_nth(0xA45E, obj.state[x], x);
}

void heart_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.behind[x] = obj.behind[HERO];
    obj.box_w[x] = 4;
    obj.box_h[x] = 4;
    item_picture[x] = 4;
    obj.timer[x] = 0x60;
}

void heart_sways_down(u8 x)
{
    object_moves(x);
    arg[4] = 0;
    probe_level(1, x);
    if (arg[3] & ON_FLOOR) obj.state[x]++;
    if (!(arg[3] & IN_WATER)) heart_sways(x);
}

void heart_sways(u8 x)
{
    SET16(tmp[0], 0x0100);
    cosine_times(heart_angle[x]);
    set_speed_x(x, PTR(arg[4]));
    set_speed_y(x, 0x0080);
    add_pair(&heart_angle[x], &heart_angle_part[x], 0x0280);
}

void heart_lies(u8 x)
{
    heart_keeps_falling(x);
    if (--obj.timer[x] != 0) return;
    obj.timer[x] = 0x40;
    obj.state[x]++;
}

/* The floor may go away under it. In water it goes straight down. */
void heart_keeps_falling(u8 x)
{
    if (obj.y_page[x] != 0) return;
    arg[4] = 0;
    probe_level(1, x);
    if (arg[3] & IN_WATER) {
        object_moves_y(x);
    } else if (!(arg[3] & ON_FLOOR)) {
        object_moves(x);
        heart_sways(x);
    }
}

void heart_flickers(u8 x)
{
    heart_keeps_falling(x);
    flickers(x);
}

/* ---- all the others ---- */

void item_works(u8 x)
{
    item_glitters(x);
    item_may_be_taken(x);
    item_flashes(x);
    /* 0 item_set_up, 1 item_comes_out, 2 item_falls, 3 item_lies, 4 item_flickers, 5 item_is_taken,
       6 item_rosary_ends */
    run_nth(0xA71E, obj.state[x], x);
}

void item_glitters(u8 x)
{
    if (obj.kind[x] != GLITTERING_MONEY) return;
    animate(x, 0xA745);
    item_picture[x] = obj.picture[x];
}

/* A subweapon the hero has just dropped for another blinks as long as it can't be taken back. */
void item_flashes(u8 x)
{
    obj.palette[x] = cannot_be_hit[x] >= 0x18 && !(game.frame & 2) ? WHITE : 0;
}

/* An extra life that was taken before, and the subweapon the hero has already, are a big heart instead. */
void item_set_up(u8 x)
{
    if (obj.kind[x] == EXTRA_LIFE && game.life_taken != 0) obj.kind[x] = BIG_HEART;
    if (obj.kind[x] == rd(0xA668 + game.subweapon)) obj.kind[x] = BIG_HEART;
    object_set_up(x, NULL);
    obj.behind[x] = obj.behind[HERO];
    item_picture[x] = rd(0xA79E + (u8)((obj.kind[x] - BIG_HEART << 1) + game.character));
}

void item_falls(u8 x)
{
    if (!fall_and_probe(0, x, NULL)) return;
    obj.timer[x] = 0xF0;
    obj.state[x]++;
}

void item_lies(u8 x)
{
    if (obj.y_page[x] == 0) fall_and_probe(0, x, NULL);
    if (--obj.timer[x] != 0) return;
    obj.timer[x] = 0x50;
    obj.state[x]++;
}

void item_flickers(u8 x)
{
    if (obj.y_page[x] == 0) fall_and_probe(0, x, NULL);
    flickers(x);
}

/* The rosary's white flash is over. */
void item_rosary_ends(u8 x)
{
    game.wiped_out &= ~ROSARY;
    if (--obj.timer[x] != 0) return;
    game.rosary = 0;
    object_clear(x);
}

/* ---- the number over a money bag that was taken: obj.timer says which of the five ---- */

void score_number_works(u8 x)
{
    /* 0 score_number_set_up, 1 score_number_rises, 2 object_ends_after_v1 */
    run_nth(0xA9A2, obj.state[x], x);
}

void score_number_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = 0;
    SET16(tmp[0], nth(0xA9E1, obj.timer[x]));
    if (score_add_two_bytes()) hero_gets_life();
    obj.picture[x] = rd(0xA9DC + obj.timer[x]);
    obj.v1[x] = 0x18;
    set_speed_y(x, -0x0200);
}

void score_number_rises(u8 x)
{
    object_moves_y(x);
    if (--obj.v1[x] != 0) return;
    obj.v1[x] = 0x10;
    obj.state[x]++;
}
