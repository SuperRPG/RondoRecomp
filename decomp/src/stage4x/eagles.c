/* The eagles of stage 4' and what comes with them. In the forest one after another flies across, each with a fleaman
 * in its claws; it lets go of him over the hero, and he falls on the ground and hops at them. Over the river one
 * brings a basket, out of which things drop when it is struck, and at the end another brings a wooden signpost and
 * lets it fall on the bank (river_ride.c): the hero can read there which valley this is. Bats that fly in waves, four
 * in a row, come over the water with the ferry.
 *
 * One sender makes them all but those over the river: eagles, bats, and the frogs in the pool (frogs_s4x.c). */
#include "../hero/hero.h"
#include "../level/rooms.h"
#include "../level/status_bar.h"

enum { EAGLE = 0x2C, FLEAMAN = 0x2D, SIGN = 0xC7, BAT = 0x49, FROG = 0xCB, FLAMES = 0x9B };      /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { STAYS_IN_PICTURE = 1 };                               /* obj.flags */
enum { TO_THE_RIGHT = 1 };                                   /* way_to_hero */

static u8 chance(void)
{
    random_next(NULL);
    return game.random;
}

/* ---- who sends them ---- */

#define sends_what obj.param
#define next_in obj.timer
#define waves_sent obj.v2                                    /* (nobody counts them) */

/* the bats' */
#define bat_waits obj.v4                                     /* frames until it starts */
#define bat_place obj.v3                                     /* in the row */
#define bat_height obj.v5                                    /* which of four */

static void sends_eagle(u8 x)
{
    enum { FIRST = 0x1A, END = 0x20 };                       /* slots: one for the eagle, one for its fleaman */
    u8 screen = layers.x_page[0];
    if (screen != 2 && screen != 4) return;
    u8 eagle = FIRST;
    while (obj.kind[eagle] != 0) {
        eagle += 2;
        if (eagle >= END) return;
    }
    object_make(EAGLE, x, eagle);
    next_in[x] = (chance() & 0x3F) + 0x50;
}

static void sends_frog(u8 x)
{
    u8 frog;
    if (!free_slot_from_30(&frog, NULL)) return;
    object_make(FROG, x, frog);
    next_in[x] = 0x80;
}

static void sends_bats(u8 x)
{
    enum { FIRST = 0x20, END = 0x40, IN_A_ROW = 4 };
    if (waves_sent[x] >= 0x80) return;
    u8 slot = FIRST;
    while ((obj.kind[slot] | obj.kind[slot + 1] | obj.kind[slot + 2] | obj.kind[slot + 3]) != 0) {
        slot += IN_A_ROW;
        if (slot >= END) return;
    }
    u8 height = chance() & 3;
    for (u8 place = IN_A_ROW; place-- != 0; slot++) {
        object_clear(slot);
        object_make(BAT, x, slot);
        bat_place[slot] = place;
        bat_height[slot] = height;
    }
    next_in[x] = 0xF0;
}

/* Not while the stage's name is there. */
void flyer_sender_s4x_works(u8 x)
{
    enum { EAGLES = 0, FROGS = 2 };                          /* else it is the bats */
    enum { NAME_PICTURE = 4 };

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if (obj.picture[STAGE_NAME] == NAME_PICTURE) return;
    if (next_in[x] != 0) {
        next_in[x]--;
        return;
    }
    switch (sends_what[x]) {
    case EAGLES:
        sends_eagle(x);
        return;
    case FROGS:
        sends_frog(x);
        return;
    }
    sends_bats(x);
}

/* ---- the bats: small and gray, with red under their wings ---- */

/* They are only there between the first two screens of the room and the last. */
static bool no_bats_here(void)
{
    return layers.x_page[0] == layers.last_page || layers.x_page[0] < 2;
}

