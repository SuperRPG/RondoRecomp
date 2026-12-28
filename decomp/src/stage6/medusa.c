/* Medusa, the second boss in Stage 6's last hall (stage6.h): a woman down to the hips, a snake from there on. She drops in, comes
 * up to the hero and backs off again, and has three ways to attack: a beam from her eyes, for which blue sparks gather first;
 * three snakes out of her hair, which come after the hero in waves; and a jump in which her tail whirls and then shoots
 * out at them. Whoever strikes her drives her back a little; the third time in a row she leaps over them. Beaten she breaks
 * down, loses her colors and dissolves.
 *
 * Her tail is eight objects in the slots behind hers, each at the end of the one before. What makes it wind: she writes down
 * the angle it starts at in each frame, and the further back a joint is, the older is the angle it takes. */
#include "stage6.h"

enum { MEDUSA = 0x2C, MEDUSA_TAIL, MEDUSA_SPARK, MEDUSA_BEAM, MEDUSA_SNAKE };      /* kinds */
enum { COMES_NEARER = 2, BACKS_OFF, ATTACKS, IS_DRIVEN_BACK, DIES };               /* her states */
enum { LEAPS_OFF = 6 };                                      /* a step of ATTACKS */
enum { ATTACKS_AFTER = 0x80, FALLS_HARD_AT = 0xA4, MEDUSA_FEELS = 4 };
enum { TAIL_JOINTS = 8, UPWARD = 0xC0, DOWNWARD = 0x40 };

/* the tail's angles in the last 240 frames, the newest first: in the memory of the stage's code */
enum { TAIL_ANGLES = 0xBA41, TAIL_REMEMBERS = 0xF0 };

/* Medusa */
#define tail_angle obj.timer
#define tail_sways obj.v1                                    /* added to it: goes to and fro */
#define tail_sways_part obj.v2
#define tail_phase obj.v3                                    /* the angle of that */
#define medusa_clock obj.v4                                  /* counts all frames */
#define crawls_right obj.v5
#define attacks_in obj.v7                                    /* so many frames */
#define medusa_waits obj.v8                                  /* frames, for this and that */
#define tail_shoots_out obj.v9                               /* 1 for the one frame: the joints wait for it */
#define driven_back obj.v10                                  /* so many times, without an attack in between */
#define cannot_be_hit obj.v11                                /* for so many frames */
#define next_attack obj.weapon
#define dot_to_go obj.hit                                    /* as she dissolves */

static void tail_becomes_straight(u8 angle)
{
    for (u8 n = 0; n < TAIL_REMEMBERS; n++) wr(TAIL_ANGLES + n, angle);
}

void medusa_works(u8 x)
{
    medusa_clock[x]++;
    medusa_may_be_driven_back(x);
    medusa_meets_her_end(x);
    medusa_does_her_state(x);
    for (u8 n = TAIL_REMEMBERS - 1; n > 0; n--) wr(TAIL_ANGLES + n, rd(TAIL_ANGLES + n - 1));
    wr(TAIL_ANGLES, tail_sways[x] + tail_angle[x]);
}

void medusa_may_be_driven_back(u8 x)
{
    if (obj.hit_by[x] < HIT_BY_WEAPON) return;
    if (obj.state[x] != COMES_NEARER && obj.state[x] != BACKS_OFF) return;
    play_sound(0x78);
    turns_to_hero(x);
    obj.state[x] = IS_DRIVEN_BACK;
    animation_starts(x);
}

void medusa_meets_her_end(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    obj.side[x] = 0;
    stands_still(x);
    animation_starts(x);
    changes_to(x, DIES);
}

void medusa_does_her_state(u8 x)
{
    /* 0 medusa_set_up, 1 medusa_drops_in, 2 medusa_comes_nearer, 3 medusa_backs_off, 4 medusa_attacks,
       5 medusa_is_driven_back, 6 medusa_dies */
    run_nth(0xBB9A, obj.state[x], x);
}

