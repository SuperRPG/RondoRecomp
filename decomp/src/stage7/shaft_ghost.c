/* Shaft's ghost, the boss at the end of Stage 7. Over a golden bowl a fire burns; it goes out, and a cloak floats
 * down from there, swaying to and fro. It lies on the floor for a moment, then stands up, and the ghost is in it.
 *
 * He keeps to one side of the hall, flies about there, and sends black bats that take shape somewhere in the air and
 * dive at the hero, faster and faster. From time to time he goes up, wrapped in smoke, and calls a beast: on the
 * right the bones of the wyvern, on the left the skull of the behemoth (ghost_beasts.c). A hit makes him leap over to
 * the other side. Beaten, he lets a crystal ball fall, goes dark and dissolves, and becomes the orb (orb_s7.c). */
#include "shaft_ghost.h"
#include "../level/rooms.h"

enum { SMOKE = 0x22, BAT = 0x28, STAGE_ORB, CRYSTAL = 0x2B, CRYSTAL_PIECE, SPARK_FLAMES = 0x9B };        /* kinds */
enum { FLIES_ABOUT = 2, CALLS_BEAST, CHANGES_SIDES, DIES };  /* his states */
enum { CLOAK_LIES = 7 };                                     /* a step of coming */

#define ghost_waits obj.timer                                /* frames */
#define ghost_angle obj.v1                                   /* the way he flies, */
#define ghost_speed obj.v2                                   /* and how fast */
#define ghost_speed_part obj.v3
#define ghost_place obj.v4                                   /* 0, 1: right, below and above; 2, 3: left */
#define ghost_clock obj.v6                                   /* counts all frames */
#define ghost_calls_in obj.v7                                /* so many frames of flying about */
#define ghost_burns_for obj.v9                               /* frames after a hit; no other hit counts then */
#define ghost_next_bat obj.hit                               /* in so many frames */
#define dot_to_go obj.weapon                                 /* as he dissolves */
#define cells_from spare[0]                                    /* of his picture, in video RAM: which may lose dots */
#define cells_to spare[1]
enum { OTHER_SIDE = 2 };                                     /* of ghost_place */

void shaft_ghost_works(u8 x)
{
    ghost_clock[x]++;
    shaft_ghost_sends_bats(x);
    shaft_ghost_minds_hits(x);
    shaft_ghost_dies_when_beaten(x);
    /* 0 shaft_ghost_set_up, 1 shaft_ghost_comes, 2 shaft_ghost_flies_about, 3 shaft_ghost_summons,
     * 4 shaft_ghost_changes_sides, 5 shaft_ghost_dies */
    run_nth(0xB169, obj.state[x], x);
}

void shaft_ghost_sends_bats(u8 x)
{
    u8 bat;

    if (obj.state[x] != FLIES_ABOUT) return;
    if (ghost_next_bat[x] != 0) {
        ghost_next_bat[x]--;
        return;
    }
    ghost_next_bat[x] = 0x22;
    if (free_slot_from_30(&bat, NULL)) object_make(BAT, x, bat);
}

void shaft_ghost_minds_hits(u8 x)
{
    if (ghost_burns_for[x] != 0) {
        shaft_ghost_sheds_flames(x);
        ghost_burns_for[x]--;
        return;
    }
    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    ghost_burns_for[x] = 0x10;
    play_sound(0x8D);
    if (obj.state[x] == FLIES_ABOUT) changes_to(x, CHANGES_SIDES);
}

void shaft_ghost_sheds_flames(u8 x)
{
    u8 flame;

    if ((ghost_clock[x] & 7) != 0 || !free_slot_from_30(&flame, NULL)) return;
    object_make(FLAMES, x, flame);
    obj.speed_x[flame] = chance(32) - 0x10;
    obj.speed_y[flame] = chance(32) - 0x20;
    object_moves(flame);
    play_sound(0x13);
}

void shaft_ghost_dies_when_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= DIES) return;
    changes_to(x, DIES);
    obj.side[x] = 0;
}

void shaft_ghost_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.behind[x] = 0x80;
    set_speed_y(x, -0x0180);
    ghost_calls_in[x] = 0xE0;
}

/* ---- he comes ---- */

void shaft_ghost_comes(u8 x)
{
    /* 0 shaft_ghost_waits_for_view, 1 shaft_ghost_lights_bowl, 2 shaft_ghost_fire_goes_out,
     * 3 shaft_ghost_waits_in_bowl, 4 shaft_ghost_cloak_rises, 5 shaft_ghost_cloak_sways,
     * 6 shaft_ghost_cloak_sways_back, 7 shaft_ghost_cloak_lies, 8 shaft_ghost_stands_up, 9 shaft_ghost_brings_light */
    run_nth(0xB238, obj.step[x], x);
}

