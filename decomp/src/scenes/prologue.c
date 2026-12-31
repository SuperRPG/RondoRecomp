/* The story before the first stage, in pictures: a hand slams onto a map; Richter at home, and then on his way on a
 * cart; Dracula's castle, skeletons rising from a graveyard, giants and a burning town, the captured Annette; Richter
 * in the town, his whip with the ball at its end, and the skeletons it breaks.
 *
 * One object of each picture moves the view or cuts out a part of it; others are the figures. Most pictures are shown
 * in a window: the screen is divided at two lines, with layer 1 between them and layer 2 below, and no sprites
 * outside. */
#include "objects.h"

/* game.raster: with the window; and with the cart's meadow around it */
enum { WINDOW = 0x13, WINDOW_ON_CART = 0x14 };
/* layers.y of the window's first line and of the first one after it. The high byte of the second: sprites below it
 * too */
enum { INSIDE = 1, BELOW, WINDOW_TOP = 5, WINDOW_BOTTOM };
enum { TREES = 0, HILLS = 3, MEADOW = 4 };                   /* the layers behind the cart */
enum { ANIMATIONS = 0x8A05 };                                /* by number: animate_nth */

/* ---- what other scenes use too ---- */

/* The next step of an animation out of a table of them. True when it has gone on to another picture. */
bool animate_nth(u8 which, u8 x, u16 animations, bool *r_ended)
{
    SET16(arg[0], nth(animations, which));
    return animate_step(x, NULL, r_ended);
}

/* The object's timer, one less in each frame. */
bool timer_runs(u8 x)
{
    return --obj.timer[x] != 0;
}

/* ---- the window ---- */

/* The picture stays where it is, and the window shows its lines from `top` on. */
static void open_window(u8 top, u8 bottom)
{
    game.raster = WINDOW;
    layers.y[WINDOW_TOP] = layers.y[INSIDE] = top;
    layers.y[WINDOW_BOTTOM] = layers.y[BELOW] = bottom;
}

/* ---- at home, and on the way ---- */

/* It falls onto the map, and the picture shakes. */
void hand_slams_on_map(u8 x)
{
    enum { TABLE = 0x60 };
    switch (obj.state[x]) {
    case 0:
        open_window(0x2F, 0xAF);
        game.raster_line = 0;
        obj.sheet[x] = 3;
        obj.picture[x] = 1;
        obj.speed_x_part[x] = 0xC0;
        obj.state[x]++;
        return;
    case 1:
        add_speed_y(x, 0x0060);
        object_moves(x);
        if (obj.y[x] < TABLE) return;
        obj.y[x] = TABLE;
        obj.x[x] = 0x60;
        obj.state[x]++;
        return;
    case 2:
        SET16(tmp[0], 0x07FF);
        obj.timer[x] += 0x10;                                /* here the angle of the shaking: half a wave */
        if (obj.timer[x] >= 0x80) {
            obj.y[x] = TABLE;
            obj.state[x]++;
            layers.y[INSIDE] = 0x2F;
            layers.y[BELOW] = 0xAF;
            return;
        }
        sine_times(obj.timer[x]);
        obj.y[x] = TABLE + arg[5];
        layers.y[INSIDE] = 0x2F - arg[5];
        layers.y[BELOW] = 0xAF - arg[5];
        return;
    }
}

void cart_ground_passes(void)
{
    layers.x[HILLS] += 4;
    layers.x[MEADOW] += 8;
}

/* Richter at home; then the window closes over it from above and below, and he is on the cart. */
void home_gives_way_to_cart(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        open_window(0x2F, 0xBF);
        game.raster = WINDOW_ON_CART;
        layers.y_high[INSIDE]++;
        layers.y[TREES] = 0x5F;
        layers.y[MEADOW] = 0xA7;
        obj.timer[x] = 0x40;
        obj.state[x]++;
        return;
    case 1:
        if (!timer_runs(x)) obj.state[x]++;
        return;
    case 2:
        cart_ground_passes();
        if (!(game.ticks & 1)) return;
        layers.y[WINDOW_TOP]++;
        layers.y[WINDOW_BOTTOM]--;
        if (layers.y[WINDOW_TOP] == 0x78) obj.state[x]++;
        layers.y[INSIDE] = layers.y[WINDOW_TOP];
        if (layers.y[WINDOW_BOTTOM] >= 0xA7) layers.y[MEADOW] = layers.y[WINDOW_BOTTOM];
        return;
    default:
        cart_ground_passes();
        return;
    }
}

