/* The harpies between the wheels of the clock tower (stage 7), one at the right side of the room and one at the left.
 * One waits in the air with a dagger in her foot until the hero is as high up as she is, and kicks it at them. Then
 * she flies about her place, faster and faster, and every few seconds throws three flames that follow the hero. When
 * the hero is on her side she dives at them, takes them in her feet, carries them up and throws them off the other
 * way. A weapon that comes near she dodges, though not while she is diving. */
#include "objects.h"
#include "../level/rooms.h"

enum { HARPY_DAGGER = 0x4B, HARPY_FLAME, SMALL_FLAMES = 0x9C };        /* kinds */
enum { FLIES = 2, ATTACKS, DODGES, DIES };                   /* her states */
enum { RECOVERS = 3, THROWS_FLAMES, CARRIES_HERO };          /* steps of ATTACKS; 0 to 2: she dives */
enum { THROWN = 0x12, THROWN_END = 0x15 };                   /* slots: the dagger's, or the three flames' */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { ON_THE_WING = 0xC238 };                               /* an animation: diving, throwing */

/* obj.param: 0 the one at the right, 1 the one at the left */
#define harpy_ticks obj.v1                                   /* counts her frames */
#define harpy_course obj.v2                                  /* the angle she flies at */
#define harpy_speed obj.v3
#define harpy_speed_part obj.v4
#define attacks_in obj.v7                                    /* frames */
#define weapon_slot obj.v8                                   /* the weapon that is near (weapon_is_near) */
#define dives_made obj.v9
#define has_hero obj.weapon
#define hero_across obj.hit                                  /* how far they are from her */
#define hero_down obj.v10

static void starts(u8 x, u8 state, u8 step)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.state[x] = state;
    obj.step[x] = step;
}

static void next_step_starts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x]++;
}

void harpy_works(u8 x)
{
    harpy_ticks[x]++;
    harpy_minds_weapons(x);
    harpy_minds_hero(x);
    harpy_dies_when_beaten(x);
    /* 0 harpy_set_up, 1 harpy_waits, 2 harpy_flies, 3 harpy_attacks, 4 harpy_dodges, 5 harpy_falls_dead */
    run_nth(0xBF9B, obj.state[x], x);
}

void harpy_minds_weapons(u8 x)
{
    enum { MAY_DODGE = 0xBFD2 };                             /* by state */

    if (rd(MAY_DODGE + obj.state[x]) == 0 || (SEEN_PAGE(x) | obj.y_page[x]) != 0) return;
    if (weapon_is_near(x)) starts(x, DODGES, 0);
}

void harpy_minds_hero(u8 x)
{
    enum { MAY_DIVE = 0xC058 };                              /* by state */
    bool on_her_side = obj.param[x] != 0 ? obj.x[HERO] < 0x70 : obj.x[HERO] >= 0x80;

    if (!on_her_side || rd(MAY_DIVE + obj.state[x]) == 0) return;
    dives_made[x]++;
    starts(x, ATTACKS, 0);
}

void harpy_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    set_speed_y(x, 0);
    obj.side[x] = 0;
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

void harpy_set_up(u8 x)
{
    object_set_up(x, NULL);
    attacks_in[x] = 0xF0;
}

/* The dagger leaves her foot at the end of a somersault. */
void harpy_waits(u8 x)
{
    obj.left[x] = way_to_hero(x) & 1;
    if (obj.step[x] == 0) {
        animate(x, 0xC0B2);
        if (distance_y(x) < 0x18) next_step_starts(x);
        return;
    }
    if (!animation_ended(x, 0xC0DB)) return;
    object_clear(THROWN);
    object_make(HARPY_DAGGER, x, THROWN);
    obj.state[x]++;
    obj.step[x] = 0;
}

/* ---- she flies ---- */

void harpy_flies(u8 x)
{
    enum { SOUND_WINGS = 0x22 };

    if ((harpy_ticks[x] & 7) == 0) play_sound_if_seen(SOUND_WINGS, x);
    if (--attacks_in[x] != 0) {
        harpy_flies_about_her_place(x);
        return;
    }
    attacks_in[x] = 0xC0;
    starts(x, ATTACKS, THROWS_FLAMES);
}

/* She turns towards it all the time: slower as long as it isn't ahead, faster when it is. (The place is one of the
 * room, and in making one of the screen of it the game loses the borrow: at some heights of the camera it is a screen
 * too low.) */
