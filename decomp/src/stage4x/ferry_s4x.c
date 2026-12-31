/* The ferry at the river in the forest of stage 4'. The ferryman stands in his boat; when the hero steps in he says
 * that he'll take them to a good place (ferryman_words.c), and rows off to the right with four strokes of his oar.
 * At the other bank he waits. Each time the hero steps into the boat again he speaks and throws them something:
 * food first, and from then on the key, which opens the gate at the end of the forest (ways_s4x.c). The ferry of
 * stage 2' (stage2x/ferry.c) is much the same. */
#include "../hero/hero.h"

enum { WORDS = 0x4A };                                       /* a kind */
enum { WORDS_SLOT = 0x10, THING_SLOT = 0x11 };
enum { DECK = 0x1630 };                                      /* for hero_lands_on: 0x30 to each side, 0x16 up */
enum { FLOATS_AT = 0xBC, DIPS = 0x0140 };                    /* the boat: how high; its speed as the hero lands on it */
enum { MOVES_WITH_ROOM = 1 };                                /* obj.flags; the boat does it by itself, more exactly */
enum { WAITS_THERE = 4 };                                    /* a state */

#define hero_aboard obj.timer
#define waits_for obj.v1                                     /* frames */
#define strokes obj.v2
#define has_spoken obj.v3                                    /* so many times, up to 3 */

void ferry_s4x_works(u8 x)
{
    /* 0 ferry_s4x_set_up, 1 ferry_s4x_waits, 2 ferryman_s4x_speaks, 3 ferry_s4x_sails; and at the other bank
     * 4 ferry_s4x_waits, 5 ferryman_s4x_gives_item, 6 ferry_s4x_waits_at_dock */
    run_nth(0xDBB5, obj.state[x], x);
}

static bool hero_stands_in(u8 x)
{
    SET16(tmp[8], DECK);
    return hero_lands_on(x);
}

static bool hero_is_on_ground(void)
{
    return (hero.ground[0] | hero.ground[1] | hero.ground[2]) & SOLID;
}

void ferry_s4x_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.left[x] = 1;
}

/* Until the hero steps in; then they stand still and look, and listen. */
void ferry_s4x_waits(u8 x)
{
    enum { WHICH_WORDS_END = 3 };

    if (!hero_stands_in(x)) return;
    object_clear(WORDS_SLOT);
    object_make(WORDS, x, WORDS_SLOT);
    obj.param[WORDS_SLOT] = has_spoken[x];
    if (has_spoken[x] < WHICH_WORDS_END) has_spoken[x]++;
    set_speed_y(x, DIPS);
    hero_aboard[x] = 1;
    waits_for[x] = 0x80;
    obj.v1[HERO] = 0xC0;                                     /* frames, with nothing pressed */
    hero.in_scene = 2;
    obj.v2[HERO] = 0;
    obj.flags[x] |= MOVES_WITH_ROOM;
    obj.state[x]++;
}

void ferryman_s4x_speaks(u8 x)
{
    hero_stands_in(x);
    floats_up_to(FLOATS_AT, x);
    if (--waits_for[x] == 0) obj.state[x]++;
}

/* ---- across the river ---- */

void ferry_s4x_sails(u8 x)
{
    moves_with_layer_exactly(x);
    floats_up_to(FLOATS_AT, x);
    ferryman_s4x_rows(x);
    if (waits_for[x] != 0) waits_for[x]--;
    else ferry_s4x_carries_hero(x);
}

/* When the hero leaves the boat it doesn't notice them for eight frames. */
void ferry_s4x_carries_hero(u8 x)
{
    if (!hero_stands_in(x)) {
        if (hero_aboard[x]) waits_for[x] = 8;
        hero_aboard[x] = 0;
        return;
    }
    game.hero_flags = (game.hero_flags | CARRIED_ACROSS) & ~(OBJECT_RIGHT | OBJECT_LEFT);
    game.carried_x_part = obj.speed_x_part[x];
    game.carried_x = obj.speed_x[x];
    if (!hero_aboard[x] && obj.y[x] == FLOATS_AT) set_speed_y(x, DIPS);
    hero_aboard[x] = 1;
}

/* Each stroke drives the boat on, and it slows down until the next. After the last it is there, and once the hero
 * is on the ground the ride is over. */
void ferryman_s4x_rows(u8 x)
{
    enum { STROKES = 4, OAR_PULLS = 3 };                     /* (the second is a picture) */

    if (strokes[x] < STROKES && animate(x, 0xDD25) && obj.picture[x] == OAR_PULLS) {
        strokes[x]++;
        set_speed_x(x, 0x0170);
        object_moves_x(x);
        return;
    }
    add_speed_x(x, -4);
    if ((s8)obj.speed_x[x] < 0) {
        set_speed_x(x, 0);
        if (strokes[x] == STROKES && hero_is_on_ground()) {
            obj.flags[x] &= ~MOVES_WITH_ROOM;
            obj.state[x]++;
        }
    }
    object_moves_x(x);
}

/* ---- at the other bank ---- */

/* When he has spoken he throws it, up and to the right. Who has the key already gets the potion that makes them
 * invisible. */
void ferryman_s4x_gives_item(u8 x)
{
    enum { THINGS = 0xDDF0, KEY_OR_POTION = 0xDDF4 };        /* tables of kinds: by how often he has spoken; and for */
    enum { ONE_OF_THESE = 0xFF, HAS_KEY = 7 };               /* this, by game.subweapon */

    u8 state = obj.state[x];
    ferryman_s4x_speaks(x);
    if (obj.state[x] == state) return;
    u8 thing = rd(THINGS + has_spoken[x]);
    if (thing == ONE_OF_THESE) thing = rd(KEY_OR_POTION + (game.subweapon == HAS_KEY));
    object_clear(THING_SLOT);
    object_make(thing, x, THING_SLOT);
    obj.y[THING_SLOT] -= 0x18;
    obj.x[THING_SLOT] -= 0x10;
    obj.speed_y[THING_SLOT] = -6;
    set_speed_x(THING_SLOT, 0x0180);
    obj.v11[THING_SLOT] = 0x50;                              /* so long it can't be taken */
}

/* Until the hero has stepped out; then it all begins again. */
void ferry_s4x_waits_at_dock(u8 x)
{
    floats_up_to(FLOATS_AT, x);
    if (waits_for[x] == 0) ferry_s4x_carries_hero(x);
    else waits_for[x]--;
    obj.flags[x] &= ~MOVES_WITH_ROOM;
    if (hero_is_on_ground()) obj.state[x] = WAITS_THERE;
}
