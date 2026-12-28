/* Death in the prologue. He comes out of the thunderstorm, circles over the horses and throws his scythe, which can
 * be broken. When he has been hit often enough, or the scythe hasn't come back for six seconds, he drifts away,
 * speaks, and calls a green skull; then the castle comes into sight, and he flies off.
 *
 * What is seen of him is another object, his figure, in the slot before his; the scythe and the skull are in
 * scythe_s0.c. */
#include "ride.h"

enum { CALLS_SKULL = 11 };                                   /* a state */
enum { DRIFTED_BACK = 2 };                                   /* a step of it */
enum { BEATEN = 0x80 };                                      /* obj.traits: his life has run out */
enum { ENEMY = 2 };                                          /* obj.side of what can be hurt */
enum { TRIES_HERO = 0x73, WILL_BE_BACK = 0x76 };             /* he says "Let me put your strength to the test" and
                                                                "Next time, it will not go like this" */

#define waits_for obj.v1                                     /* frames; with obj.timer 256 times as many */
#define frames_seen obj.v2
#define course obj.v3                                        /* the angle he flies at */
#define bobs_at obj.v4
#define storm_rages obj.v7                                   /* lightning every now and then */
#define wind_blows obj.v8
#define sparks_for obj.weapon                                /* frames: the whip has hit him */
#define loop_speed obj.hit
#define loop_speed_part obj.v10

void death_s0_works(u8 x)
{
    frames_seen[x]++;
    death_s0_bobs(x);
    death_s0_beaten(x);
    death_s0_lightning(x);
    death_s0_wind_blows(x);
    death_s0_sheds_sparks(x);
    death_s0_does_state(x);
}

