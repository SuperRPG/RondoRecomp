/* What the heroes do, picture by picture, and what goes with it: dust under their feet, splashes, the potion's glow.
 *
 * An act is a list of pairs, how many frames and which picture. A table has an address for each (RICHTER_ACTS,
 * MARIA_ACTS); obj.act says which one it is, act_step how far in it they are, obj.wait how long the picture stays. */
#include "hero.h"

enum { ACT_AT_END = 0xFF, ACT_FROM_START = 0xFE };           /* in place of the frames */

/* The act's list, in tmp[0], and where in it they are. */
u8 hero_act_find(u16 acts)
{
    SET16(tmp[0], nth(acts, obj.act[HERO]));
    return act_step[HERO] << 1;
}

void hero_act_picture(u8 at)
{
    obj.picture[HERO] = rd(PTR(tmp[0]) + (u8)(at + 1));
}

/* The picture of the step they are at. */
void hero_act_show(u16 acts)
{
    u8 at = hero_act_find(acts);
    u8 frames = rd(PTR(tmp[0]) + at);
    obj.wait[HERO] = frames;
    if (frames == ACT_AT_END) return;
    if (frames == ACT_FROM_START) hero_act_restart(acts);
    else hero_act_picture(at);
}

void hero_act_restart(u16 acts)
{
    act_step[HERO] = 0;
    hero_act_show(acts);
}

bool hero_act_start(u8 act, u16 acts)
{
    obj.act[HERO] = act;
    hero_act_restart(acts);
    return LEFTOVER(z);
}

/* A frame of it. At the end the last picture stays. */
void hero_act_step(u16 acts)
{
    if (obj.wait[HERO] == ACT_AT_END) return;
    if (--obj.wait[HERO] != 0) {
        hero_act_picture(hero_act_find(acts));
        return;
    }
    act_step[HERO]++;
    hero_act_show(acts);
}

/* A frame of it, too: is it over, or does it go on? */
bool hero_act_ended(u16 acts)
{
    hero_act_step(acts);
    return obj.wait[HERO] == ACT_AT_END;
}

bool hero_act_goes_on(u16 acts)
{
    return !hero_act_ended(acts);
}

/* ---- doors, and the potion ---- */

/* Doors at the sides of a room let out only who faces the nearer one. `states`: in which states, 0 or 1 for each. */
void hero_may_go_out(u16 states)
{
    hero.goes_out = 0;
    if (obj.step[HERO] != 0) return;
    hero.goes_out = rd(states + obj.state[HERO]);
    bool right_half = obj.x[HERO] >= 0x80, faces_left = obj.left[HERO] != 0;
    if (faces_left == right_half) hero.goes_out = 0;
}

/* The potion: nothing can hurt them for a while. Their colors change as it wears off: six of them at `glows`, and after
 * them how much of it is left then. */
void hero_is_invisible(u16 glows)
{
    enum { WHOLE = 0x80, NEARLY_OVER = 0x10, GLOWS = 6 };
    if (hero.invisible == 0) return;
    hero.slowed = 0;
    hero.slowed_rounds = 0;
    obj.weapon[HERO] = 2;
    if ((game.frame & 3) != 0) return;
    safe_for[HERO] = 0x80;
    if (hero.invisible == WHOLE) play_sound(0x31);
    if (hero.invisible == NEARLY_OVER) play_sound(0x32);
    if (--hero.invisible == 0) {
        safe_for[HERO] = 1;
        obj.weapon[HERO] = 1;
        return;
    }
    for (int n = 0; n < GLOWS; n++)
        if (hero.invisible == rd(glows + GLOWS + n)) {
            hero_colors_change(rd(glows + n));
            return;
        }
}

/* ---- dust, a cloud for each foot (slots 1 and 2), unless flames burn there ---- */

enum { FLAME = 1, OTHER_FLAME, DUST = 4, LANDING_DUST };

static bool burns(u8 x) { return obj.kind[x] == FLAME || obj.kind[x] == OTHER_FLAME; }

void richter_raises_dust(void)
{
    for (u8 x = 1; x <= 2; x++)
        if (!burns(x)) richter_dust_in(x);
}

void richter_dust_in(u8 x)
{
    object_clear(x);
    obj.kind[x] = DUST;
}

void maria_raises_slide_dust(void)
{
    maria_raises_dust(DUST);
}

void maria_raises_landing_dust(void)
{
    maria_raises_dust(LANDING_DUST);
}

void maria_raises_dust(u8 kind)
{
    for (u8 x = 1; x <= 2; x++)
        if (!burns(x)) maria_dust_in(x, kind);
}

void maria_dust_in(u8 x, u8 kind)
{
    object_clear(x);
    obj.kind[x] = kind;
}

/* ---- water ---- */

void maria_feels_water(void)
{
    if ((hero.ground[0] | hero.ground[1] | hero.ground[2]) & WATER) maria_splashes();
}

/* Drops fly up from her feet, and flames on her go out. */
void maria_splashes(void)
{
    play_sound(0x23);
    for (u8 x = 2; x != 0; x--) {
        if (obj.kind[x] != FLAME) continue;
        object_clear(x);
        hero_colors_change(COLORS_FLASH);
        x = 7;              /* (and then the slots from 6 down: her doves have the same number and go too) */
    }
    int y = AT_Y(HERO);
    add_y(HERO, 0x10);
    hero_splash_drops(0, HERO);
    set_y(HERO, y);
}
