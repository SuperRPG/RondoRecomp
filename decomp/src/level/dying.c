/* The hero dies (PLAY_HERO_DIES): they fall at once or are out of the picture already, everything else goes on at a
 * quarter of its speed, the music stops, and after a while the stage goes on from the room it says in
 * game.room_before, with a life less. Without one it is over. */
#include "rooms.h"

enum { NONE_LEFT = 0x80 };                                   /* game.step: GAME OVER comes */
enum { TAKES_LIFE = 2, WAITS };                              /* game.substep */
enum { A_WHILE = 0x60 };                                     /* frames */

static void works(void (*status)(void), u16 weapon_hits)
{
    enum { QUARTER = 3 };                                    /* game.slowed */
    game.frame++;
    status();
    if (game.substep != WAITS) {
        game.slowed = QUARTER;
        call_at(PLAY_BACKGROUND_MOVES);
        room_objects_work();
        weapons_hit_objects(weapon_hits);
        game.slowed = 0;
    }
    bank_in_actors();
    /* 0 dying_starts, 1 dying_until_down, 2 dying_stops_disc, 3 dying_waits, 4 dying_starts_over, 5 dying_out_of_room,
     * 6 dying_waits_before_end */
    call_at(nth(0x87C7, game.substep));
}

/* takes tmp[0], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9]; gives tmp[0xC] */
void dying_works(void)
{
    works(status_works, 0x9525);
}

/* takes tmp[0], tmp[2], tmp[3], tmp[4], tmp[8], tmp[9]; gives tmp[0xC] */
void dying_works_end(void)
{
    works(status_works_end, 0x9837);
}

void dying_starts(void)
{
    call_at(HERO_DIES);
    call_at(HERO_PICTURE_LOADS);
    next_substep();
}

void next_substep(void)
{
    game.substep++;
}

/* takes tmp[0] */
void dying_until_down(void)
{
    u8 picture = obj.picture[HERO];
    call_at(HERO_IS_DYING);
    if (picture != obj.picture[HERO]) call_at(HERO_PICTURE_LOADS);
    if (game.hero_is_down) next_substep();
}

/* The System Card's CD_PAUSE, until the drive has done it. */
void dying_stops_disc(void)
{
    dying_takes_life(card_8());
}

void dying_takes_life(u8 disc_fails)
{
    while (disc_fails != 0) disc_fails = card_8();
    if (game.lives == 0) {
        game.step = NONE_LEFT;
        return;
    }
    game.lives = bcd_sub(game.lives, 1, 1);
    dying_waits_a_while();
}

void dying_waits_a_while(void)
{
    scene_clock[0] = A_WHILE;
    game.substep++;
}

void dying_waits(void)
{
    if (--scene_clock[0] == 0) game.substep++;
}

/* Who fell out of the room needn't fall down any more. With no life left it takes a while all the same. */
void dying_out_of_room(void)
{
    if (game.lives == 0) dying_waits_a_while();
    else game.substep = TAKES_LIFE;
}

void dying_waits_before_end(void)
{
    if (--scene_clock[0] == 0) game.substep = TAKES_LIFE;
}

/* ---- and starts again ---- */

void dying_starts_over(void)
{
    enum { SECOND_AREA = 0x80 };                             /* game.stage */
    game.room = game.room_before;
    game.arrival = ARRIVES_ANEW;
    game.switches = 0;
    game.flags &= ~BOSS_BAR_SHOWN;
    if (game.stage & SECOND_AREA) dying_stops_disc_first();
    else dying_starts_room();
}

void dying_stops_disc_first(void)
{
    dying_disc_stopped(card_8());
}

/* The boss's music is the sound chip's. */
void dying_disc_stopped(u8 disc_fails)
{
    while (disc_fails != 0) disc_fails = card_8();
    game.flags |= CHIP_PLAYS;
    dying_starts_room();
}

/* A demo is over instead. */
void dying_starts_room(void)
{
    if (game.demo != 0) {
        game.step++;
        return;
    }
    game.raster = 0;
    game.dark_for = 2;
    game.phase = PLAY_STARTS;
}
