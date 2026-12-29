/* The heroes, hit. Standing they reel, or are knocked off their feet and fly back; crouching they are pushed; on stairs
 * they hold on. Strong hits throw them across the room, and they slide on along the floor. Some hits burn, some slow
 * them down, and some turn them to stone, until a few presses of the buttons shake it off.
 *
 * Their state is HURT; what they did before is in state_before and step_before. Both heroes do nearly the same. */
#include "hero.h"

/* obj.step[HERO] */
enum {
    IS_HIT, PUSHED_CROUCHING, FALLS_BACK, HOLDS_ON,
    REELS = 6, THROWN, ON_THE_FLOOR, THROWN_HARD, ON_THE_FLOOR_HARD, REELS_CROUCHING
};
enum { HIT_THROWS = 3, HIT_THROWS_HARD = 4 };                /* more of HIT_KIND */
enum { ACT_AT_END = 0xFF };                                  /* obj.wait */
enum { AS_FLAMES = 1 };                                      /* obj.kind of slots 1 and 2 */

void richter_is_hurt(void)
{
    /* 0 richter_is_hit, 1 richter_pushed_crouching, 2 4 5 richter_falls_back, 3 richter_recovers_on_stairs, 6
     * richter_reels, 7 9 richter_is_thrown, 8 $A richter_slides_on_ground, $B richter_reels_crouching */
    call_at(nth(0xB22D, obj.step[HERO]));
}

void maria_is_hurt(void)
{
    /* the same as Richter's */
    call_at(nth(0xB28E, obj.step[HERO]));
}

/* ---- the hit ---- */

static bool ground_a_pixel_lower(u16 feet)
{
    obj.y[HERO]++;
    hero_feels_ground(feet);
    return hero_finds_ground(NULL);
}

/* Whatever else was wrong with them is over. */
static void old_harm_ends(void)
{
    hero.attack = 0;
    hero.petrified = 0;
    hero.shaken = 0;
    hero.slowed = 0;
    hero.slowed_rounds = 0;
}

/* They fly away from what hit them. */
static bool hit_from_left(void)
{
    u8 page = obj.x_page[obj.hit[HERO]];
    if (page != 0) return (s8)page < 0;
    return obj.x[obj.hit[HERO]] < obj.x[HERO];
}

/* Fire, stone or a curse that slows. */
static void hit_does_more(u8 colors_slowed)
{
    u8 hit = obj.hit_by[HERO];
    obj.hit_by[HERO] = 0;
    if (hit & HIT_BURNS) {
        object_clear(1);
        object_clear(2);
        obj.kind[1] = AS_FLAMES;
        obj.kind[2] = AS_FLAMES;
        obj.anim_wait[1] = 10;
        hero_colors_change(0x0A);
    } else if (hit & HIT_PETRIFIES) {
        play_sound(0x12);
        hero.petrified++;
        hero_colors_change(COLORS_OF_STONE);
    } else if (hit & HIT_SLOWS) {
        play_sound(0x24);
        guest_speaks(SAYS_CURSED);
        hero.slowed = 0xFF;
        hero.slowed_rounds = 1;
        hero_colors_change(colors_slowed);
    }
}

/* ---- Richter is hit ---- */

void richter_is_hit(void)
{
    enum { WAS_IN_AIR = 0xB428 };                            /* for each state */
    hero_feels_ground(RICHTER_FEET);
    if (hero_finds_ground(NULL) || ground_a_pixel_lower(RICHTER_FEET)) richter_comes_up_to_ground();
    richter_forgets_buttons();
    old_harm_ends();
    hero.backflip = 0;
    if ((obj.hit_by[HERO] & HIT_KIND) == HIT_CRUSHED) {
        thrown_right[HERO] = obj.left[HERO];
        obj.hit_by[HERO] = 2;
    } else {
        thrown_right[HERO] = hit_from_left();
    }

    u8 kind = obj.hit_by[HERO] & HIT_KIND;
    if (kind == HIT_THROWS_HARD) {                           /* always to the right */
        set_speed_y(HERO, -0x0680);
        hero_off_the_ground();
        set_speed_x(HERO, 0x0380);
        obj.step[HERO] = THROWN_HARD;
    } else if (kind == HIT_THROWS) {
        bool in_air = rd(WAS_IN_AIR + state_before[HERO]) != 0;
        if (!in_air) hero_off_the_ground();
        set_speed_y(HERO, in_air ? -0x01B0 : -0x03B0);
        set_speed_x(HERO, nth(0xB435, thrown_right[HERO]));
        obj.step[HERO] = THROWN;
    } else {
        hero_stops();
        /* by state: 0 1 richter_hit_standing, 2 $A richter_hit_crouching, 3 4 9 $B $C richter_hit_in_air,
         * 5 to 8 richter_hit_on_stairs */
        call_at(nth(0xB2C1, state_before[HERO]));
        return;
    }
    hero_act_start(0x1F, RICHTER_ACTS);
    hero.on_stairs = 0;
    richter_says(SAYS_THROWN);
    richter_hit_does_more();
}

