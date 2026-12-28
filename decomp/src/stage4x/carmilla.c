/* Carmilla, the first of the two at the end of stage 4'. A white mask hangs in the middle of the hall. When the hero
 * comes it rises and breaks, and there is a skull behind it, as large as a horse, with a naked woman sitting on it. It
 * floats round in circles, then in waves, and now and then weeps a tear of blood, which bursts into flames on the
 * ground.
 *
 * The bar of life is for both sisters: when little is left of it Carmilla's skull sinks down, burns and goes to
 * pieces, and the rest is what Laura has (laura.c), who has been in the fight for a while then. */
#include "carmilla.h"

enum { MASK_PIECE = 0xA9, BLOOD_TEAR = 0xAB, TEAR_FLAME, SKULL_PIECE = 0xB1 };     /* kinds */
enum { PIECES = 0x11 };                                      /* the slots for what the mask and the skull break into */
enum { ACTS = 0xBA0A };                                      /* the animations of all that is in this file */

#define its_act obj.timer                                    /* which of them */
enum { FLOATS, MASK_BREAKS = 2, TEAR_FALLS, TEAR_BURSTS };

enum { SKULL = 2, MASK = 0x0D };                             /* pictures */

/* ---- animations by number: obj.timer (its_act) in a table of them; for laura.c too ---- */

void act_s4x_starts(u8 x, u16 acts)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    act_s4x_goes_on(x, acts, NULL);
}

/* True when it has gone on to another picture; and was that the end? */
bool act_s4x_goes_on(u8 x, u16 acts, bool *ended)
{
    bool ends;

    SET16(arg[0], nth(acts, obj.timer[x]));
    bool next = animate_step(x, NULL, &ends);
    if (ended) *ended = ends;
    return next;
}

/* ---- Carmilla ---- */

#define life_shown obj.v4                                    /* what the bar goes back to when she dies */
#define wait obj.v1
#define next_tear obj.v2
#define tears_every obj.v3
#define step_after_tear obj.v10
#define round_angle obj.v9
#define round_angle_part obj.v8
#define wave_angle obj.weapon
#define wave_angle_part obj.hit
#define sway_angle obj.v2                                    /* while she sinks */
#define sway_angle_part obj.v3

enum { DIES = 6 };                                           /* a state */

void carmilla_works(u8 x)
{
    carmilla_is_hit(x);
    carmilla_may_be_beaten(x);
    carmilla_does_state(x);
}

/* She is beaten with this left on the bar, and no less, for her sister. */
void carmilla_is_hit(u8 x)
{
    enum { HER_LAST = 8, SISTERS_PART = 5 };
    if ((obj.traits[x] & DEAD) || obj.hit_by[x] < FIRST_WEAPON) return;
    play_sound(0xD2);
    if (obj.life[CARMILLA] >= HER_LAST) return;
    obj.life[CARMILLA] = SISTERS_PART;
    life_shown[x] = SISTERS_PART;
    obj.traits[x] |= DEAD;
}

void carmilla_may_be_beaten(u8 x)
{
    if (obj.state[x] == DIES) return;
    if (!(obj.traits[x] & DEAD)) {
        life_shown[x] = obj.life[x];
        return;
    }
    play_sound(0xD3);
    obj.state[x] = DIES;
    obj.step[x] = 0;
    obj.side[x] = 0;
    obj.life[x] = life_shown[x];
}

void carmilla_does_state(u8 x)
{
    /* 0 carmilla_set_up, 1 carmilla_waits_for_hero, 2 carmilla_mask_rises, 3 carmilla_mask_breaks,
       4 carmilla_fight_starts, 5 carmilla_fights, 6 carmilla_dies */
    run_nth(0xB3FE, obj.state[x], x);
}

void carmilla_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.picture[x] = MASK;
}

/* Then the way back is shut, and the candelabra are gone. */
void carmilla_waits_for_hero(u8 x)
{
    enum { HALL = 2, CANDELABRA = 0x40, CANDELABRA_END = 0x44 };
    if (game.phase != PLAY_RUNS || layers.x_page[0] != HALL) return;
    layers.last_x = 0x80;
    game.sprite_order = 3;
    for (u8 slot = CANDELABRA; slot < CANDELABRA_END; slot++) object_clear(slot);
    set_speed_y(x, -0x0080);
    obj.state[x]++;
}

