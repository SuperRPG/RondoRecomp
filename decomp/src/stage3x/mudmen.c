/* The mud in the graveyard's hollows and in the caves, and the mudmen that live in it.
 *
 * The hero sinks into the mud, first fast and then slower, gets along at a quarter of their speed, and jumps out of it
 * only a little way: whoever stays in it goes under. When they have left, it closes again. As long as such a place is
 * near, one mudman after the other rises somewhere in it, trudges off to where the hero was, and sinks back at the
 * edge. Beaten, one bursts into eight splashes of mud. */
#include "objects.h"

enum { MUDMAN = 0x36, MUD_SPLASH, SMALL_FLAMES = 0x9C };     /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */

/* ---- the mud ---- */

#define mud_place obj.param                                  /* which of the places: how wide and deep it is */
#define mud_depth obj.timer                                  /* what is left of it under the hero's feet */
#define hero_in_mud obj.v1
#define hero_in_mud_for obj.v2                               /* frames, up to 8 */
enum { HALF_WIDTHS = 0xB11F, DEPTHS = 0xB123 };              /* tables, by place */

static s16 half_hero_speed_x(void)
{
    return (s16)(obj.speed_x[HERO] << 8 | obj.speed_x_part[HERO]) >> 1;
}

static void hero_leaves_mud(u8 x)
{
    enum { HERO_DIES = 4 };                                  /* game.phase */

    if (mud_depth[x] < rd(DEPTHS + mud_place[x])) mud_depth[x]++;
    if (hero_in_mud[x] != 0 && obj.speed_y[HERO] != 0 && game.phase != HERO_DIES) {
        set_speed_x(HERO, half_hero_speed_x());
        set_speed_y(HERO, -0x0340);
    }
    hero_in_mud[x] = 0;
    hero_in_mud_for[x] = 0;
}

/* The ground they stand on is this object, which gets lower under them, and carries them against the way they walk: not
 * at all forward in one frame, half as far as they would go in the next. */
void swamp_mud_works(u8 x)
{
    enum { BELOW_SCREEN = 0xFA, SINKS_FAST_FOR = 8 };
    enum { BESIDE_OBJECT = 6, CARRIED_ACROSS = 0x10 };       /* game.hero_flags */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        mud_depth[x] = rd(DEPTHS + mud_place[x]);
        return;
    }
    if (obj.y_page[HERO] == 1 || obj.y[HERO] >= BELOW_SCREEN) return;
    tmp[8] = rd(HALF_WIDTHS + mud_place[x]);
    tmp[9] = mud_depth[x];
    if (mud_depth[x] == 0) return;
    bool in_it = hero_lands_on(x);
    game.hero_flags &= ~BESIDE_OBJECT;
    if (!in_it) {
        hero_leaves_mud(x);
        return;
    }
    hero_in_mud[x] = 1;
    game.hero_flags |= CARRIED_ACROSS;
    int back = -(obj.speed_x[HERO] << 8 | obj.speed_x_part[HERO]);
    if (hero_in_mud_for[x] < SINKS_FAST_FOR) {
        mud_depth[x] -= rd(0xB198 + hero_in_mud_for[x]);
        hero_in_mud_for[x]++;
    } else if (!(game.frame & 1)) {
        back = (s16)back >> 1;
        mud_depth[x]--;
    }
    set_pair(&game.carried_x, &game.carried_x_part, back);
}

/* ---- who sends the mudmen: an object at the same place ---- */

#define next_in_high obj.timer                               /* frames until the next */
#define next_in_low obj.v1

void mudmen_come(u8 x)
{
    u8 mudman;

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    if ((next_in_high[x] | next_in_low[x]) != 0) {
        add_pair(&next_in_high[x], &next_in_low[x], -1);
        return;
    }
    if (!slot_for_mudman(&mudman)) return;
    object_make(MUDMAN, x, mudman);
    set_pair(&next_in_high[x], &next_in_low[x], nth(0xBA3F, chance_from_objects(x, true) & 3));
}