/* ---- Dracula's castle ---- */

void dark_castle_flashes(u8 animation, u8 x)
{
    if (animate_nth(animation, x, ANIMATIONS, NULL) && obj.picture[x] != 0) colors_animate(0x0D, 1);
}

static void set_up_lightning(u8 x)
{
    if (obj.state[x] != 0) return;
    obj.sheet[x] = 3;
    obj.state[x]++;
}

void dark_castle_lightning_left(u8 x)
{
    set_up_lightning(x);
    dark_castle_flashes(4, x);
}

void dark_castle_lightning_right(u8 x)
{
    set_up_lightning(x);
    dark_castle_flashes(5, x);
}

/* ---- the graveyard ---- */

void graveyard_turns_violet(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        open_window(0x2F, 0xBF);
        obj.timer[x] = 0x40;
        obj.state[x]++;
        return;
    case 1:
        if (timer_runs(x)) return;
        colors_animate(0x19, 7);
        obj.state[x]++;
        return;
    }
}

/* Four of them, one after another. Each comes up out of its grave until it stands. */
static void skeleton_comes_up(u8 x, u8 stands_at)
{
    object_moves(x);
    if (obj.y[x] == stands_at) obj.state[x]++;
}

void skeleton_rises_in_front(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        obj.sheet[x] = 3;
        obj.picture[x] = 0x31;
        obj.speed_y[x] -= 2;
        obj.timer[x] = 0xB0;
        obj.state[x]++;
        return;
    case 1:
        if (!timer_runs(x)) obj.state[x]++;
        return;
    case 2:
        skeleton_comes_up(x, 0x48);
        return;
    }
}

/* The slot before each has the earth it breaks open: that waits longer too. */
static void skeleton_rises(u8 x, u8 after, u8 earth_waits)
{
    switch (obj.state[x]) {
    case 0:
        obj.sheet[x] = 3;
        obj.speed_y_part[x] = 0x60;
        obj.speed_y[x] -= 2;
        obj.timer[x] = after;
        obj.anim_wait[x - 1] += earth_waits;
        obj.state[x]++;
        return;
    case 1:
        if (timer_runs(x)) return;
        obj.picture[x] = 0x32;
        obj.state[x]++;
        return;
    case 2:
        skeleton_comes_up(x, 0x60);
        return;
    }
}

void skeleton_rises_second(u8 x)
{
    skeleton_rises(x, 0x90, 0x10);
}

void skeleton_rises_third(u8 x)
{
    skeleton_rises(x, 0xA0, 0x20);
}

void skeleton_rises_behind(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        obj.sheet[x] = 3;
        obj.speed_y[x]--;
        obj.timer[x] = 0x80;
        obj.state[x]++;
        return;
    case 1:
        if (!timer_runs(x)) obj.state[x]++;
        return;
    case 2:
        animate_nth(7, x, ANIMATIONS, NULL);
        skeleton_comes_up(x, 0x68);
        return;
    }
}

/* ---- the attack on the town ---- */

/* From a giant's legs up to his head. */
void view_climbs_giant(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        game.raster = WINDOW;
        layers.y[INSIDE] = 0x0F;
        layers.y_high[INSIDE]++;
        layers.y[WINDOW_TOP] = 0x2F;
        layers.y[WINDOW_BOTTOM] = 0xBF;
        layers.x_high[BELOW]++;
        obj.state[x]++;
        return;
    case 1:
        add_pair(&layers.y_high[INSIDE], &layers.y[INSIDE], -1);
        if (layers.y[INSIDE] == 0x2F) obj.state[x]++;
        return;
    }
}

/* She rises into the picture, then she opens her eyes and shuts them. The next two slots are parts of her that go
 * along; the second is gone when she is up. */
void annette_raises_head(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        game.raster = WINDOW;
        layers.y[WINDOW_TOP] = 0x1F;
        layers.y[INSIDE] = 0;
        layers.y_high[0]++;
        layers.y[WINDOW_BOTTOM] = 0xBF;
        layers.x_high[BELOW]++;
        obj.state[x]++;
        return;
    case 1:
        if (!(game.ticks & 1)) return;
        layers.y[INSIDE]++;
        obj.y[x + 1]--;
        obj.y[x + 2]--;
        if (layers.y[INSIDE] != 0x1F) return;
        obj.state[x]++;
        obj.picture[x + 2] = 0;
        return;
    default:
        animate_nth(0x0B, x + 1, ANIMATIONS, NULL);
        return;
    }
}