/* Up and down a little, once the fight with the scythe is over. */
void death_s0_bobs(u8 x)
{
    if (obj.state[x] < CALLS_SKULL) return;
    SET16(tmp[0], 0x0040);
    cosine_times(bobs_at[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    bobs_at[x] += 2;
}

void death_s0_lightning(u8 x)
{
    if (storm_rages[x] == 0 || (frames_seen[x] & 0x1F) != 0) return;
    random_next(NULL);
    if ((game.random & 7) >= 3) return;
    random_next(NULL);
    colors_animate(rd(0xB4E9 + (game.random & 3)), 5);
}

/* The wind of the ride pushes the hero back all the time. */
void death_s0_wind_blows(u8 x)
{
    enum { CARRIED_ACROSS = 0x10 };                          /* game.hero_flags */
    if (wind_blows[x] == 0) return;
    game.hero_flags = CARRIED_ACROSS;
    set_pair(&game.carried_x, &game.carried_x_part, -0x00A0);
}

void death_s0_sheds_sparks(u8 x)
{
    enum { WHIP = 5 };                                       /* obj.hit_by */
    u8 flame;

    if (obj.hit_by[x] == WHIP) {
        play_sound(0x75);
        sparks_for[x] = 0x10;
    }
    if (sparks_for[x] == 0) return;
    sparks_for[x]--;
    if ((game.frame & 7) != 0 || !free_slot_from_20(&flame)) return;
    object_make(RIDE_FLAME, x, flame);
    obj.timer[flame] = 1;                                    /* its color */
}

void death_s0_beaten(u8 x)
{
    if (!(obj.traits[x] & BEATEN) || obj.state[x] >= CALLS_SKULL) return;
    obj.state[x] = CALLS_SKULL;
    obj.step[x] = 0;
}

void death_s0_does_state(u8 x)
{
    /* 0 death_s0_far_away, 1 death_s0_storm_goes_on, 2 death_s0_storm_ends, 3 death_s0_flies_past,
       4 death_s0_swoops_in, 5 death_s0_takes_place, 6 death_s0_lets_hero_go, 7 death_s0_holds_scythe,
       8 death_s0_throws_scythe, 9 death_s0_waits_for_scythe, 10 death_s0_gives_up, 11 death_s0_calls_skull */
    run_nth(0xB557, obj.state[x], x);
}

/* True when timer and waits_for have come to 0, as one number. */
static bool long_wait_is_over(u8 x)
{
    add_pair(&obj.timer[x], &waits_for[x], -1);
    return (obj.timer[x] | waits_for[x]) == 0;
}

/* ---- he comes ---- */

void death_s0_far_away(u8 x)
{
    object_set_up(x, NULL);
    object_clear(FIGURE);
    object_make(DEATHS_FIGURE, x, FIGURE);
    set_x(x, 0x003C);
    set_y(x, 0x0030);
    obj.speed_x_part[x] = 0x80;
    obj.timer[x] = 4;
    storm_rages[x] = 1;
}

/* For 1024 frames: the carriage comes, and the title is shown. */
void death_s0_storm_goes_on(u8 x)
{
    if (!long_wait_is_over(x)) return;
    colors_animate(0x84, 5);
    colors_animate(0x86, 4);
    storm_rages[x] = 0;
    waits_for[x] = 0x60;
    obj.state[x]++;
}

void death_s0_storm_ends(u8 x)
{
    if (--waits_for[x] == 0) {
        waits_for[x] = 0x80;                                 /* for death_s0_flash_if_due */
        obj.state[x]++;
    } else if (waits_for[x] == 0x35) {
        play_sound(0x77);
    }
}

/* Small, across the sky from left to right, in one flash of lightning after the other. */
void death_s0_flies_past(u8 x)
{
    animate(x, 0xB612);
    object_moves(x);
    death_s0_flash_if_due(x);
    if (obj.x[x] != 0xC8) return;
    play_sound(0x74);
    animation_restarts(x);
    obj.state[x]++;
}

void death_s0_flash_if_due(u8 x)
{
    enum { WHEN = 0xB642, WHICH = 0xB64A, FLASHES = 8 };
    if (waits_for[x] == 0) {
        storm_rages[x] = 1;
        return;
    }
    for (int n = 0; n < FLASHES; n++) {
        if (waits_for[x] != rd(WHEN + n)) continue;
        colors_animate(rd(WHICH + n), 5);
        break;
    }
    waits_for[x]--;
}

/* The hero waits, and looks up at him. */
static void hero_stands_by(void)
{
    hero_is_led(2, 0);
}

/* In a curve, and he grows. Now Richter throws off his cloak. */
void death_s0_swoops_in(u8 x)
{
    SET16(tmp[0], 0x0200);
    set_speed_by_angle(course[x], x);
    object_moves(x);
    course[x] += 4;
    if (!animation_ended(x, 0xB6A4)) return;
    obj.state[RIDE]++;
    wind_blows[x] = 1;
    obj.side[x] = ENEMY;
    hero_stands_by();
    hero.in_scene = 2;
    course[x] = 0xC0;
    waits_for[x] = 0x20;
    death_pose[x] = 1;
    obj.state[x]++;
}

/* ---- the fight with the scythe ---- */

enum { HOVERS = 0xB6DA };                                    /* an animation */

void death_s0_takes_place(u8 x)
{
    animate(x, HOVERS);
    hero_stands_by();
    death_s0_circles(x);
    if (--waits_for[x] != 0) return;
    waits_for[x] = 0x40;
    death_pose[x] = WITH_SCYTHE;
    obj.state[x]++;
}

/* A round takes 128 frames; after each he is put where it began, exactly. */
void death_s0_circles(u8 x)
{
    SET16(tmp[0], 0x0180);
    set_speed_by_angle(course[x], x);
    object_moves(x);
    course[x] += 2;
    if (course[x] != 0) return;
    obj.x[x] = 0xD5;
    obj.x_part[x] = 0x4C;
    obj.y[x] = 0x2F;
    obj.y_part[x] = 0x83;
}

void death_s0_lets_hero_go(u8 x)
{
    animate(x, HOVERS);
    hero_stands_by();
    death_s0_circles(x);
    if (--waits_for[x] != 0) return;
    death_holds_for[x] = 0x80;
    obj.state[x]++;
}

void death_s0_holds_scythe(u8 x)
{
    animate(x, HOVERS);
    death_s0_circles(x);
    death_pose[x] = WITH_SCYTHE;
    if (--death_holds_for[x] != 0) return;
    animation_restarts(x);
    death_pose[x] = 0;                                       /* the pictures are his own now, not his figure's */
    obj.state[x]++;
}

void death_s0_throws_scythe(u8 x)
{
    enum { LETS_GO = 0x18 };                                 /* a picture */
    bool ended;

    SET16(arg[0], 0xB79A);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        obj.timer[x] = 1;
        waits_for[x] = 0x80;
        death_pose[x] = 3;
        obj.state[x]++;
        return;
    }
    if (!changes || obj.picture[x] != LETS_GO) return;
    play_sound(0x42);
    object_clear(THROWN);
    object_make(SCYTHE, x, THROWN);
}

/* It makes him go back to holding it when it is there (scythe_s0_returns). */
void death_s0_waits_for_scythe(u8 x)
{
    animate(x, HOVERS);
    death_s0_circles(x);
    if (!long_wait_is_over(x)) return;
    obj.side[x] = 0;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* Nothing came back: over to the right, and on as if he had been beaten. */
void death_s0_gives_up(u8 x)
{
    enum { X = 0xE0, Y = 0x30 };
    animate(x, HOVERS);
    SET16(tmp[8], X);
    SET16(tmp[0xA], Y);
    u8 angle = angle_to_point(x);
    SET16(tmp[0], 0x0100);
    set_speed_by_angle(angle, x);
    object_moves(x);
    if ((obj.x_page[x] | obj.y_page[x]) != 0) return;
    if ((u8)(obj.x[x] - (X - 4)) >= 8 || (u8)(obj.y[x] - (Y - 4)) >= 8) return;
    play_sound(TRIES_HERO);
    death_pose[x] = 4;
    waits_for[x] = 0xB0;
    tiles_put(0x83, 5);
    animation_restarts(x);
    obj.state[x] = CALLS_SKULL;
    obj.step[x] = DRIFTED_BACK;
}

/* ---- the skull, and he leaves ---- */

void death_s0_calls_skull(u8 x)
{
    /* 0 death_s0_recoils, 1 death_s0_drifts_back, 2 death_s0_speaks, 3 death_s0_goes_on_speaking,
       4 death_s0_lifts_hand, 5 death_s0_makes_skull, 6 death_s0_watches_skull, 7 death_s0_shows_castle,
       8 death_s0_says_farewell, 9 death_s0_flies_loop, 10 death_s0_flies_off, 11 death_s0_ends_fight */
    run_nth(0xB87A, obj.step[x], x);
}

void death_s0_recoils(u8 x)
{
    death_s0_loses_scythe(x);
    tiles_put(0x83, 5);
    obj.side[x] = 0;
    animation_restarts(x);
    set_speed_x(x, 0x0300);
    death_pose[x] = 0;
    obj.step[x]++;
}

/* The scythe in the air is blown away; one that he holds breaks. */
void death_s0_loses_scythe(u8 x)
{
    if (obj.kind[THROWN] == SCYTHE) {
        scythe_fate[THROWN] = IT_BLOWS_AWAY;
        return;
    }
    if (scythe_is_broken[x] != 0) return;
    object_clear(THROWN);
    object_make(SCYTHE, x, THROWN);
    scythe_fate[THROWN] = IT_BREAKS;
}

/* Off to the right, and back to its edge. */
void death_s0_drifts_back(u8 x)
{
    animate(x, 0xB921);
    object_moves_x(x);
    death_s0_up_a_little(x);
    add_speed_x(x, -0x0018);
    if ((s8)obj.speed_x[x] >= 0 || SEEN_PAGE(x) != 0 || SEEN_LOW(x) >= 0xE0) return;
    play_sound(TRIES_HERO);
    animation_restarts(x);
    death_pose[x] = 4;
    waits_for[x] = 0xB0;
    obj.step[x]++;
}

void death_s0_up_a_little(u8 x)
{
    if (obj.y[x] >= 0x30) obj.y[x]--;
}

void death_s0_speaks(u8 x)
{
    animate(x, HOVERS);
    if (--waits_for[x] != 0) return;
    tiles_put(0x85, 5);
    death_pose[x] = 5;
    waits_for[x] = 0x7B;
    obj.picture[x - 1] = 0x2F;                               /* the figure's */
    obj.step[x]++;
}

void death_s0_goes_on_speaking(u8 x)
{
    animate(x, HOVERS);
    if (--waits_for[x] != 0) return;
    death_pose[x] = 0;
    animation_restarts(x);
    obj.step[x]++;
}

void death_s0_lifts_hand(u8 x)
{
    if (!animation_ended(x, 0xB995)) return;
    death_pose[x] = 6;
    waits_for[x] = 0x3A;
    obj.step[x]++;
}

void death_s0_makes_skull(u8 x)
{
    animate(x, HOVERS);
    if (--waits_for[x] != 0) return;
    object_clear(THROWN);
    object_make(GREEN_SKULL, x, THROWN);
    death_pose[x] = 7;
    waits_for[x] = 0x83;
    obj.step[x]++;
}

void death_s0_watches_skull(u8 x)
{
    animate(x, HOVERS);
    if (--waits_for[x] != 0) return;
    animation_restarts(x);
    death_pose[x] = 0;
    obj.step[x]++;
}

void death_s0_shows_castle(u8 x)
{
    if (!animation_ended(x, 0xBA0E)) return;
    storm_rages[x] = 0;
    death_pose[x] = 8;
    obj.timer[x] = 1;
    waits_for[x] = 0x80;
    obj.step[x]++;
    object_clear(CASTLE);
    object_make(FAR_CASTLE, x, CASTLE);
}

void death_s0_says_farewell(u8 x)
{
    animate(x, HOVERS);
    if (!long_wait_is_over(x)) return;
    tiles_put(0x86, 5);
    play_sound(WILL_BE_BACK);
    animation_restarts(x);
    course[x] = 0;
    loop_speed[x] = 2;
    loop_speed_part[x] = 0;
    death_pose[x] = 0;
    obj.step[x]++;
}

/* Once around, a little slower all the time, ... */
void death_s0_flies_loop(u8 x)
{
    animate(x, 0xBA9A);
    tmp[0] = loop_speed_part[x];
    tmp[1] = loop_speed[x];
    set_speed_by_angle(course[x], x);
    object_moves(x);
    add_pair(&loop_speed[x], &loop_speed_part[x], -1);
    course[x] += 4;
    if (course[x] < 4) obj.step[x]++;
}

/* ... and away to the right. */
void death_s0_flies_off(u8 x)
{
    object_moves_x(x);
    if (SEEN_PAGE(x) == 0 || (s8)SEEN_LOW(x) >= 0) return;
    waits_for[x] = 0x20;
    obj.step[x]++;
}

void death_s0_ends_fight(u8 x)
{
    if (--waits_for[x] != 0) return;
    obj.state[RIDE]++;
    object_clear(x);
}

/* ---- his figure ---- */

/* It is where he is, and shows what his pose is: one picture or an animation; or nothing, while he shows himself. */
void death_s0_figure_works(u8 x)
{
    enum { POSES = 0xBE33, ANIMATIONS = 0xBE3C };
#define pose_shown obj.timer
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    copy_place(DEATH, x);
    u8 pose = death_pose[DEATH];
    if (pose != pose_shown[x]) animation_restarts(x);
    pose_shown[x] = pose;
    u8 what = rd(POSES + pose);
    if ((s8)what >= 0) obj.picture[x] = what;
    else animate(x, nth(ANIMATIONS, what & 0x0F));
}
