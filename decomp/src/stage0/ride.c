/* The prologue's ride: tree trunks rush past, then the carriage comes from the left, goes ahead and falls back to its
 * place, the stage's title is shown, and Richter throws off his cloak when Death attacks (death_s0.c). At the end the
 * carriage leaves with him. The room itself is one screen that doesn't move; layer 1 is the carriage, layer 5 the
 * grass.
 *
 * The carriage is made of the background and of objects: hood, wheels, two horses and the coachman. The hero isn't
 * seen before the fight: they wait with the pad held for them.
 *
 * The same room has something else in it: "To be continued...", the game's name, and that it is due in fall 1993. It
 * is probably from a disc for trying the game out. Nothing in play leads there, but a file started with II, SELECT, RUN
 * and left held on the second pad begins with the second area of its stage, and stage 0 has none: this is what is
 * there instead. */
#include "ride.h"

enum { ANNOUNCEMENT_ASKED = 0xC0 };                          /* game.stage_asked: that very stage, second area */
enum { ALREADY_THERE = 0x80 };                               /* layers.x[1], with 0xFF above it */

/* ---- the ride ---- */

#define jolt_step obj.v2
#define hero_is_shown obj.v5                                 /* from the title's end until the hero's double comes */

void ride_works(u8 x)
{
    /* 0 ride_starts, 1 ride_through_trees, 2 ride_out_of_trees, 3 ride_carriage_overtakes,
       4 ride_carriage_falls_back, 5 ride_waits_for_death, 6 ride_fight_starts, 7 carriage_only_sways,
       8 ride_carriage_leaves, 9 ride_goes_dark */
    run_nth(0xAF0E, obj.state[x], x);
}

/* Ducked and not to be seen, for as long as this is called. */
void hero_hides_on_ride(void)
{
    hero_is_led(0x10, PAD_DOWN);
    obj.picture[HERO] = 0;
}

static void announcement_comes(void)
{
    enum { LINES = 5, SUBWEAPON = 0x56, SCORE_PANEL = 0x57 };
    u8 line;

    tiles_put(0x84, 0);
    colors_animate(0x8E, 5);
    objects_clear();
    obj.picture[SUBWEAPON] = 0;
    obj.picture[SCORE_PANEL] = 0;
    for (int n = 0; n < LINES; n++) {
        free_slot_from_30(&line, NULL);
        object_make(ANNOUNCEMENT, n, line);
        obj.param[line] = n;
    }
    layers.x_high[1]++;
    music_play_again();
}

void ride_starts(u8 x)
{
    hero_hides_on_ride();
    if (game.stage_asked == ANNOUNCEMENT_ASKED) {
        announcement_comes();
        return;
    }
    object_set_up(x, NULL);
    obj.timer[x] = 0x80;
    layers.x_high[1]++;                                      /* the carriage is a screen further left */
}

void ride_next_state(u8 frames, u8 x)
{
    obj.timer[x] = frames;
    obj.state[x]++;
}

/* A tree each time the grass has gone by so many pixels: a power of 2, less 1. */
void ride_tree_if_due(u8 every, u8 x)
{
    u8 tree;

    if ((every & layers.x[5]) != 0) return;
    free_slot_from_30(&tree, NULL);
    object_make(TREE, x, tree);
}

void ride_through_trees(u8 x)
{
    hero_hides_on_ride();
    if (--obj.timer[x] != 0) ride_tree_if_due(0x1F, x);
    else ride_next_state(0, x);
}

/* Fewer of them, and now and then a bush between two. */
void ride_out_of_trees(u8 x)
{
    enum { BUSH = 1 };
    u8 bush;

    hero_hides_on_ride();
    if (--obj.timer[x] == 0) {
        ride_next_state(0x40, x);
        return;
    }
    ride_tree_if_due(0x7F, x);
    if ((layers.x[5] & 0x7F) != 0x40) return;
    random_next(NULL);
    if ((game.random & 3) != 0) return;
    free_slot_from_30(&bush, NULL);
    object_make(TREE, x, bush);
    obj.param[bush] = BUSH;
}

/* From the left, and half a screen too far. */
void ride_carriage_overtakes(u8 x)
{
    hero_hides_on_ride();
    ride_jolts(x);
    layers.speed_x[1] = 0;
    if (layers.x_high[1] == 0xFF && layers.x[1] == ALREADY_THERE) ride_next_state(ALREADY_THERE, x);
    else layers.speed_x[1] = -2;
}

void ride_carriage_falls_back(u8 x)
{
    u8 left = 1;

    hero_hides_on_ride();
    ride_jolts(x);
    layers.speed_x[1] = 0;
    if ((layers.x_high[1] | layers.x[1]) != 0) {
        layers.speed_x[1]++;
        return;
    }
    game.phase = PLAY_SHOWS_TITLE;
    obj.v1[HERO]--;
    hero.in_scene = 1;
    game.flags &= ~TITLE_WAS_SHOWN;
    stage_title_set_up(0x93D0, &left);
    ride_next_state(left, x);
}

