/* The opening's objects (opening.c makes them). In the order they come: lightning at the church by night; the coffin
 * in the chapel, which flickers; along the row of knights with their swords; one of them is thrust into the coffin;
 * light bursts out of it and the lid flies to pieces; Dracula rises and leaves as a bat; lightning over Dracula's
 * castle. Some are only there for what they do to the picture and show nothing themselves. */
#include "../system/system.h"

enum { ANIMATIONS = 0x8EED };                                /* by number: animate_nth */
enum { LIGHT = 2, LIGHT_AT_ITS_BRIGHTEST = 0x0D };           /* the coffin's animation, its picture as the lid bursts */
enum { FIRST_PIECE = 4, LAST_PIECE = 0x1E, PIECE = 8 };      /* the lid's: slots, kind */
enum { KNIGHT = 0x1170, MIRRORED_KNIGHT = 0x2CE0 };          /* tiles in video RAM */

void opening_object_works(u8 kind, u8 x)
{
    /* 1 subtitle_works, 2 picture_animates_once, 3 picture_flies, 4 knight_tiles_mirrored,
     * 5 view_passes_knights, 6 sword_is_thrust, 7 coffin_bursts, 8 coffin_piece_flies, 9 dracula_rises,
     * A bat_leaves_castle, B bat_second_leaves, C view_climbs_to_castle, D castle_lightning_left,
     * E castle_lightning_right, F bat_comes_from_left, 10 bat_comes_from_right, 11 church_lightning_left,
     * 12 church_lightning_right, 13 chapel_flickers */
    run_nth(0x898A, kind - 1, x);
}

/* ---- for any picture ---- */

void picture_animates_once(u8 x)
{
    if (obj.state[x] != 0) return;
    bool ended;
    animate_nth(obj.param[x], x, ANIMATIONS, &ended);
    if (ended) obj.state[x]++;
}

/* Straight on for some time, then it stays. */
void picture_flies(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        obj.speed_x[x] = rd(0x89E8 + obj.param[x]);
        obj.speed_y[x] = rd(0x89EA + obj.param[x]);
        obj.state[x]++;
        return;
    case 1:
        object_moves(x);
        if (--obj.timer[x] == 0) obj.state[x]++;
        return;
    }
}

/* ---- the church and the chapel ---- */

static void set_up_lightning(u8 x)
{
    if (obj.state[x] != 0) return;
    obj.sheet[x] = 3;
    obj.state[x]++;
}

void church_lightning_flashes(u8 animation, u8 x)
{
    if (animate_nth(animation, x, ANIMATIONS, NULL) && obj.picture[x] != 0) colors_animate(7, 1);
}

void church_lightning_left(u8 x)
{
    set_up_lightning(x);
    church_lightning_flashes(0, x);
}

void church_lightning_right(u8 x)
{
    set_up_lightning(x);
    church_lightning_flashes(1, x);
}

/* The screen beside it has the same picture lit up white: 8 frames of 128. */
void chapel_flickers(u8 x)
{
    if (obj.state[x] == 0) obj.state[x]++;
    obj.timer[x]++;
    layers.x_high[0] = (obj.timer[x] & 0x7F) >= 0x78;
}

/* ---- the knights ---- */

static u8 mirrored(u8 pixels)
{
    u8 other_way = 0;
    for (int n = 0; n < 8; n++) other_way = other_way << 1 | (pixels >> n & 1);
    return other_way;
}

/* Those on the other side of the coffin look the other way: their tiles are made from the first ones'. */
void knight_tiles_mirrored(u8 x)
{
    if (obj.state[x] == 0) {
        obj.state[x]++;
        return;
    }
    vdc_select_read();
    chip_put(KNIGHT);
    vdc_select_write();
    chip_put(MIRRORED_KNIGHT);
    vdc_select_data();
    for (int n = 0; n < MIRRORED_KNIGHT - KNIGHT; n++) {
        io_wr(0x0002, mirrored(io_rd(0x0002)));
        io_wr(0x0003, mirrored(io_rd(0x0003)));
    }
    object_clear(x);
}

