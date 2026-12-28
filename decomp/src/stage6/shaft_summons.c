/* The last hall of Stage 6: Shaft calls the bosses. He stands on a ledge high up when the hero comes in, far on the left, and
 * can't be touched yet. He throws a blue ball, which breaks the way in and the floor the hero stands on (scenery/pieces.c,
 * the loose floor): they fall into the hall. Then he draws the magic circle on the wall behind and goes up out of sight.
 *
 * The circle does the rest: it lights up, flashes, and the next boss is there; when that one is dead it goes out and comes
 * again. After the great bat, Medusa, the mummy and the creature Shaft himself comes. */
#include "stage6.h"

enum { SHAFT_BALL = 0x25, BLUE_GLITTER, MAGIC_CIRCLE };      /* kinds */
enum { CIRCLE_SLOT = 0x40, BALL_SLOT = 0x50 };               /* (the loose floor looks there for the ball) */
enum { HALL_PAGE = 3, HALL_END = 0x80 };                     /* where the hall is in the level, and how far the view goes */
enum { FLASH = 5, FLASH_SLOT = 3 };                          /* colors.effect */

/* ---- Shaft on his ledge ---- */

void shaft_summons_works(u8 x)
{
    /* 0 object_set_up, 1 shaft_waits_for_view, 2 shaft_throws_ball, 3 shaft_draws_circle, 4 object_only_rises */
    run_nth(0xB132, obj.state[x], x);
}

static void hero_has_to_watch(void)
{
    scripted_for[HERO] = 3;
    hero.in_scene = 2;
    scripted_pad[HERO] = 0;
}

void shaft_waits_for_view(u8 x)
{
    hero_has_to_watch();
    animate(x, 0xB168);
    if (layers.x_page[0] < HALL_PAGE) return;
    mark_gone(x);
    animation_starts(x);
    obj.state[x]++;
}

void shaft_throws_ball(u8 x)
{
    bool ended;

    hero_has_to_watch();
    layers.last_page = HALL_PAGE;
    layers.last_x = HALL_END;
    bool changes = animate_and_tell(x, 0xB1B4, &ended);
    if (ended) {
        animation_starts(x);
        obj.timer[x] = 0x40;
        obj.state[x]++;
        return;
    }
    if (changes && obj.anim_at[x] == 9) make_in(BALL_SLOT, SHAFT_BALL, x);
}

void shaft_draws_circle(u8 x)
{
    animate(x, 0xB168);
    shaft_sheds_blue_glitter(x);
    if (--obj.timer[x] != 0) return;
    colors_animate(0x86, 5);
    make_in(CIRCLE_SLOT, MAGIC_CIRCLE, x);
    play_sound(0x72);
    set_speed_y(x, -0x0080);
    obj.state[x]++;
}

/* ---- the glitter around his hands ---- */

void shaft_sheds_blue_glitter(u8 x)
{
    u8 glitter;
    if (game.frame & 1) return;
    if (free_slot_from_30(&glitter, NULL)) object_make(BLUE_GLITTER, x, glitter);
}

/* From somewhere above his head, up at one of four speeds. (One of four speeds across, too, but it never moves that way.) */
void shaft_blue_glitter_works(u8 x)
{
    if (obj.state[x] != 0) {
        if (animation_ended(x, 0xB411)) object_clear(x);
        else object_moves_y(x);
        return;
    }
    object_set_up(x, NULL);
    obj.speed_x[x] = chance(32) - 0x18;
    obj.speed_y[x] = chance(16) - 0x20;
    object_moves(x);
    set_speed_x(x, nth(0xB3ED, chance(4)));
    set_speed_y(x, nth(0xB3F5, chance(4)));
    animation_starts(x);
}

/* ---- the ball ---- */

#define ball_angle obj.timer
#define ball_waits obj.v1

void shaft_ball_works(u8 x)
{
    /* 0 shaft_ball_set_up, 1 shaft_ball_hovers, 2 shaft_ball_flies, 3 shaft_ball_breaks_way_in */
    run_nth(0xB2BE, obj.state[x], x);
}

void shaft_ball_set_up(u8 x)
{
    object_set_up(x, NULL);
    obj.speed_y[x] = -0x20;
    object_moves_y(x);
    obj.speed_x[x] = 0;
    obj.speed_y[x] = 0;
    colors_animate(0x8A, 5);
    ball_waits[x] = 0x20;
}

void shaft_ball_hovers(u8 x)
{
    if (--ball_waits[x] != 0) return;
    play_sound(0x73);
    obj.state[x]++;
}

