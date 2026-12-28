/* The hero across the screen, and the camera that follows: it keeps the hero in the middle, as far as the room goes.
 *
 * Places and speeds are pixels and 256ths: the hero's X on the screen obj.x[HERO] and obj.x_part[HERO], speed obj.speed_x[HERO] and obj.speed_x_part[HERO]; the
 * camera's place in the level layers.x_page[0] (page), layers.x[0] and layers.x_part[0], and how far it goes this frame layers.speed_x[0] and layers.speed_x_part[0]. */
#include "objects.h"

enum { MIDDLE = 0x80, LEFT_EDGE = 0x10, RIGHT_EDGE = 0xF0 };

/* Where the camera may go: the room's first page and its last page and X; an open arena has its own (view.h). */
static int rightmost(void) { return view.arena ? view.arena_right & 0xFFF : layers.last_page << 8 | layers.last_x; }

static void hero_at(u8 x, u8 part)
{
    obj.x[HERO] = x;
    obj.x_part[HERO] = part;
}
static void camera_goes(u8 pixels, u8 part)
{
    layers.speed_x[0] = pixels;
    layers.speed_x_part[0] = part;
}

/* Where the hero would be with the camera standing still (tmp[5], tmp[4]), */
void hero_would_be_at(void)
{
    int part = obj.speed_x_part[HERO] + obj.x_part[HERO];
    tmp[4] = part;
    tmp[5] = obj.speed_x[HERO] + obj.x[HERO] + (part >> 8);
}
/* and how far that is from the middle (tmp[1], tmp[0]). */
void hero_would_be_off_middle(void)
{
    tmp[0] = tmp[4];
    tmp[1] = tmp[5] - MIDDLE;
}

/* Right of the middle, or in it: there, and here. */
bool hero_would_be_past_middle(void)
{
    return tmp[5] >= MIDDLE;
}
bool hero_is_past_middle(void)
{
    return obj.x[HERO] >= MIDDLE;
}

/* The hero moves, the camera doesn't; or stands at an edge of the screen. */
void hero_goes_there(void)
{
    hero_at(tmp[5], tmp[4]);
}
void hero_at_right_edge(void)
{
    hero_at(RIGHT_EDGE, 0);
}
void hero_at_left_edge(void)
{
    hero_at(LEFT_EDGE, 0);
}

/* Would the camera, on page a at tmp[3], be as far right as it may go, or further? */
bool camera_is_rightmost(u8 a, bool *r_z)
{
    int at = a << 8 | tmp[3], most = rightmost();
    if (r_z) *r_z = at == most;
    return at >= most;
}

/* The camera's place after moving by pixels and part (tmp[3], tmp[2] and the page, which is given back). */
static u8 camera_after(u8 pixels, u8 part, int way)
{
    int parts = part + layers.x_part[0], x = pixels + layers.x[0] + (parts >> 8);
    tmp[2] = parts;
    tmp[3] = x;
    return layers.x_page[0] + (way < 0 ? 0xFF : 0) + (x >> 8);
}

/* To the right. */
void camera_goes_right(u8 x)
{
    if (!hero_free_to_right(x)) return;           /* a wall */
    camera_goes(0, 0);
    hero_would_be_at();
    if (tmp[5] >= RIGHT_EDGE) {
        hero_at_right_edge();
        return;
    }
    if (!hero_would_be_past_middle()) {
        hero_goes_there();
        return;
    }
    bool there;
    tmp[3] = layers.x[0];
    camera_is_rightmost(layers.x_page[0], &there);
    if (there) {
        hero_goes_there();
        return;
    }
    hero_would_be_off_middle();
    bool from_middle = hero_is_past_middle();
    if (from_middle) {
        tmp[0] = obj.speed_x_part[HERO];
        tmp[1] = obj.speed_x[HERO];
    }
    if (!camera_is_rightmost(camera_after(tmp[1], tmp[0], 1), NULL)) {
        if (!from_middle) hero_at(MIDDLE, 0);
        camera_goes(tmp[1], tmp[0]);
        return;
    }
    /* the camera as far as it may, the hero the rest */
    camera_goes((u8)rightmost() - layers.x[0] - (0 < layers.x_part[0]), 0 - layers.x_part[0]);
    u8 part = tmp[4];
    hero_at(tmp[5] - layers.speed_x[0] - (part < layers.speed_x_part[0]), part - layers.speed_x_part[0]);
}

/* To the left; and the frame's walk for a hero the camera follows. */
void camera_goes_across(u8 x)
{
    x = hero_moves_y_to_floor(x);
    camera_goes(0, 0);
    if ((obj.speed_x[HERO] | obj.speed_x_part[HERO]) != 0) {
        if ((s8)obj.speed_x[HERO] >= 0) {
            camera_goes_right(x);
            return;
        }
    } else if (!(game.hero_flags & 4)) {
        if (game.hero_flags & 2) camera_goes_right(x);
        return;
    }
    if (!hero_free_to_left(x)) return;              /* a wall */
    hero_would_be_at();
    if (tmp[5] <= LEFT_EDGE) {
        hero_at_left_edge();
        return;
    }
    if (hero_would_be_past_middle()) {
        hero_goes_there();
        return;
    }
    hero_would_be_off_middle();
    bool from_middle = hero_is_past_middle();
    /* (a room's left wall is a page's beginning, an arena's anywhere) */
    if (view.arena || layers.x_page[0] == layers.first_page[0]) {
        int least = view.arena ? view.arena_left & 0xFFF : layers.first_page[0] << 8;
        if ((layers.x_page[0] << 8 | layers.x[0]) == least && layers.x_part[0] == 0) {
            hero_goes_there();
            return;
        }
        u8 page = from_middle ? camera_after(tmp[1], tmp[0], -1) : camera_after(obj.speed_x[HERO], obj.speed_x_part[HERO], -1);
        int past = (s16)((page << 8 | tmp[3]) - least);
        if (past < 0) {
            /* the camera as far as it may, the hero the rest */
            camera_goes((u8)least - layers.x[0] - (0 < layers.x_part[0]), 0 - layers.x_part[0]);
            int part = obj.x_part[HERO] + tmp[2];
            hero_at(obj.x[HERO] + past + (part >> 8), part);
            return;
        }
    }
    if (from_middle) {
        hero_at(MIDDLE, 0);
        camera_goes(tmp[1], tmp[0]);
    } else {
        camera_goes(obj.speed_x[HERO], obj.speed_x_part[HERO]);
    }
}