/* Along one side, then along the other, which is a screen further down, to its middle. */
void view_passes_knights(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        obj.state[x]++;
        return;
    case 1:
        if (++layers.x[0] != 0) return;
        layers.y_high[0]++;
        obj.state[x]++;
        return;
    case 2:
        if (++layers.x[0] == 0x80) obj.state[x]++;
        return;
    }
}

/* ---- the coffin ---- */

/* Faster and faster down into it; then the picture turns red and shakes. */
void sword_is_thrust(u8 x)
{
    switch (obj.state[x]) {
    case 0:
        obj.state[x]++;
        obj.speed_y[x] = 2;
        layers.y[0] = 0xFF;
        return;
    case 1:
        add_speed_y(x, 0x0040);
        int y = (layers.y[0] << 8 | obj.y_part[x]) - (obj.speed_y[x] << 8 | obj.speed_y_part[x]);
        obj.y_part[x] = y;
        layers.y[0] = y >> 8;
        if (y >= 0) return;
        layers.y[0] = 0;
        colors_animate(0x0A, 1);
        obj.timer[x] = 0x10;
        obj.state[x]++;
        return;
    case 2:
        random_next(NULL);
        layers.x[0] = (game.random & 7) << 1;
        layers.x_high[0] = 0;
        if (--obj.timer[x] != 0) return;
        layers.x[0] = 0;
        layers.x_high[0] = 0;
        obj.state[x]++;
        return;
    }
}

/* Its lid in 27 pieces, outwards and up. */
static void make_lid_pieces(void)
{
    u16 piece = 0x8BFE;                                      /* of each: X, Y, how fast up, picture */
    for (u8 slot = LAST_PIECE; slot >= FIRST_PIECE; slot--, piece += 4) {
        object_clear(slot);
        obj.x[slot] = rd(piece);
        set_speed_x(slot, (obj.x[slot] - 0x80) * 2);
        obj.y[slot] = rd(piece + 1);
        obj.speed_y[slot] = rd(piece + 2);
        random_next(NULL);
        obj.speed_y_part[slot] = game.random;
        obj.picture[slot] = rd(piece + 3);
        obj.sheet[slot] = 3;
        obj.kind[slot] = PIECE;
    }
}

/* The light that comes out of it, brighter and brighter. */
void coffin_bursts(u8 x)
{
    if (obj.state[x] == 0) {
        obj.sheet[x] = 3;
        obj.state[x]++;
        return;
    }
    if (obj.state[x] != 1) return;
    bool ended, changed = animate_nth(LIGHT, x, ANIMATIONS, &ended);
    if (ended) {
        obj.state[x]++;
    } else if (changed && obj.picture[x] == LIGHT_AT_ITS_BRIGHTEST) {
        colors_animate(8, 1);
        make_lid_pieces();
    }
}

void coffin_piece_flies(u8 x)
{
    if (obj.state[x] == 0) {
        obj.state[x]++;
        return;
    }
    object_moves(x);
    add_speed_y(x, 0x0020);
    if ((s8)obj.y_page[x] > 0 && obj.y[x] >= 0x80) object_clear(x);
}

/* ---- Dracula's castle, once the view has gone up to it from the skulls ---- */

static bool view_is_at_castle(void)
{
    return (layers.x_high[0] | layers.y_high[0] | layers.y[0]) == 0;
}

void castle_lightning_flashes(u8 animation, u8 x)
{
    bool changed = animate_nth(animation, x, ANIMATIONS, NULL);
    if (changed && obj.picture[x] != 0 && colors.effect[0] == 0) colors_animate(9, 1);
}

void castle_lightning_left(u8 x)
{
    set_up_lightning(x);
    if (view_is_at_castle()) castle_lightning_flashes(8, x);
}

void castle_lightning_right(u8 x)
{
    set_up_lightning(x);
    if (view_is_at_castle()) castle_lightning_flashes(9, x);
}
