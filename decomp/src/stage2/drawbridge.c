/* The castle's drawbridge at the end of the garden (stage 2). When the hero has come to the moat and the axe armor
 * there is beaten, play stops (level/way_on.c moves the picture on to the gate), and the bridge comes down: a row of
 * golden balls that turns about its hinge at the wall, with a silver one at the end that the chain is fixed to. Down,
 * it hits the ground, everything trembles for a moment, and the hero is walked across.
 *
 * It is one object for each ball and each link of the chain. All are put where the one before them is and then moved
 * out by their length, at their angle. When the bridge is down it becomes a part of the background, and only the chain
 * stays. */
#include "objects.h"

enum { AXE_ARMOR = 0x25, BRIDGE = 0x39 };                    /* kinds */
/* its slots; the balls are in those between the hinge and the end. The links lie in turn in the first and the second
 * row */
enum { END_SLOT = 0x2C, LINKS = 0x2D, LINKS_2 = 0x36, LINKS_END = 0x3F, LAST_LINK_SLOT = 0x50 };
enum { WALL_SLOT = 0x4C, GATE_SLOT = 0x51 };                 /* of the castle: they tremble too */
enum { BALLS = 9, UP = 0xC0, LEFT_END = 0x7F };              /* angles; the second one is where it lies flat */

#define part_length obj.v1                                   /* pixels from the part before it, whose slot is: */
#define part_before obj.v3                                   /* (the hinge's own, for the hinge) */
#define part_angle obj.v2                                    /* of a link: twice its angle */
#define part_waits obj.v4                                    /* frames until it moves; of the hinge, later: trembles */
#define part_is obj.v5
#define link_picture obj.v7                                  /* the flatter it lies, the higher */
#define rests_at obj.speed_y                                 /* its height when nothing trembles */
enum { A_BALL, NOTHING, THE_END, A_LINK, A_SPECK };        /* part_is */

/* gives x: the object loop goes on after the slot it finds there */
u8 drawbridge_works(u8 x)
{
    /* 0 object_set_up, 1 drawbridge_waits_for_hero, 2 drawbridge_is_put_together, 3 drawbridge_comes_down,
     * 4 drawbridge_trembles */
    return call_regs(go(nth(0xD53F, obj.state[x])), (Regs){.x = x}).x;
}

void drawbridge_waits_for_hero(u8 x)
{
    enum { AT_THE_MOAT = 0x06B0 };                           /* where the camera is then */
    enum { THROUGH_A_DOOR = 3, KILL_ALL = 2 };               /* game.leaving, game.wiped_out */

    if (!hero.goes_out) return;
    if ((layers.x_high[0] << 8 | layers.x[0]) < AT_THE_MOAT) return;
    for (int slot = OBJECTS_START; slot < SLOTS; slot++) {
        if (obj.kind[slot] == AXE_ARMOR) return;
    }
    game.leaving = THROUGH_A_DOOR;
    game.wiped_out = KILL_ALL;
    obj.state[x]++;
}

/* ---- its parts ---- */

static void make_part(u8 hinge, u8 part, u8 is, u8 before, u8 length)
{
    object_clear(part);
    object_make(BRIDGE, hinge, part);
    drawbridge_part_set_up(part);
    part_is[part] = is;
    part_before[part] = before;
    part_length[part] = length;
    part_waits[part] = 0xA0;
    obj.state[part] = obj.state[hinge];
}

void drawbridge_is_put_together(u8 x)
{
    enum { ROW_PICTURE = 9, ROW_2_PICTURE = 5 };

    game.wiped_out = 0;
    obj.state[x]++;
    part_is[x] = A_BALL;
    part_before[x] = x;
    part_length[x] = 0;
    part_angle[x] = UP;
    part_waits[x] = 0xA0;

    int y = AT_Y(x);
    for (u8 ball = x + 1; ball <= x + BALLS; ball++) {
        make_part(x, ball, A_BALL, ball - 1, 16);
        part_angle[ball] = UP;
        y -= 16;
        set_y(ball, y);
        obj.x[ball]++;
        obj.picture[ball] = 1;
    }
    u8 last = x + BALLS;
    obj.picture[last] = 2;
    obj.v6[x] = last;

    make_part(x, END_SLOT, THE_END, last, 10);
    obj.picture[END_SLOT] = 0x14;
    for (u8 link = LINKS; link < LINKS_END; link++) {
        make_part(x, link, A_LINK, rd(0xD6BA + link - LINKS), 20);
        link_picture[link] = link < LINKS_2 ? ROW_PICTURE : ROW_2_PICTURE;
    }
    part_length[LINKS_2] = 10;
    part_length[LINKS] = 10;
    obj.picture[x] = 0;
}

void drawbridge_part_set_up(u8 y)
{
    object_set_up(y, NULL);
}

/* ---- down ---- */

/* Something tiny and red (a firefly, perhaps) comes in on the left while the bridge comes down, and flutters off to the
 * right. */
