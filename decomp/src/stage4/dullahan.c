/* The Dullahan, the boss of stage 4: a knight without a head, twice as tall as the hero, with a long sword. The sword
 * stands in the floor of the hall; when the hero is there it rises, turns around itself, and the armor appears behind
 * it.
 *
 * It keeps at the sword's length from the hero, and after a while attacks: it stabs; it leaps and drives the sword into
 * the floor where it comes down; it plants the sword, and pillars of ice come out of the floor one behind the other; it
 * takes its head, which flies after the hero as a green ghost and comes back; or the head hangs in the air and screams,
 * and rocks fall from the ceiling. If the hero is far above or below it, it is one of the last two. A blow of a weapon
 * makes it attack sooner.
 *
 * In the end it throws the head up once more, which bursts into seven fireballs; the armor falls to pieces, and they
 * burn and vanish. */
#include "dullahan.h"

/* its states */
enum { FALLS = 3, WALKS_UP, WALKS_BACK, ATTACKS, DIES };

/* its pictures that count */
enum { SWORD_IS_OUT = 0x17, HOLDS_HEAD_UP = 0x26, LETS_HEAD_GO = 0x3B, LETS_LAST_HEAD_GO = 0x40 };

enum { FLOOR = 1, WALLS = 2, KEEP_OUT = 0x20 };              /* probe_level */
enum { ON_FLOOR = 1 };                                       /* what it says, in arg[3] */
enum { WALL = 2 };                                           /* and in probes.kind */
enum { HIT_BY_WEAPON = 5 };                                  /* obj.hit_by: from here on */
enum { HERO_IS_RIGHT = 1 };                                  /* way_to_hero */

#define walks_way obj.v1                                     /* 1 right; not always the way it faces */
#define clock obj.v2                                         /* counts its frames */
#define attacks_done obj.v3
#define attacks_in obj.v4                                    /* frames */
#define rocks_made obj.v6
#define next_dot obj.v7