void carmilla_mask_rises(u8 x)
{
    object_moves_y(x);
    if (obj.y[x] >= 0x40) return;
    its_act[x] = MASK_BREAKS;
    obj.state[x]++;
}

static void comes_apart(u8 x, u8 kind, u8 pieces)
{
    for (u8 n = 0; n < pieces; n++) {
        object_clear(PIECES + n);
        object_make(kind, x, PIECES + n);
        obj.param[PIECES + n] = n;
    }
}

void carmilla_mask_breaks(u8 x)
{
    bool ended;

    act_s4x_goes_on(x, ACTS, &ended);
    if (!ended) return;
    comes_apart(x, MASK_PIECE, 5);
    obj.picture[x] = SKULL;
    wait[x] = 0xC0;
    obj.state[x]++;
}

void carmilla_fight_starts(u8 x)
{
    enum { ROUND = 1 };                                      /* a step of the fight */
    if (--wait[x] != 0) return;
    its_act[x] = FLOATS;
    step_after_tear[x] = ROUND;
    tears_every[x] = 0xE0;
    next_tear[x] = 0xE0;
    wait[x] = 0x40;
    obj.state[x]++;
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    game.flags |= BOSS_BAR_SHOWN;
    obj.side[x] |= 2;
    play_sound(0xD1);
    colors_flash(1, 3);
}

void carmilla_fights(u8 x)
{
    act_s4x_goes_on(x, ACTS, NULL);
    if (next_tear[x] != 0) next_tear[x]--;
    if (next_tear[x] == 0 && carmilla_sheds_tear(x)) {
        step_after_tear[x] = obj.step[x];
        obj.step[x] = 0;
        wait[x] = 0x40;
        next_tear[x] = tears_every[x];
    }
    /* 0 carmilla_waits_a_moment, 1 carmilla_starts_round, 2 carmilla_goes_round, 3 carmilla_starts_waves,
       4 carmilla_goes_in_waves */
    run_nth(0xB501, obj.step[x], x);
}

bool carmilla_sheds_tear(u8 x)
{
    u8 tear;

    if (!free_slot_from_30(&tear, NULL)) return false;
    object_make(BLOOD_TEAR, x, tear);
    return true;
}

void carmilla_waits_a_moment(u8 x)
{
    if (wait[x] != 0 && --wait[x] != 0) return;
    obj.step[x] = step_after_tear[x];
}

enum { HALF_TURN = 0x80 };                                   /* an angle: a whole turn is 256 */

static void round_begins(u8 x, u8 tears)
{
    round_angle_part[x] = 0;
    round_angle[x] = HALF_TURN;
    tears_every[x] = tears;
    obj.step[x]++;
}

/* The way across is the same in both of her paths: from the right to the left and back, once each round. */
static void round_goes_across(u8 x)
{
    SET16(tmp[0], 0x0120);
    cosine_times(round_angle[x]);
    set_speed_x(x, PTR(arg[4]));
    object_moves_x(x);
}

/* True at the end of the round. She is put exactly where it began then. */
static bool round_ends(u8 x)
{
    u8 before = round_angle[x];
    add_pair(&round_angle[x], &round_angle_part[x], -0x0070);
    if (round_angle[x] == before || round_angle[x] != HALF_TURN) return false;
    obj.y[x] = 0x40;
    obj.y_part[x] = 0;
    round_angle_part[x] = 0;
    obj.x[x] = 0xB0 - layers.x[0];
    obj.x_part[x] = 0;
    return true;
}

void carmilla_starts_round(u8 x)
{
    round_begins(x, 0xE0);
}