/* Until all of the hall can be seen. Whatever else there was is gone. */
void shaft_ghost_waits_for_view(u8 x)
{
    if ((layers.x_page[0] | layers.x[0]) != 0) return;
    for (u8 slot = GHOST + 1; slot < 0x4F; slot++) object_clear(slot);
    ghost_waits[x] = 0x60;
    obj.step[x]++;
}

void shaft_ghost_lights_bowl(u8 x)
{
    if (--ghost_waits[x] != 0) return;
    colors_animate(0x82, 5);
    obj.step[x]++;
    play_sound(0x25);
}

void shaft_ghost_fire_goes_out(u8 x)
{
    if (!animation_ended(x, 0xB2A7)) {
        object_moves_y(x);
        return;
    }
    obj.x[x] = 0x7C;
    set_y(x, 0x0026);
    obj.picture[x] = 0;
    ghost_waits[x] = 0x30;
    obj.step[x]++;
}

void shaft_ghost_waits_in_bowl(u8 x)
{
    if (--ghost_waits[x] != 0) return;
    obj.sheet[x] = 4;
    obj.palette[x] = 0x10;
    ghost_waits[x] = 0x40;
    set_speed_y(x, -0x0040);
    obj.step[x]++;
}

enum { CLOAK_FLUTTERS = 0xB36A };                            /* pictures */

void shaft_ghost_cloak_rises(u8 x)
{
    animate(x, CLOAK_FLUTTERS);
    object_moves_y(x);
    if (--ghost_waits[x] != 0) return;
    obj.behind[x] = 0;
    ghost_angle[x] = 0x40;                                   /* straight down */
    obj.step[x]++;
}

/* Down in a bow, `by` its angle in each frame. True when that is at its end; on the floor it stays, and the music
 * fades. */
static bool cloak_sways(u8 x, int by, u8 end)
{
    enum { ON_FLOOR = 0xB6 };

    animate(x, CLOAK_FLUTTERS);
    if (obj.y[x] >= ON_FLOOR) {
        game.flags |= MUSIC_IS_OVER;
        play_sound(CHIP_MUSIC_FADES);
        play_sound(0x72);
        obj.step[x] = CLOAK_LIES;
        obj.y[x] = ON_FLOOR;
        ghost_waits[x] = 0x20;
        return false;
    }
    set_speed_at(x, ghost_angle[x], 0x0120);
    object_moves(x);
    ghost_angle[x] += by;
    if (ghost_angle[x] != end) return false;
    ghost_angle[x] = 0x40;
    return true;
}

void shaft_ghost_cloak_sways(u8 x)
{
    if (cloak_sways(x, -2, 0xE0)) obj.step[x]++;
}

void shaft_ghost_cloak_sways_back(u8 x)
{
    if (cloak_sways(x, 2, 0xA0)) obj.step[x]--;
}

void shaft_ghost_cloak_lies(u8 x)
{
    obj.picture[x] = 1;
    if (--ghost_waits[x] != 0) return;
    obj.speed_x[x] = 0x12;
    obj.speed_y[x] = -0x20;
    object_moves(x);
    animation_starts(x);
    obj.picture[x] = 3;
    obj.step[x]++;
}

void shaft_ghost_stands_up(u8 x)
{
    if (!animation_ended(x, 0xB404)) return;
    ghost_waits[x] = 0x48;
    obj.step[x]++;
}

/* The hall's colors come up in five steps; then the fight begins, with its music and his bar. */
void shaft_ghost_brings_light(u8 x)
{
    enum { STEPS = 5, WHEN = 0xB42D, COLORS = 0xB432 };

    shaft_ghost_flies(x);
    if (--ghost_waits[x] == 0) {
        game.flags &= ~CHIP_PLAYS;
        game.flags &= ~MUSIC_IS_OVER;
        music_play_again();
        game.flags |= BOSS_BAR_SHOWN;
        ghost_angle[x] = 0;
        obj.side[x] = 2;
        obj.state[x]++;
        obj.step[x] = 0;
        return;
    }
    for (u8 n = 0; n < STEPS; n++) {
        if (ghost_waits[x] == rd(WHEN + n)) {
            colors_animate(rd(COLORS + n), 5);
            return;
        }
    }
}

/* ---- he flies about ---- */