/* Her tail straight up. */
void medusa_set_up(u8 x)
{
    object_set_up(x, NULL);
    attacks_in[x] = ATTACKS_AFTER;
    tail_angle[x] = UPWARD;
    tail_becomes_straight(UPWARD);
    for (u8 n = 0; n < TAIL_JOINTS; n++) {
        u8 joint = x + 1 + n;
        make_in(joint, MEDUSA_TAIL, x);
        obj.timer[joint] = n;
    }
}

/* Slowly: she moves in one frame of four. */
void medusa_drops_in(u8 x)
{
    medusa_sways_tail(x);
    if ((medusa_clock[x] & 3) != 0) return;
    if (!medusa_falls_to_floor(x)) return;
    obj.side[x] = 2;
    obj.state[x]++;
}

bool medusa_falls_to_floor(u8 x)
{
    return falls_down_to(x, FALLS_HARD_AT, MEDUSA_FEELS);
}

/* ---- to and fro before the hero ---- */

void medusa_comes_nearer(u8 x)
{
    medusa_crawls(x);
    medusa_lays_tail_behind(x);
    crawls_right[x] = obj.left[x];
    if ((medusa_clock[x] & 3) == 0) turns_to_hero(x);
    if (medusa_may_attack(x)) return;
    if (distance_x(x, NULL) < 0x50) obj.state[x] = BACKS_OFF;
}

void medusa_crawls(u8 x)
{
    animate(x, 0xBC88);
    set_speed_x(x, nth(0xBC84, crawls_right[x]));
    medusa_moves_to_wall(x);
}

void medusa_moves_to_wall(u8 x)
{
    moves_to_wall(x, MEDUSA_FEELS);
}

/* It turns to the side she looks away from, and sways.
 * gives tmp[2] */
void medusa_lays_tail_behind(u8 x)
{
    tail_angle[x] = turned(tail_angle[x], rd(0xBCD9 + obj.left[x]), 8);
    medusa_sways_tail(x);
}

/* Up and down in 64 frames, by its speed. */
void medusa_sways_tail(u8 x)
{
    SET16(tmp[0], 0x00C0);
    cosine_times(tail_phase[x]);
    add_pair(&tail_sways[x], &tail_sways_part[x], PTR(arg[4]));
    tail_phase[x] += 4;
    if (tail_phase[x] >= 4) return;
    tail_sways[x] = 0;                                       /* once round: what has added up on the way goes */
    tail_sways_part[x] = 0;
}

void medusa_backs_off(u8 x)
{
    medusa_crawls(x);
    medusa_lays_tail_behind(x);
    crawls_right[x] = obj.left[x] ^ 1;
    medusa_watches_hero(x, (medusa_clock[x] & 3) == 0);
}

/* The rest of that; the parts of it have entries of their own. */
void medusa_watches_hero(u8 x, bool turns)
{
    if (turns) medusa_faces_way(way_to_hero(x), x);
    else medusa_minds_distance(x);
}

void medusa_faces_way(u8 way, u8 x)
{
    obj.left[x] = way & 1;
    medusa_minds_distance(x);
}

void medusa_minds_distance(u8 x)
{
    if (medusa_may_attack(x)) return;
    if (distance_x(x, NULL) >= 0x70) obj.state[x] = COMES_NEARER;
}

/* True when it is time for it. */
bool medusa_may_attack(u8 x)
{
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return false;
    }
    driven_back[x] = 0;
    attacks_in[x] = ATTACKS_AFTER;
    changes_to(x, ATTACKS);
    return true;
}

/* A little, by her tail. Eight frames nothing can hit her, and she attacks sooner. */
void medusa_is_driven_back(u8 x)
{
    if (!animation_ended(x, 0xBF4E)) {
        set_speed_x(x, nth(0xBF55, obj.left[x]));
        medusa_moves_to_wall(x);
        tail_angle[x] += 4;
        return;
    }
    cannot_be_hit[x] = 8;
    attacks_in[x] >>= 1;
    driven_back[x]++;
    obj.state[x] = COMES_NEARER;
    if (driven_back[x] < 3) return;
    obj.state[x] = ATTACKS;
    obj.step[x] = LEAPS_OFF;
    attacks_in[x] = 0x20;
    driven_back[x] = 0;
}

