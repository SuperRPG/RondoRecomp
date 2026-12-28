/* The pair at the end of stage 5', in the last hall: two tall knights in dark green armor, each with a shield as long
 * as himself and a sword longer than that (enemies/swordsman.c has what stage 2' shares, where there is only one of
 * them). The first walks in from the right once the hero is at the end of the hall, the second then comes from the
 * left. They keep some distance and have three attacks, all with a long warning: a blow from above, a hail of stabs,
 * and a swing from low down that sends a wave of blue flames ahead, up to four of those in a row. When half his life
 * is gone a knight drops the shield. With both of them burned the door comes up out of the floor.
 *
 * Shield and sword are objects of their own, before and behind the knight; the sword's has nothing to be seen, only
 * the box that hurts. (Which of the series' names they have isn't certain.) */
#include "../level/rooms.h"

enum { MINIBOSS = 0x34, SHIELD, WAVE, SWORD, FIRE_CLOUD = 0x9E };      /* kinds */
enum { COMES_CLOSER = 2, BACKS_OFF, ATTACKS };               /* his states */
enum { STEPS_BACK = 2 };                                     /* a step of ATTACKS */
enum { SHIELD_HOLDS_UNTIL = 0x17 };                          /* his life */
enum { WAITS = 0xD678 };                                     /* a table: miniboss_backs_off */
enum { FIRST_PICTURE = 2, LAST_BOX = 0x22 };
enum { WALKING = 0xD479 };                                   /* pictures */
enum { DOOR = 0x43 };                                        /* its slot */

#define is_second obj.param                                  /* the first one's slot is three before his */
#define frames_left obj.timer
#define attacks_in obj.v1                                    /* frames */
#define goes_right obj.v2
#define his_attacks obj.v4                                   /* counts them */
#define his_frames obj.v5                                    /* counts them; nobody asks */
#define lost_shield obj.v6
#define again obj.v7                                         /* so many more swings in a row */

static void takes_box(u8 x, u16 boxes, u8 which)
{
    u16 box = boxes + (u8)(which << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
}

/* As animate and animation_ended, but with both answers. */
static bool animate_until(u8 x, u16 pictures, bool *ended)
{
    SET16(arg[0], pictures);
    return animate_step(x, NULL, ended);
}

void miniboss_s5x_works(u8 x)
{
    u8 shield = x - 1;

    his_frames[x]++;
    face_hero_in_states(x, 0xD2A7);
    miniboss_dies_when_beaten(x);
    miniboss_s5x_box_by_picture(x);
    miniboss_s5x_acts(x);
    if (lost_shield[x]) return;
    if (obj.life[x] < SHIELD_HOLDS_UNTIL) {
        obj.state[shield]++;
        lost_shield[x]++;
        obj.class[x] &= 0xFC;                                /* weapons go through him from now on */
        return;
    }
    /* he holds it before him, by his picture */
    copy_place(x, shield);
    obj.left[shield] = obj.left[x];
    obj.palette[shield] = obj.palette[x];
    u16 hold = 0xD810 + (u8)((obj.picture[x] - FIRST_PICTURE) << 1);
    obj.speed_x[shield] = rd(hold);
    obj.speed_y[shield] = rd(hold + 1);
    if (obj.left[shield] != 0) turn_speed_x(shield);
    object_moves(shield);
}

void miniboss_s5x_acts(u8 x)
{
    /* 0 miniboss_s5x_set_up, 1 miniboss_s5x_comes_in, 2 miniboss_s5x_comes_closer, 3 miniboss_s5x_backs_off,
     * 4 miniboss_s5x_attacks, 5 miniboss_s5x_dies, 6 breakable_breaks (which none of them comes to) */
    run_nth(0xD28A, obj.state[x], x);
}

void miniboss_s5x_box_by_picture(u8 x)
{
    takes_box(x, 0xD8A6, rd(0xD2FD + (u8)(obj.picture[x] - FIRST_PICTURE)));
    obj.box_w[x] += 8;
}

void miniboss_s5x_set_up(u8 x)
{
    object_set_up(x, NULL);
    object_clear(x - 1);
    object_make(SHIELD, x, x - 1);
    object_clear(x + 1);
    object_make(SWORD, x, x + 1);
    attacks_in[x] = 0x50;
    random_next(NULL);
    his_attacks[x] = game.random;
    if (is_second[x]) obj.state[x]++;                        /* it comes closer at once */
}

/* ---- the first comes in ---- */

void miniboss_s5x_comes_in(u8 x)
{
    /* 0 miniboss_s5x_waits_for_view, 1 miniboss_s5x_calls_second, 2 miniboss_s5x_steps_in */
    run_nth(0xD3B8, obj.step[x], x);
}

/* The hall's last screen is shut behind the hero, and what else is in it goes. */
void miniboss_s5x_waits_for_view(u8 x)
{
    enum { LAST_PAGE = 3, ENEMIES_DIE = 2 };

    if (layers.x_page[0] != LAST_PAGE) return;
    layers.first_page[0] = LAST_PAGE;
    frames_left[x] = 0x60;
    game.wiped_out = ENEMIES_DIE;
    obj.step[x]++;
}

/* The hero is made to stand still for that long. */
void miniboss_s5x_calls_second(u8 x)
{
    u8 second = x + 3;

    hero.in_scene = 2;
    hero_is_led(0x10, 0);
    game.wiped_out = 0;
    if (--frames_left[x] != 0) return;
    tiles_put(0x83, 5);                                      /* their pictures */
    object_clear(second);
    object_make(MINIBOSS, x, second);
    set_x(second, -0x0020);
    from_the_edge(second);
    is_second[second] = 1;
    obj.step[x]++;
}

void miniboss_s5x_steps_in(u8 x)
{
    if (!animate(x, WALKING)) return;
    obj.speed_x[x] = -5;
    object_moves_x(x);
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) >= 0xC0) return;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* ---- to and fro ---- */