void view_passes_burning_town(u8 x)
{
    if (obj.state[x] == 0 && ++layers.x[0] == 0x80) obj.state[x]++;
}

/* Richter's boot in the town */
void window_of_boot(u8 x)
{
    if (obj.state[x] != 0) return;
    open_window(0x27, 0xC7);
    obj.state[x]++;
}

/* ---- four panels of Richter: he stands there; his boot comes down; his hand on the whip; his face ---- */

/* Layer 1 is the upper two, layer 2 the lower two; what is to come is a screen off. Each object of a panel waits in
 * state 1 until the one here moves it on. */
enum { PANEL_HAND = 1, PANEL_FIGURE, PANEL_DUST = 4, PANEL_FACE = 6 };     /* slots */

void panels_appear(u8 x)
{
    /* 0 panels_start, 1 panels_change_tiles, 2 panel_boot_starts, 3 panel_boot_steps_in, 4 panel_hand_opens,
     * 5 panel_face_opens, 6 does_nothing */
    run_nth(0x853A, obj.state[x], x);
}

void panels_start(u8 x)
{
    open_window(0x0F, 0x6F);
    obj.timer[x] = 0x40;
    obj.state[x]++;
}

void panels_change_tiles(u8 x)
{
    if (timer_runs(x)) return;
    tiles_copy(0, 7);
    obj.timer[x] = 0x20;
    obj.state[x]++;
}

void panel_boot_starts(u8 x)
{
    if (timer_runs(x)) return;
    colors_animate(0x18, 7);
    obj.picture[PANEL_FIGURE]++;
    obj.x[3] += 2;
    layers.x_high[BELOW]++;
    layers.x[BELOW]--;
    obj.state[x]++;
}

void panel_boot_steps_in(u8 x)
{
    u8 to = layers.x[BELOW] - 4;
    if (to < 0x80) {
        to = 0x80;
        layers.y_high[WINDOW_BOTTOM]++;
        obj.timer[x] = 0x30;
        obj.state[PANEL_DUST]++;
        colors_animate(0x17, 7);
        obj.state[x]++;
    }
    layers.x[BELOW] = to;
}

void panel_hand_opens(u8 x)
{
    if (timer_runs(x)) return;
    layers.y_high[WINDOW_BOTTOM] = 0;
    layers.y_high[INSIDE]++;
    layers.y_high[BELOW]++;
    layers.y[BELOW] = 0x6F;
    layers.x_high[BELOW] = 0;
    layers.x[BELOW] = 0;
    obj.timer[x] = 0x20;
    obj.state[PANEL_HAND]++;
    obj.state[x]++;
}

void panel_face_opens(u8 x)
{
    if (timer_runs(x)) return;
    layers.y_high[WINDOW_BOTTOM]++;
    layers.x_high[BELOW]++;
    obj.state[PANEL_FACE]++;
    obj.state[x]++;
}

void panel_boot_dust(u8 x)
{
    if (obj.state[x] == 0) {
        obj.sheet[x] = 3;
        obj.state[x]++;
        return;
    }
    if (obj.state[x] == 1) return;
    bool ended;
    animate_nth(0x0E, x, ANIMATIONS, &ended);
    if (ended) object_clear(x);
}

void panel_hand_comes_up(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        obj.sheet[x] = 3;
        obj.state[x]++;
        return;
    case 2:
        obj.picture[x] = 0x0D;
        if (--obj.y[x] != 0x40) return;
        obj.palette[x] = 0x8D;
        obj.state[x]++;
        return;
    }
}

/* Stays out of sight until it is its turn, and then plays an animation once. */
static void plays_when_told(u8 x, u8 animation)
{
    if (obj.state[x] == 0) {
        obj.sheet[x] = 3;
        obj.state[x]++;
    } else if (obj.state[x] == 2) {
        bool ended;
        animate_nth(animation, x, ANIMATIONS, &ended);
        if (ended) obj.state[x]++;
    }
}

void panel_face_looks_up(u8 x)
{
    plays_when_told(x, 0x0F);
}

/* ---- the whip ---- */

