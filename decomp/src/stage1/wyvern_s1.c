/* The wyvern at the castle's gate, the first stage's boss. While the hero walks along the wall it crosses the sky,
 * small and far away. At the end of the wall it roars, swoops past in front, and comes down for the fight.
 *
 * It flies to and fro above the hero, beats its wings a few times on the spot, and then does one of three things: it
 * swoops down through an arc and seizes the hero with its claws, it breathes fire onto the ground, or it spits a ball
 * of fire that runs along the ground (wyvern_fire_s1.c). Beaten, it sinks behind the ground in explosions and becomes
 * the orb.
 *
 * Its two claws are objects of their own in the next slots. */
#include "../level/rooms.h"

enum { WYVERN = 0x10, CLAWS, GROUND_FIRE_SLOT = 0x13 };      /* slots */
enum { ORB = 0x22, WYVERN_FLAME = 0x25, CLAW, GROUND_FIRE = 0x28, BIG_FLAMES = 0x9E };           /* kinds */
enum { FLIES_ABOUT = 3, ATTACKS, DIES };                     /* states */
enum { SWOOPS = 2, SLOWS_DOWN };                             /* steps of an attack */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { ENEMY = 2 };                                          /* obj.side of what can be hurt, and hurts */
enum { RIGHT = 1 };                                          /* way_to_hero, and obj.left is 1 when it faces right */

#define frames_seen obj.timer
#define waits_for obj.v1                                     /* frames */
#define beats_left obj.v1                                    /* or how often it beats its wings yet */
#define next_attack obj.v2
#define is_dissolving obj.v3
#define began_near_edge obj.v4
#define dot obj.v5