/* ---- her attacks ---- */

void medusa_attacks(u8 x)
{
    /* 0 medusa_chooses; 1 medusa_shoots_beam; 2 medusa_throws_snakes; 3 medusa_gets_ready_to_jump, 4 medusa_whirls_tail,
       5 medusa_strikes_in_jump; 6 medusa_leaps_off, 7 medusa_comes_down */
    run_nth(0xBD38, obj.step[x], x);
}

/* From a list of eight: the step the attack starts with. */
void medusa_chooses(u8 x)
{
    animation_starts(x);
    driven_back[x] = 0;
    obj.step[x] = rd(0xBD61 + (next_attack[x] & 7));
    next_attack[x]++;
}

void medusa_shoots_beam(u8 x)
{
    enum { BEAM_SLOT = 0x50, SHOOTS = 0x25 };                /* a picture */
    bool ended;

    medusa_lays_tail_behind(x);
    medusa_gathers_sparks(x);
    bool changes = animate_and_tell(x, 0xBDA4, &ended);
    if (ended) {
        changes_to(x, COMES_NEARER);
        return;
    }
    if (!changes || obj.picture[x] != SHOOTS) return;
    play_sound(0x2E);
    make_in(BEAM_SLOT, MEDUSA_BEAM, x);
    obj.left[BEAM_SLOT] = obj.left[x];
}

/* One in every eighth frame, before the beam. */
void medusa_gathers_sparks(u8 x)
{
    u8 spark;
    if (obj.anim_at[x] >= 5 || (medusa_clock[x] & 7) != 0) return;
    if (free_slot_from_30(&spark, NULL)) object_make(MEDUSA_SPARK, x, spark);
}

void medusa_throws_snakes(u8 x)
{
    medusa_lays_tail_behind(x);
    medusa_lets_snakes_go(x);
    if (animation_ended(x, 0xBDE4)) changes_to(x, COMES_NEARER);
}

void medusa_lets_snakes_go(u8 x)
{
    enum { SNAKES = 3 };
    u8 snake;

    if (obj.anim_at[x] != 10) return;
    play_sound(0x25);
    for (u8 n = 0; n < SNAKES && free_slot_from_30(&snake, NULL); n++) {
        object_make(MEDUSA_SNAKE, x, snake);
        obj.param[snake] = n;
        obj.left[snake] = obj.left[x];
    }
}

/* ---- the jump with the tail ---- */

void medusa_gets_ready_to_jump(u8 x)
{
    set_speed_x(x, 0);
    set_speed_y(x, -0x0700);
    medusa_waits[x] = 0x30;
    obj.step[x]++;
}

/* Still on the floor. */
void medusa_whirls_tail(u8 x)
{
    tail_angle[x] += 6;
    if (--medusa_waits[x] != 0) return;
    medusa_waits[x] = 0x1C;
    obj.step[x]++;
}

void medusa_strikes_in_jump(u8 x)
{
    medusa_strikes_with_tail(x);
    if (medusa_falls_to_floor(x)) changes_to(x, COMES_NEARER);
}

/* It hangs down at first; then it shoots out at the hero, and stays so. */
void medusa_strikes_with_tail(u8 x)
{
    if (medusa_waits[x] == 0) {
        tail_shoots_out[x] = 0;
        tail_becomes_straight(tail_angle[x]);
        return;
    }
    if (--medusa_waits[x] != 0) {
        tail_angle[x] = turned(tail_angle[x], DOWNWARD, 8) & 0xF8;
        return;
    }
    play_sound(0x1A);
    tail_angle[x] = angle_beside_hero(x + 1, 0, -0x10) & 0xF8;
    tail_shoots_out[x] = 1;
}

/* ---- the leap, high over the hero, to get away ---- */

