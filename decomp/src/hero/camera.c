/* The hero's move through a room, together with the camera. On the screen the hero goes as far as its middle; from
 * there on the camera goes instead, until it is at the room's end, and the hero again for the rest. What carries
 * the hero (a platform, a raft) is added to their own speed for the frame.
 *
 * How the camera may go is the room's: not at all, only to the right, across (walk.c), or up and down. */
#include "hero.h"

enum { MIDDLE = 0x80, LEFT_EDGE = 0x10, RIGHT_EDGE = 0xF0 };
enum { CAMERA_CARRIED = 8 };                                 /* game.hero_flags: up and down the camera goes instead */
enum { TO_RIGHT, TO_LEFT };                                  /* which side to ask HERO_AT_WALL for */

/* the hero's own code (hero.c), Richter's or Maria's: is a wall at their side, no ground below, and once all have
 * moved */
enum { HERO_AT_WALL = 0xA021, HERO_FINDS_NO_GROUND = 0xA024, HERO_STANDS_ON_OBJECT = 0xA006 };
enum { CAMERA_WAYS = 0x6689, OUT_OF_WALL = 0x693E };         /* by the room's background; by how deep they are in it */

static int hero_speed_y(void)
{
    return obj.speed_y[HERO] << 8 | obj.speed_y_part[HERO];
}
static void hero_y_is(int y)                                 /* pixels and 256ths, as the speeds */
{
    set_pair(&obj.y[HERO], &obj.y_part[HERO], y);
}
static int camera_y(void)
{
    return layers.y[0] << 8 | layers.y_part[0];
}
static void camera_speed_x(int speed)
{
    set_pair(&layers.speed_x[0], &layers.speed_x_part[0], speed);
}
static void camera_speed_y(int speed)
{
    set_pair(&layers.speed_y[0], &layers.speed_y_part[0], speed);
}

/* ---- the frame's move ---- */

void hero_and_camera_move(void)
{
    int own_x = obj.speed_x[HERO] << 8 | obj.speed_x_part[HERO], own_y = hero_speed_y();
    if (game.hero_flags & CARRIED_ACROSS) add_speed_x(HERO, game.carried_x << 8 | game.carried_x_part);
    if (game.hero_flags & CARRIED_DOWN) {
        add_speed_y(HERO, game.carried_y << 8 | game.carried_y_part);
        layers.y_part[0] = obj.y_part[hero.carrier];
        obj.y_part[HERO] = obj.y_part[hero.carrier];
    }
    if (game.hero_flags & CAMERA_CARRIED) {
        camera_speed_y(game.carried_y << 8);
        obj.y[HERO] -= game.carried_y;
    } else {
        camera_goes_by_room();
    }
    set_speed_y(HERO, own_y);
    set_speed_x(HERO, own_x);
    call_at(HERO_STANDS_ON_OBJECT);
    game.hero_flags = 0;
    hero.sunk_in_object = 0;
    hero.pushed = 0;
    game.carried_x_part = 0;
    game.carried_x = 0;
    game.carried_y_part = 0;
    game.carried_y = 0;
}

void camera_goes_by_room(void)
{
    /* camera_stands, camera_goes_only_right, camera_goes_across, camera_goes_up_and_down */
    u8 x = layers.background << 1;
    call_at_x(rd16(CAMERA_WAYS + x), x);
}

/* ---- the hero alone ---- */

void hero_stops_x(void)
{
    set_speed_x(HERO, 0);
}

/* Not above the top of the screen, except on stairs. */
void hero_moves_y(void)
{
    int y = (obj.y_page[HERO] << 16 | obj.y[HERO] << 8 | obj.y_part[HERO]) + (s16)hero_speed_y();
    hero_y_is(y);
    obj.y_page[HERO] = y >> 16;
    if ((s8)obj.y_page[HERO] >= 0 || hero.on_stairs != 0) return;
    set_y(HERO, 0);
    obj.y_part[HERO] = 0;
}

u8 hero_moves_y_to_floor(u8 x)
{
    if (hero_speed_y() == 0) return x;
    hero_moves_y();
    if ((s8)obj.speed_y[HERO] < 0) return x;
    call_regs(HERO_FINDS_NO_GROUND, (Regs){.x = x, .y = LEFTOVER(y)});
    return LEFTOVER(x);
}

