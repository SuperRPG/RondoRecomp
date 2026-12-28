/* What comes at the hero on the docks at night (stage 5'): invisible objects that send mermen, fish, bats or
 * medusa heads as long as the hero is in the room, and the fish itself. */
#include "../level/status_bar.h"

/* ---- who sends them ---- */

enum { BAT = 0x2A, MEDUSA_HEAD = 0x38 };                     /* kinds; the mermen's and the fish's are in a table */
enum { MERMEN_AND_FISH, LOW_BATS, MEDUSAS, LOW_MEDUSAS, BATS };                      /* what this one sends */
enum { SWIMMERS = 0x28, SWIMMERS_END = 0x30 };               /* slots: no more than eight of them at once */
enum { NAME_PICTURE = 4, HIGH_UP = 0x70 };

#define sends obj.param
#define next_in_high obj.timer
#define next_in obj.v1                                       /* frames */
#define has_sent obj.v2

void docks_send_enemies(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up_from(x, 0xAD37);
        if (sends[x] != MERMEN_AND_FISH) return;
        for (int n = 0; n < 2; n++) docks_send_swimmer(x);
        return;
    }
    if (obj.picture[STAGE_NAME] == NAME_PICTURE) return;     /* not while the stage's name is there */
    if (next_in_high[x] != 0 || next_in[x] != 0) {
        add_pair(&next_in_high[x], &next_in[x], -1);
        return;
    }
    /* 0 docks_send_swimmer, 1 docks_send_bat, 2, 3 docks_send_medusa_head, 4 docks_send_bat */
    run_nth(0x91CC, sends[x], x);
}

/* A merman, mostly, and a fish now and then, while the hero is on the dock. */
void docks_send_swimmer(u8 x)
{
    if (obj.y[HERO] < HIGH_UP) {
        has_sent[x]++;
        u8 slot = SWIMMERS;
        while (obj.kind[slot] != 0) {
            if (++slot >= SWIMMERS_END) return;
        }
        object_clear(slot);
        object_make(rd(0x9204 + (has_sent[x] & 7)), x, slot);
    }
    next_in[x] = 0xA0;
}

void docks_send_bat(u8 x)
{
    u8 bat;

    if (sends[x] == BATS || obj.y[HERO] >= HIGH_UP) {
        if (!free_slot_from_30(&bat, NULL)) return;
        object_make(BAT, x, bat);
    }
    next_in[x] = 0xC0;
}

void docks_send_medusa_head(u8 x)
{
    u8 head;

    if (!free_slot_from_30(&head, NULL)) return;
    object_make(MEDUSA_HEAD, x, head);
    u8 which = sends[x] - MEDUSAS;
    obj.param[head] = which;
    random_next(NULL);
    next_in[x] = (game.random & 0x7F) + rd(0x924B + which);
}

/* ---- the fish: it swims along at the top of the water, up and down in small waves, and jumps out at the hero
 * ---- */

enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FISH_BURNS = 3 };                                     /* its last state */
enum { NEAR = 0x60, FISH_PICTURES = 0x9346, LEAPS = 0x934F };

#define fish_wave obj.timer

void leaping_fish_works(u8 x)
{
    leaping_fish_beaten(x);
    /* 0 leaping_fish_set_up, 1 leaping_fish_swims, 2 leaping_fish_leaps, 3 swimmer_burns_up */
    run_nth(0x9262, obj.state[x], x);
}

/* (the fish of stages 2 and 4' too) */
void leaping_fish_beaten(u8 x)
{
    if ((obj.traits[x] & DEAD) == 0 || obj.state[x] >= FISH_BURNS) return;
    obj.side[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.sheet[x] = 3;
    obj.picture[x] = 0;
    set_speed_y(x, -0x0102);
    obj.state[x] = FISH_BURNS;
}

/* In from one side or the other, by chance. */
void leaping_fish_set_up(u8 x)
{
    object_set_up_from(x, 0xAD37);
    random_next(NULL);
    fish_wave[x] = game.random;
    u8 side = (game.random & 1) << 2;
    set_speed_x(x, rd16(0x92D4 + side));
    set_x(x, rd16(0x92D6 + side));
    from_the_edge(x);
    random_next(NULL);
    obj.y[x] = rd(0x92DC + (game.random & 3));
    obj.left[x] = way_to_hero(x) & 1;
}

/* Near the hero one chance in 128 each frame, and eight leaps to choose from. */
void leaping_fish_swims(u8 x)
{
    animate(x, FISH_PICTURES);
    SET16(tmp[0], 0x0040);
    cosine_times(fish_wave[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves_y(x);
    fish_wave[x]++;
    object_moves_x(x);
    if (distance_x(x, NULL) >= NEAR) return;
    random_next(NULL);
    if (game.random >= 2) return;
    random_next(NULL);
    u8 leap = (game.random & 7) << 2;
    set_speed_x(x, rd16(LEAPS + leap));
    set_speed_y(x, rd16(LEAPS + 2 + leap));
    if (obj.left[x] != 0) turn_speed_x(x);
    obj.state[x]++;
}

void leaping_fish_leaps(u8 x)
{
    animate(x, FISH_PICTURES);
    swimmer_splashes(x);                                     /* where it comes out, and where it goes in again */
    add_speed_y(x, 0x20);
    object_moves(x);
}