static void animation_restarts(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

void wyvern_s1_works(u8 x)
{
    frames_seen[x]++;
    wyvern_s1_does_nothing(x);
    wyvern_s1_beaten(x);
    wyvern_s1_does_state(x);
    if (is_dissolving[x] != 0 || obj.picture[x] == 0) return;
    u8 needs = rd(0xB168 + obj.picture[x]);                  /* tiles, for some pictures */
    if (needs != 0) tiles_put(0x81 + needs, 5);
}

void wyvern_s1_does_nothing(u8 x)
{
}

void wyvern_s1_beaten(u8 x)
{
    if (!(obj.traits[x] & DEAD) || obj.state[x] >= DIES) return;
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

void wyvern_s1_does_state(u8 x)
{
    /* 0 wyvern_s1_set_up, 1 next_state_after_v1, 2 wyvern_s1_arrives, 3 wyvern_s1_flies_about, 4 wyvern_s1_attacks,
       5 wyvern_s1_dies */
    run_nth(0xB1E1, obj.state[x], x);
}

void wyvern_s1_set_up(u8 x)
{
    object_set_up(x, NULL);
    for (int n = 0; n < 2; n++) {
        object_clear(CLAWS + n);
        object_make(CLAW, x, CLAWS + n);
    }
    waits_for[x] = 0x40;
}

/* Every 32 frames. */
void wyvern_s1_beats_wings(u8 x)
{
    if ((frames_seen[x] & 0x1F) == 0) play_sound(0x29);
}

/* ---- it comes ---- */

enum { BEATS_WINGS = 0xB375 };                               /* an animation */

void wyvern_s1_arrives(u8 x)
{
    /* 0 wyvern_s1_starts_far_away, 1 wyvern_s1_crosses_sky, 2 wyvern_s1_waits_for_hero, 3 wyvern_s1_roars,
       4 wyvern_s1_swoops_past, 5 wyvern_s1_waits_above, 6 wyvern_s1_comes_down */
    run_nth(0xB224, obj.step[x], x);
}

void wyvern_s1_starts_far_away(u8 x)
{
    set_x(x, -0x0010);
    from_the_edge(x);
    set_y(x, 0x0030);
    set_speed_x(x, 0x00C0);
    obj.step[x]++;
}

/* From left to right, small. Then the speeds for when it swoops past are set. */
void wyvern_s1_crosses_sky(u8 x)
{
    animate(x, 0xB289);
    object_moves_x(x);
    if (SEEN_PAGE(x) != 1 || SEEN_LOW(x) < 0x20) return;
    obj.picture[x] = 0;
    set_speed_x(x, -0x0400);
    set_speed_y(x, 0x0500);
    animation_restarts(x);
    obj.step[x]++;
}

/* At the end of the wall the room locks behind the hero (castle_gate.c). */
void wyvern_s1_waits_for_hero(u8 x)
{
    if (layers.x_page[0] != 2) return;
    waits_for[x] = 0x60;
    obj.step[x]++;
}

void wyvern_s1_roars(u8 x)
{
    if (--waits_for[x] != 0) return;
    play_sound(0x84);
    set_x(x, 0x0110);
    from_the_edge(x);
    set_y(x, 0x0010);
    obj.step[x]++;
}

/* Down from the right, and up and away on the left. */
void wyvern_s1_swoops_past(u8 x)
{
    animate(x, 0xB30B);
    object_moves(x);
    add_speed_x(x, 0x0010);
    add_speed_y(x, -0x0020);
    if (obj.y_page[x] == 0 || obj.y[x] >= 0xC0) return;
    waits_for[x] = 0x40;
    obj.step[x]++;
}

void wyvern_s1_waits_above(u8 x)
{
    if (--waits_for[x] != 0) return;
    obj.side[x] = ENEMY;
    set_x(x, 0x00F0);
    set_speed_x(x, -0x00E0);
    set_speed_y(x, 0x0200);
    animation_restarts(x);
    obj.step[x]++;
}

void wyvern_s1_comes_down(u8 x)
{
    wyvern_s1_beats_wings(x);
    animate(x, BEATS_WINGS);
    object_moves(x);
    if (obj.y_page[x] != 0 || obj.y[x] < 0x40) return;
    game.flags &= ~CHIP_PLAYS;
    game.flags &= ~MUSIC_IS_OVER;
    music_play_again();
    game.flags |= BOSS_BAR_SHOWN;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* ---- it flies to and fro ---- */

void wyvern_s1_flies_about(u8 x)
{
    wyvern_s1_beats_wings(x);
    /* 0 wyvern_s1_picks_way, 1 wyvern_s1_turns, 2 wyvern_s1_flies_across, 3 wyvern_s1_turns, 4 wyvern_s1_hovers */
    run_nth(0xB397, obj.step[x], x);
}

/* For two to five beats of its wings. It turns first if it doesn't look that way. */
void wyvern_s1_picks_way(u8 x)
{
    animation_restarts(x);
    obj.step[x]++;
    random_next(NULL);
    beats_left[x] = (game.random & 3) + 2;
    began_near_edge[x] = wyvern_s1_near_edge(x, NULL, NULL);
    if (wyvern_s1_way_to_fly(x) == obj.left[x]) obj.step[x]++;
}

/* Or outside. *r_z: it is just at the right one's beginning. */
bool wyvern_s1_near_edge(u8 x, u8 *r_a, bool *r_z)
{
    enum { LEFT_EDGE = 0x38, RIGHT_EDGE = 0xC8 };
    bool outside = obj.x_page[x] != 0;
    u8 at = obj.x[x];
    if (r_a) *r_a = outside ? obj.x_page[x] : at;
    if (r_z) *r_z = !outside && at == RIGHT_EDGE;
    return outside || at < LEFT_EDGE || at >= RIGHT_EDGE;
}

/* To the other half of the screen; from outside to the hero. As way_to_hero's first bit. */
u8 wyvern_s1_way_to_fly(u8 x)
{
    if (SEEN_PAGE(x) == 0) return SEEN_LOW(x) < 0x80 ? RIGHT : 0;
    return way_to_hero(x) & RIGHT;
}

void wyvern_s1_turns(u8 x)
{
    if (!animation_ended(x, 0xB411)) return;
    obj.picture[x] = 5;
    obj.left[x] ^= 1;
    obj.step[x]++;
}

enum { STILL_NEAR_EDGE, AT_EDGE, BETWEEN };                  /* wyvern_s1_where_it_is */

/* Until it has beaten its wings often enough or is at the other edge. Then it turns to the hero. */
void wyvern_s1_flies_across(u8 x)
{
    bool stays;

    u8 speed = nth(0xB462, obj.left[x]);                     /* the low byte of what is there, for both of its bytes */
    set_speed_x(x, speed << 8 | speed);
    object_moves_x(x);
    if (!animation_ended(x, BEATS_WINGS)) return;
    u8 where = wyvern_s1_where_it_is(x, &stays);
    if (stays) return;
    if (where != AT_EDGE && --beats_left[x] != 0) return;
    beats_left[x] = 1;
    obj.step[x]++;
    if ((way_to_hero(x) & RIGHT) == obj.left[x]) obj.step[x]++;
}

/* *r_z is meant to be true as long as it hasn't left the edge where it began, so that those beats don't count. But it
 * is so at one single place only, and the others count. */
u8 wyvern_s1_where_it_is(u8 x, bool *r_z)
{
    bool at_that_place;
    bool near_edge = wyvern_s1_near_edge(x, NULL, &at_that_place);
    bool began_there = began_near_edge[x] != 0;
    if (r_z) *r_z = near_edge && began_there && at_that_place;
    if (!near_edge) return BETWEEN;
    return began_there ? STILL_NEAR_EDGE : AT_EDGE;
}

void wyvern_s1_hovers(u8 x)
{
    if (!animation_ended(x, BEATS_WINGS) || --beats_left[x] != 0) return;
    obj.state[x] = ATTACKS;
    obj.step[x] = 0;
}

/* ---- it attacks ---- */

void wyvern_s1_attacks(u8 x)
{
    /* 0 wyvern_s1_picks_attack, 1 wyvern_s1_rears, 2 wyvern_s1_swoops, 3 wyvern_s1_slows_down,
       4 wyvern_s1_breathes_fire, 5 wyvern_s1_spits_fire */
    run_nth(0xB4CA, obj.step[x], x);
}

/* Always in the same order, eight of them. */
void wyvern_s1_picks_attack(u8 x)
{
    animation_restarts(x);
    obj.step[x] = rd(0xB4EC + (next_attack[x] & 7));
    next_attack[x]++;
}

void wyvern_s1_attack_ends(u8 x)
{
    random_next(NULL);
    obj.step[x] = 0;
    animation_restarts(x);
    obj.state[x] = FLIES_ABOUT;
}

void wyvern_s1_rears(u8 x)
{
    if (!animation_ended(x, 0xB525)) return;
    play_sound(0x85);
    set_speed_x(x, nth(0xB532, obj.left[x]));
    set_speed_y(x, 0x0600);
    obj.step[x]++;
}

/* Down and up again. Only the claws are dangerous then. */
void wyvern_s1_swoops(u8 x)
{
    obj.harm[x] = 0;
    animate(x, nth(0xB575, (s8)obj.speed_y[x] < 0));
    object_moves(x);
    add_speed_y(x, -0x0030);
    if ((s8)obj.speed_y[x] >= 0 || obj.y[x] >= 0x78) return;
    obj.harm[x] = 2;
    obj.step[x]++;
}

/* Half as fast every eight frames, until it stands in the air. */
void wyvern_s1_slows_down(u8 x)
{
    animate(x, 0xB580);
    object_moves(x);
    if ((frames_seen[x] & 7) != 0) return;
    object_half_as_fast(x);
    s16 speed = obj.speed_y[x] << 8 | obj.speed_y_part[x];
    if (speed == 0 || speed == -1) wyvern_s1_attack_ends(x);
}

void wyvern_s1_breathes_fire(u8 x)
{
    enum { MOUTH_IS_OPEN = 0x0A };                           /* so far in the animation */
    bool ended;
    u8 flame;

    SET16(arg[0], 0xB62B);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        wyvern_s1_attack_ends(x);
        return;
    }
    if (changes && obj.anim_at[x] == MOUTH_IS_OPEN) play_sound(0x2A);
    if (obj.anim_at[x] < MOUTH_IS_OPEN || (frames_seen[x] & 3) != 0) return;
    if (!free_slot_from_20(&flame)) return;
    object_make(WYVERN_FLAME, x, flame);
    obj.left[flame] = obj.left[x];
}

void wyvern_s1_spits_fire(u8 x)
{
    enum { MOUTH_IS_OPEN = 0x14 };                           /* a picture */
    bool ended;

    SET16(arg[0], 0xB675);
    bool changes = animate_step(x, NULL, &ended);
    if (ended) {
        wyvern_s1_attack_ends(x);
        return;
    }
    if (!changes || obj.picture[x] != MOUTH_IS_OPEN) return;
    play_sound(0x86);
    object_make(GROUND_FIRE, x, GROUND_FIRE_SLOT);
    obj.left[GROUND_FIRE_SLOT] = obj.left[x];
}

/* ---- the claws ---- */

#define holds_hero obj.timer
#define hero_from_claw_x obj.v1                              /* where the hero was when it took hold */
#define hero_from_claw_y obj.v2

/* A pixel nearer to 0. */
static void draw_in(u8 *from_claw)
{
    if (*from_claw != 0) *from_claw += rd(0xBB60 + (*from_claw >> 7));
}

/* A claw that touches the hero in the swoop carries them along until the attack is over. At the edge of the screen it
 * holds on. */
void wyvern_claw_s1_works(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.speed_y[x] = 0x1A;                               /* so far below the wyvern's middle */
        return;
    }
    if (game.phase == PLAY_HERO_DIES) return;
    copy_place(WYVERN, x);
    u8 place = ((x - CLAWS) << 1) + obj.left[WYVERN];
    obj.speed_x[x] = rd(0xBA90 + place);
    object_moves(x);

    bool attacks = obj.state[WYVERN] == ATTACKS;
    if (holds_hero[x] == 0) {
        if (!attacks || (obj.step[WYVERN] != SWOOPS && obj.step[WYVERN] != SLOWS_DOWN)) return;
        obj.side[x] = ENEMY;
        if (obj.hit_by[x] == 0 || obj.hit_by[x] >= 5) return;          /* only the hero, not a weapon */
        hero_from_claw_x[x] = obj.x[HERO] - obj.x[x];
        hero_from_claw_y[x] = obj.y[HERO] - obj.y[x];
        holds_hero[x] = 1;
        return;
    }
    if (!wyvern_claw_s1_at_edge(x) && !attacks) {
        obj.side[x] = 0;
        holds_hero[x] = 0;
        return;
    }
    copy_place(x, HERO);
    obj.speed_x[HERO] = hero_from_claw_x[x];
    obj.speed_y[HERO] = hero_from_claw_y[x];
    object_moves(HERO);
    draw_in(&hero_from_claw_x[x]);
    draw_in(&hero_from_claw_y[x]);
    obj.speed_x[HERO] = obj.speed_x[WYVERN];                 /* for when it lets go */
    obj.speed_x_part[HERO] = obj.speed_x_part[WYVERN];
    set_speed_y(HERO, -0x0100);
    hero_is_led(2, 0);
}

bool wyvern_claw_s1_at_edge(u8 x)
{
    return SEEN_PAGE(x) != 0 || SEEN_LOW(x) >= 0xF0 || SEEN_LOW(x) < 0x10;
}

/* ---- it dies ---- */

enum { GROUND = 0xB8 };

void wyvern_s1_dies(u8 x)
{
    /* 0 wyvern_s1_lets_go, 1 next_step, 2 wyvern_s1_goes_behind_ground, 3 wyvern_s1_cries, 4 wyvern_s1_writhes,
       5 wyvern_s1_explodes, 6 wyvern_s1_dissolves */
    run_nth(0xB692, obj.step[x], x);
}

void wyvern_s1_lets_go(u8 x)
{
    object_clear(CLAWS);
    object_clear(CLAWS + 1);
    obj.side[x] = 0;
    set_speed_y(x, 0);
    animation_restarts(x);
    waits_for[x] = 0x40;
    obj.step[x]++;
}

/* From now on no sprite is shown where the ground is (split_castle_gate). */
void wyvern_s1_goes_behind_ground(u8 x)
{
    layers.x[7] = 1;
    set_speed_y(x, 0);
    animation_restarts(x);
    obj.step[x]++;
}

void wyvern_s1_cries(u8 x)
{
    play_sound(0x87);
    obj.step[x]++;
}

/* Every fourth frame, slowly faster. */
void wyvern_s1_sinks(u8 x)
{
    if ((frames_seen[x] & 3) != 0) return;
    add_speed_y(x, 0x000E);
    object_moves_y(x);
    if (obj.y[x] < GROUND) return;
    set_speed_y(x, 0);
    obj.y[x] = GROUND;
}

void wyvern_s1_writhes(u8 x)
{
    wyvern_s1_sinks(x);
    if (!animation_ended(x, 0xB74D)) return;
    waits_for[x] = 0xF0;
    obj.step[x]++;
}

void wyvern_s1_explodes(u8 x)
{
    wyvern_s1_sinks(x);
    wyvern_s1_darkens(x);
    wyvern_s1_blast_if_due(x);
    if (waits_for[x] != 0) waits_for[x]--;
    if (obj.y[x] < GROUND) return;
    set_speed_y(x, 0x0040);
    is_dissolving[x] = 1;
    obj.step[x]++;
}

/* In three steps to black. */
void wyvern_s1_darkens(u8 x)
{
    enum { WHEN = 0xB795, PALETTES = 0xB798, STEPS = 3 };
    for (int n = 0; n < STEPS; n++) {
        if (waits_for[x] != rd(WHEN + n)) continue;
        obj.palette[x] = rd(PALETTES + n);
        return;
    }
}

/* Eight explosions in every 64 frames, each at its own time and place. */
void wyvern_s1_blast_if_due(u8 x)
{
    enum { WHEN = 0xB7D7, WHERE = 0xB7DF, BLASTS = 8 };
    u8 flames, n = 0;

    while ((frames_seen[x] & 0x3F) != rd(WHEN + n)) {
        if (++n >= BLASTS) return;
    }
    game.self = x;
    game.other = n;
    if (!free_slot_from_20(&flames)) return;
    object_make(BIG_FLAMES, x, flames);
    play_sound(0x18);
    obj.speed_x[flames] = rd(WHERE + n * 2);                 /* a step of that many pixels, not a speed */
    obj.speed_y[flames] = rd(WHERE + 1 + n * 2);
    object_moves(flames);
}

/* One dot out of 64 every fourth frame, and down into the ground. Its slot is the orb's then. */
void wyvern_s1_dissolves(u8 x)
{
    object_moves_y(x);
    if ((frames_seen[x] & 3) == 0) {
        dot[x] = (dot[x] + 0x13) & 0x3F;
        wyvern_s1_loses_dots(dot[x]);
    }
    if (obj.y_page[x] != 1 || obj.y[x] < 0x10) return;
    object_clear(x);
    obj.kind[x] = ORB;
}

void wyvern_s1_loses_dots(u8 which)
{
    enum { CELLS = 0x1B };
    dots_choose(which);
    for (int n = 0; n < CELLS; n++) dots_clear_by_number(n, 0xB869);
}