void shaft_ghost_flies_about(u8 x)
{
    turns_to_hero(x);
    if (ghost_calls_in[x] != 0) {
        ghost_calls_in[x]--;
        shaft_ghost_flies(x);
        return;
    }
    ghost_calls_in[x] = 0xE0;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* After a point on his side of the hall, faster while it is ahead of him and slower while he has to turn: so he goes
 * round it in bows. */
void shaft_ghost_flies(u8 x)
{
    enum { POINTS = 0xB510 };                                /* across and down, by ghost_place */
    enum { AHEAD = 4, FASTEST = 0x01C0, SLOWEST = 0x0080, FASTER = 0x10 };

    animate(x, 0xB530);
    u16 speed = ghost_speed[x] << 8 | ghost_speed_part[x];
    set_speed_at(x, ghost_angle[x], speed);
    object_moves(x);

    u16 point = POINTS + (u8)(ghost_place[x] << 2);
    u8 wanted = angle_to_place(x, rd16(point), rd16(point + 2));
    ghost_angle[x] = turned(ghost_angle[x], wanted, 2) & 0xFE;
    if ((u8)(ghost_angle[x] - wanted + AHEAD) >= 2 * AHEAD) {
        if (speed >= SLOWEST) speed -= FASTER;
    } else if (ghost_speed[x] != 0 && ghost_speed_part[x] >= (u8)FASTEST) {
        speed = FASTEST;
    } else {
        speed += FASTER;
    }
    set_pair(&ghost_speed[x], &ghost_speed_part[x], speed);
}

/* To the other side of the hall in a bow over the hero, and there the beast is another one, and comes sooner. */
void shaft_ghost_changes_sides(u8 x)
{
    enum { LANDS_AT = 0x94 };

    if (obj.step[x] == 0) {
        obj.side[x] = 0;
        turns_to_hero(x);
        set_speed_x(x, nth(0xB619, obj.left[x]));
        set_speed_y(x, -0x0400);
        obj.step[x]++;
        return;
    }
    object_moves(x);
    add_speed_y(x, 0x20);
    if ((s8)obj.speed_y[x] < 0 || obj.y[x] < LANDS_AT) return;
    obj.y[x] = LANDS_AT;
    obj.side[x] = 2;
    obj.left[x] ^= 1;
    ghost_place[x] ^= OTHER_SIDE;
    ghost_calls_in[x] >>= 2;
    changes_to(x, FLIES_ABOUT);
}

/* ---- he calls a beast ---- */

void shaft_ghost_summons(u8 x)
{
    /* 0 shaft_ghost_calls_beast, 1 shaft_ghost_waits_for_beast */
    run_nth(0xB54B, obj.step[x], x);
}

/* While it is there he stays above. */
void shaft_ghost_calls_beast(u8 x)
{
    enum { BEASTS = 0xB56B };                                /* kinds, by ghost_place */

    make_in(BEAST, rd(BEASTS + ghost_place[x]), x);
    ghost_place[x]++;
    ghost_waits[x] = 0x40;
    obj.step[x]++;
}

void shaft_ghost_waits_for_beast(u8 x)
{
    shaft_ghost_smokes(x);
    shaft_ghost_flies(x);
    if (ghost_waits[x] != 0) {
        ghost_waits[x]--;
        return;
    }
    if (obj.kind[BEAST] != 0) return;
    ghost_place[x]--;
    changes_to(x, FLIES_ABOUT);
}

void shaft_ghost_smokes(u8 x)
{
    u8 smoke;

    if (ghost_waits[x] < 0x20 || (ghost_clock[x] & 1)) return;
    if (free_slot_from_30(&smoke, NULL)) object_make(SMOKE, x, smoke);
}

/* From somewhere around his head, up at one of four speeds. (One of four across, too, but it never moves that way.) */
void ghost_smoke_works(u8 x)
{
    if (obj.state[x] != 0) {
        if (animation_ended(x, 0xB763)) object_clear(x);
        else object_moves_y(x);
        return;
    }
    object_set_up(x, NULL);
    obj.palette[x] = 0x10;
    obj.speed_x[x] = chance(16) - 8;
    obj.speed_y[x] = chance(16) - 0x10;
    object_moves(x);
    set_speed_x(x, nth(0xB73F, chance(4)));
    set_speed_y(x, nth(0xB747, chance(4)));
    animation_starts(x);
}

/* ---- the bats ---- */

#define bat_speed_part obj.v1
#define bat_angle obj.v2
#define bat_speed obj.timer

void ghost_bat_works(u8 x)
{
    /* 0 ghost_bat_set_up, 1 ghost_bat_takes_shape, 2 ghost_bat_flies_at_hero */
    run_nth(0xBC06, obj.state[x], x);
}

/* Somewhere in the upper third of the hall. */
void ghost_bat_set_up(u8 x)
{
    object_set_up(x, NULL);
    u8 at = chance(128);
    set_x(x, (u8)(at + chance(64) + 0x20));
    set_y(x, chance(64) + 0x10);
}

void ghost_bat_takes_shape(u8 x)
{
    if (!animation_ended(x, 0xBC5C)) return;
    obj.side[x] = 2;
    bat_angle[x] = angle_to_hero(x);
    set_pair(&bat_speed[x], &bat_speed_part[x], 0x0080);
    obj.state[x]++;
}

/* Straight to where the hero was. */
void ghost_bat_flies_at_hero(u8 x)
{
    animate(x, 0xBC9A);
    set_speed_at(x, bat_angle[x], bat_speed[x] << 8 | bat_speed_part[x]);
    add_pair(&bat_speed[x], &bat_speed_part[x], 8);
    object_moves(x);
}

/* ---- his end ---- */

void shaft_ghost_dies(u8 x)
{
    hero.cannot_die = 1;
    /* 0 shaft_ghost_stands_still, 1 shaft_ghost_drops_crystal, 2 shaft_ghost_goes_dark, 3 shaft_ghost_dissolves */
    run_nth(0xB634, obj.step[x], x);
}

void shaft_ghost_stands_still(u8 x)
{
    ghost_waits[x] = 0x80;
    obj.picture[x] = 5;
    obj.step[x]++;
}

void shaft_ghost_drops_crystal(u8 x)
{
    u8 crystal;

    if (--ghost_waits[x] != 0) return;
    colors_animate(0x96, 5);
    if (!free_slot_from_30(&crystal, NULL)) {
        ghost_waits[x] = 0;                                  /* it tries again in 256 frames */
        return;
    }
    object_make(CRYSTAL, x, crystal);
    ghost_waits[x] = 0xC0;
    obj.step[x]++;
}

void shaft_ghost_goes_dark(u8 x)
{
    if (--ghost_waits[x] != 0) return;
    colors_animate(0x97, 5);
    ghost_waits[x] = 0xC0;
    obj.step[x]++;
}

void shaft_ghost_dissolves(u8 x)
{
    cells_from = 0;
    cells_to = 10;
    shaft_ghost_loses_dots(x);
    if (--ghost_waits[x] != 0) return;
    object_clear(x);
    obj.kind[x] = STAGE_ORB;
    obj.state[x] = 0;
}

/* One of 64 in every other frame: 0x13 at a time gets to each of them once.
 * takes spare[0], spare[1] */
void shaft_ghost_loses_dots(u8 x)
{
    if (ghost_clock[x] & 1) return;
    cells_lose_dot(dot_to_go[x], 0xB6D8, cells_from, cells_to);
    dot_to_go[x] = (dot_to_go[x] + 0x13) & 0x3F;
}

/* ---- the crystal ball ---- */

enum { FALLS_FASTER = 0x18 };

/* It falls, and breaks into six pieces. */
void ghost_crystal_works(u8 x)
{
    enum { WHOLE_BALL = 0x1F, PIECES = 6, ON_FLOOR = 0xB8 };
    u8 piece;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.palette[x] = 0x10;
        obj.picture[x] = WHOLE_BALL;
        return;
    }
    add_speed_y(x, FALLS_FASTER);
    object_moves_y(x);
    if (obj.y[x] < ON_FLOOR) return;
    obj.y[x] = ON_FLOOR;
    for (u8 n = 0; n < PIECES && free_slot_from_30(&piece, NULL); n++) {
        object_make(CRYSTAL_PIECE, x, piece);
        obj.param[piece] = n;
    }
    object_clear(x);
}

/* It flies up, falls, and lies there for a second, with small flames on it all the time. */
void ghost_crystal_piece_works(u8 x)
{
    enum { PICTURES = 0xBD2A, SPEEDS = 0xBD30, ON_FLOOR = 0xBC };
    u16 speeds;

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        obj.palette[x] = 0x10;
        obj.picture[x] = rd(PICTURES + obj.param[x]);
        speeds = SPEEDS + (u8)(obj.param[x] << 2);
        set_speed_x(x, rd16(speeds));
        set_speed_y(x, rd16(speeds + 2));
        return;
    case 1:
        ghost_crystal_piece_burns(x);
        add_speed_y(x, FALLS_FASTER);
        object_moves(x);
        if (obj.y[x] < ON_FLOOR) return;
        obj.y[x] = ON_FLOOR;
        obj.timer[x] = 0x40;
        obj.state[x]++;
        return;
    default:
        ghost_crystal_piece_burns(x);
        if (--obj.timer[x] == 0) object_clear(x);
        return;
    }
}

void ghost_crystal_piece_burns(u8 x)
{
    u8 flame;

    if (chance(16) == 0 && free_slot_from_30(&flame, NULL)) object_make(SPARK_FLAMES, x, flame);
}