/* Death ends this state, when he swoops in. */
void ride_waits_for_death(u8 x)
{
    if (hero_is_shown[x] == 0 && game.phase != PLAY_SHOWS_TITLE) {
        hero_is_shown[x]++;
        tiles_put(0x81, 5);
    }
    hero_hides_on_ride();
    ride_jolts(x);
}

void ride_fight_starts(u8 x)
{
    obj.state[x]++;
    ride_jolts(x);
}

/* Death is gone. When the hero stands, a double of theirs takes their place, which goes with the carriage: off to the
 * right, faster and faster. */
void ride_carriage_leaves(u8 x)
{
    ride_jolts(x);
    if ((obj.state[HERO] | obj.step[HERO]) != 0 || obj.speed_y[HERO] != 0 || hero.ground[0] == 0) return;
    u8 twin = obj.param[x];                                  /* the coachman's slot, from the room's list */
    if (hero_is_shown[x] != 0) {
        hero_is_shown[x] = 0;
        object_clear(twin);
        obj.kind[twin] = HERO_ON_RIDE;
        hero_is_led(0x10, 0);
        hero.in_scene = 2;
        card_15(0x0C);                                       /* the music fades */
        return;
    }
    add_speed_x(twin, 0x0010);
    layers.speed_x[1] = -obj.speed_x[twin];
    hero_is_led(0x10, 0);
    hero.in_scene = 2;
    obj.sheet[twin] = obj.sheet[HERO];
    obj.picture[twin] = obj.picture[HERO];
    obj.left[twin] = obj.left[HERO];
    obj.picture[HERO] = 0;
    if (layers.x_high[1] == 0xFE) ride_next_state(0x40, x);
}

void ride_goes_dark(u8 x)
{
    hero_is_led(0x10, 0);
    hero.in_scene = 2;
    obj.picture[HERO] = 0;
    layers.x[1] = 0;
    layers.x_high[1] = 1;
    if (--obj.timer[x] == 0) {
        game.leaving = 3;
        game.exit = 0x83;
    } else if (obj.timer[x] == 0x3F) {
        colors_fade_out(0x80, 5);
    }
}

/* The carriage jumps over a stone, by chance: one time in two that the grass has gone by a whole screen. */
void ride_jolts(u8 x)
{
    enum { DOWN_BY = 0xB129, DOWN_BY_HIGH = 0xB133, STEPS = 9 };
    u8 step = jolt_step[x];
    if (step == 0) {
        if (layers.x[5] != 0) return;
        random_next(NULL);
        if (game.random & 0x80) jolt_step[x]++;
        return;
    }
    jolt[x] = rd(DOWN_BY + step);
    add_pair(&layers.y_high[1], &layers.y[1], -(rd(DOWN_BY_HIGH + step) << 8 | rd(DOWN_BY + step)));
    jolt_step[x] = step == STEPS ? 0 : step + 1;
}

/* ---- what passes ---- */

/* The room's first ones come from its list and have their place already. */
void ride_tree_works(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    obj.sheet[x] = 6;
    u8 which = obj.param[x];
    obj.picture[x] = rd(0xB17E + which);
    if (obj.layer[x] != 0) return;
    set_x(x, 0x0120);
    from_the_edge(x);
    obj.y[x] = rd(0xB180 + which);
    goes_with_layer(x, 6);
}

/* Dracula's castle on the horizon, when Death is about to leave. */
void far_castle_passes(u8 x)
{
    if (obj.state[x] != 0) {
        object_moves(x);
        return;
    }
    object_set_up(x, NULL);
    obj.picture[x] = 0x6F;
    set_x(x, 0x0120);
    from_the_edge(x);
    set_y(x, 0x0038);
    set_speed_x(x, -0x0020);
}

/* ---- the carriage ---- */

/* The room's list has the places of its parts for a carriage that is there; they start a screen further left, like
 * the layer. */
static void carriage_part_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.x_page[x]--;
}

void carriage_hood_works(u8 x)
{
    if (obj.state[x] == 0) {
        carriage_part_set_up(x);
        obj.picture[x] = 6;
    }
    obj.y[x] += jolt[RIDE];
}

void carriage_wheel_works(u8 x)
{
    if (obj.state[x] == 0) carriage_part_set_up(x);
    obj.y[x] += jolt[RIDE];
    animate(x, nth(0xB250, obj.param[x]));
}

