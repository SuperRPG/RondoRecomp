/* The end of the game with Richter: Dracula goes up in flames, rocks fall, Richter looks back at the castle from a
 * cliff, and rides across a meadow while the names go by (staff_roll.c). The pictures and the figures come from the
 * scene's script (scene_script.c); these objects are what moves in them. */
#include "../system/system.h"

/* of many objects of other scenes and stages, too */
void object_state_ends(u8 x)
{
    obj.state[x]++;
}

/* ---- Dracula's end ---- */

/* Four pictures of the flames, a screen each. */
void flames_behind_dracula(void)
{
    if ((game.ticks & 7) != 0) return;
    u8 which = game.ticks >> 3 & 3;
    layers.x_high[0] = rd(0x8686 + which);
    layers.y_high[0] = rd(0x868A + which);
}

/* What he is made of is there every other screen only. */
void dracula_flickers(u8 x)
{
    enum { EVERY_OTHER_SCREEN = 0x10 };
    obj.palette[0x13] = EVERY_OTHER_SCREEN;
    obj.palette[0x11] = EVERY_OTHER_SCREEN;
    obj.palette[0x0F] = EVERY_OTHER_SCREEN;
    object_clear(x);
}

/* One of 15 rocks somewhere above the screen, in one of 16 slots. False: that one is taken. */
bool rock_is_made(void)
{
    enum { ROCK = 8 };
    random_next(NULL);
    u8 slot = rd(0x860F + (game.random & 0x0F));
    if (obj.kind[slot] != 0) return false;
    random_next(NULL);
    obj.x[slot] = game.random;
    random_next(NULL);
    obj.y[slot] = game.random & 0x7F;
    obj.y_page[slot] = 0xFF;
    random_next(NULL);
    u8 picture = game.random & 0x0F;
    if (picture == 0) picture++;
    obj.picture[slot] = 0x27 + picture;
    obj.sheet[slot] = 3;
    obj.kind[slot] = ROCK;
    return true;
}

void rocks_come_down(u8 x)
{
    if (obj.state[x] == 0) {
        obj.state[x]++;
    } else {
        if (--obj.timer[x] != 0) return;
        if (!rock_is_made()) {
            obj.timer[x]++;                                  /* tries again in the next frame */
            return;
        }
    }
    obj.timer[x] = 8;
}

void rock_falls(u8 x)
{
    add_speed_y(x, 0x0040);
    object_moves_y(x);
    if ((s8)obj.y_page[x] > 0) object_clear(x);
}

/* ---- Richter goes home ---- */

void richter_walks_along_cliff(u8 x)
{
    scene_object_moves(x, 0x86E7, 0x86F2, 0x86FD, 0x8708);
    animate_nth(obj.v1[x], x, 0x8722, NULL);
}

/* Layers 1 to 4, each at its own speed. */
void ride_layers_move(u8 x)
{
    enum { MEADOW = 0x1E };                                  /* game.raster */
    enum { SPEEDS_PART = 0x85A6, SPEEDS = 0x85AA, SPEEDS_HIGH = 0x85AE };
    if (obj.state[x] == 0) {
        game.raster = MEADOW;
        obj.state[x]++;
        return;
    }
    for (int layer = 1; layer < 5; layer++) {
        int part = layers.x_part[layer] + rd(SPEEDS_PART + layer);
        layers.x_part[layer] = part;
        int to = layers.x[layer] + rd(SPEEDS + layer) + (part >> 8);
        layers.x[layer] = to;
        layers.x_high[layer] += rd(SPEEDS_HIGH + layer) + (to >> 8);
    }
}

/* The grass at the bottom of the map: three pictures of it in turn. */
void meadow_passes(u8 x)
{
    enum { FIRST = 0x0C, END = 0x0F };
    if (obj.state[x] == 0) {
        obj.state[x]++;
        obj.v1[x] = FIRST;
    } else {
        if (--obj.timer[x] != 0) return;
        if (++obj.v1[x] == END) obj.v1[x] = FIRST;
        tiles_put_0(obj.v1[x]);
    }
    obj.timer[x] = 9;
}

/* The horse falls back and catches up, five times in all, and then it leaves. */
void horse_drifts(u8 x)
{
    enum { HORSE = 0x10 };                                   /* its slot */
    if (obj.state[x] > 4) {
        set_speed_x(HORSE, -0x0060);
        object_moves_x(HORSE);
        return;
    }
    bool left = !(obj.state[x] & 1);
    set_speed_x(HORSE, left ? -0x0010 : 0x0010);
    object_moves_x(HORSE);
    if (left ? obj.x[HORSE] < 0x40 : obj.x[HORSE] >= 0x80) obj.state[x]++;
}

/* T, H, E, N and D, out of the staff roll's letters (0x80 bytes each, A first). */
void the_end_letters_load(u8 x)
{
    vdc_select_write();
    chip_put(0x7000);
    vdc_select_data();
    tia(0xB980, 2, 0x80);
    tia(0xB380, 2, 0x80);
    tia(0xB200, 2, 0x80);
    tia(0xB680, 2, 0x80);
    tia(0xB180, 2, 0x80);
    object_clear(x);
}
