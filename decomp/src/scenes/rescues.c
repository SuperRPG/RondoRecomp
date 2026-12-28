/* What moves in the scenes between the stages by a routine of its own; all else there the scene's script places and
 * moves (scene_script.c). Three of the scenes have such objects:
 *
 * Annette is Dracula's captive (after stage 5): while his eyes look on, the picture of a door slides in from the right;
 * later he vanishes in front of the door of her cell, flickering.
 * Maria is freed (stage 2): she hangs asleep in the light over a seal in the floor, sinks and bobs up and down.
 * Richter comes up from below, holds out his arms and has her.
 * Annette is freed (stage 7): the two run into each other's arms. Then Dracula's face looms behind Richter.
 *
 * An object here has no picture itself. It sits in a slot out of the way ($10 and $11) and moves the figures in the
 * first slots, which the script has put there, or the background. */
#include "objects.h"

/* the figures' slots */
enum { DRACULA = 0 };
enum { RICHTER = 0, MARIA = 1, ARMS = 2, FLOATING = 0x10 };  /* FLOATING: the object that moves Maria */
enum { ANNETTE = 0, RICHTER_RUNS = 1 };
enum { EVERY_OTHER_SCREEN = 0x10 };                          /* obj.palette */

/* of many objects elsewhere too */
void object_next_state(u8 x)
{
    obj.state[x]++;
}


/* ---- Annette is Dracula's captive ---- */

/* Kind 5: the background goes a whole screen to the left, until its page 0 is there. */
void captive_page_slides(u8 x)
{
    if (obj.state[x] == 0) {
        obj.timer[x] = 256 / 8;
        obj.state[x]++;
        return;
    }
    layers.x[0] += 8;
    if (--obj.timer[x] != 0) return;
    layers.x_high[0] = 0;
    object_clear(x);
}

/* Kind 6. */
void dracula_vanishes_by_door(void)
{
    obj.palette[DRACULA] = EVERY_OTHER_SCREEN;
}

/* ---- Maria is freed ---- */

/* Kind 4: the light, and Maria in it. */
void maria_floats(u8 x)
{
    /* 0 maria_light_is_shut, 1 maria_light_opens, 2 maria_comes_down, 3 maria_bobs, 4 does_nothing */
    run_nth(0x8286, obj.state[x], x);
}

void maria_light_is_shut(u8 x)
{
    layers.y[0] = 0xFC;
    object_next_state(x);
}

void maria_light_opens(u8 x)
{
    layers.y[0] -= 4;
    if (layers.y[0] == 0) object_next_state(x);
}

void maria_comes_down(u8 x)
{
    add_y(MARIA, 1);
    if (obj.y[MARIA] == 0x50) object_next_state(x);
}

/* Until Richter is near: he takes this object out of the state (richter_catches_maria). */
void maria_bobs(u8 x)
{
    SET16(tmp[0], 0x000F);
    obj.timer[x]++;
    sine_times(obj.timer[x] << 1);
    set_y(MARIA, PTR(arg[4]) + 0x50);
}

/* Kind 5: Richter. */
void richter_rises_to_maria(u8 x)
{
    /* 0 richter_catches_maria, 1 does_nothing, 2 does_nothing */
    run_nth(0x8238, obj.state[x], x);
}

/* His body and his arms are two figures. */
void richter_catches_maria(u8 x)
{
    add_y(RICHTER, -1);
    add_y(ARMS, -1);
    switch (obj.y[ARMS]) {
    case 0xB1:
        obj.state[FLOATING]++;
        return;
    case 0x91:
        obj.picture[ARMS]++;                                 /* he raises them */
        return;
    case 0x71:
        obj.state[x]++;
        return;
    }
}

/* ---- Annette is freed ---- */

/* Kind 4: a strip of the picture, which opens wider after a while (raster routine $13 shows what is between two
 * lines). */
#define window_wait_high obj.v1                              /* obj.timer's times 256 */
#define window_top layers.y[5]
#define window_bottom layers.y[6]
void annette_window_opens(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        game.raster = 0x13;
        layers.y_high[0]++;
        window_top = 0x3F;
        window_bottom = 0x8F;
        layers.x_high[2]++;
        window_wait_high[x] = 1;
        obj.timer[x] = 0x70;
        obj.state[x]++;
        return;
    case 1:
        if (--obj.timer[x] != 0) return;
        window_wait_high[x]--;
        if ((s8)window_wait_high[x] < 0) obj.state[x]++;
        return;
    case 2:
        if (window_top != 0x27) add_pair(&window_top, &layers.y_part[5], -0x0080);
        add_pair(&window_bottom, &layers.y_part[6], 0x0080);
        if (window_bottom == 0xC7) obj.state[x]++;
        return;
    }
}

/* Kind 6. */
void annette_meets_richter(u8 x)
{
    /* 0 annette_scene_waits, 1 annette_and_richter_run, 2 does_nothing */
    run_nth(0x82CC, obj.state[x], x);
}

void annette_scene_waits(u8 x)
{
    obj.timer[x] = 0x60;
    object_state_ends(x);
}

/* Towards each other, up and down as they run. For the last pixels only he moves. */
void annette_and_richter_run(u8 x)
{
    if (--obj.timer[x] == 0xFF) {
        object_state_ends(x);
        return;
    }
    if (obj.timer[x] >= 8) {
        SET16(tmp[0], 0x0002);
        sine_times((obj.timer[x] << 3) + 0xC0);
        obj.y[ANNETTE] = obj.y[RICHTER_RUNS] = arg[4] + 0x53;
        add_x(ANNETTE, 1);
    }
    obj.x[RICHTER_RUNS]--;
}

/* Kind 7: the background, his face, drifts up to the left. */
void dracula_looms_behind(u8 x)
{
    if (obj.state[x] == 0) {
        obj.state[x]++;
    } else if (obj.state[x] == 1) {
        layers.x[0]++;
        add_pair(&layers.y[0], &layers.y_part[0], 0x0080);
        if (layers.x[0] == 0xFF) obj.state[x]++;
    }
}