void carmilla_goes_round(u8 x)
{
    round_goes_across(x);
    SET16(tmp[0], 0x0050);
    sine_times(round_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    if (round_ends(x)) obj.step[x]++;
}

void carmilla_starts_waves(u8 x)
{
    round_begins(x, 0x80);
}

/* From then on she stays with the two paths in turn. */
void carmilla_goes_in_waves(u8 x)
{
    enum { ROUND_GOES_ON = 2 };
    SET16(tmp[0], 0x0100);
    sine_times(wave_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    add_pair(&wave_angle[x], &wave_angle_part[x], 0x01C0);
    round_goes_across(x);
    if (round_ends(x)) obj.step[x] = ROUND_GOES_ON;
}

/* ---- her end ---- */

void carmilla_dies(u8 x)
{
    /* 0 carmilla_sinks, 1 carmilla_breaks_up, 2 does_nothing */
    run_nth(0xB645, obj.step[x], x);
}

/* Swaying, and in flames. */
void carmilla_sinks(u8 x)
{
    if (obj.y[x] >= 0x98) {
        carmilla_is_dead[LAURA] = 1;
        wait[x] = 0;
        act_s4x_goes_on(x, ACTS, NULL);
        obj.step[x]++;
        return;
    }
    SET16(tmp[0], 0x0100);
    cosine_times(sway_angle[x]);
    set_speed_x(x, PTR(arg[4]));
    set_speed_y(x, 0x0080);
    add_pair(&sway_angle[x], &sway_angle_part[x], 0x0280);
    object_moves_x(x);
    object_moves_y(x);
    carmilla_burns(x);
}

/* A flame somewhere on her every eighth frame. */
void carmilla_burns(u8 x)
{
    enum { FLAMES = 0x12, FLAMES_END = 0x20 };               /* slots */
    act_s4x_goes_on(x, ACTS, NULL);
    if ((game.frame & 7) != 0) return;
    for (u8 flame = FLAMES; flame < FLAMES_END; flame++) {
        if (obj.kind[flame] != 0) continue;
        object_clear(flame);
        object_make(SMALL_FLAME, x, flame);
        object_goes_astray(flame, 32, 15, 15);
        return;
    }
}

void carmilla_breaks_up(u8 x)
{
    carmilla_burns(x);
    wait[x]++;
    if (wait[x] < 0x80 || obj.picture[x] != SKULL) return;
    play_sound(0x19);
    comes_apart(x, SKULL_PIECE, 7);
    obj.picture[x] = 0;
    obj.step[x]++;
}

/* ---- pieces of the mask and the skull ---- */

/* It hangs there for a while, then falls. With the last of them the tune ends. */
void mask_piece_works(u8 x)
{
#define hangs_for obj.v1
    enum { LAST_PIECE = 4 };
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 4;
        obj.picture[x] = rd(0xB76C + obj.param[x]);
        hangs_for[x] = rd(0xB771 + obj.param[x]);
        return;
    }
    if (hangs_for[x] == 0) {
        object_moves_y(x);
        gravity_to_limit(x);
        return;
    }
    if (--hangs_for[x] != 0 || obj.param[x] != LAST_PIECE) return;
    game.flags |= MUSIC_IS_OVER;
    play_sound(CHIP_MUSIC_FADES);
}

/* It flies off burning. */
void skull_piece_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.palette[x] = BLINKS;
        u8 n = obj.param[x];
        obj.picture[x] = rd(0xBA03 + n);
        object_goes_by(x, rd(0xB9D9 + n), rd(0xB9E0 + n));
        set_speed_x(x, nth(0xB9E7, n));
        set_speed_y(x, nth(0xB9F5, n));
        return;
    }
    if ((s8)obj.speed_y[x] > 0) skull_piece_trails(x);
    object_moves_x(x);
    object_moves_y(x);
    add_speed_y(x, 0x10);
    if ((s8)obj.speed_y[x] >= 3) obj.speed_y_part[x] = 0;    /* no faster */
}

/* Each in its turn, so that there are never too many. */
void skull_piece_trails(u8 x)
{
    u8 flame;

    if ((obj.param[x] & 3) != (game.frame & 3) || !free_slot_from_20(&flame)) return;
    object_make(FLAME, x, flame);
    object_goes_by(flame, 8, 8);
    obj.palette[flame] = BLINKS;
}