/* From the side that the hero looks to, at about their height; up and down as it flies. */
#define bat_angle obj.timer
void wave_bat_works(u8 x)
{
    enum { WAITS_FOR = 0xC420, HEIGHTS = 0xC424 };           /* by place; from the hero's */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        if (no_bats_here()) {
            object_clear(x);
            return;
        }
        if (obj.left[HERO] == 0) {
            set_x(x, 0x0140);
            from_the_edge(x);
            set_speed_x(x, -0x0140);
        } else {
            obj.left[x] = 1;
            set_x(x, -0x0040);
            from_the_edge(x);
            set_speed_x(x, 0x0140);
        }
        bat_waits[x] = rd(WAITS_FOR + bat_place[x]);
        obj.v2[x]++;
        set_y(x, AT_Y(HERO));
        obj.speed_y[x] = rd(HEIGHTS + bat_height[x]);
        object_moves_y(x);
        return;
    }
    if (bat_waits[x] != 0) {
        bat_waits[x]--;
        if (no_bats_here()) object_clear(x);
        return;
    }
    animate(x, 0xC417);
    SET16(tmp[0], 0x0100);
    cosine_times(bat_angle[x]);
    set_speed_y(x, PTR(arg[4]));
    object_moves(x);
    bat_angle[x] += 2;
}

/* ---- an eagle with a fleaman ---- */

enum { EAGLE_FLIES = 1, EAGLE_LETS_GO = 3, EAGLE_FALLS };    /* its states */
enum { NEAR_HERO = 1, HAS_LET_GO = 0x80 };                   /* eagle_sees */

#define eagle_frames obj.v1                                  /* counted */
#define eagles_fleaman obj.v2                                /* his slot: the one after its own */
#define eagle_sees obj.v3
/* the fleaman */
#define fleamans_eagle obj.param                             /* its slot; 0: he is by himself */
#define fleaman_jump obj.timer

void eagle_works(u8 x)
{
    eagle_frames[x]++;
    eagle_sees_hero(x);
    eagle_dies_when_beaten(x);
    /* 0 eagle_set_up, 1 eagle_flies, 2 eagle_flaps_hard, 3 eagle_lets_go, 4 falls_in_flames, 5 raft_skeleton_bone_flies
     * (it never gets there) */
    run_nth(0xC443, obj.state[x], x);
}

void eagle_sees_hero(u8 x)
{
    if (eagle_sees[x] & HAS_LET_GO || distance_x(x, NULL) >= 0x30) return;
    eagle_sees[x] = NEAR_HERO;
}

/* The ones over the river too. */
void eagle_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= EAGLE_FALLS || !(obj.traits[x] & DEAD)) return;
    obj.picture[x] = 5;
    set_speed_y(x, 0);
    obj.state[x] = EAGLE_FALLS;
    obj.step[x] = 0;
    obj.side[x] = 0;
}

/* From the side the hero is near, or if they are in the middle, from either; high up, at one of eight heights. */
void eagle_set_up(u8 x)
{
    enum { FROM_SIDES = 0xC4F2, HEIGHTS = 0xC4FA };          /* a place and a speed for each side */
    u8 heros = obj.x[HERO];
    u8 fleaman = x + 1;

    object_set_up(x, NULL);
    u8 right = heros >= 0x40 && heros < 0xC0 ? chance() & 1 : heros >> 7;
    set_x(x, nth(FROM_SIDES, right << 1));
    from_the_edge(x);
    set_speed_x(x, nth(FROM_SIDES + 2, right << 1));
    obj.y_page[x] = 0;
    obj.y[x] = rd(HEIGHTS + (chance() & 7));
    obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
    if (obj.kind[fleaman] != 0) {
        object_clear(x);
        return;
    }
    object_clear(fleaman);
    object_make(FLEAMAN, x, fleaman);
    obj.left[fleaman] = obj.left[x];
    fleamans_eagle[fleaman] = x;
    eagles_fleaman[x] = fleaman;
}

void eagle_flies(u8 x)
{
    object_moves_x(x);
    animate(x, 0xC52D);
    if (eagle_sees[x] == NEAR_HERO) {
        obj.state[x] = EAGLE_LETS_GO;
        return;
    }
    if (eagle_sees[x] & HAS_LET_GO && (chance() & 0x7F) == 0) obj.state[x]++;
}

void eagle_flaps_hard(u8 x)
{
    if (animation_ended(x, 0xC56E)) obj.state[x]--;
}

void eagle_lets_go(u8 x)
{
    if (!animation_ended(x, 0xC566)) return;
    fleamans_eagle[eagles_fleaman[x]] = 0;
    eagle_sees[x] = HAS_LET_GO;
    obj.state[x] = EAGLE_FLIES;
}

/* ---- the fleaman ---- */