/* Off to the right at first, then in a flat bow below him to the left, until it is at the edge of the screen. */
void shaft_ball_flies(u8 x)
{
    enum { TO_THE_LEFT = 0x8E, WAY_IN = 0x10, WAY_IN_Y = 0x50 };
    if (ball_angle[x] < TO_THE_LEFT) ball_angle[x] += 3;
    set_speed_at(x, ball_angle[x], 0x0380);
    set_speed_y(x, (s16)(obj.speed_y[x] << 8 | obj.speed_y_part[x]) >> 1);
    object_moves(x);
    if (SEEN_PAGE(x) != 0 || SEEN_LOW(x) >= WAY_IN) return;
    obj.picture[x] = 0;
    obj.y[x] = WAY_IN_Y;
    ball_waits[x] = 0x80;
    obj.state[x]++;
}

/* Eight explosions at their times, twice over; then the background has the hole. */
void shaft_ball_breaks_way_in(u8 x)
{
    enum { TIMES = 0xB387, PLACES = 0xB38F, EXPLOSIONS = 8, BROKEN_WAY_IN = 7 };
    u8 explosion;

    if (--ball_waits[x] == 0) {
        draw_picture(BROKEN_WAY_IN, 0);
        object_clear(x);
        return;
    }
    u8 n = 0;
    while (n < EXPLOSIONS && rd(TIMES + n) != (ball_waits[x] & 0x3F)) n++;
    if (n == EXPLOSIONS) return;
    game.self = x;
    game.other = n;
    if (!free_slot_from_30(&explosion, NULL)) return;
    object_make(EXPLOSION, x, explosion);
    play_sound(0x15);
    obj.speed_x[explosion] = rd(PLACES + n * 2);
    obj.speed_y[explosion] = rd(PLACES + 1 + n * 2);
    object_moves(explosion);
}

/* ---- the magic circle, an invisible object: its picture is in the background ---- */

#define bosses_beaten game.stage_flag

/* by the bosses' numbers: their code and pictures on the disc (for Richter; Maria's come next), if they aren't there already;
 * their kinds; and an animation of colors that goes with them */
enum { BOSS_AREAS = 0xB041, BOSS_KINDS = 0xB047, BOSS_COLORS = 0xB04C };

void magic_circle_works(u8 x)
{
    /* 0 magic_circle_set_up, 1 magic_circle_lights_up, 2 magic_circle_brings_boss, 3 magic_circle_waits_for_end,
       4 magic_circle_goes_out, 5 magic_circle_is_done */
    run_nth(0xAFA5, obj.state[x], x);
}

void magic_circle_set_up(u8 x)
{
    object_set_up(x, NULL);
    bosses_beaten = 0;
    obj.timer[x] = 0xA0;
}

void magic_circle_lights_up(u8 x)
{
    if (--obj.timer[x] != 0) return;
    play_sound(0x47);
    colors_animate(0x87, 5);
    obj.timer[x] = 0xB4;
    obj.state[x]++;
}

void magic_circle_brings_boss(u8 x)
{
    enum { IS_DONE = 5, BOSS_BAR_THERE = 4 };                /* a state; game.flags */
    if (bosses_beaten == LAST_BOSS) {
        scripted_for[HERO] = 0x80;
        scripted_pad[HERO] = UP;
    }
    if (--obj.timer[x] != 0) return;
    u8 area = rd(BOSS_AREAS + bosses_beaten);
    if (area != 0) samples_load(area + game.character);
    play_sound(0x74);
    colors_animate(0x88, 5);
    colors_flash(0, FLASH_SLOT);
    u8 its_colors = rd(BOSS_COLORS + bosses_beaten);
    if (its_colors != 0) colors_animate(its_colors, 8);
    game.flags |= BOSS_BAR_THERE;
    make_in(BOSS, rd(BOSS_KINDS + bosses_beaten), x);
    if (bosses_beaten >= LAST_BOSS) obj.state[x] = IS_DONE;
    else obj.state[x]++;
}

/* The tiles of the ledges on the walls are made firm in every frame: under a hero who rides on one of the mummy's stone slabs
 * they aren't (mummy.c). */
void magic_circle_waits_for_end(u8 x)
{
    for (u8 tile = LEDGE_TILES; tile < LEDGE_TILES_END; tile++) wr(TILE_SHAPES + tile, SOLID);
    if (obj.kind[BOSS] != 0) return;
    obj.timer[x] = 0x50;
    bosses_beaten++;
    obj.state[x]++;
}

void magic_circle_goes_out(u8 x)
{
    enum { LIGHTS_UP = 1 };
    if (--obj.timer[x] != 0) return;
    colors_animate(0x86, 5);
    tiles_put(0xA9, 1);
    obj.timer[x] = 0x60;
    obj.state[x] = LIGHTS_UP;
}

/* Shaft is there. The rest of the stage comes from the disc while he is on his way down. */
void magic_circle_is_done(u8 x)
{
    enum { WANTS_LAST_ROOMS = 1 };                           /* game.continued: for mode_play */
    if (colors.effect[FLASH_SLOT] == FLASH) return;
    scripted_for[HERO] = 4;
    scripted_pad[HERO] = UP;
    game.continued |= WANTS_LAST_ROOMS;
    object_clear(x);
}