void richter_hit_standing(void)
{
    if (step_before[HERO] == 1 || (obj.hit_by[HERO] & 3) != 1) {
        richter_knocked_off_feet();
        return;
    }
    obj.step[HERO] = REELS;
    hero_act_start(0x1E, RICHTER_ACTS);
    richter_cries_out();
}

void richter_knocked_off_feet(void)
{
    set_speed_y(HERO, -0x0400);
    obj.step[HERO] = FALLS_BACK;
    obj.picture[HERO] = 0x46;
    richter_cries_out();
}

void richter_hit_crouching(void)
{
    if (step_before[HERO] != 0) {
        richter_knocked_off_feet();
        return;
    }
    obj.step[HERO] = (obj.hit_by[HERO] & 3) == 1 ? REELS_CROUCHING : PUSHED_CROUCHING;
    obj.picture[HERO] = 0x72;
    hurt_for[HERO] = 8;
    richter_cries_out();
}

void richter_hit_in_air(void)
{
    richter_knocked_off_feet();
    set_speed_y(HERO, -0x0300);
}

/* Only some hits knock him off them. */
void richter_hit_on_stairs(void)
{
    enum { AT_THEIR_END = 0xB37D };                          /* for each step: he still or already stands beside them */
    if ((obj.hit_by[HERO] & HIT_KIND) == HIT_ON_STAIRS) {
        /* (these ask which side he faces, not whether he goes up or down) */
        if (state_before[HERO] == UP_RIGHT || state_before[HERO] == DOWN_RIGHT) richter_off_stairs_up();
        else richter_off_stairs_down();
        richter_knocked_off_feet();
        set_speed_y(HERO, -0x0500);
    } else if (rd(AT_THEIR_END + step_before[HERO])) {
        richter_hit_standing();
    } else {
        hurt_for[HERO] = 0x20;
        obj.step[HERO] = HOLDS_ON;
        richter_cries_out();
    }
}

void richter_cries_out(void)
{
    if (!(obj.hit_by[HERO] & (HIT_PETRIFIES | HIT_SLOWS))) richter_says(SAYS_HURT);
    richter_hit_does_more();
}

void richter_hit_does_more(void)
{
    hit_does_more(0x17);
}

/* ---- Maria is hit ---- */

void maria_is_hit(void)
{
    /* for each state; the table ends before FIST, and what is read there makes her fly as from the air */
    enum { WAS_IN_AIR = 0xB4B3, WAS_IN_SHELL = 2 };
    hero_feels_ground(MARIA_FEET);
    if (hero_finds_ground(NULL) || ground_a_pixel_lower(MARIA_FEET)) maria_comes_up_to_ground();
    maria_forgets_buttons();
    old_harm_ends();
    maria_finds_way_thrown();
    hero_stops();

    u8 kind = obj.hit_by[HERO] & HIT_KIND;
    if (kind != HIT_THROWS && kind != HIT_THROWS_HARD) {
        /* by state: 0 1 maria_hit_standing, 2 $A maria_hit_crouching, 3 to 6, 9, $B, $C, $E maria_hit_in_air, 7 8
         * maria_hit_on_stairs, $D $F maria_knocked_off_feet, $10 maria_hit_in_shell, $11 maria_hit_with_double. (Going
         * up stairs she is hit as in the air and falls off them; going down she holds on.) */
        call_at(nth(0xB33C, state_before[HERO]));
        return;
    }
    u8 was = rd(WAS_IN_AIR + state_before[HERO]);
    if (was == WAS_IN_SHELL) maria_shell_bursts();
    if (kind == HIT_THROWS_HARD) {                           /* always to the right */
        thrown_right[HERO] = 1;
        set_speed_y(HERO, -0x0700);
        hero_off_the_ground();
        set_speed_x(HERO, 0x0480);
        obj.step[HERO] = THROWN_HARD;
    } else {
        bool in_air = was != 0 && was != WAS_IN_SHELL;
        if (!in_air) hero_off_the_ground();
        set_speed_y(HERO, in_air ? -0x01B0 : -0x03B0);
        set_speed_x(HERO, nth(0xB4C4, thrown_right[HERO]));
        obj.step[HERO] = THROWN;
    }
    hero_act_start(0x1B + thrown_forward[HERO], MARIA_ACTS);
    hero.on_stairs = 0;
    play_sound(0x67);
    maria_hit_does_more();
}