void harpy_flies_about_her_place(u8 x)
{
    enum { PLACES = 0xC1C8 };                                /* across on the screen, down in the room */
    enum { SLOWEST = 0x00E0, FASTEST = 0x0240 };

    obj.left[x] = way_to_hero(x) & 1;
    animate(x, 0xC1D0);
    u16 speed = harpy_speed[x] << 8 | harpy_speed_part[x];
    SET16(tmp[0], speed);
    set_speed_by_angle(harpy_course[x], x);
    object_moves(x);

    u16 place = PLACES + (u8)(obj.param[x] << 2);
    SET16(tmp[8], rd16(place));
    tmp[0xA] = rd(place + 2) - layers.y[0];
    tmp[0xB] = rd(place + 3) - layers.y_page[0];
    u8 wanted = angle_to_point(x);
    tmp[0] = 4;
    tmp[1] = harpy_course[x];
    tmp[2] = wanted;
    harpy_course[x] = turn_angle_towards() & 0xFC;
    bool ahead = (u8)(harpy_course[x] - wanted + 4) < 8;
    if (!ahead) {
        if (speed >= SLOWEST) speed -= 0x10;
    } else if (harpy_speed[x] >= FASTEST >> 8 && harpy_speed_part[x] >= (FASTEST & 0xFF)) {
        speed = FASTEST;
    } else {
        speed += 0x18;
    }
    set_pair(&harpy_speed[x], &harpy_speed_part[x], speed);
}

/* ---- she attacks ---- */

void harpy_attacks(u8 x)
{
    /* 0 harpy_starts_dive, 1 harpy_takes_aim, 2 harpy_dives, 3 harpy_recovers, 4 harpy_throws_flames,
       5 harpy_carries_hero_up, 6 harpy_throws_hero */
    run_nth(0xC1ED, obj.step[x], x);
}

void harpy_starts_dive(u8 x)
{
    has_hero[x] = 0;
    attacks_in[x] = 0xC0;
    set_speed_y(x, -0x0400);
    obj.step[x]++;
}

void harpy_takes_aim(u8 x)
{
    object_moves_y(x);
    if (!animation_ended(x, ON_THE_WING)) return;
    u8 course = angle_to_hero(x);
    SET16(tmp[0], 0x0400);
    set_speed_by_angle(course, x);
    obj.timer[x] = 0x30;
    obj.step[x]++;
}

/* Until she has the hero, or has come past them. */
void harpy_dives(u8 x)
{
    enum { HERO_IS_BELOW = 2 };                              /* way_to_hero */

    animate(x, ON_THE_WING);
    harpy_holds_hero(x);
    object_moves(x);
    if (has_hero[x] != 0) {
        obj.timer[x] = 0x30;
        obj.step[x] = CARRIES_HERO;
        return;
    }
    if (way_to_hero(x) & HERO_IS_BELOW && --obj.timer[x] != 0) return;
    obj.timer[x] = 0x18;
    next_step_starts(x);
}

void harpy_recovers(u8 x)
{
    harpy_flies_about_her_place(x);
    if (--obj.timer[x] != 0) return;
    obj.state[x] = FLIES;
    obj.step[x] = 0;
}

void harpy_carries_hero_up(u8 x)
{
    animate(x, ON_THE_WING);
    harpy_holds_hero(x);
    obj.left[x] = rd(0xC308 + obj.param[x]);
    set_speed_y(x, -0x0100);
    object_moves_y(x);
    if (--obj.timer[x] == 0) next_step_starts(x);
}

void harpy_throws_hero(u8 x)
{
    enum { LETS_GO = 3 };                                    /* that far on in the animation */
    bool ended;

    if (obj.anim_at[x] < LETS_GO) harpy_holds_hero(x);
    SET16(arg[0], 0xC351);
    bool changed = animate_step(x, NULL, &ended);
    if (ended) {
        obj.timer[x] = 0x40;
        obj.step[x] = RECOVERS;
        return;
    }
    if (!changed || obj.anim_at[x] != LETS_GO) return;
    set_speed_x(HERO, nth(0xC362, obj.param[x]));
    set_speed_y(HERO, -0x0700);
}

static void comes_nearer(u8 *place, u8 off_by)
{
    if (off_by != 0) *place += rd(0xC5A2 + (off_by >> 7));
}

/* As soon as the hero touches her she has them. They are kept where they were taken, and pixel by pixel brought to
 * where her feet are, 32 pixels down. They can do nothing meanwhile. (The speed the hero gets is slot $16's, where
 * nothing is.) */