/* Four slots: there are never more of them. */
bool slot_for_mudman(u8 *slot)
{
    enum { FIRST = 0x1C, END = 0x20 };

    u8 y = FIRST;
    while (y < END && obj.kind[y] != 0) y++;
    if (slot) *slot = y;
    if (y == END) return false;
    object_clear(y);
    return true;
}

/* ---- the mudman ---- */

enum { MUDMAN_COMES, MUDMAN_SINKS = 3, MUDMAN_BURNS };       /* some of its states */

void mudman_works(u8 x)
{
    mudman_dies_when_beaten(x);
    mudman_box_by_picture(x);
    /* 0 mudman_comes, 1 mudman_rises, 2 mudman_walks, 3 mudman_sinks_back, 4 mudman_burns */
    run_nth(0xBA72, obj.state[x], x);
}

void mudman_dies_when_beaten(u8 x)
{
    if (obj.state[x] == MUDMAN_COMES || !(obj.traits[x] & DEAD)) return;
    mudman_splashes_apart(x);
    obj.state[x] = MUDMAN_BURNS;
}

#define which_splash obj.timer

void mudman_splashes_apart(u8 x)
{
    enum { SPLASHES = 8 };
    u8 splash;

    for (u8 n = 0; n < SPLASHES; n++) {
        game.other = n;
        if (!free_slot_from_30(&splash, NULL)) return;
        object_make(MUD_SPLASH, x, splash);
        which_splash[splash] = n;
    }
}

/* As big as what is out of the mud. */
void mudman_box_by_picture(u8 x)
{
    enum { FIRST_PICTURE = 0x2A };

    if (obj.picture[x] == 0) {
        obj.box_w[x] = 0;
        obj.box_h[x] = 0;
        return;
    }
    u8 size = (obj.picture[x] - FIRST_PICTURE) << 1;
    obj.box_w[x] = rd(0xBAC9 + size);
    obj.box_h[x] = rd(0xBACA + size);
}

/* At one of eight places in the mud, but not right at the hero, and with one of four speeds. */
void mudman_comes(u8 x)
{
    enum { NEAREST = 0x18 };

    bool c = object_set_up(x, NULL);
    obj.speed_x[x] = rd(0xBB20 + (chance_from_objects(x, c) & 7));
    object_moves_x(x);
    if (distance_x(x, NULL) < NEAREST) {
        object_clear(x);
        return;
    }
    set_speed_x(x, nth(0xBB28, chance_from_objects(x, true) & 3));
    obj.left[x] = way_to_hero(x) & 1;
    if (obj.left[x] != 0) turn_speed_x(x);
}

void mudman_rises(u8 x)
{
    if (!animation_ended(x, 0xBB4B)) return;
    obj.harm[x] = 2;
    obj.score[x] = 0x0E;
    obj.state[x]++;
}

void mudman_walks(u8 x)
{
    enum { WALLS = 2, KEEP_OUT = 0x20, AT_WALL = 2 };        /* probe_level's */

    animate(x, 0xBB88);
    object_moves_x(x);
    arg[4] = 4;
    probe_level(WALLS | KEEP_OUT, x);
    if (!(arg[3] & AT_WALL)) return;
    obj.harm[x] = 0;
    obj.score[x] = 0;
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
    obj.step[x] = 0;
    obj.state[x] = MUDMAN_SINKS;
}

void mudman_sinks_back(u8 x)
{
    if (animation_ended(x, 0xBBA6)) object_clear(x);
}

void mudman_burns(u8 x)
{
    obj.kind[x] = SMALL_FLAMES;
    obj.state[x] = 0;
}

/* One of its eight splashes: it flies up and falls out of the picture. */
void mud_splash_works(u8 x)
{
    if (obj.state[x] != 0) {
        gravity(x);
        object_moves(x);
        if (obj.y_page[x] != 0) object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    u16 record = 0xBBF5 + (u8)(which_splash[x] << 3);        /* how high it starts, its picture, its speeds */
    obj.speed_y[x] = rd(record);
    object_moves_y(x);
    obj.picture[x] = rd(record + 1);
    set_speed_x(x, rd16(record + 2));
    set_speed_y(x, rd16(record + 4));
}
