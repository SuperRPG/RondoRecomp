/* What an item does for the hero who takes it: hearts and gold are counted, a subweapon is changed for the one in
 * hand, which drops out, food heals, the rosary kills all that is in sight, the potion makes invisible for a
 * while, and there are extra lives. Items themselves are in items.c. */
#include "objects.h"

enum { SMALL_HEART = 0x83, MONEY = 0x85, SUBWEAPONS = 0x80, SCORE_NUMBER = 0x9F };               /* kinds */
enum { APPEARS = 1, IS_TAKEN = 5 };                          /* states: from the first on it can be taken */
enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 5 };             /* obj.hit_by */
enum { FLOOR = 1 };                                          /* probe_level: asked for, and found */
enum { STATUS_PUTS_LIVES = 0x9151, STATUS_PUTS_GOLD = 0x9181 };      /* the status bar's */
enum { TAKING = 0x0B };                                      /* the sound of it */
enum { FULL_HEALTH = 0x5C, FOOD = 0x28, MOST = 0x99 };       /* (the last in decimal) */
enum { ROSARY = 2 };                                         /* game.wiped_out */
enum { WORTH_FOOD = 3, WORTH_LIFE = 4 };                     /* which score number, after those of the money */

#define cannot_be_hit obj.v11                                /* for so many frames; nor taken */
#define item_picture obj.v1

/* ---- before it ---- */

/* Where there is ground already, nothing comes out. */
void item_comes_out(u8 x)
{
    if ((s8)obj.speed_y[x] >= 0) {
        arg[4] = 2;
        probe_level(FLOOR, x);
        if (arg[3] & FLOOR) {
            object_clear(x);
            return;
        }
    }
    obj.picture[x] = item_picture[x];
    obj.state[x]++;
}

void item_may_be_taken(u8 x)
{
    if (obj.state[x] < APPEARS || obj.state[x] >= IS_TAKEN) return;
    if (obj.hit_by[x] >= HERO_TOUCHES && obj.hit_by[x] < HERO_TOUCHES_END) obj.state[x] = IS_TAKEN;
}

void item_is_taken(u8 x)
{
    /* 0 and 1 item_gives_hearts, 2 to 5 item_gives_gold, 6 item_rosary_flashes, 7 item_gives_invisibility,
       8 item_gives_health, 9 to 15 item_gives_subweapon, 16 item_gives_life */
    run_nth(0xA56B, obj.kind[x] - SMALL_HEART, x);
}

/* It goes on as the number of points that rises there. */
static void becomes_number(u8 x, u8 which)
{
    obj.kind[x] = SCORE_NUMBER;
    obj.timer[x] = which;
    obj.state[x] = 0;
}

/* ---- hearts and gold ---- */

void item_gives_hearts(u8 x)
{
    u8 size = obj.kind[x] - SMALL_HEART;
    play_sound(rd(0xA5B0 + size));
    u8 had = game.hearts, more = rd(0xA5B2 + size);
    game.hearts = bcd_add_carry(had, more, 0) ? MOST : bcd_add(had, more, 0);
    call_at(STATUS_PUTS_GOLD);                               /* (which hasn't changed) */
    object_clear(x);
}

void item_gives_gold(u8 x)
{
    play_sound(TAKING);
    u8 size = obj.kind[x] - MONEY;
    u8 low = game.gold[0], high = game.gold[1], more = rd(0xA5EB + size);
    bool carry = bcd_add_carry(low, more, 0);
    game.gold[0] = bcd_add(low, more, 0);
    game.gold[1] = bcd_add(high, 0, carry);
    if (bcd_add_carry(high, 0, carry)) {
        game.gold[0] = MOST;
        game.gold[1] = MOST;
    }
    item_shows_number(x, size);
}

void item_shows_number(u8 x, u8 which)
{
    call_at(STATUS_PUTS_GOLD);
    becomes_number(x, which);
}

/* ---- a subweapon ---- */

void item_gives_subweapon(u8 x)
{
    play_sound(TAKING);
    u8 had = game.subweapon;
    hero.subweapon_unloaded = 1;
    game.subweapon = rd(0xA650 + (u8)(obj.kind[x] - SUBWEAPONS));
    u8 dropped = rd(0xA668 + had);
    if (dropped == 0) {
        object_clear(x);
        return;
    }
    /* the old one hops out of the hero */
    obj.kind[x] = dropped;
    obj.state[x] = 0;
    cannot_be_hit[x] = 0x60;
    copy_place(HERO, x);
    add_y(x, -8);
    set_speed_y(x, -0x0140);
    set_speed_x(x, rd16(0xA671 + (u8)(obj.left[HERO] << 1)));
}

/* ---- the others ---- */

/* The screen flashes, and what the rosary can kill dies. One at a time. */
void item_rosary_flashes(u8 x)
{
    if (game.rosary != 0) {
        object_clear(x);
        return;
    }
    game.rosary = 1;
    play_sound(0x50);
    colors_flash(0, 3);
    obj.timer[x] = 0x12;
    game.wiped_out |= ROSARY;
    obj.picture[x] = 0;
    obj.state[x]++;
}

void item_gives_invisibility(u8 x)
{
    play_sound(TAKING);
    hero.invisible = 0x80;
    object_clear(x);
}

/* For a hero in full health it is points. */
void item_gives_health(u8 x)
{
    if (game.health == FULL_HEALTH) {
        play_sound(TAKING);
        becomes_number(x, WORTH_FOOD);
        return;
    }
    game.health += FOOD;
    if (game.health >= FULL_HEALTH) game.health = FULL_HEALTH;
    object_clear(x);
}

void item_gives_life(u8 x)
{
    becomes_number(x, WORTH_LIFE);
    game.life_taken = 1;
    hero_gets_life();
}

/* Also for points. */
void hero_gets_life(void)
{
    play_sound(0x52);
    u8 had = game.lives;
    game.lives = bcd_add_carry(had, 1, 0) ? MOST : bcd_add(had, 1, 0);
    call_at(STATUS_PUTS_LIVES);
}
