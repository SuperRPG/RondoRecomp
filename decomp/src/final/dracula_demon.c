/* Dracula's second form: a huge winged demon. It leaps over the hero, spits three balls of fire, or walks to the edge and
 * throws a bolt of lightning. What hits its body doesn't hurt it, but stops it for a moment; only the head can be hurt.
 * Beaten, it cries out, turns white and is gone; the hall comes back, and in it Dracula as he was. He sinks to his knees,
 * and the last orb appears.
 *
 * His first form, and what both share, is in dracula_count.c. */
#include "final.h"

enum { DEAD = 0x80 };                                        /* obj.traits */
enum { I_OF_ALL_BEINGS = 0x92 };                             /* what he says at the end */
enum { STANDS = 0xB6E9 };                                    /* an animation */

#define next_shot obj.v4                                     /* the same, of the attacks alone */
#define shots_spat obj.v5

/* ---- it comes ---- */

void demon_arrives(u8 x)
{
    /* 0 demon_set_up, 1 demon_hangs_there, 2 demon_lands */
    run_nth(0xB5C1, obj.step[x], x);
}

/* A new life, and a box of its own at the head. Three more objects are the boxes of its body (dracula_box_works). */
void demon_set_up(u8 x)
{
    obj.picture[x] = 0x59;
    obj.life[x] = 0x5C;
    obj.class[x] = 0;
    obj.act[x] = 3;
    obj.traits[x] = 0;
    obj.side[x] = ENEMY;
    obj.box_x[x] = -0x18;
    obj.box_y[x] = -0x10;
    obj.box_w[x] = 0x10;
    obj.box_h[x] = 0x10;
    for (int n = 0; n < 3; n++) {
        object_clear(BOXES + n);
        object_make(BOX, x, BOXES + n);
        obj.param[BOXES + n] = 1 + n;
    }
    colors_animate(0x86, 5);
    colors_animate(0x84, 4);
    set_speed_y(x, 0);
    waits_for[x] = 0x40;
    obj.step[x]++;
}

void demon_hangs_there(u8 x)
{
    if (--waits_for[x] == 0) obj.step[x]++;
}

void demon_lands(u8 x)
{
    if (animation_ended(x, 0xB695)) {
        game.flags |= BOSS_BAR_SHOWN;
        face_hero(x);
        waits_for[x] = 0x20;
        obj.state[x]++;
        obj.step[x] = 0;
        return;
    }
    object_moves_y(x);
    add_speed_y(x, 0x000C);
    if (obj.y_page[x] == 0 && obj.y[x] >= FLOOR) obj.y[x] = FLOOR;
}

/* ---- between its attacks ---- */

void demon_stands(u8 x)
{
    demon_calls_far_lightning(x);
    demon_stops_when_hit(x);
    animate(x, STANDS);
    if (--waits_for[x] != 0) return;
    animation_restarts(x);
    obj.state[x] = rd(0xB6D9 + (next_attack[x] & 0x0F));     /* DEMON_LEAPS or DEMON_ATTACKS */
    next_attack[x]++;
    obj.step[x] = 0;
}

/* What is only there to be seen, if there is a free slot. */
static bool background_slot(u8 *slot)
{
    for (u8 n = GLITTER; n < GLITTER_END; n++) {
        if (obj.kind[n] != 0) continue;
        object_clear(n);
        *slot = n;
        return true;
    }
    return false;
}

/* Now and then: in one frame out of 32. */
void demon_calls_far_lightning(u8 x)
{
    u8 lightning;

    random_next(NULL);
    if ((game.random & 0x1F) == 0 && background_slot(&lightning)) object_make(FAR_LIGHTNING, x, lightning);
}

/* By a weapon, on its body: half as long as that weapon stops others. */
void demon_stops_when_hit(u8 x)
{
    enum { FIRST_WEAPON = 5, STOPS_FOR = 0xA27D };
    for (int n = 0; n < 3; n++) {
        u8 hit_by = obj.hit_by[BOXES + n];
        if (hit_by == 0) continue;
        if (hit_by >= FIRST_WEAPON) obj.wait[x] = rd(STOPS_FOR + hit_by) >> 1;
        return;
    }
}