void maria_finds_way_thrown(void)
{
    u8 kind = obj.hit_by[HERO] & HIT_KIND;
    if (kind == HIT_CRUSHED) {
        thrown_right[HERO] = obj.left[HERO];
        obj.hit_by[HERO] = 2;
    } else {
        thrown_right[HERO] = kind == HIT_THROWS_HARD || hit_from_left();
    }
    thrown_forward[HERO] = (thrown_right[HERO] ^ obj.left[HERO]) & 1;
}

void maria_hit_standing(void)
{
    if (step_before[HERO] == 1 || (obj.hit_by[HERO] & 3) != 1) {
        maria_knocked_off_feet();
        return;
    }
    obj.step[HERO] = REELS;
    hero_act_start(0x1A, MARIA_ACTS);
    maria_cries_out();
}

void maria_knocked_off_feet(void)
{
    obj.step[HERO] = FALLS_BACK;
    hero_act_start(0x22 + thrown_forward[HERO], MARIA_ACTS);
    set_speed_y(HERO, -0x0400);
    maria_cries_out();
}

void maria_hit_crouching(void)
{
    if (step_before[HERO] != 0) {
        maria_knocked_off_feet();
        return;
    }
    obj.step[HERO] = (obj.hit_by[HERO] & 3) == 1 ? REELS_CROUCHING : PUSHED_CROUCHING;
    obj.picture[HERO] = 0x16;
    hurt_for[HERO] = 8;
    maria_cries_out();
}

void maria_hit_in_air(void)
{
    maria_knocked_off_feet();
    set_speed_y(HERO, -0x0200);
}

void maria_hit_on_stairs(void)
{
    if ((obj.hit_by[HERO] & HIT_KIND) == HIT_ON_STAIRS) {
        maria_knocked_off_feet();
        set_speed_y(HERO, -0x0500);
        return;
    }
    hurt_for[HERO] = 0x20;
    obj.picture[HERO] = 0x2C;
    obj.step[HERO] = HOLDS_ON;
    maria_cries_out();
}

void maria_hit_in_shell(void)
{
    maria_shell_bursts();
    maria_knocked_off_feet();
}

void maria_hit_with_double(void)
{
    object_clear(0x0F);
    maria_knocked_off_feet();
}

void maria_cries_out(void)
{
    if (!(obj.hit_by[HERO] & (HIT_PETRIFIES | HIT_SLOWS))) play_sound(0x66);
    maria_hit_does_more();
}

void maria_hit_does_more(void)
{
    hit_does_more(0x1C);
}

/* ---- falling back, knocked off their feet ---- */

/* obj.speed_y when they come down: stone only makes a thud, else it is as from a great height. */
enum { LANDS_AS_STONE = 2, LANDS_HARD = 7 };

void richter_falls_back(void)
{
    richter_goes_way_thrown();
    if ((s8)obj.speed_y[HERO] >= 0) {
        bool stone = hero.petrified != 0;
        u8 foot;
        hero_feels_ground(RICHTER_FEET);
        if (hero_finds_ground(&foot) && hero_lands_there(foot, RICHTER_FEET)) {
            obj.speed_y[HERO] = stone ? LANDS_AS_STONE : LANDS_HARD;
            richter_lands(foot);
            if (stone) richter_lands_as_stone();
            return;
        }
        bool on_stairs = hero_catches_stairs(), below = !on_stairs && richter_catches_stairs_below();
        if (on_stairs || below) {
            obj.speed_y[HERO] = stone ? LANDS_AS_STONE : LANDS_HARD;
            if (stone) {
                richter_lands_as_stone();
                richter_lands_as_stone();
            } else if (on_stairs) {
                richter_onto_stairs();
            } else {
                richter_onto_stairs_below();
            }
            return;
        }
        richter_splashes();
    }
    richter_gravity();
}