/* Beside a wall they are in; in a jump they only stop, once they come down. */
static bool hero_free_to(u8 side, u8 x)
{
    if (call_regs(HERO_AT_WALL, (Regs){.x = x, .y = side}).z) return true;
    if (obj.state[HERO] == JUMPS) {
        if ((s8)obj.speed_y[HERO] >= 0) hero_stops_x();
        return false;
    }
    u8 was = obj.x[HERO], beside = side == TO_LEFT ? was + rd(OUT_OF_WALL + tmp[0]) : was - tmp[0];
    if (side == TO_LEFT && beside >= RIGHT_EDGE) {
        hero_at_right_edge();
    } else if (side == TO_RIGHT && beside < LEFT_EDGE) {
        hero_at_left_edge();
    } else {
        obj.x[HERO] = beside;
        obj.x_part[HERO] = 0;
        hero_stops_x();
        game.hero_flags = 0;
        /* (no room on the other side either: back) */
        if (call_regs(HERO_AT_WALL, (Regs){.x = was, .y = !side}).a != 0) obj.x[HERO] = was;
    }
    return false;
}

bool hero_free_to_right(u8 x)
{
    return hero_free_to(TO_RIGHT, x);
}

bool hero_free_to_left(u8 x)
{
    return hero_free_to(TO_LEFT, x);
}

/* Across, the camera standing still: as far as the screen's edges. Standing, they may still be pushed by an
 * object. */
u8 hero_moves_across(u8 x, u8 *r_y)
{
    bool stands = (obj.speed_x[HERO] | obj.speed_x_part[HERO]) == 0;
    if (stands && !(game.hero_flags & (OBJECT_LEFT | OBJECT_RIGHT))) return x;
    bool to_left = stands ? (game.hero_flags & OBJECT_LEFT) != 0 : (s8)obj.speed_x[HERO] < 0;
    bool free = to_left ? hero_free_to_left(x) : hero_free_to_right(x);
    if (r_y) *r_y = LEFTOVER(y);
    if (free) {
        add_pair(&obj.x[HERO], &obj.x_part[HERO], obj.speed_x[HERO] << 8 | obj.speed_x_part[HERO]);
        if (obj.x[HERO] >= RIGHT_EDGE) hero_at_right_edge();
        else if (obj.x[HERO] < LEFT_EDGE) hero_at_left_edge();
    }
    return LEFTOVER(x);
}

/* (Is part of what walk.c asks: just at the middle, a part of a pixel more counts as past it.) */
void hero_x_has_part(bool *r_c)
{
    if (obj.x_part[HERO] != 0 && r_c) *r_c = 1;
}

/* ---- a camera that stands still, unless what carries the hero carries it too ---- */

void camera_stands(u8 x)
{
    camera_speed_x(0);
    camera_speed_y(0);
    hero_moves_across(hero_moves_y_to_floor(x), NULL);
    if (game.hero_flags & CARRIED_ACROSS) return;
    camera_speed_x(game.carried_x << 8 | game.carried_x_part);
    camera_speed_y(game.carried_y << 8 | game.carried_y_part);
}

/* ---- a camera that never goes back: only to the right ---- */

void camera_goes_only_right(u8 x)
{
    hero_led_out_right();
    x = hero_moves_y_to_floor(x);
    camera_speed_x(0);
    if ((obj.speed_x[HERO] | obj.speed_x_part[HERO]) != 0) {
        if ((s8)obj.speed_x[HERO] >= 0) {
            camera_goes_right(x);
            return;
        }
    } else if (!(game.hero_flags & OBJECT_LEFT)) {
        if (game.hero_flags & OBJECT_RIGHT) camera_goes_right(x);
        return;
    }
    if (call_regs(HERO_AT_WALL, (Regs){.x = x, .y = TO_LEFT}).z) {
        hero_would_be_at();
        if (tmp[5] <= LEFT_EDGE) hero_at_left_edge();
        else hero_goes_there();
        return;
    }
    if (obj.state[HERO] == JUMPS) {
        if ((s8)obj.speed_y[HERO] >= 0) hero_stops_x();
        return;
    }
    u8 beside = rd(OUT_OF_WALL + tmp[0]) + obj.x[HERO];
    if (beside >= RIGHT_EDGE) {
        hero_at_right_edge();
        return;
    }
    obj.x[HERO] = beside;
    obj.x_part[HERO] = 0;
    hero_stops_x();
}

