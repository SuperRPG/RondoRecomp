/* The ways through stage 1, and what has to do with them: the end of the village street, the exits, the walls that
 * break and what that opens, the waterfalls the hero walks behind, and the board they can read. */
#include "objects.h"
#include "../level/rooms.h"

enum { THROUGH_A_DOOR = 3 };                                 /* game.leaving */
enum { EXIT_DONE = 0x80 };                                   /* game.exit */
enum { STANDS_AND_LOOKS = 2 };                               /* hero.in_scene */
enum { RIGHT = 0x20, UP = 0x10 };                            /* the pad */

/* ---- on to the next part ---- */

/* The village street: where it ends the hero walks on alone, and everyone else is gone. */
void village_end_works(u8 x)
{
    /* 0 object_set_up_only, 1 village_end_waits, 2 village_end_leads_hero */
    run_nth(0xB237, obj.state[x], x);
}

void village_end_waits(u8 x)
{
    enum { END = 3 };                                        /* the last screen of the street */
    enum { SKELETONS_COME = 0x41 };                          /* slot (skeletons_s1.c) */

    if (layers.x_page[0] < END) return;
    object_clear(SKELETONS_COME);
    game.frame = 0;
    obj.timer[x] = 0x5B;
    game.wiped_out |= 2;
    game.cannot_pause = 1;
    obj.state[x]++;
}

void village_end_leads_hero(u8 x)
{
    game.frame = 0;
    hero_is_led(4, RIGHT);
    hero.in_scene = STANDS_AND_LOOKS;
    if (--obj.timer[x] != 0) return;
    game.exit = EXIT_DONE;
    game.leaving = THROUGH_A_DOOR;
    game.wiped_out = 0;
}

/* The same, standing still while the picture goes dark. No room of the game has it. */
void hero_waits_for_darkness(u8 x)
{
    enum { WAITS = 1 };
    enum { FADES = 5, FADE_IS_ON = 0x80 };                   /* a slot of colors, and its number then */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.state[x] == WAITS) {
        if (colors.number[FADES] != FADE_IS_ON) return;
        game.cannot_pause = 1;
        obj.state[x]++;
    }
    game.frame = 0;
    hero_is_led(4, 0);
    hero.in_scene = STANDS_AND_LOOKS;
    if (colors.number[FADES] != 0) return;
    game.exit = EXIT_DONE;
    game.leaving = THROUGH_A_DOOR;
}

/* The way out at the end of the golem's street, where the hero touches it. */
void town_exit_works(u8 x)
{
    enum { FADE_MUSIC = 0x0C };                              /* for the CD */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (!((game.doors_locked ^ 1) & hero.goes_out)) return;
    if (obj.hit_by[x] == 0 || obj.hit_by[x] >= 3) return;    /* 1 and 2: with their body */
    game.exit = obj.param[x] | EXIT_DONE;
    game.leaving = THROUGH_A_DOOR;
    card_15(FADE_MUSIC);
}

/* ---- the water ---- */

/* From now on the hero is drawn behind the falling water. */
void waterfall_hides_hero(u8 x)
{
    object_set_up(x, NULL);
    obj.behind[HERO] = 0xC0;
    mark_gone(x);
}

/* ---- walls that break ---- */

enum { LAST_WALL = 8 };                                      /* its bit in game.switches */

/* One of them broken, the room goes on behind it: on to the left for the last wall, else to the right. */
void broken_wall_opens_room(u8 x)
{
    if (obj.state[x] == 0) object_set_up(x, NULL);
    if (obj.timer[x] != 0) return;
    u8 broken = game.switches & obj.param[x];
    if (broken == 0) return;
    if (broken == LAST_WALL) layers.first_page[0] = 1;
    else layers.last_page = 3;
    obj.timer[x]++;
    game.flags |= VIEW_CENTERS;
    mark_gone(x);
}

/* The stairs, whose slot the parameter tells, then lead to another room: 8. */
void broken_wall_changes_exit(u8 x)
{
    enum { ROOM = 8 };

    if (obj.state[x] == 0) object_set_up(x, NULL);
    if (obj.timer[x] != 0 || !(game.switches & LAST_WALL)) return;
    u8 stairs = obj.param[x];
    obj.param[stairs] = (obj.param[stairs] & 0xF0) | ROOM;
    obj.timer[x]++;
}