void richter_lands_as_stone(void)
{
    richter_raises_dust();
    play_sound(0x4A);
}

void richter_goes_way_thrown(void)
{
    richter_goes_to_side(thrown_right[HERO]);
}

void richter_goes_to_side(u8 right)
{
    set_speed_x(HERO, nth(0xB5AA, right));
}

void maria_falls_back(void)
{
    hero_act_step(MARIA_ACTS);
    maria_goes_way_thrown();
    if ((s8)obj.speed_y[HERO] >= 0) {
        bool stone = hero.petrified != 0;
        u8 foot;
        hero_feels_ground(MARIA_FEET);
        if (hero_finds_ground(&foot) && hero_lands_there(foot, MARIA_FEET)) {
            obj.speed_y[HERO] = stone ? LANDS_AS_STONE : LANDS_HARD;
            maria_lands(foot);
            if (stone) maria_lands_as_stone();
            return;
        }
        bool on_stairs = hero_catches_stairs(), below = !on_stairs && maria_catches_stairs_below();
        if (on_stairs || below) {
            if (stone) {
                maria_stone_on_stairs();
                return;
            }
            obj.speed_y[HERO] = LANDS_HARD;
            if (on_stairs) maria_onto_stairs();
            else maria_onto_stairs_below();
            return;
        }
        maria_feels_water();
    }
    maria_thrown_gravity();
}

/* A mistake of the game, put right here: Richter's makes the thud twice, but where hers should do it first, it calls
 * itself, forever. If stairs caught Maria (with up held, or firm ones) when she fell back as stone, the game stopped. */
void maria_stone_on_stairs(void)
{
    obj.speed_y[HERO] = LANDS_AS_STONE;
    maria_lands_as_stone();
    maria_lands_as_stone();
}

void maria_lands_as_stone(void)
{
    maria_raises_landing_dust();
    play_sound(0x4A);
}

void maria_goes_way_thrown(void)
{
    set_speed_x(HERO, nth(0xB653, thrown_right[HERO]));
}

/* ---- thrown across the room, and on along the floor ---- */

/* If a foot has reached the floor they stay on it. */
static bool thrown_to_floor(u16 feet)
{
    u8 foot;
    if (!hero_finds_ground(&foot) || !hero_lands_there(foot, feet)) return false;
    obj.y[HERO] -= hero.sunk[foot];
    set_speed_y(HERO, 0);
    return true;
}

static bool comes_down(void)
{
    return obj.y_page[HERO] == 0 && (s8)obj.speed_y[HERO] >= 0;
}

void richter_is_thrown(void)
{
    hero_feels_ground(RICHTER_FEET);
    if (comes_down()) {
        if (thrown_to_floor(RICHTER_FEET)) {
            richter_raises_dust();
            bool falls_flat = obj.wait[HERO] == ACT_AT_END;
            if (falls_flat) play_sound(2);
            hero_act_start(falls_flat ? 0x20 : 0x21, RICHTER_ACTS);
            obj.step[HERO]++;
            set_speed_x(HERO, nth(0xB4C1, obj.step[HERO] == ON_THE_FLOOR_HARD ? 1 : thrown_right[HERO]));
            return;
        }
        richter_splashes();
    }
    richter_gravity();
    hero_act_step(RICHTER_ACTS);
}

void maria_is_thrown(void)
{
    hero_feels_ground(MARIA_FEET);
    if (comes_down()) {
        if (thrown_to_floor(MARIA_FEET)) {
            maria_raises_landing_dust();
            bool falls_flat = obj.wait[HERO] == ACT_AT_END;
            if (falls_flat) play_sound(2);
            hero_act_start(falls_flat ? 0x1D : 0x24, MARIA_ACTS);
            obj.step[HERO]++;
            set_speed_x(HERO, nth(0xB56A, thrown_right[HERO]));
            return;
        }
        maria_feels_water();
    }
    maria_thrown_gravity();
    hero_act_step(MARIA_ACTS);
}