static void starts_animation(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

static void goes_on_with(u8 x, u8 state)
{
    obj.state[x] = state;
    obj.step[x] = 0;
}

static void faces_hero(u8 x)
{
    obj.left[x] = way_to_hero(x) & HERO_IS_RIGHT;
}

/* What is below the floor isn't seen (split_hides_sprites): the sword stands in it, the ice comes out of it. */
static void floor_hides_sprites(void)
{
    game.raster = 0x0B;
    game.raster_line = 0xBF;
}

static void floor_hides_nothing(void)
{
    game.raster_line = 0;
    game.raster = 0;
}

static void hall_stands_still(void)
{
    layers.shake_y = 0;
    layers.shake_y_high = 0;
}

void dullahan_works(u8 x)
{
    clock[x]++;
    dullahan_turns_to_hero(x);
    dullahan_is_struck(x);
    dullahan_is_beaten(x);
    dullahan_box(x);
    /* 0 dullahan_set_up, 1 dullahan_waits, 2 dullahan_comes, 3 falls_then_next_state, 4 dullahan_walks_up,
       5 dullahan_walks_back, 6 dullahan_attacks, 7 dullahan_dies */
    run_nth(0xB061, obj.state[x], x);
}

/* Every eighth frame, in the states in which it can. */
void dullahan_turns_to_hero(u8 x)
{
    if ((clock[x] & 7) == 0 && rd(0xB089 + obj.state[x]) != 0) faces_hero(x);
}

void dullahan_is_struck(u8 x)
{
    if (obj.state[x] != ATTACKS && obj.hit_by[x] >= HIT_BY_WEAPON) attacks_in[x] >>= 1;
}

void dullahan_is_beaten(u8 x)
{
    if ((obj.traits[x] & DEAD) && obj.state[x] < DIES) goes_on_with(x, DIES);
}

/* Where it can be hit, by its picture. */
void dullahan_box(u8 x)
{
    if (obj.side[x] == 0) return;
    tmp[2] = (obj.picture[x] - 1) << 1;                      /* (who works next may read it) */
    u16 box = 0xBEEC + 2 * tmp[2];
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

/* ---- it comes ---- */

void dullahan_set_up(u8 x)
{
    object_set_up(x, NULL);
    attacks_in[x] = 0x80;
    object_clear(SWORD_SLOT);
    object_make(SWORD, x, SWORD_SLOT);
}

/* The camera goes only as far as the hall. */
void dullahan_waits(u8 x)
{
    enum { HALL_PAGE = 2 };
    floor_hides_sprites();
    layers.last_page = HALL_PAGE;
    layers.last_x = 0x80;
    if (obj.step[x] == 0) {
        if (layers.x_page[0] != HALL_PAGE) return;
        obj.timer[x] = 0x80;
        obj.step[x]++;
        return;
    }
    if (--obj.timer[x] != 0) return;
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    obj.timer[x] = 0x48;
    set_speed_y(x, -0x0040);
    obj.picture[x] = 1;
    obj.state[x]++;
    obj.step[x] = 0;
}

void dullahan_comes(u8 x)
{
    /* 0 dullahan_sword_rises, 1 dullahan_sword_turns, 2 dullahan_takes_shape */
    run_nth(0xB17E, obj.step[x], x);
}

void dullahan_sword_rises(u8 x)
{
    object_moves_y(x);
    if (--obj.timer[x] != 0) return;
    floor_hides_nothing();
    set_speed_y(x, 0);
    obj.step[x]++;
}

void dullahan_sword_turns(u8 x)
{
    if (!animation_ended(x, 0xB1BA)) return;
    play_sound(0x46);
    obj.sheet[x] = 4;                                        /* from here on, the knight's pictures */
    obj.picture[x] = 1;
    obj.step[x]++;
}

void dullahan_takes_shape(u8 x)
{
    if (!animation_ended(x, 0xB25C)) return;
    tiles_put(0x82, 5);
    game.flags |= BOSS_BAR_SHOWN;
    obj.side[x] = 2;
    obj.state[x]++;
}

/* ---- it walks ---- */

void dullahan_walks_up(u8 x)
{
    dullahan_steps(x);
    walks_way[x] = obj.left[x];
    if (distance_x(x, NULL) < 0x58) {
        obj.state[x] = WALKS_BACK;
    } else {
        dullahan_wants_attack(x);
    }
}

/* It moves with each new picture, not in between. At a wall it walks the other way. */
void dullahan_steps(u8 x)
{
    if (!animate(x, nth(0xB2DA, obj.state[x] - WALKS_UP))) return;
    set_speed_x(x, nth(0xB2FE, walks_way[x]));
    if (dullahan_moves_or_turns(x)) obj.state[x] = rd(0xB2FC + (u8)(obj.state[x] - WALKS_UP));
}

/* True when it was at a wall. Where there is no floor it falls. */
bool dullahan_moves_or_turns(u8 x)
{
    object_moves_x(x);
    arg[4] = 4;
    probe_level(FLOOR, x);
    if (!(arg[3] & ON_FLOOR)) {
        set_speed_x(x, 0);
        set_speed_y(x, 0);
        obj.state[x] = FALLS;
        return false;
    }
    arg[4] = 4;
    probe_level(WALLS | KEEP_OUT, x);
    u8 side = (s8)obj.speed_x[x] < 0 ? 0 : 2;
    if (!((probes.kind[side] | probes.kind[side + 1]) & WALL)) return false;
    turn_speed_x(x);
    object_moves_x(x);
    return true;
}

void dullahan_wants_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return;
    }
    goes_on_with(x, ATTACKS);
    attacks_in[x] = rd(0xB36B + (attacks_done[x] & 3));
}

void dullahan_walks_back(u8 x)
{
    dullahan_steps(x);
    walks_way[x] = obj.left[x] ^ 1;
    if (distance_x(x, NULL) >= 0x78) {
        obj.state[x] = WALKS_UP;
    } else {
        dullahan_wants_attack(x);
    }
}

/* ---- it attacks ---- */

void dullahan_attacks(u8 x)
{
    /* 0 dullahan_chooses, 1 dullahan_stabs, 2 dullahan_crouches, 3 dullahan_leaps, 4 dullahan_lands,
       5 dullahan_calls_ice, 6 dullahan_throws_head, 7 dullahan_awaits_head, 8 dullahan_puts_head_on,
       9 dullahan_shakes_hall */
    run_nth(0xB39B, obj.step[x], x);
}