void miniboss_s5x_comes_closer(u8 x)
{
    miniboss_s5x_walks(x);
    goes_right[x] = obj.left[x];
    if (miniboss_s5x_waits_to_attack(x)) return;
    if (distance_x(x, NULL) < 0x50) obj.state[x] = BACKS_OFF;
}

void miniboss_s5x_backs_off(u8 x)
{
    miniboss_s5x_walks(x);
    goes_right[x] = obj.left[x] ^ 1;
    if (miniboss_s5x_waits_to_attack(x)) return;
    if (distance_x(x, NULL) >= 0x78) obj.state[x] = COMES_CLOSER;
}

/* A step with each new picture. */
void miniboss_s5x_walks(u8 x)
{
    if (!animate(x, WALKING)) return;
    obj.speed_x[x] = rd(0xD477 + goes_right[x]);
    miniboss_s5x_minds_edge(x);
}

void miniboss_s5x_minds_edge(u8 x)
{
    arg[4] = 0x12;
    walks_until_wall(x);
}

/* True: now. Only where he can be seen. */
bool miniboss_s5x_waits_to_attack(u8 x)
{
    if (SEEN_PAGE(x) != 0) return false;
    if (attacks_in[x] != 0) {
        attacks_in[x]--;
        return false;
    }
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
    return true;
}

/* ---- his attacks ---- */

void miniboss_s5x_attacks(u8 x)
{
    /* 0 miniboss_chooses_attack, 1 miniboss_s5x_strikes_down, 2 miniboss_s5x_steps_back, 3 miniboss_s5x_stabs,
     * 4 miniboss_s5x_swings_sword, 5 miniboss_backs_off */
    run_nth(0xD4CE, obj.step[x], x);
}

/* The two that are followed by some steps back: he moves forward a little with each picture, and with one of them he
 * cries out. */
static void attacks_with(u8 x, u16 pictures, u16 speeds, u8 cries_at, u8 sound)
{
    enum { HIS_CRY = 0xE0 };
    bool ended;

    bool changed = animate_until(x, pictures, &ended);
    if (ended) {
        frames_left[x] = 0x40;
        obj.step[x] = STEPS_BACK;
        return;
    }
    if (!changed) return;
    if (obj.anim_at[x] == cries_at) {
        play_sound(HIS_CRY);
        play_sound(sound);
    }
    obj.speed_x[x] = rd(speeds + obj.left[x]);
    miniboss_s5x_minds_edge(x);
}

void miniboss_s5x_strikes_down(u8 x)
{
    attacks_with(x, 0xD538, 0xD551, 8, 0x1A);
}

void miniboss_s5x_stabs(u8 x)
{
    attacks_with(x, 0xD5BD, 0xD5BB, 9, 7);
}

void miniboss_s5x_steps_back(u8 x)
{
    if (animate(x, 0xD575)) {
        obj.speed_x[x] = rd(0xD582 + obj.left[x]);
        miniboss_s5x_minds_edge(x);
    }
    if (--frames_left[x] == 0) miniboss_backs_off(x, WAITS);
}