/* (The game takes the same byte for the pixels and the 256ths of the speed.) */
void medusa_leaps_off(u8 x)
{
    u8 speed = rd(0xBEE2 + (u8)(obj.left[x] << 1));
    set_speed_x(x, speed << 8 | speed);
    set_speed_y(x, -0x0740);
    obj.step[x]++;
}

void medusa_comes_down(u8 x)
{
    medusa_lays_tail_behind(x);
    if (medusa_falls_to_floor(x)) changes_to(x, COMES_NEARER);
}

/* ---- her end ---- */

void medusa_dies(u8 x)
{
    tail_angle[x] = turned(tail_angle[x], rd(0xBCD9 + obj.left[x]), 8) & 0xF8;
    tail_sways[x] = 0;
    tail_sways_part[x] = 0;
    /* 0 medusa_breaks_down, 1 medusa_loses_colors, 2 medusa_dissolves */
    run_nth(0xBF8A, obj.step[x], x);
}

void medusa_breaks_down(u8 x)
{
    medusa_falls_to_floor(x);
    if (!animation_ended(x, 0xBFA9)) return;
    medusa_waits[x] = 0x40;
    obj.step[x]++;
}

/* In four steps, at their times. */
void medusa_loses_colors(u8 x)
{
    enum { TIMES = 0xBFDF, STEPS = 4 };
    if (--medusa_waits[x] == 0) {
        medusa_waits[x] = 0x80;
        obj.step[x]++;
        return;
    }
    for (u8 n = 0; n < STEPS; n++) {
        if (medusa_waits[x] != rd(TIMES + n)) continue;
        colors_animate(0x8B + n, 5);
        return;
    }
}

void medusa_dissolves(u8 x)
{
    medusa_loses_dots(x);
    if (--medusa_waits[x] == 0) object_clear(x);
}

/* One of 64 in every other frame, spread all over: 0x13 at a time gets to each of them once. */
void medusa_loses_dots(u8 x)
{
    enum { CELLS = 0xC01D, HER_CELLS = 13 };
    if (medusa_clock[x] & 1) return;
    dot_to_go[x] = (dot_to_go[x] + 0x13) & 0x3F;
    cells_lose_dot(dot_to_go[x], CELLS, 0, HER_CELLS);
}

/* ---- a joint of her tail ---- */

#define joint_number obj.timer                               /* 0 is next to her */
#define joint_angle obj.v1
#define joint_lashes_for obj.v4                              /* frames */
#define joint_length obj.v5
enum { USUAL_LENGTH = 8, LASHING_LENGTH = 14 };

void medusa_tail_works(u8 x)
{
    if (obj.kind[BOSS] != MEDUSA) {
        object_clear(x);
        return;
    }
    /* 0 medusa_tail_set_up, 1 medusa_tail_follows, 2 medusa_tail_lashes */
    run_nth(0xC053, obj.state[x], x);
}

void medusa_tail_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = rd(0xC06B + joint_number[x]);
    joint_length[x] = USUAL_LENGTH;
}

/* At the angle the tail had some frames ago: how many is in a table. */
void medusa_tail_follows(u8 x)
{
    medusa_tail_joins(x, 0xC0DF);
    joint_angle[x] = rd(TAIL_ANGLES + rd(0xC0A9 + joint_number[x]));
    set_speed_at(x, joint_angle[x], joint_length[x] << 8);
    object_moves(x);
    tmp[0] = USUAL_LENGTH;
    tmp[1] = -1;
    medusa_tail_stretches(x);
    if (tail_shoots_out[BOSS] == 0) return;
    joint_lashes_for[x] = 0x18;
    obj.state[x]++;
}

/* To where the one before it is, and a bit further, by which joint it is and the side she faces. */
void medusa_tail_joins(u8 x, u16 places)
{
    obj.palette[x] = obj.palette[BOSS];
    obj.side[x] = obj.side[BOSS];
    copy_place_from(x, x - 1);
    u8 its = (joint_number[x] << 2) + obj.left[BOSS];
    obj.speed_x[x] = rd(places + its);
    obj.speed_y[x] = rd(places + 2 + its);
    object_moves(x);
}

