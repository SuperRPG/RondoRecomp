/* What moves in the scenes between the stages by a routine of its own; all else there the scene's script places and
 * moves (scene_script.c). These are such objects:
 *
 * Annette is Dracula's captive (after stage 5): he and the picture behind him drift to the left; while his eyes look on,
 * the picture of a door slides in from the right; later he vanishes in front of the door of her cell, flickering.
 * Maria is freed (stage 2): she hangs asleep in the light over a seal in the floor, sinks and bobs up and down.
 * Richter comes up from below, holds out his arms and has her.
 * Tera is freed (stage 3'): she and the hero who has found her slide into the picture. In the end the hero raises a hand:
 * Richter two fingers, Maria her thumb.
 * Iris is freed (stage 4'): she comes a little nearer.
 * Annette is freed (stage 7): the two run into each other's arms. Then Dracula's face looms behind Richter. Maria has a
 * scene of her own with Annette, where they run towards each other as well.
 *
 * An object here has no picture itself. It sits in a slot out of the way ($10 and $11) and moves the figures in the
 * first slots, which the script has put there, or the background. */
#include "objects.h"

/* the figures' slots */
enum { DRACULA = 0 };
enum { RICHTER = 0, MARIA = 1, ARMS = 2, FLOATING = 0x10 };  /* FLOATING: the object that moves Maria */
enum { ANNETTE = 0, RICHTER_RUNS = 1, MARIA_RUNS = 1 };
enum { EVERY_OTHER_SCREEN = 0x10 };                          /* obj.palette */
/* those set free (progress[0]); scene_script.c has the other two */
enum { TERA = 4, IRIS = 2 };

/* of many objects elsewhere too */
void object_next_state(u8 x)
{
    obj.state[x]++;
}


/* ---- Annette is Dracula's captive ---- */

/* Kind 4: his five figures drift to the left, the background faster than they. */
void captive_picture_drifts(u8 x)
{
    enum { FIGURES = 0x8284 };                               /* their slots */

    if (obj.state[x] == 0) {
        layers.x[0] = 0x100 - 0x60;
        obj.timer[x] = 0x60;
        obj.state[x]++;
        return;
    }
    layers.x[0]++;
    for (int n = 0; n < 5; n++) {
        u8 figure = rd(FIGURES + n);
        set_speed_x(figure, -0x0060);
        object_moves_x(figure);
    }
    if (--obj.timer[x] != 0) return;
    layers.x_high[0] = 0;
    object_clear(x);
}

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

/* ---- Tera is freed ---- */

/* The script. For the stage after this the hero has all the health back. */
void tera_scene_starts(void)
{
    enum { FULL = 0x5C };

    screen_start_over();
    progress[0] |= TERA;
    game.health = FULL;
    SET16(script[0], nth(0x8031, game.character));
    SET16(scene_clock[0], 0xFFFF);
    game.phase++;
}

void tera_scene_entry(void)
{
    tera_scene_starts();
}

/* Kind 5: the picture of the two slides in, one and a half pixels a frame, until its second page is there. */
void tera_picture_slides(u8 x)
{
    /* 0 tera_picture_half_out, 1 tera_picture_comes_in, 2 does_nothing */
    run_nth(0x8370, obj.state[x], x);
}

void tera_picture_half_out(u8 x)
{
    layers.x[0] = 0x80;
    obj.state[x]++;
}

void tera_picture_comes_in(u8 x)
{
    int place = (layers.x[0] << 8 | layers.x_part[0]) + 0x0180;
    layers.x_part[0] = place;
    layers.x[0] = place >> 8;
    if (place < 0x10000) return;
    layers.x[0] = 0;
    layers.x_high[0]++;
    obj.state[x]++;
}

/* The raised hand comes round on part of a circle; obj.timer is the angle then. */
enum { HAND_SHEET = 3 };

/* Kind 6: Richter's. At the top it waits, and then goes a bit down to the left. */
void richter_raises_fingers(u8 x)
{
    enum { PICTURE = 0x0D, CENTER_X = 0xCE, CENTER_Y = 0xB1, RADIUS = 0x5F };

    switch (obj.state[x]) {
    case 0:
        obj.sheet[x] = HAND_SHEET;
        obj.picture[x] = PICTURE;
        obj.timer[x] = 0x60;
        obj.state[x]++;
        return;
    case 1:
        SET16(tmp[0], RADIUS << 8);
        obj.timer[x]++;
        set_speed_by_angle(obj.timer[x], x);
        obj.x[x] = CENTER_X + obj.speed_x[x];
        obj.y[x] = CENTER_Y + obj.speed_y[x];
        if (obj.timer[x] < 0x80) return;
        obj.timer[x] = 8;
        obj.state[x]++;
        return;
    case 2:
        if (--obj.timer[x] != 0) return;
        obj.timer[x] = 8;
        set_speed_x(x, -0x0400);
        set_speed_y(x, 0x0200);
        obj.state[x]++;
        return;
    case 3:
        object_moves(x);
        if (--obj.timer[x] == 0) obj.state[x]++;
        return;
    }
}