/* From Richter's back along the chain to the ball: a screen, and then one to the right and down of it. */
void view_follows_whip(u8 x)
{
    int to = layers.x[0] + 6;
    switch (obj.state[x]) {
    case 0:
        layers.x[0] = to;
        if (to < 0x100) return;
        layers.y_high[0]++;
        obj.state[x]++;
        return;
    case 1:
        layers.x[0] = to + 1;
        if (to < 0x100) return;
        layers.x_high[0]++;
        layers.x[0] = 0;
        obj.state[x]++;
        return;
    }
}

/* True when it has gone round once. */
bool view_eight_left(void)
{
    layers.x[0] -= 8;
    return layers.x[0] == 0;
}

/* The other way, from Richter along the chain, over the same screen again and again, until the skull comes in, in
 * slot 1. */
void view_follows_ball(u8 x)
{
    enum { SKULL = 1, NEXT_SCREEN = 0xF8 };
    if (obj.state[x] == 0) {
        layers.x_high[0]++;
        layers.y_high[0]++;
        obj.state[x]++;
        return;
    }
    if (obj.state[x] > 4) return;
    if (obj.state[x] == 4) {
        add_x(SKULL, 0x10);
        if (view_eight_left()) obj.state[x]++;
        return;
    }
    view_eight_left();
    if (layers.x[0] != NEXT_SCREEN) return;
    switch (obj.state[x]) {
    case 1:
        layers.x_high[0] = 0;
        break;
    case 2:
        layers.y_high[0] = 0;
        tiles_put(0x0D, x);
        break;
    case 3:
        layers.y_high[0]++;
        break;
    }
    obj.state[x]++;
}

/* The ball is in the middle, and the skull, in slot 1, has come to it. */
void skull_bursts(u8 x)
{
    enum { SKULL = 1, FIRST_PIECE = 0x10, PIECES = 31, PIECE = 0x1A };
    if (obj.state[x] == 0) {
        if (obj.x_page[SKULL] == 0 && obj.x[SKULL] == 0x78) obj.state[x]++;
        return;
    }
    for (int n = 0; n < PIECES; n++) {
        u8 slot = FIRST_PIECE + n;
        object_clear(slot);
        obj.sheet[slot] = 3;
        obj.kind[slot] = PIECE;
        obj.picture[slot] = 0x50 + n;
        obj.x[slot] = rd(0x832C + n);
        obj.y[slot] = rd(0x834B + n);
    }
    obj.picture[SKULL] = 0;
    object_clear(x);
}

/* Away from the middle of the skull, faster the further out it has been, and down. */
void skull_piece_flies(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        set_speed_x(x, (AT_X(x) - 0x70) * 8);
        set_speed_y(x, (AT_Y(x) - 0x58) * 8);
        obj.state[x]++;
        return;
    case 1:
        add_speed_y(x, 0x0018);
        object_moves(x);
        return;
    }
}

/* ---- Richter and the skeletons ---- */

/* The skeleton without its head, slot 0, comes into the picture, and then Richter behind the ball. */
void view_comes_to_richter(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        open_window(0x1F, 0xAF);
        obj.timer[x] = 0x20;
        obj.state[x]++;
        return;
    case 1:
        if (!timer_runs(x)) obj.state[x]++;
        return;
    case 2:
        obj.state[x]++;
        return;
    case 3:
        layers.x[INSIDE] += 4;
        if (layers.x[INSIDE] != 0) return;
        obj.state[0]++;                                      /* headless_skeleton_burns */
        layers.x_high[INSIDE]++;
        obj.state[x]++;
        return;
    }
}

void headless_skeleton_burns(u8 x)
{
    plays_when_told(x, 0x10);
}

/* The skeletons around him: the near ones, slots 1 to 3, go past faster than he does. */
void view_passes_skeletons(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        layers.x[0] = 0x80;
        obj.state[x]++;
        return;
    case 1:
        add_x(1, -1);
        obj.x[2]--;
        add_x(3, -1);
        if (--layers.x[0] == 0) obj.state[x]++;
        return;
    }
}

/* Richter bent forward, his headband in the wind */
void window_of_richter(u8 x)
{
    if (obj.state[x] != 0) return;
    open_window(0x1F, 0xBF);
    obj.state[x]++;
}

/* ---- pictures that are not in the first screen of the map ---- */

void view_one_screen_right(u8 x)
{
    layers.x_high[0]++;
    object_clear(x);
}

void view_one_screen_down(u8 x)
{
    layers.y_high[0]++;
    object_clear(x);
}