static void speck_comes(u8 x)
{
    u8 speck = x - 1;
    object_clear(speck);
    object_make(BRIDGE, x, speck);
    obj.x[speck] = obj.x[x] - 0x18;
    obj.x_page[speck]--;
    obj.y[speck] = obj.y[x] - 0x30;
    drawbridge_part_set_up(speck);
    part_waits[speck] = 0;
    obj.state[speck] = obj.state[x];
    obj.picture[speck] = 0x15;
    part_is[speck] = A_SPECK;
}

static void speck_flies(u8 x)
{
    SET16(tmp[0], 0x0040);
    part_angle[x] += 4;
    set_speed_by_angle(part_angle[x], x);
    object_moves(x);
    set_speed_x(x, 0x0090);
    set_speed_y(x, 0);
    object_moves(x);
}

/* A link comes to rest at half of the way up. */
static void link_turns(u8 x)
{
    enum { TWICE_THE_WAY_UP = 0xC0, AND_DOWN = 0x40 };
    u8 angle = part_angle[x];
    if (angle == TWICE_THE_WAY_UP || angle == AND_DOWN) {
        obj.state[x]++;
        if (x == LINKS_2) {                                  /* one more, in front of the silver ball */
            object_clear(LAST_LINK_SLOT);
            object_make(BRIDGE, END_SLOT, LAST_LINK_SLOT);
            object_set_up(LAST_LINK_SLOT, NULL);
            obj.state[LAST_LINK_SLOT] = obj.state[x];
            obj.picture[LAST_LINK_SLOT] = 0x17;
            part_is[LAST_LINK_SLOT] = A_LINK;
            rests_at[LAST_LINK_SLOT] = obj.y[LAST_LINK_SLOT];
        }
    } else if (angle != 0 && (angle & 0x0F) == 0) {
        link_picture[x]++;
    }
    obj.picture[x] = SEEN_PAGE(x) == 0 ? link_picture[x] : 0;
}

/* 16 tiles into the background's map. */
static void draw_row(u16 at, u16 row)
{
    enum { PALETTE_AND_PAGE = 0x73 };
    vdc_select_write();
    io_wr(0x0002, at);
    io_wr(0x0003, at >> 8);
    vdc_select_data();
    for (int n = 0; n < 0x10; n++) {
        io_wr(0x0002, rd(row + n));
        io_wr(0x0003, PALETTE_AND_PAGE);
    }
}

/* From now on the bridge is background. The game leaves $20, the last count of tiles, where the slot was, so in this
 * frame the objects from slot $21 on do their work a second time. */
static u8 bridge_lies(u8 x)
{
    enum { MAP_ROW = 0x062C, TILES = 0xD845 };
    for (int n = 0; n < 4; n++) {
        obj.picture[LINKS + n] = 0;
        obj.picture[LINKS_2 + n] = 0;
    }
    obj.picture[END_SLOT] = 0;
    part_waits[x] = 0x18;
    rests_at[WALL_SLOT] = obj.y[WALL_SLOT];
    rests_at[GATE_SLOT] = obj.y[GATE_SLOT];
    draw_row(MAP_ROW, TILES);
    draw_row(MAP_ROW + 0x40, TILES + 0x10);
    return 0x20;
}

/* gives x: when the last part has come to rest it leaves $20 there, and the loop goes over the slots from $21 again */
u8 drawbridge_comes_down(u8 x)
{
    u8 is = part_is[x];
    if (is == NOTHING) return x;
    if (part_waits[x] != 0) {
        if (--part_waits[x] == 0 && x == part_before[x]) speck_comes(x);
        return x;
    }
    if (is == A_SPECK) {
        speck_flies(x);
        return x;
    }
    if (is == THE_END) part_angle[x] = 0xE0;
    u8 angle = part_angle[x];
    if (is == A_LINK) {
        link_turns(x);
        angle = (s8)angle >> 1;
    }
    SET16(tmp[0], part_length[x] << 8);
    set_speed_by_angle(angle, x);
    copy_place(part_before[x], x);
    object_moves(x);
    rests_at[x] = obj.y[x];
    if (--part_angle[x] != LEFT_END) return x;
    obj.state[x]++;
    if (is != A_BALL) return x;
    obj.picture[x] = 0;
    return x == part_before[x] ? bridge_lies(x) : x;
}

/* The hinge moves the whole picture, with the castle and the hero, by a few pixels; the chain goes with it. (In the
 * last frame that is 1, what is left of the count, and there it stays.) */
void drawbridge_trembles(u8 x)
{
    enum { BRIDGE_LAYER = 3, HERO_Y = 0xAA };
    if (part_is[x] == A_LINK) {
        obj.y[x] = rests_at[x] - layers.y[BRIDGE_LAYER];
        return;
    }
    if (x != part_before[x] || part_waits[x] == 0) return;
    u8 up = 1;
    if (--part_waits[x] != 0) {
        random_next(NULL);
        up = game.random & 7;
    }
    layers.y[BRIDGE_LAYER] = up;
    obj.y[GATE_SLOT] = rests_at[GATE_SLOT] - up;
    obj.y[HERO] = HERO_Y - up;
    obj.y[WALL_SLOT] = rests_at[WALL_SLOT] - (up >> 1);
}