/* Kind 7: Maria's. It goes up too far, and quickly halfway back. */
static void marias_hand_is_at(u8 x, u8 angle)
{
    enum { CENTER_X = 0x90, CENTER_Y = 0xFF, RADIUS = 0x4F };

    SET16(tmp[0], RADIUS << 8);
    obj.timer[x] = angle;
    set_speed_by_angle(angle, x);
    obj.x[x] = CENTER_X + obj.speed_x[x];
    tmp[0] = (s8)obj.speed_y[x] < 0 ? 0xFF : 0;
    set_y(x, CENTER_Y + (s8)obj.speed_y[x]);
}
void maria_raises_thumb(u8 x)
{
    enum { PICTURE = 0x12, TOP = 0xB0, STAYS = 0x98 };

    switch (obj.state[x]) {
    case 0:
        obj.sheet[x] = HAND_SHEET;
        obj.picture[x] = PICTURE;
        obj.timer[x] = 0x80;
        obj.state[x]++;
        return;
    case 1:
        marias_hand_is_at(x, obj.timer[x] + 1);
        if (obj.timer[x] != TOP) return;
        obj.timer[x] = 1;
        obj.state[x]++;
        return;
    case 2:
        if (--obj.timer[x] != 0) return;
        obj.timer[x] = TOP;
        obj.state[x]++;
        return;
    case 3:
        marias_hand_is_at(x, obj.timer[x] - 3);
        if (obj.timer[x] == STAYS) obj.state[x]++;
        return;
    }
}

/* ---- Iris is freed ---- */

void iris_scene_starts(void)
{
    screen_start_over();
    progress[0] |= IRIS;
    SET16(script[0], nth(0x802D, game.character));
    SET16(scene_clock[0], 0xFFFF);
    game.phase++;
}

/* Kind 2 in this scene; the same as scene_object_animates. */
void iris_scene_object_animates(u8 x)
{
    bool ended;

    if (obj.state[x] != 0) return;
    animate_nth(obj.param[x], x, 0x82F8, &ended);
    if (ended && (s8)obj.param[x] >= 0) obj.state[x]++;
}

/* Kind 4: her two figures go to the left, and up; so does what is in slot $11. */
void iris_comes_nearer(u8 x)
{
    static const u8 FIGURES[] = {0x11, 2, 3};

    switch (obj.state[x]) {
    case 0:
        obj.timer[x] = 0x20;
        obj.state[x]++;
        return;
    case 1:
        obj.timer[x]--;
        if ((s8)obj.timer[x] < 0) {
            obj.state[x]++;
            return;
        }
        for (int n = 0; n < 3; n++) {
            add_x(FIGURES[n], -2);
            obj.y[FIGURES[n]]--;
        }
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

/* Kind 5: the same for Maria's scene. */
void annette_and_maria_window_opens(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        game.raster = 0x13;
        layers.y_high[0]++;
        window_top = 0x47;
        window_bottom = 0x97;
        layers.x_high[2]++;
        window_wait_high[x] = 0;
        obj.timer[x] = 0xFF;
        obj.state[x]++;
        return;
    case 1:
        if (--obj.timer[x] != 0) return;
        window_wait_high[x]--;
        if ((s8)window_wait_high[x] < 0) obj.state[x]++;
        return;
    case 2:
        if (window_top != 0x2F) add_pair(&window_top, &layers.y_part[5], -0x0080);
        add_pair(&window_bottom, &layers.y_part[6], 0x0080);
        if (window_bottom == 0xBF) obj.state[x]++;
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

/* Kind 8. */
void annette_meets_maria(u8 x)
{
    /* 0 annette_and_maria_wait, 1 annette_and_maria_run, 2 does_nothing */
    run_nth(0x8271, obj.state[x], x);
}

void annette_and_maria_wait(u8 x)
{
    obj.timer[x] = 0x50;
    object_next_state(x);
}

/* As annette_and_richter_run; she is smaller than he. */
void annette_and_maria_run(u8 x)
{
    if (--obj.timer[x] == 0xFF) {
        object_next_state(x);
        return;
    }
    if (obj.timer[x] >= 0x10) {
        SET16(tmp[0], 0x0002);
        sine_times((obj.timer[x] << 3) + 0xC0);
        obj.y[ANNETTE] = arg[4] + 0x43;
        obj.y[MARIA_RUNS] = obj.y[ANNETTE] + 0x28;
        add_x(ANNETTE, 1);
    }
    obj.x[MARIA_RUNS]--;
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