/* Once the door in the slot of its parameter opens, what is behind it can be seen: its colors come. */
void open_door_lets_light_in(u8 x)
{
    enum { OPENS = 2 };                                      /* the door's state */
    enum { BY_PART_AND_HERO = 0x9C1A };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.state[obj.param[x]] < OPENS) return;
    u8 part = game.part + 1;
    colors_animate(rd(BY_PART_AND_HERO + (u8)((u8)(part << 1) + game.character + (part >> 7))), 8);
    mark_gone(x);
}

/* A wall as in scenery/breakable.c, with records and a sound of this stage; drops of water fly. */
#define wall_hits obj.timer
#define wall_record obj.v1                                   /* 16 bytes for each */

static u8 of_wall(u8 x, u8 what)
{
    enum { RECORDS = 0xB07E };
    return rd(RECORDS + what + wall_record[x]);
}
enum { HITS, BOX_W, BOX_H, PICTURE, BREAKS_BY, BECOMES, MOVES };

static void wall_is_drawn(u8 x, u8 hits)
{
    draw_picture(of_wall(x, PICTURE) + hits, 0);
}

void town_wall_works(u8 x)
{
    enum { HARMS = 0xB0DE };                                 /* for each way of breaking a row: which hits count */

    if (obj.state[x] == 0) {
        if (game.switches & switch_bit(obj.param[x])) {
            object_clear(x);
            return;
        }
        object_set_up(x, NULL);
        wall_record[x] = obj.param[x] << 4;
        obj.box_w[x] = of_wall(x, BOX_W);
        obj.box_h[x] = of_wall(x, BOX_H);
        wall_is_drawn(x, wall_hits[x]);
        return;
    }
    if ((SEEN_PAGE(x) | obj.y_page[x]) != 0) wall_is_drawn(x, wall_hits[x]);
    if (rd(HARMS + (u8)((of_wall(x, BREAKS_BY) << 4) + obj.hit_by[x])) == 0) return;
    obj.v11[x] = 0x18;                                       /* frames until it can be hit again */
    wall_is_drawn(x, wall_hits[x] + 1);
    play_sound(0x7F);
    hero_splash_drops(1, x);
    if (++wall_hits[x] < of_wall(x, HITS)) {                 /* the next piece is somewhere else */
        u8 moves = MOVES + ((wall_hits[x] - 1) << 1);
        obj.speed_x[x] = of_wall(x, moves);
        obj.speed_y[x] = of_wall(x, moves + 1);
        object_moves(x);
        return;
    }
    game.switches |= switch_bit(obj.param[x]);
    obj.kind[x] = of_wall(x, BECOMES);
    obj.state[x] = 0;
    obj.speed_x[x] = 0;
    obj.speed_y[x] = 0;
}

/* ---- the board ---- */

/* When the hero stands before it and UP is pressed, a speech bubble comes up over them with the town's name in it. */
void sign_works(u8 x)
{
    enum { READS_AT = 0xAA, FROM = 0xCC, TO = 0xD4 };        /* on the screen */
    bool ended;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        return;
    }
    if (obj.step[x] == 0) {
        bool before_it = obj.y[HERO] == READS_AT && obj.x[HERO] >= FROM && obj.x[HERO] < TO;
        if (!before_it || !(game.pressed & UP)) return;
        obj.step[x]++;
        obj.anim_at[x] = 0;
        obj.anim_wait[x] = 0;
        obj.x[x] = obj.x[HERO];
        obj.y[x] = obj.y[HERO] - 0x28;
        return;
    }
    hero_is_led(0xC0, UP);                                   /* they look up at it */
    SET16(arg[0], 0xD443);
    bool next_picture = animate_step(x, NULL, &ended);
    if (ended) {
        obj.step[x] = 0;
        obj.picture[x] = 0;
        obj.v1[HERO] = 0;
        return;
    }
    if (next_picture) play_sound(0x3B);
}