/* A list of sixteen for each quarter of its life, one after the other; a 0 there is a rest. */
void dullahan_chooses(u8 x)
{
    enum { WITH_HEAD = 4 };                                  /* the head flies, or screams */
    u8 attack;

    if (distance_y(x) < 0x30) {
        u8 list = (obj.life[x] >> 1) & 0xF0;
        attack = rd(0xB3F8 + (u8)((attacks_done[x] & 0x0F) + list));
        attacks_done[x]++;
        if (attack == 0) {
            goes_on_with(x, WALKS_UP);
            return;
        }
    } else {
        random_next(NULL);
        attack = WITH_HEAD + (game.random & 1);
    }
    obj.step[x] = rd(0xB428 + attack);
    faces_hero(x);
    starts_animation(x);
}

void dullahan_stabs(u8 x)
{
    bool ended;

    SET16(arg[0], 0xB463);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        goes_on_with(x, WALKS_BACK);
        return;
    }
    if (!changes || obj.picture[x] != SWORD_IS_OUT) return;
    play_sound(0xCD);
    play_sound(0x1F);
    obj.speed_x[x] = rd(0xB470 + obj.left[x]);
    dullahan_moves_or_turns(x);
}

/* Before it leaps; the further the hero is away, the faster. */
void dullahan_crouches(u8 x)
{
    if (!animation_ended(x, 0xB4BC)) return;
    floor_hides_sprites();
    u16 speeds = 0xB4C9 + (distance_x(x, NULL) >> 5 << 2);
    set_speed_x(x, rd16(speeds));
    set_speed_y(x, rd16(speeds + 2));
    starts_animation(x);
    obj.step[x]++;
    if (obj.left[x] != 0) turn_speed_x(x);
}

void dullahan_leaps(u8 x)
{
    animate(x, 0xB50F);
    if (!fall_and_probe(4, x, NULL)) return;
    play_sound(0xCE);
    play_sound(0x4A);
    starts_animation(x);
    obj.step[x]++;
}

/* It pulls the sword out of the floor. */
void dullahan_lands(u8 x)
{
    if (!animation_ended(x, 0xB53C)) return;
    floor_hides_nothing();
    starts_animation(x);
    goes_on_with(x, WALKS_BACK);
}

void dullahan_calls_ice(u8 x)
{
    floor_hides_sprites();
    dullahan_makes_ice(x);
    if (!animation_ended(x, 0xB568)) return;
    floor_hides_nothing();
    goes_on_with(x, WALKS_UP);
}

/* At three moments while the sword is in the floor. */
void dullahan_makes_ice(u8 x)
{
    enum { SWORD_IS_IN_FLOOR = 6, PILLARS = 3 };
    u8 pillar;

    if (obj.anim_at[x] != SWORD_IS_IN_FLOOR) return;
    u8 n = 0;
    while (obj.anim_wait[x] != rd(0xB5A5 + n)) {
        if (++n >= PILLARS) return;
    }
    if (!free_slot_from_30(&pillar, NULL)) return;
    play_sound(0x48);
    object_make(ICE_PILLAR, x, pillar);
    obj.left[pillar] = obj.left[x];
}

void dullahan_throws_head(u8 x)
{
    bool ended;

    SET16(arg[0], 0xB5D2);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        obj.step[x]++;
        return;
    }
    if (!changes || obj.picture[x] != LETS_HEAD_GO) return;
    play_sound(0xCF);
    object_clear(HEAD_SLOT);
    object_make(FLYING_HEAD, x, HEAD_SLOT);
}

void dullahan_awaits_head(u8 x)
{
    if (obj.kind[HEAD_SLOT] != FLYING_HEAD) obj.step[x]++;
}

void dullahan_puts_head_on(u8 x)
{
    if (animation_ended(x, 0xB5FE)) goes_on_with(x, WALKS_UP);
}

/* The head goes up and screams; the hall shakes and rocks fall. */
void dullahan_shakes_hall(u8 x)
{
    enum { HEAD_GOES = 4 };                                  /* obj.anim_at */
    bool ended;

    dullahan_makes_rocks(x);
    dullahan_hall_picture_shakes(x);
    SET16(arg[0], 0xB640);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        hall_stands_still();
        goes_on_with(x, WALKS_BACK);
        return;
    }
    if (!changes || obj.anim_at[x] != HEAD_GOES) return;
    object_clear(HEAD_SLOT);
    object_make(FLYING_HEAD, x, HEAD_SLOT);
    obj.param[HEAD_SLOT] = SCREAMS;
}