void miniboss_s5x_swings_sword(u8 x)
{
    enum { SWORD_COMES_UP = 0x25 };                          /* a picture */
    enum { NEXT_SWING = 6 };                                 /* where that begins in the animation */
    bool ended;
    u8 wave;

    bool changed = animate_until(x, 0xD642, &ended);
    if (ended) {
        if (again[x] == 0) {
            miniboss_backs_off(x, WAITS);
            return;
        }
        again[x]--;
        obj.anim_at[x] = NEXT_SWING;
        return;
    }
    if (!changed || obj.picture[x] != SWORD_COMES_UP) return;
    play_sound(0x1B);
    play_sound(0xE1);
    if (!free_slot_from_30(&wave, NULL)) return;
    object_make(WAVE, x, wave);
    obj.left[wave] = obj.left[x];
}

/* The wave: it stays where the sword was, and goes out. */
void miniboss_s5x_wave_works(u8 x)
{
    enum { FIRST_OF_WAVE = 0x2C };                           /* a picture */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_x[x] = rd(0xD77E + obj.left[x]);
        obj.speed_y[x] = 0x1B;
        object_moves(x);
        return;
    }
    if (animation_ended(x, 0xD7B2)) object_clear(x);
    else takes_box(x, 0xD966, obj.picture[x] - FIRST_OF_WAVE);
}

/* ---- beaten ---- */

void miniboss_s5x_dies(u8 x)
{
    /* 0 miniboss_s5x_cries, 1 miniboss_s5x_burns, 2 miniboss_s5x_door_comes_up */
    run_nth(0xD68E, obj.step[x], x);
}

void miniboss_s5x_cries(u8 x)
{
    obj.side[x] = 0;
    play_sound(0xE2);
    object_clear(x + 1);
    frames_left[x] = 0x40;
    obj.step[x]++;
}

/* He goes down on his knees; eight clouds of fire, each at a time and a place of its own. */
void miniboss_s5x_burns(u8 x)
{
    enum { CLOUDS = 8, WHEN = 0xD717, WHERE = 0xD71F };
    u8 cloud, n = 0;

    obj.palette[x] = 0x10;
    if (animation_ended(x, 0xD6D2)) {
        if (is_second[x]) {
            object_clear(x);
            return;
        }
        obj.picture[x] = 0;
        obj.step[x]++;
        return;
    }
    frames_left[x]--;
    while (frames_left[x] != rd(WHEN + n)) {
        if (++n >= CLOUDS) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&cloud, NULL)) return;
    object_make(FIRE_CLOUD, x, cloud);
    play_sound(0x18);
    obj.speed_x[cloud] = rd(WHERE + (n << 1));
    obj.speed_y[cloud] = rd(WHERE + 1 + (n << 1));
    object_moves(cloud);
}

/* The first, not to be seen any more, waits for the second to be beaten too; then the door rises behind the floor. */
void miniboss_s5x_door_comes_up(u8 x)
{
    enum { STANDS_AT = 0x9F, BEHIND_IT = 0x80 };

    if (obj.kind[x + 3] != 0) return;
    obj.behind[DOOR] = BEHIND_IT;
    obj.hit_by[DOOR] = 0;                                    /* the hero can't go through yet */
    add_y(DOOR, -2);
    if (obj.y_page[DOOR] != 0 || obj.y[DOOR] >= STANDS_AT) return;
    obj.y[DOOR] = STANDS_AT;
    object_clear(x);
}

/* ---- his shield and his sword ---- */

void miniboss_s5x_shield_works(u8 x)
{
    /* 0 object_set_up, 1 does_nothing, 2 miniboss_s5x_shield_falls */
    run_nth(0xD7D9, obj.state[x], x);
}

void miniboss_s5x_shield_falls(u8 x)
{
    enum { STAYS_OUTSIDE = 2 };                              /* obj.flags: isn't removed far outside the screen */

    if (obj.step[x] != 0) {
        gravity_to_limit(x);
        object_moves(x);
        return;
    }
    set_speed_x(x, nth(0xD806, obj.left[x]));
    obj.speed_y[x] = -2;
    obj.flags[x] &= ~STAYS_OUTSIDE;
    obj.step[x]++;
}

void miniboss_s5x_sword_works(u8 x)
{
    u8 knight = x - 1;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.kind[knight] != MINIBOSS) {
        object_clear(x);
        return;
    }
    copy_place_from(x, knight);
    u8 box = obj.picture[knight] - FIRST_PICTURE;
    takes_box(x, 0xD8DA, box < LAST_BOX ? box : LAST_BOX);
    obj.left[x] = obj.left[knight];
    obj.side[x] = obj.side[knight];
}