/* takes tmp[0], tmp[1]: until its length is that, and by how much a frame */
void medusa_tail_stretches(u8 x)
{
    if (joint_length[x] != tmp[0]) joint_length[x] += tmp[1];
}

/* All of them turn to the new angle at once, and get longer. */
void medusa_tail_lashes(u8 x)
{
    medusa_tail_joins(x, 0xC179);
    joint_angle[x] = turned(joint_angle[x], tail_angle[BOSS], 8) & 0xF8;
    set_speed_at(x, joint_angle[x], joint_length[x] << 8);
    object_moves(x);
    tmp[0] = LASHING_LENGTH;
    tmp[1] = 2;
    medusa_tail_stretches(x);
    if (--joint_lashes_for[x] == 0) obj.state[x]--;
}

/* ---- the beam ---- */

void medusa_beam_works(u8 x)
{
    /* 0 object_set_up, 1 medusa_beam_appears, 2 medusa_beam_flies */
    run_nth(0xC1AB, obj.state[x], x);
}

void medusa_beam_appears(u8 x)
{
    enum { BEAM = 0x36 };                                    /* a picture */
    if (!animation_ended(x, 0xC1EE)) return;
    obj.speed_x[x] = rd(0xC1F5 + obj.left[x]);
    obj.speed_y[x] = -0x10;
    object_moves(x);
    set_speed_x(x, nth(0xC1F7, obj.left[x]));
    obj.side[x] = 2;
    obj.picture[x] = BEAM;
    obj.state[x]++;
}

void medusa_beam_flies(u8 x)
{
    animate(x, 0xC20A);
    object_moves_x(x);
}

/* ---- a spark: from somewhere before her face it flies in to her eyes ---- */

#define spark_angle obj.timer
#define spark_distance obj.v1

static void spark_is_at_its_distance(u8 x)
{
    set_speed_at(x, spark_angle[x], spark_distance[x] << 8);
    object_moves(x);
}

void medusa_spark_works(u8 x)
{
    copy_place(BOSS, x);
    obj.speed_x[x] = rd(0xC255 + obj.left[BOSS]);
    obj.speed_y[x] = -0x18;
    object_moves(x);
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        spark_angle[x] = chance(128) + rd(0xC257 + obj.left[BOSS]);
        spark_distance[x] = chance(32) + 8;
        spark_is_at_its_distance(x);
        return;
    }
    animate(x, 0xC27D);
    spark_is_at_its_distance(x);
    if (--spark_distance[x] == 0) object_clear(x);
}

/* ---- a snake, curled up to a ring ---- */

#define snake_angle obj.timer
#define snake_speed obj.v1
#define snake_speed_part obj.v2
#define snake_wave obj.v3                                    /* the angle of its going up and down */
#define snake_clock obj.v4                                   /* nobody reads it */

/* Three of them spread out, slower and slower, and then come after the hero; only then they hurt. When she dies they go up in
 * flames. */
void medusa_snake_works(u8 x)
{
    snake_clock[x]++;
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = rd(0xC2B6 + obj.left[x]);
        obj.speed_y[x] = -10;
        object_moves(x);
        snake_angle[x] = rd(0xC2B8 + (u8)((obj.left[x] << 2) + obj.param[x]));
        snake_speed[x] = 3;
        return;
    }
    animate(x, 0xC351);
    set_speed_at(x, snake_angle[x], snake_speed[x] << 8 | snake_speed_part[x]);
    object_moves(x);
    if (snake_speed[x] >= 2 || snake_speed_part[x] != 0) {
        add_pair(&snake_speed[x], &snake_speed_part[x], -0x20);
    } else {
        obj.side[x] = 2;
    }
    snake_angle[x] = turned(snake_angle[x], angle_to_hero(x), 1);
    SET16(tmp[0], 0x0100);
    cosine_times(snake_wave[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    snake_wave[x] += 4;
    if (obj.kind[BOSS] == MEDUSA && obj.state[BOSS] != DIES) return;
    obj.kind[x] = FLAMES;
    obj.state[x] = 0;
}