enum { FLEAMAN_GETS_READY = 3, FLEAMAN_IN_THE_AIR = 5 };     /* his states */

void fleaman_s4x_works(u8 x)
{
    /* 0 fleaman_s4x_set_up, 1 fleaman_s4x_waits, 2 fleaman_s4x_is_carried, 3 fleaman_gets_ready, 4 fleaman_s4x_jumps,
     * 5 fleaman_is_in_the_air */
    run_nth(0xC809, obj.state[x], x);
}

void fleaman_s4x_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.palette[x] = 0x8C;
    if (fleamans_eagle[x] != 0) obj.state[x]++;
}

void fleaman_s4x_waits(u8 x)
{
    animate(x, 0xC846);
    obj.left[x] = way_to_hero(x) & TO_THE_RIGHT;
    if (distance_x(x, NULL) < 0x60) obj.state[x] = FLEAMAN_GETS_READY;
}

/* Until the eagle lets go of him or is beaten. */
void fleaman_s4x_is_carried(u8 x)
{
    u8 eagle = fleamans_eagle[x];
    if (eagle != 0 && obj.kind[eagle] == EAGLE) {
        copy_place(eagle, x);
        obj.speed_y[x] = 0x14;                               /* he hangs below it */
        object_moves_y(x);
        return;
    }
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.state[x] = FLEAMAN_IN_THE_AIR;
}

/* As fleaman_jumps in enemies/fleaman_skeleton.c, with a table of its own: where each side's jumps are in it, and
 * their speeds. */
void fleaman_s4x_jumps(u8 x)
{
    enum { JUMPS = 0xC934 };
    u8 at = (fleaman_jump[x] << 2) + rd(JUMPS + obj.left[x]);
    set_speed_x(x, rd16(JUMPS + 2 + at));
    fleaman_s4x_leaves_ground(rd(JUMPS + 5 + at), x, at);
}

void fleaman_s4x_leaves_ground(u8 speed, u8 x, u8 at)
{
    enum { JUMPS_PART = 0xC938 };
    obj.speed_y[x] = speed;
    obj.speed_y_part[x] = rd(JUMPS_PART + at);
    obj.state[x]++;
}

/* ---- the eagles over the river, and their load ---- */

/* It flies in, stays over the hero for a while, and flies off; the one with the signpost lets go of it. */
void river_eagle_works(u8 x)
{
    eagle_frames[x]++;
    eagle_dies_when_beaten(x);
    /* 0 river_eagle_set_up, 1 river_eagle_comes, 2 river_eagle_stays, 3 river_eagle_flies, 4 falls_in_flames */
    run_nth(0xC5B1, obj.state[x], x);
}

#define river_angle obj.v10                                  /* where it flies to: it turns slowly */
#define river_angle_part obj.hit
#define stays_for obj.timer
#define with_signpost obj.param

/* Above the right end of the picture; what it carries goes in the slot after its own. */
void river_eagle_set_up(u8 x)
{
    enum { LOAD = 0xB0 };                                    /* a kind */

    object_set_up(x, NULL);
    set_x(x, 0x0118);
    set_y(x, -0x0018);
    river_angle[x] = 0x50;
    u8 load = x + 1;
    object_clear(load);
    obj.kind[load] = LOAD;
    obj.param[load] = with_signpost[x];
}

/* Until it is near the hero; the one with the signpost to a place in the picture. */
void river_eagle_comes(u8 x)
{
    river_eagle_flies(x);
    if (!with_signpost[x]) {
        if (distance_x(x, NULL) >= 0x30) return;
        obj.state[x]++;
        stays_for[x] = 0xE0;
        return;
    }
    if (obj.x_page[x] != 0 || obj.x[x] >= 0xC8) return;
    obj.state[x]++;
    stays_for[x] = 0x80;
}

/* In one place. Then the signpost falls. */
void river_eagle_stays(u8 x)
{
    animate(x, 0xC56E);
    if (--stays_for[x] != 0) return;
    obj.state[x]++;
    if (with_signpost[x]) obj.state[x + 1]++;
}

