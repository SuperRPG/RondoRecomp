/* The thief in the cave of candles (stage 3): a man who runs and somersaults around the hero. When he touches them he
 * takes their subweapon, or a big heart from who has none, and runs off to the left with it over his head. In the end
 * he throws a rope up through the ceiling and is pulled out on it; beaten before that he leaves it behind. */
#include "objects.h"

enum { ROPE = 0x35, BIG_HEART = 0x84 };                      /* kinds */
enum { RUNS_ABOUT = 2, JUMPS, RUNS_OFF };                    /* his states */
enum { FEET = 0x0C };                                        /* his places for probe_level */
enum { FLOOR = 1 };                                          /* what he asks of it */
enum { SPEEDS = 0xD3AC };                                    /* a table: to the left and to the right, for each pace */

#define his_pace obj.timer                                   /* 0 to 3 */
#define his_loot obj.v1                                      /* its slot */
#define runs_for obj.v2                                      /* frames */
#define his_frames obj.v3

static void animation_starts_over(u8 x)
{
    obj.anim_at[x] = 0;
    obj.anim_wait[x] = 0;
}

/* The way he looks. True when a wall is there or the floor ends. */
static bool runs_until_edge(u8 x)
{
    set_speed_x(x, rd16(SPEEDS + (u8)((his_pace[x] << 2) + (obj.left[x] << 1))));
    if (fall_to_floor(FEET, x, NULL)) return true;
    arg[4] = FEET;
    probe_level(FLOOR, x);
    bool to_left = (s8)obj.speed_x[x] < 0;
    return !(probes.kind[to_left ? 1 : 2] & 1);
}

void thief_works(u8 x)
{
    his_frames[x]++;
    thief_carries_item(x);
    thief_changes_pace(x, false);
    thief_meets_hero(x);
    /* 0 set_up_and_gone, 1 thief_lands, 2 thief_runs_about, 3 thief_jumps, 4 thief_runs_off, 5 thief_escapes */
    call_at_xc(go(nth(0xD241, obj.state[x])), x, obj.state[x] >> 7);
}

/* Over his head, by his picture. It can't be taken, and doesn't go away with time. */
void thief_carries_item(u8 x)
{
    enum { HANDS = 0xD2A0, FIRST_PICTURE = 0x9C };           /* where they are: across and down */
    enum { ITEM_LIES = 2 };                                  /* a state */
    u8 loot = his_loot[x];

    if (loot == 0) return;
    copy_place(x, loot);
    game.self = x;
    u16 hands = HANDS + (u8)(obj.picture[x] - FIRST_PICTURE << 1);
    obj.speed_x[loot] = rd(hands);
    obj.speed_y[loot] = rd(hands + 1);
    if (obj.left[x] != 0) obj.speed_x[loot] = -obj.speed_x[loot];
    object_moves(loot);
    set_speed_x(loot, 0);
    set_speed_y(loot, 0);
    obj.hit_by[loot] = 0;
    if (obj.state[loot] >= ITEM_LIES) obj.state[loot] = ITEM_LIES;
}

void thief_changes_pace(u8 x, bool c)
{
    if ((his_frames[x] & 0x7F) == 0) his_pace[x] = chance_from_objects(x, c) & 3;
}

void thief_meets_hero(u8 x)
{
    enum { BY_WEAPON = 5 };                                  /* obj.hit_by: below it was the hero */

    if (obj.hit_by[x] == 0 || obj.hit_by[x] >= BY_WEAPON || obj.state[x] >= RUNS_OFF) return;
    thief_steals(x);
    animation_starts_over(x);
    runs_for[x] = rd(0xD2FB + (chance_from_objects(x, false) & 3));
    obj.state[x] = RUNS_OFF;
}

/* (With no slot free the subweapon is gone all the same.) */
void thief_steals(u8 x)
{
    enum { ITEMS = 0xD328 };                                 /* for each subweapon */
    u8 item = BIG_HEART;
    u8 loot;

    if (game.subweapon != 0) {
        hero.subweapon_unloaded = 1;
        item = rd(ITEMS + game.subweapon);
        game.subweapon = 0;
        if (item == 0) return;
    }
    if (!free_slot_from_30(&loot, NULL)) return;
    object_make(item, x, loot);
    his_loot[x] = loot;
    play_sound(0xA8);
}

/* ---- he is after the hero ---- */

void thief_lands(u8 x)
{
    if (fall_and_probe(FEET, x, NULL)) obj.state[x]++;
}

/* He jumps at walls and gaps, when the hero strikes, and now and then for no reason. */
void thief_runs_about(u8 x)
{
    enum { HERO_STRIKES = 1 };                               /* obj.step[HERO] */

    animate(x, 0xD3BC);
    obj.left[x] = way_to_hero(x) & 1;
    if (!runs_until_edge(x)) {
        bool to_left = (s8)obj.speed_x[x] < 0;
        if ((chance_from_objects(x, to_left) & 0x1F) != 0 && obj.step[HERO] != HERO_STRIKES) return;
    }
    obj.state[x] = JUMPS;
    obj.step[x] = 0;
}

void thief_jumps(u8 x, bool c)
{
    enum { LEAPS = 0xD3FA };                                 /* four: speeds across and up */

    if (obj.step[x] == 0) {
        u16 leap = LEAPS + ((chance_from_objects(x, c) & 3) << 2);
        set_speed_x(x, rd16(leap));
        set_speed_y(x, rd16(leap + 2));
        animation_starts_over(x);
        obj.step[x]++;
        if (obj.left[x] != 0) turn_speed_x(x);
        return;
    }
    animate(x, 0xD42F);
    if (!fall_and_probe_middle(FEET, x)) return;
    animation_starts_over(x);
    obj.state[x] = RUNS_ABOUT;
    obj.step[x] = 0;
    obj.v4[x] = 0;
}

/* ---- he has what he wanted ---- */

void thief_runs_off(u8 x)
{
    animate(x, 0xD493);
    obj.left[x] = 0;
    if (!runs_until_edge(x) && --runs_for[x] != 0) return;
    animation_starts_over(x);
    obj.state[x]++;
    obj.step[x] = 0;
}

void thief_escapes(u8 x)
{
    /* 0 thief_crouches, 1 thief_throws_rope, 2 thief_is_pulled_up */
    run_nth(0xD4AC, obj.step[x], x);
}

void thief_crouches(u8 x)
{
    if (!animation_ended(x, 0xD51F)) return;
    set_speed_x(x, 0);
    set_speed_y(x, -0x0600);
    animation_starts_over(x);
    obj.step[x]++;
}

/* In the air. */
void thief_throws_rope(u8 x)
{
    u8 rope;

    gravity_to_limit(x);
    object_moves(x);
    if (!animation_ended(x, 0xD528)) return;
    if (!free_slot_from_30(&rope, NULL)) return;
    object_make(ROPE, x, rope);
    set_speed_y(x, -0x0200);
    animation_starts_over(x);
    obj.step[x]++;
}

void thief_is_pulled_up(u8 x)
{
    animate(x, 0xD531);
    rises_out_of_sight(x);
}

void rises_out_of_sight(u8 x)
{
    enum { FAR_ABOVE = 0xFE };                               /* more than a screen */

    object_moves_y(x);
    if (obj.y_page[x] == FAR_ABOVE) object_clear(x);
}

/* ---- his rope, from the ceiling down to his hands ---- */

void thief_rope_works(u8 x)
{
    if (obj.state[x] != 0) {
        rises_out_of_sight(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_y[x] = -96;
    object_moves_y(x);
    obj.speed_y[x] = -2;
}