/* Every fourth frame, at the places of a list. */
void dullahan_makes_rocks(u8 x)
{
    u8 rock;

    if (obj.picture[x] != HOLDS_HEAD_UP || (clock[x] & 3) != 0 || !free_slot_from_30(&rock, NULL)) return;
    object_make(ROCK, x, rock);
    obj.x[rock] = rd(0xB68B + (rocks_made[x] & 0x0F));
    rocks_made[x]++;
}

void dullahan_hall_picture_shakes(u8 x)
{
    if (obj.picture[x] != HOLDS_HEAD_UP) {
        hall_stands_still();
        return;
    }
    set_pair(&layers.shake_y_high, &layers.shake_y, nth(0xB6BD, clock[x] & 7));
}

/* ---- its end ---- */

void dullahan_dies(u8 x)
{
    hero.cannot_die = 1;
    fall_and_probe(4, x, NULL);
    /* 0 dullahan_stiffens, 1 dullahan_looks_for_head, 2 dullahan_throws_last_head, 3 dullahan_stands_headless,
       4 dullahan_goes_to_pieces, 5 dullahan_pieces_lie, 6 dullahan_pieces_vanish */
    run_nth(0xB6E9, obj.step[x], x);
}

void dullahan_stiffens(u8 x)
{
    obj.picture[x] = 0x44;
    hall_stands_still();
    starts_animation(x);
    obj.side[x] = 0;
    tiles_put(0x83, 5);
    obj.step[x]++;
}

/* If its head is in the air already, it has none to throw. */
void dullahan_looks_for_head(u8 x)
{
    enum { STANDS_HEADLESS = 3 };
    tiles_put(0x84, 5);
    if (obj.kind[HEAD_SLOT] != 0) {
        obj.step[x] = STANDS_HEADLESS;
        return;
    }
    play_sound(0xCF);
    obj.step[x]++;
}

void dullahan_throws_last_head(u8 x)
{
    bool ended;

    SET16(arg[0], 0xB75A);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        obj.step[x]++;
        return;
    }
    if (!changes || obj.picture[x] != LETS_LAST_HEAD_GO) return;
    object_clear(HEAD_SLOT);
    object_make(LAST_HEAD, x, HEAD_SLOT);
}

void dullahan_stands_headless(u8 x)
{
    obj.picture[x] = 0x43;
    if (obj.kind[HEAD_SLOT] != 0) return;
    object_clear(SWORD_SLOT);
    obj.timer[x] = 0x60;
    obj.step[x]++;
}

void dullahan_goes_to_pieces(u8 x)
{
    if (--obj.timer[x] != 0) return;
    dullahan_makes_pieces(x);
    obj.picture[x] = 0;
    obj.timer[x] = 0x40;
    obj.step[x]++;
}

void dullahan_makes_pieces(u8 x)
{
    enum { PIECES = 15 };
    for (u8 n = 0; n < PIECES; n++) {
        u8 piece = PIECE_SLOT + n;
        object_clear(piece);
        object_make(ARMOR_PIECE, x, piece);
        obj.left[piece] = obj.left[x];
        obj.param[piece] = n;
    }
}

void dullahan_pieces_lie(u8 x)
{
    if (--obj.timer[x] != 0) return;
    floor_hides_nothing();
    obj.timer[x] = 0xB0;
    obj.step[x]++;
}

/* which cells of the pieces' pictures: from, and up to but not with */
#define cells_from spare[0]
#define cells_end spare[1]

void dullahan_pieces_vanish(u8 x)
{
    cells_from = 0;
    cells_end = 0x12;
    dullahan_pieces_lose_dots(x);
    if (--obj.timer[x] != 0) return;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.kind[x] = ORB;
    obj.state[x] = 0;
}

/* One dot of each cell, every other frame. */
void dullahan_pieces_lose_dots(u8 x)
{
    if (clock[x] & 1) return;
    dots_choose(next_dot[x]);
    u8 cell = cells_from;
    do {
        dots_clear_by_number(cell, 0xB821);
    } while (++cell < cells_end);
    next_dot[x] = (next_dot[x] + 0x13) & 0x3F;               /* all 64 of a cell, in a mixed order */
}
