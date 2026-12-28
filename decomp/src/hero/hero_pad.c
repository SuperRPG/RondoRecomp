/* What the heroes take from the pad: each frame's buttons, jumping, crouching, what is kept for later, and Maria's
 * command. */
#include "hero.h"

/* Richter's I counts when it has been down for three frames, so he jumps two frames late; Maria doesn't. */
void richter_reads_pad(void)
{
    game.pad_before = game.pad;
    for (int n = 3; n != 0; n--) hero.pad_was[n] = hero.pad_was[n - 1];
    game.pad = hero.pad_was[0] = pads_held[0];
    tmp[0] = (hero.pad_was[0] ^ hero.pad_was[3]) & hero.pad_was[2] & hero.pad_was[1] & hero.pad_was[0] & I;
    game.pressed = ((game.pad ^ game.pad_before) & game.pad & ~I) | tmp[0];
}

void maria_reads_pad(void)
{
    game.pad_before = game.pad;
    game.pad = pads_held[0];
    game.pressed = (game.pad ^ game.pad_before) & game.pad;
}

bool hero_presses_jump(void)
{
    return game.pressed & I;
}

bool richter_holds_down(void)
{
    return game.pad & DOWN;
}

bool maria_holds_down(void)
{
    return game.pad & DOWN;
}

void richter_faces_pad(void)
{
    if (game.pad & SIDES) obj.left[HERO] = !(game.pad & RIGHT);
}

/* ---- buttons pressed where they can't be followed yet count as pressed until they can ---- */

/* In the air: the item crash comes when they land. */
void hero_keeps_select(void)
{
    if (game.pressed & SELECT) hero.kept_select = SELECT;
}

/* Between two steps of the stairs. */
void hero_keeps_button(u8 buttons)
{
    hero.kept_buttons |= buttons;
}

void richter_keeps_buttons(void)
{
    hero_keeps_button(game.pressed & (I | II));
}

void maria_keeps_buttons(void)
{
    hero_keeps_button(game.pressed & (I | II));
}

/* ---- Maria's double: up, down, down and forward, each at most ten frames after the one before, and then II ---- */

void maria_follows_command(void)
{
    enum { COMMAND = 0xB96B, IN_TIME = 10, WHOLE = 3 };      /* the ways: for each facing right, facing left */
    if (hero.fist_wait == 0) {
        hero.fist_step = 0;
        hero.fist_ready = 0;
    } else {
        hero.fist_wait--;
        u8 ways = game.pad & WAYS;
        if (ways == 0 || ways != rd(COMMAND + (u8)((hero.fist_step << 1) + obj.left[HERO]))) return;
        if (++hero.fist_step == WHOLE) hero.fist_ready++;
    }
    hero.fist_wait = IN_TIME;
}