/* ---- it leaps ---- */

void demon_leaps(u8 x)
{
    demon_calls_far_lightning(x);
    demon_stops_when_hit(x);
    if (obj.step[x] == 0) {
        face_hero(x);
        if (!animation_ended(x, 0xB7CE)) return;
        set_speed_x(x, nth(0xB6F6, obj.left[x]));
        set_speed_y(x, -0x0500);
        obj.step[x]++;
        return;
    }
    if (animation_ended(x, 0xB7D5)) {
        set_speed_y(x, 0);
        animation_restarts(x);
        waits_for[x] = 0x18;
        obj.state[x]--;                                      /* DEMON_STANDS */
        obj.step[x] = 0;
        return;
    }
    demon_glitters(x);
    add_speed_y(x, 0x001D);
    object_moves(x);
    if (obj.y_page[x] != 0 || obj.y[x] < FLOOR) return;
    obj.y[x] = FLOOR;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
}

/* Green sparks fall from it, one every other frame. */
void demon_glitters(u8 x)
{
    u8 spark;

    if ((frames_seen[x] & 1) != 0 || !background_slot(&spark)) return;
    object_make(DEMON_GLITTER, x, spark);
    obj.left[spark] = obj.left[x];
}

static void leaps_next(u8 x)
{
    keeps_tiles[x] = 0;
    obj.state[x] = DEMON_LEAPS;
    obj.step[x] = 0;
}

/* ---- it attacks ---- */

enum { SPITS_FIRE = 2 };                                     /* a step */

void demon_attacks(u8 x)
{
    demon_calls_far_lightning(x);
    demon_stops_when_hit(x);
    /* 0 demon_picks_attack, 1 demon_draws_breath, 2 demon_spits_fire, 3 demon_spits_again, 4 demon_walks,
       5 demon_gathers_lightning, 6 demon_throws_lightning, 7 demon_attack_ends */
    run_nth(0xB829, obj.step[x], x);
}

/* It leaps instead if it is too near to the edge it looks at. But for the left one that is asked the wrong way round:
 * it attacks only if it is there, that is, hardly ever. A hero on its left has to do with the leaps alone. */
void demon_picks_attack(u8 x)
{
    enum { LEFT_EDGE = 0x30, RIGHT_EDGE = 0xD0 };
    face_hero(x);
    bool looks_right = obj.left[x] != 0;
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) >= (looks_right ? RIGHT_EDGE : LEFT_EDGE)) {
        obj.state[x] = DEMON_LEAPS;
        obj.step[x] = 0;
        next_attack[x]--;
        return;
    }
    shots_spat[x] = 0;
    obj.step[x] = rd(0xB87A + (next_shot[x] & 7));           /* demon_draws_breath or demon_walks */
    next_shot[x]++;
}

void demon_draws_breath(u8 x)
{
    if (!animation_ended(x, 0xB8AB)) return;
    dracula_makes(GLOW, LIGHT_SLOT, x);
    obj.param[LIGHT_SLOT] = AT_ITS_MOUTH;
    keeps_tiles[x] = 1;
    obj.step[x]++;
}

/* Three, in three directions; for the first it waits until the ball at its mouth has grown. */
void demon_spits_fire(u8 x)
{
    if (obj.kind[LIGHT_SLOT] != 0) return;
    play_sound(0x26);
    dracula_makes(DEMON_FIRE, DEMON_FIRE_SLOT, x);
    obj.param[DEMON_FIRE_SLOT] = shots_spat[x];
    waits_for[x] = 0x38;
    obj.step[x]++;
}

void demon_spits_again(u8 x)
{
    if (--waits_for[x] != 0) return;
    if (++shots_spat[x] < 3) obj.step[x] = SPITS_FIRE;
    else leaps_next(x);
}