/* The two horses run differently while the carriage is overtaking. */
void carriage_horse_works(u8 x)
{
#define has_overtaken obj.timer
    if (obj.state[x] == 0) carriage_part_set_up(x);
    u8 run = obj.param[x];
    if (has_overtaken[x] == 0) {
        if (obj.state[RIDE] < CARRIAGE_FALLS_BACK) {
            run += 2;
        } else {
            animation_restarts(x);
            has_overtaken[x]++;
        }
    }
    animate(x, nth(0xB1F5, run));
}

/* The driver's seat in front is no place to fight: the hero gets no further. */
void carriage_front_works(u8 x)
{
    enum { FRONT = 0xC0 };
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
    } else if (obj.x[HERO] >= FRONT) {
        obj.x[HERO] = FRONT - 1;
    }
}

/* Richter in his cloak, with the reins. When Death attacks he throws the cloak off, and it flies away behind. */
void coachman_works(u8 x)
{
    enum { NOT_YET, DRIVES, THROWS_OFF_CLOAK };
#define cracks_whip obj.timer
    switch (obj.state[x]) {
    case NOT_YET:
        carriage_part_set_up(x);
        return;
    case DRIVES:
        if (obj.state[RIDE] == FIGHT_STARTS) {
            obj.picture[x] = 0x1C;
            obj.v1[x] = 0x0A;
            obj.state[x]++;
            return;
        }
        if (cracks_whip[x] == 0 && obj.state[RIDE] == CARRIAGE_OVERTAKES && (layers.x[1] & 0x7F) == 0) {
            play_sound(0x72);
            animation_restarts(x);
            cracks_whip[x]++;
        }
        if (cracks_whip[x] == 0) animate(x, 0xB2FA);
        else if (animation_ended(x, 0xB2FF)) cracks_whip[x] = 0;
        return;
    case THROWS_OFF_CLOAK:
        if (--obj.v1[x] != 0) return;
        goes_with_layer(x, 5);
        obj.state[x]++;
        return;
    default:                                                 /* now it is the cloak alone */
        obj.y[x]++;
        if ((s8)SEEN_LOW(x) < 0 || (s8)SEEN_PAGE(x) >= 0) return;
        tiles_put(0x82, 5);
        object_clear(x);
    }
}

/* The hero's double, while the carriage leaves: it goes along with it. */
void hero_on_ride_works(u8 x)
{
    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    obj.x[x] = obj.x[HERO];
    obj.y[x] = obj.y[HERO];
    goes_with_layer(x, 1);
}

/* ---- the announcement ---- */

/* Five lines that come in from both sides. The last one then waits, for RUN or for 21 seconds, and takes everything
 * away in three steps; after that the game starts anew with the logo. */
void announcement_works(u8 x)
{
    enum { X = 0xB44E, Y = 0xB453, X_PAGE = 0xB458, Y_PAGE = 0xB45D };
    enum { SPEED_X = 0xB462, SPEED_Y = 0xB467, FRAMES = 0xB46C };
    enum { LAST_LINE = 4 };
    u8 line = obj.param[x];

    hero_hides_on_ride();
    game.cannot_pause = 1;
    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        obj.picture[x] = 0x1E + line;
        obj.x[x] = rd(X + line);
        obj.x_page[x] = rd(X_PAGE + line);
        obj.y[x] = rd(Y + line);
        obj.y_page[x] = rd(Y_PAGE + line);
        obj.speed_x[x] = rd(SPEED_X + line);
        obj.speed_y[x] = rd(SPEED_Y + line);
        obj.timer[x] = rd(FRAMES + line);
        return;
    case 1:
        object_moves(x);
        if (--obj.timer[x] != 0) return;
        if (line == LAST_LINE) colors_animate(0x82, 5);
        obj.v1[x] = 5;
        obj.state[x]++;
        return;
    case 2:
        if (line != LAST_LINE) return;
        if (!(pads_pressed[0] & PAD_RUN) && (announcement_waits(x) || announcement_long_wait(x))) return;
        card_15(0x0C);
        colors_fade_out(0x81, 5);
        obj.timer[x] = 0x50;
        obj.state[x]++;
        return;
    case 3:
    case 4:
        if (announcement_waits(x)) return;
        colors_fade_out(obj.state[x] == 3 ? 0x82 : 0x83, 5);
        obj.timer[x] = 0x80;
        obj.state[x]++;
        return;
    default:
        if (announcement_waits(x)) return;
        game.leaving = 3;
        game.exit = 0x83;
    }
}

/* 256 frames each. */
bool announcement_long_wait(u8 x)
{
    obj.v1[x]--;
    return announcement_goes_on(obj.v1[x] == 0);
}

bool announcement_waits(u8 x)
{
    obj.timer[x]--;
    return announcement_goes_on(obj.timer[x] == 0);
}

bool announcement_goes_on(bool over)
{
    return !over;
}