void harpy_holds_hero(u8 x)
{
    enum { HIT_BY_WEAPON = 5 };                              /* obj.hit_by: the hero is 1 to 4 */

    if (game.phase == PLAY_HERO_DIES) return;
    if (has_hero[x] == 0) {
        if (obj.hit_by[x] == 0 || obj.hit_by[x] >= HIT_BY_WEAPON) return;
        hero_across[x] = obj.x[HERO] - obj.x[x];
        hero_down[x] = obj.y[HERO] - obj.y[x];
        has_hero[x] = 1;
        return;
    }
    copy_place(x, HERO);
    obj.speed_x[HERO] = hero_across[x];
    obj.speed_y[HERO] = hero_down[x];
    object_moves(HERO);
    comes_nearer(&hero_across[x], hero_across[x] + rd(0xC59A + obj.param[x]));
    comes_nearer(&hero_down[x], hero_down[x] - 0x20);
    obj.speed_x[HERO] = obj.speed_x[0x16];
    obj.speed_x_part[HERO] = obj.speed_x_part[0x16];
    set_speed_y(HERO, -0x0100);
    hero_is_led(2, 0);
}

/* ---- she dodges a weapon ---- */

void harpy_dodges(u8 x)
{
    /* 0 harpy_darts_from_weapon, 1 harpy_darts, 2 harpy_has_dodged */
    run_nth(0xC378, obj.step[x], x);
}

/* To one side or the other of the line to it, by chance. */
void harpy_darts_from_weapon(u8 x)
{
    u8 weapon = weapon_slot[x];
    u8 to_middle = obj.left[weapon] != 0 ? -obj.box_x[weapon] : obj.box_x[weapon];
    SET16(tmp[8], AT_X(weapon) + to_middle);
    SET16(tmp[0xA], AT_Y(weapon));
    u8 to_weapon = angle_to_point(x);
    SET16(tmp[0], 0x0600);
    random_next(NULL);
    set_speed_by_angle(to_weapon + rd(0xC3D0 + (game.random & 1)), x);
    obj.timer[x] = 0x0A;
    obj.step[x]++;
}

void harpy_darts(u8 x)
{
    object_moves(x);
    if (--obj.timer[x] != 0) return;
    obj.timer[x] = 4;
    obj.step[x]++;
}

void harpy_has_dodged(u8 x)
{
    if (--obj.timer[x] == 0) starts(x, FLIES, obj.step[x]);
}

/* ---- she is beaten: she falls, and leaves small flames behind her ---- */

void harpy_falls_dead(u8 x)
{
    u8 flames;

    animate(x, 0xC42D);
    add_speed_y(x, 0x0014);
    object_moves_y(x);
    if (obj.y_page[x] != 0) {
        object_clear(x);
        return;
    }
    if ((harpy_ticks[x] & 7) == 0 && free_slot_from_30(&flames, NULL)) object_make(SMALL_FLAMES, x, flames);
}

/* ---- what she throws ---- */

void harpy_dagger_works(u8 x)
{
    if (obj.state[x] != 0) {
        animate(x, 0xC46A);
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = 0x20;                                   /* from her foot */
    object_moves_y(x);
    u8 course = angle_to_hero(x);
    SET16(tmp[0], 0x0380);
    set_speed_by_angle(course, x);
}

#define flame_course obj.timer                               /* the angle it flies at */
#define flame_speed obj.v1
#define flame_speed_part obj.v2
#define flame_burns obj.v3                                   /* for so many frames */

void harpy_throws_flames(u8 x)
{
    enum { SOUND_FLAME = 0x2E };

    if (!animation_ended(x, ON_THE_WING)) return;
    for (u8 flame = THROWN; flame < THROWN_END; flame++) {
        object_clear(flame);
        object_make(HARPY_FLAME, x, flame);
        obj.left[flame] = obj.left[x];
        play_sound(SOUND_FLAME);
    }
    obj.state[x] = FLIES;
    obj.step[x] = 0;
}

/* They spread out like a fan, then each turns after the hero, faster and faster. */
void harpy_flame_works(u8 x)
{
    enum { SPREAD = 0xC4A0, AHEAD = 0xC4A3 };                /* angles: by slot, and by the way she faces */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        flame_course[x] = rd(SPREAD + (u8)(x - THROWN)) + rd(AHEAD + obj.left[x]);
        flame_speed[x] = 2;
        flame_burns[x] = 0xF0;
        return;
    }
    if (--flame_burns[x] == 0) {
        obj.kind[x] = SMALL_FLAMES;
        obj.state[x] = 0;
        return;
    }
    animate(x, 0xC4FE);
    SET16(tmp[0], flame_speed[x] << 8 | flame_speed_part[x]);
    set_speed_by_angle(flame_course[x], x);
    object_moves(x);
    add_pair(&flame_speed[x], &flame_speed_part[x], 0x0010);
    if (flame_burns[x] & 1) return;
    u8 wanted = angle_to_hero(x);
    tmp[0] = 1;
    tmp[1] = flame_course[x];
    tmp[2] = wanted;
    flame_course[x] = turn_angle_towards();
}