/* ---- the tears ---- */

enum { TEAR_SET_UP, TEAR_IN_AIR, TEAR_ON_GROUND };           /* states */

static void tear_bursts(u8 x)
{
    enum { TEAR_FLAMES = 4 };
    u8 flame;

    obj.y[x] = 0xD0;
    obj.box_w[x] = 8;
    obj.box_h[x] = 8;
    for (u8 n = 0; n < TEAR_FLAMES && free_slot_from_30(&flame, NULL); n++) {
        object_make(TEAR_FLAME, x, flame);
        obj.param[flame] = n;
    }
    play_sound(0x26);
    obj.state[x]++;
    its_act[x]++;
    act_s4x_starts(x, ACTS);
}

static void tear_burns(u8 x)
{
    enum { FLAMES = 0x50, FLAMES_END = 0x55 };               /* slots */
    for (u8 flame = FLAMES; flame < FLAMES_END; flame++) {
        if (obj.kind[flame] != 0) continue;
        object_clear(flame);
        object_make(FLAME, x, flame);
        object_goes_astray(flame, 16, 7, 15);
        return;
    }
}

void blood_tear_works(u8 x)
{
    bool ended;

    switch (obj.state[x]) {
    case TEAR_SET_UP:
        object_set_up(x, NULL);
        object_goes_by(x, 8, -8);
        obj.speed_y[x] = 0;
        its_act[x] = TEAR_FALLS;
        break;
    case TEAR_IN_AIR:
        object_moves_y(x);
        gravity_to_limit(x);
        if (obj.y[x] < 0xD0) act_s4x_goes_on(x, ACTS, NULL);
        else tear_bursts(x);
        break;
    default:
        if ((game.frame & 3) == 0) tear_burns(x);
        act_s4x_goes_on(x, ACTS, &ended);
        if (ended) object_clear(x);
    }
}

/* One of the four burning splashes of a tear: it leaps away, two to each side, and goes out where it comes down. */
void tear_flame_works(u8 x)
{
#define goes_out_in obj.v1
    u8 flame;

    switch (obj.state[x]) {
    case TEAR_SET_UP:
        object_set_up(x, NULL);
        u8 n = obj.param[x];
        its_act[x] = rd(0xB919 + n);
        obj.left[x] = rd(0xB91D + n);
        obj.speed_x[x] = rd(0xB921 + n);
        object_moves_x(x);
        set_speed_x(x, nth(0xB925, n));
        set_speed_y(x, nth(0xB92D, n));
        break;
    case TEAR_IN_AIR:
        act_s4x_goes_on(x, ACTS, NULL);
        tear_flame_trails(x);
        object_moves_x(x);
        object_moves_y(x);
        add_speed_y(x, 0x10);
        if ((s8)obj.speed_y[x] < 0) return;
        SET16(tmp[0], obj.x_page[x] << 8 | obj.x[x]);
        SET16(tmp[2], (obj.y_page[x] << 8 | obj.y[x]) + 8);
        if (!(ground_shape_at(0x9A2C, NULL) & SOLID)) return;
        obj.y[x] -= tmp[2];                                  /* how deep in the ground it is */
        if (free_slot_from_30(&flame, NULL)) {
            object_make(FLAME, x, flame);
            obj.y[flame] += 8;
        }
        goes_out_in[x] = 6;
        obj.side[x] = 0;
        obj.palette[x] = BLINKS;
        obj.state[x]++;
        break;
    default:
        if (--goes_out_in[x] == 0) object_clear(x);
    }
}

/* Once it comes down it leaves a flame behind every fourth frame. */
void tear_flame_trails(u8 x)
{
    u8 flame;

    if ((s8)obj.speed_y[x] < 0) return;
    obj.palette[x] = BLINKS;
    if ((game.frame & 3) != 0 || !free_slot_from_20(&flame)) return;
    object_make(FLAME, x, flame);
    object_goes_by(flame, rd(0xB90D + obj.param[x]), 8);
    obj.palette[flame] = BLINKS;
}