/* Over an edge they fly on. */
void richter_slides_on_ground(void)
{
    if ((game.frame & 7) == 0) richter_raises_dust();
    hero_feels_ground(RICHTER_FEET);
    if (!hero_finds_ground(NULL) && !ground_a_pixel_lower(RICHTER_FEET)) {
        obj.step[HERO]--;
        return;
    }
    richter_comes_up_to_ground();
    if (hero_act_ended(RICHTER_ACTS)) richter_crouches_again();
}

void maria_slides_on_ground(void)
{
    if ((game.frame & 7) == 0) maria_raises_landing_dust();
    hero_feels_ground(MARIA_FEET);
    if (!hero_finds_ground(NULL) && !ground_a_pixel_lower(MARIA_FEET)) {
        obj.step[HERO]--;
        return;
    }
    if (hero_act_ended(MARIA_ACTS)) maria_crouches_again();
}

/* ---- hit standing or crouching, and still on their feet ---- */

/* The act of reeling; stone keeps its picture. */
static bool has_reeled(u16 acts)
{
    if (hero.petrified == 0) return hero_act_ended(acts);
    u8 picture = obj.picture[HERO];
    hero_act_step(acts);
    obj.picture[HERO] = picture;
    return obj.wait[HERO] == ACT_AT_END;
}

void richter_reels(void)
{
    if (!hero_finds_ground(NULL) && !ground_a_pixel_lower(RICHTER_FEET)) {
        richter_falls();
        return;
    }
    richter_comes_up_to_ground();
    if (has_reeled(RICHTER_ACTS)) richter_stands_still();
}

void maria_reels(void)
{
    if (!hero_finds_ground(NULL) && !ground_a_pixel_lower(MARIA_FEET)) {
        maria_falls();
        return;
    }
    maria_comes_up_to_ground();
    if (has_reeled(MARIA_ACTS)) maria_stands_still();
}

void richter_pushed_crouching(void)
{
    richter_goes_way_thrown();
    richter_reels_crouching();
}

void richter_reels_crouching(void)
{
    if (!hero_finds_ground(NULL) && !ground_a_pixel_lower(RICHTER_FEET)) {
        richter_falls();
        return;
    }
    richter_comes_up_to_ground();
    if (--hurt_for[HERO] == 0) richter_crouches_again();
}

void maria_pushed_crouching(void)
{
    maria_goes_way_thrown();
    maria_reels_crouching();
}

void maria_reels_crouching(void)
{
    if (!hero_finds_ground(NULL) && !ground_a_pixel_lower(MARIA_FEET)) {
        maria_falls();
        return;
    }
    maria_comes_up_to_ground();
    if (--hurt_for[HERO] == 0) maria_crouches_again();
}

static void crouches_again(u8 picture)
{
    obj.picture[HERO] = picture;
    obj.wait[HERO] = ACT_AT_END;
    hero_stops();
    obj.state[HERO] = CROUCHES;
    obj.step[HERO] = 0;
}

void richter_crouches_again(void)
{
    crouches_again(0x0E);
}

void maria_crouches_again(void)
{
    crouches_again(0x1B);
}

/* ---- on stairs they go on where they were; an attack or a crash is over ---- */

void richter_recovers_on_stairs(void)
{
    enum { PICTURES = 0xB5D5, RESTS = 0xB1A6 };              /* going up, going down */
    obj.picture[HERO] = rd(PICTURES + ((u8)(state_before[HERO] - UP_RIGHT) >> 1));
    if (--hurt_for[HERO] != 0) return;
    obj.state[HERO] = state_before[HERO];
    obj.step[HERO] = step_before[HERO];
    if (obj.step[HERO] == 1) hero_rests_on_stairs(RESTS);
}

void maria_recovers_on_stairs(void)
{
    enum { RESTS = 0xAF2D };
    if (--hurt_for[HERO] != 0) return;
    obj.state[HERO] = state_before[HERO];
    obj.step[HERO] = step_before[HERO];
    if (obj.step[HERO] == 1 || obj.step[HERO] == 5) hero_rests_on_stairs(RESTS);
}