/* Backward, away from the hero, to have room for the bolt. */
void demon_walks(u8 x)
{
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) < 0x40 || SEEN_LOW(x) >= 0xC0) {
        animation_restarts(x);
        obj.step[x]++;
        return;
    }
    animate(x, STANDS);
    set_speed_x(x, nth(0xB6FA, obj.left[x]));
    object_moves_x(x);
}

void demon_gathers_lightning(u8 x)
{
    if (!animation_ended(x, 0xB969)) return;
    play_sound(0x4C);
    dracula_makes(GLOW, GLOW_SLOT, x);
    keeps_tiles[x] = 1;
    obj.param[GLOW_SLOT] = LIGHTNING_AT_ITS_MOUTH;
    obj.step[x]++;
}

void demon_throws_lightning(u8 x)
{
    if (obj.kind[GLOW_SLOT] != 0) return;
    dracula_makes(LIGHTNING_BOLT, THROWN, x);
    waits_for[x] = 0x38;
    obj.step[x]++;
}

void demon_attack_ends(u8 x)
{
    if (--waits_for[x] == 0) leaps_next(x);
}

/* ---- the end ---- */

void demon_beaten(u8 x)
{
    if (obj.state[x] < DEMON_STANDS || obj.state[x] >= DEMON_DIES || !(obj.traits[x] & DEAD)) return;
    obj.state[x] = DEMON_DIES;
    obj.step[x] = 0;
    SET16(tmp[0], 0x0500);                                   /* points, in decimal */
    if (score_add_two_bytes()) hero_gets_life();
}

void demon_dies(u8 x)
{
    /* 0 demon_cries_out, 1 demon_writhes, 2 demon_goes, 3 dracula_is_himself, 4 dracula_ends, 5 does_nothing */
    run_nth(0xB9B3, obj.step[x], x);
}

void demon_cries_out(u8 x)
{
    keeps_tiles[x] = 0;
    play_sound(I_OF_ALL_BEINGS);
    obj.side[x] = 0;
    for (int n = 0; n < 3; n++) object_clear(BOXES + n);
    animation_restarts(x);
    obj.step[x]++;
}

void demon_writhes(u8 x)
{
    if (!animation_ended(x, 0xBA04)) return;
    colors_animate(0x85, 4);
    colors_animate(0x87, 5);
    waits_for[x] = 0x40;
    obj.step[x]++;
}

void demon_goes(u8 x)
{
    if (--waits_for[x] != 0) return;
    obj.picture[x] = 0;
    waits_for[x] = 0x20;
    obj.step[x]++;
}

/* And his hall is there again. */
void dracula_is_himself(u8 x)
{
    if (--waits_for[x] != 0) return;
    colors_animate(0x86, 5);
    colors_animate(0x88, 4);
    tiles_put(0x8F, 4);
    obj.state[THRONE_HALL]++;
    obj.picture[x] = 0x11;
    obj.y[x] = 0x76;
    obj.step[x]++;
}

void dracula_ends(u8 x)
{
    bool ended;

    SET16(arg[0], 0xBA73);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        object_clear(THROWN);
        object_make(LAST_ORB, x, THROWN);
        obj.step[x]++;
    } else if (changes && obj.anim_at[x] == 2) {
        play_sound(0x90);
    }
}

/* What there is of him to hit or to touch besides his own box: obj.param says which, 0 the count's, the others the
 * demon's body. */
void dracula_box_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        u16 box = 0xBAC0 + (u8)(obj.param[x] << 2);
        obj.box_w[x] = rd(box);
        obj.box_h[x] = rd(box + 1);
        obj.box_x[x] = rd(box + 2);
        obj.box_y[x] = rd(box + 3);
        return;
    }
    if (obj.kind[DRACULA] != DRACULA_HIMSELF) {
        object_clear(x);
        return;
    }
    copy_place(DRACULA, x);
    obj.left[x] = obj.left[DRACULA];
    obj.side[x] = obj.side[DRACULA];
}
