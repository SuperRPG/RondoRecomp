/* The file menu's cursors. A pair of red flames burns beside what can be chosen; up and down send them on, and they
 * fly there, flickering, a quarter of the way each frame. For the letters of a name it is a pair of rings, which
 * become flames at END.
 *
 * And the menu's steps, which its screens go on by. */
#include "file_menu_pages.h"

enum { FLAME_PLACES = 0xAD1F };                              /* for each item, left and right: x, y */

/* ---- screens and their steps ---- */

void menu_goes_to(u8 screen)
{
    game.phase = screen;
    menu_substep_set(0);
}

void menu_goes_on(void)
{
    menu_goes_to(game.phase + 1);
}

void menu_substep_set(u8 step)
{
    game.substep = step;
}

void menu_next_substep(void)
{
    menu_substep_set(game.substep + 1);
}

/* ---- how they fly ---- */

/* (many others use it too) */
void object_half_as_fast(u8 x)
{
    set_speed_x(x, (s16)(obj.speed_x[x] << 8 | obj.speed_x_part[x]) >> 1);
    set_speed_y(x, (s16)(obj.speed_y[x] << 8 | obj.speed_y_part[x]) >> 1);
}

static void goes_a_quarter(u8 x, u8 across, u8 down)
{
    set_speed_x(x, (across - obj.x[x]) * 0x40);
    set_speed_y(x, (down - obj.y[x]) * 0x40);
    object_moves(x);
}

static void stops_at_goal(u8 x)
{
    if (obj.x[x] == goal_x[x] && obj.y[x] == goal_y[x]) on_its_way[x] = false;
}

/* ---- the flames ---- */

static u16 flame_place(u8 item, u8 x)
{
    return FLAME_PLACES + (u8)(item * 4 + (x & 1) * 2);
}

void menu_flame_flickers(u8 x)
{
    obj.picture[x] = (game.ticks >> 2 & 7) + 1;
}

/* At once. */
void menu_flame_put_at(u8 item, u8 x)
{
    object_clear(x);
    obj.sheet[x] = FLAME_SHEET;
    obj.timer[x] = item;
    obj.x[x] = rd(flame_place(item, x));
    obj.y[x] = rd(flame_place(item, x) + 1);
}

void menu_flames_put_at(u8 item)
{
    menu_flame_put_at(item, RED_FLAMES);
    menu_flame_put_at(item, RED_FLAMES + 1);
}

/* On their way. */
void menu_flame_goes_to(u8 x)
{
    goal_x[x] = rd(flame_place(obj.timer[x], x));
    goal_y[x] = rd(flame_place(obj.timer[x], x) + 1);
    on_its_way[x] = true;
}

u8 menu_flames_go_to(u8 item)
{
    obj.timer[RED_FLAMES] = item;
    obj.timer[RED_FLAMES + 1] = item;
    menu_flame_goes_to(RED_FLAMES);
    menu_flame_goes_to(RED_FLAMES + 1);
    return LEFTOVER(y);
}

static u8 random_aim(u8 goal)
{
    random_next(NULL);
    return goal - 8 + (game.random & 0x0F);
}

/* It doesn't aim well, so it dances around its place until it hits it. */
void menu_flame_moves(u8 x)
{
    if (on_its_way[x]) {
        u8 across = random_aim(goal_x[x]), down = random_aim(goal_y[x]);
        goes_a_quarter(x, across, down);
        stops_at_goal(x);
    }
    menu_flame_flickers(x);
}

void menu_flames_move(void)
{
    menu_flame_moves(RED_FLAMES);
    menu_flame_moves(RED_FLAMES + 1);
}

/* Up and down, around the ends, past what this file doesn't have yet. */
void menu_item_up_or_down(u8 items)
{
    enum { BEFORE_FIRST = 0x9CBE, AFTER_LAST = 0x9CC4 };
    u8 way = pads_pressed[0] & (PAD_UP | PAD_DOWN);
    if (way == 0) return;
    u8 before = rd(BEFORE_FIRST + items), after = rd(AFTER_LAST + items), item = item_at;
    do {
        if (way & PAD_DOWN) {
            if (++item == after) item = before + 1;
        } else {
            if (--item == before) item = after - 1;
        }
        menu_flames_go_to(item);
    } while ((item == OTHER_HERO && !file_has_choice(file_starts())) || (item == STAGE_SELECT && rd(NO_STAGE_SELECT)));
}

/* ---- the rings around a letter ---- */

/* To the chosen letter, both; to END, one on each side. */
void letter_rings_go(u8 x)
{
    enum { COLUMNS_X = 0x9696, ROWS_Y = 0x969E, END_ROW = 4 };
    u8 row = obj.v4[x];
    goal_y[x] = goal_y[x + 1] = rd(ROWS_Y + row);
    if (row == END_ROW) {
        goal_x[x] = 0x60;
        goal_x[x + 1] = 0xA0;
    } else {
        goal_x[x] = goal_x[x + 1] = rd(COLUMNS_X + obj.timer[x]);
    }
    on_its_way[x] = true;
    on_its_way[x + 1] = true;
}

void letter_ring_half_moves(u8 x)
{
    enum { RING_PICTURES = 0x9D55, BELOW_THE_LETTERS = 0xB0, FLAME_PICTURES = 8 };
    if (on_its_way[x]) {
        goes_a_quarter(x, goal_x[x], goal_y[x]);
        bool flame = obj.y[x] >= BELOW_THE_LETTERS, right = x > LETTER_RINGS;
        obj.picture[x] = rd(RING_PICTURES + flame * 2 + right);
        stops_at_goal(x);
    }
    if (obj.picture[x] >= 1 && obj.picture[x] <= FLAME_PICTURES) menu_flame_flickers(x);
}

void letter_rings_move(void)
{
    letter_ring_half_moves(LETTER_RINGS);
    letter_ring_half_moves(LETTER_RINGS + 1);
}