/* Near the right end of its last page they walk out by themselves. */
void hero_led_out_right(void)
{
    if (layers.x_page[0] != layers.last_page || obj.x[HERO] < 0xC0 || obj.x[HERO] >= 0xEC) return;
    scripted_for[HERO] = 0xFF;
    scripted_pad[HERO] = RIGHT;
}

/* ---- a camera that goes up and down, the hero across by themselves ---- */

/* tmp[4] and tmp[5]: where the hero would be with the camera standing still; tmp[0] and tmp[1]: how far that is
 * from the middle, and at last how far the camera goes; tmp[3]: where it would be then. */

void camera_goes_up_and_down(u8 x)
{
    u8 y = LEFTOVER(y);
    x = hero_moves_across(x, &y);
    camera_speed_y(0);
    if (hero_speed_y() == 0) layers.y_part[0] = 0;
    if ((s8)obj.speed_y[HERO] >= 0) {
        if (!call_regs(HERO_FINDS_NO_GROUND, (Regs){.x = x, .y = y}).z) return;
        camera_goes_down();
        game.hero_flags = 0;
        call_regs(HERO_FINDS_NO_GROUND, (Regs){.x = LEFTOVER(x), .y = LEFTOVER(y)});
        return;
    }
    int there = (obj.y[HERO] << 8 | obj.y_part[HERO]) + (s16)hero_speed_y();
    SET16(tmp[4], there);
    if (there >> 8 <= 0) {
        obj.y_part[HERO] = 0;
        set_y(HERO, 0);
        return;
    }
    if (hero_would_be_past_middle()) {
        hero_y_is(there);
        return;
    }
    hero_would_be_off_middle();
    bool top_page = layers.y_page[0] == layers.top_page, from_below = hero_is_below_middle();
    if (top_page && camera_y() == 0) {
        hero_y_is(there);
        return;
    }
    int way = from_below ? PTR(tmp[0]) : hero_speed_y();
    if (top_page) {
        int camera = camera_y() + (s16)way;
        tmp[3] = camera >> 8;
        if (camera < 0) {
            /* the camera as far as it may; the hero should get the rest of the way, but goes as far as the camera */
            camera_speed_y(-camera_y());
            add_pair(&obj.y[HERO], &obj.y_part[HERO], layers.speed_y[0] << 8 | layers.speed_y_part[0]);
            return;
        }
    }
    if (from_below) hero_y_is(MIDDLE << 8);
    camera_speed_y(way);
}

void camera_goes_down(void)
{
    camera_speed_y(0);
    int there = (obj.y[HERO] << 8 | obj.y_part[HERO]) + hero_speed_y();
    SET16(tmp[4], there);
    u8 page = obj.y_page[HERO] + (there >> 16);
    bool stays = !hero_would_be_past_middle();
    if (!stays) {
        tmp[3] = layers.y[0];
        camera_is_lowest(layers.y_page[0], &stays);
    }
    if (stays) {
        hero_y_is(there);
        obj.y_page[HERO] = page;
        return;
    }
    hero_would_be_off_middle();
    bool from_above = !hero_is_below_middle();
    if (!from_above) SET16(tmp[0], hero_speed_y());
    int camera = camera_y() + PTR(tmp[0]);
    tmp[3] = camera >> 8;
    if (camera_is_lowest(layers.y_page[0] + (camera >> 16), NULL)) {
        /* the camera as far as it may, the hero the rest */
        camera_speed_y((layers.bottom_y << 8) - camera_y());
        hero_y_is(there - (layers.speed_y[0] << 8 | layers.speed_y_part[0]));
        return;
    }
    if (from_above) hero_y_is(MIDDLE << 8);
    camera_speed_y(PTR(tmp[0]));
}

bool hero_is_below_middle(void)
{
    return obj.y[HERO] >= MIDDLE;
}

/* Would the camera, on a page at tmp[3], be as low as it may go, or lower? */
bool camera_is_lowest(u8 page, bool *r_z)
{
    int at = page << 8 | tmp[3], lowest = layers.bottom_page << 8 | layers.bottom_y;
    if (r_z) *r_z = at == lowest;
    return at >= lowest;
}