/* Down to the left at first, and then up in a wide curve, until it is gone. */
void river_eagle_flies(u8 x)
{
    enum { IS_GONE = 0xF0 };                                 /* an angle */

    animate(x, 0xC52D);
    SET16(tmp[0], 0x0180);
    set_speed_by_angle(river_angle[x], x);
    add_pair(&river_angle[x], &river_angle_part[x], 0x0060);
    if (river_angle[x] >= IS_GONE) {
        object_clear(x);
        return;
    }
    object_moves_x(x);
    object_moves_y(x);
}

/* In the slot after the eagle's. */
#define load_is_signpost obj.param
#define cannot_be_hit obj.v11                                /* for so many frames */

/* A basket: a thing drops out of it each time it is hit. */
static void basket_is_hit(u8 x)
{
    enum { HERO_WEAPONS = 5, THINGS = 0xC770 };              /* obj.hit_by from there on; sixteen kinds, by chance */
    u8 thing, flames;

    if (obj.hit_by[x] < HERO_WEAPONS) return;
    cannot_be_hit[x] = 0x10;
    if (!free_slot_from_20(&thing)) return;
    game.other = thing;
    object_make(rd(THINGS + (chance() >> 4)), x, thing);
    eagle_load_height(thing);
    if (!free_slot_from_50(&flames)) return;
    object_make(FLAMES, x, flames);
    eagle_load_height(flames);
}

/* The signpost comes down on the bank and stands; what the hero reads there is another object. */
static void load_falls(u8 x)
{
    enum { SHAPES = 0x971A, FOOT = 0x1C, SIGN_SLOT = 0x48 };

    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    SET16(tmp[0], AT_X(x));
    SET16(tmp[2], AT_Y(x) + FOOT);
    if (!(ground_shape_at(SHAPES, NULL) & SOLID)) {
        gravity_to_limit(x);
        object_moves_y(x);
        return;
    }
    obj.y[x] -= tmp[2];                                      /* so far it is in the ground */
    if (obj.kind[SIGN_SLOT] != 0) return;
    object_clear(SIGN_SLOT);
    object_make(SIGN, x, SIGN_SLOT);
}

void eagle_load_works(u8 x)
{
    enum { SET_UP, HANGS };                                  /* and then it falls: the eagle sets that */
    enum { SIGNPOST_PICTURE = 0x15 };

    switch (obj.state[x]) {
    case SET_UP:
        object_set_up(x, NULL);
        obj.box_y[x] = 0x14;
        obj.sheet[x] = 6;
        obj.flags[x] |= STAYS_IN_PICTURE;
        animate(x, 0xC767);
        if (load_is_signpost[x]) obj.picture[x] = SIGNPOST_PICTURE;
        eagle_load_hangs(x);
        return;
    case HANGS:
        if (obj.kind[x - 1] == 0) {
            object_clear(x);
            return;
        }
        eagle_load_hangs(x);
        if (load_is_signpost[x]) return;
        animate(x, 0xC767);
        basket_is_hit(x);
        return;
    }
    load_falls(x);
}

void eagle_load_hangs(u8 x)
{
    u8 eagle = x - 1;
    set_x(x, AT_X(eagle));
    set_y(x, AT_Y(eagle) + 0x10);
}

/* What comes out of the basket does so where that is, below the object's place. */
void eagle_load_height(u8 thing)
{
    obj.y[thing] += 0x14;
}

/* When the hero stands at the signpost and UP is pressed a speech bubble comes up over them, with the valley's name
 * in it, a letter at a time: the valley of death. (The board in the town, stage1/town_ways.c, is the same.) */
void valley_sign_works(u8 x)
{
    enum { NEAR = 0x0C };                                    /* pixels to each side */
    bool ended;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.sheet[x] = 6;
        return;
    }
    if (obj.step[x] == 0) {
        bool before_it = obj.state[HERO] == 0 && (u8)(obj.x[HERO] - obj.x[x] + NEAR) < 2 * NEAR;
        if (!before_it || !(game.pressed & UP)) return;
        obj.step[x]++;
        obj.x[x] = obj.x[HERO];
        obj.y[x] = obj.y[HERO] - 0x28;
        return;
    }
    hero_is_led(0xC0, UP);                                   /* they look up at it */
    SET16(arg[0], 0xC780);
    bool next_picture = animate_step(x, NULL, &ended);
    if (ended) {
        obj.step[x] = 0;
        obj.picture[x] = 0;
        obj.v1[HERO] = 0;
        return;
    }
    if (next_picture) play_sound(0x3B);
}
