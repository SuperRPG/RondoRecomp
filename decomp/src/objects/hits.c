/* What the hero and the weapons (slots 0-15) hit. The game compares screen places in single bytes, so only
 * what has its middle on the screen counts; in a wide picture, what has it in the picture. */
#include "objects.h"

enum { WEAPONS = 16, WHIP_TIP = 3 };
/* the high bytes of places the game keeps the low ones of: weapons.x, spare[0], hero.whip_hit_x, hero.whip_tip_x */
#define WEAPON_PAGE (&VIEW_RAM[VIEW_HITS])
#define TARGET_PAGE VIEW_RAM[VIEW_HITS + 0x10]
#define HIT_PAGE VIEW_RAM[VIEW_HITS + 0x11]
#define TIP_PAGE VIEW_RAM[VIEW_HITS + 0x12]

/* the middle of an object's box: an offset from its place, the other way round when it faces left */
static int middle_x(u8 x)
{
    int offset = (s8)obj.box_x[x];
    tmp[1] = obj.box_x[x];
    if (obj.left[x] != 0) {
        tmp[1] = -offset;
        offset = (s8)tmp[1];
    }
    tmp[0] = offset < 0 ? 0xFF : 0;
    return AT_X(x) + offset;
}

static int middle_y(u8 x)
{
    tmp[0] = (s8)obj.box_y[x] < 0 ? 0xFF : 0;
    return AT_Y(x) + (s8)obj.box_y[x];
}

void weapons_find_middles(void)
{
    for (u8 x = 0; x < WEAPONS; x++) {
        if (obj.side[x] == 0) continue;
        int at_x = middle_x(x), at_y = middle_y(x);
        weapons.x[x] = at_x;
        weapons.y[x] = at_y;
        weapons.outside[x] = (u8)(at_x >> 8) | (u8)(at_y >> 8);              /* not 0: off the screen */
        if (view.on) {
            WEAPON_PAGE[x] = at_x >> 8;
            weapons.outside[x] = out_of_sight((s16)at_x) || (u8)(at_y >> 8);
        }
    }
}

static int apart(int a, int b) { return a > b ? a - b : b - a; }

/* One object against all of them: what is hit gets what it hit in obj.hit_by and its own work done. */
void object_meets_weapons(u8 x, u16 table1)
{
    obj.hit_by[x] = 0;
    if (obj.side[x] == 0 || (obj.box_w[x] | obj.box_h[x]) == 0) return;
    int at_x = middle_x(x);
    spare[0] = at_x;
    if (view.on ? out_of_sight((s16)at_x) : (u8)(at_x >> 8) != 0) return;
    if (view.on) TARGET_PAGE = at_x >> 8;
    int at_y = middle_y(x);
    spare[1] = at_y;
    if ((u8)(at_y >> 8) != 0) return;
    /* (those of the other side are looked for from the hero's end or the weapons' end) */
    u8 y = (s8)obj.side[x] >= 0 ? WEAPONS - 1 : 0;
    for (;; y--) {
        if ((s8)y < 0) return;
        if (obj.side[y] == 0 || weapons.outside[y] != 0) continue;
        spare[2] = obj.box_w[x] + obj.box_w[y];
        spare[3] = obj.box_h[x] + obj.box_h[y];
        int from = view.on ? (s16)at_x : spare[0], to = view.on ? (s16)(WEAPON_PAGE[y] << 8 | weapons.x[y]) : weapons.x[y];
        if (apart(from, to) < spare[2] && apart(spare[1], weapons.y[y]) < spare[3]) break;
    }
    obj.hit[y] = x;
    game.other = y;
    u8 kind = obj.weapon[y];
    if (kind == 0) {
        does_nothing();
        return;
    }
    u8 entry = (kind - 1) << 1;
    tmp[0] = rd(table1 + entry);
    tmp[1] = rd(table1 + 1 + entry);
    y = game.other;
    call_at_xy(PTR(tmp[0]), x, y);
}

/* Where it was hit is kept for the spark ... */
void hit_with_spark(u8 x, u8 y)
{
    hero.whip_hit_x = spare[0];
    hero.whip_hit_y = spare[1];
    hero.whip_tip_x = weapons.x[WHIP_TIP];
    hero.whip_tip_y = weapons.y[WHIP_TIP];
    if (view.on) {
        HIT_PAGE = TARGET_PAGE;
        TIP_PAGE = WEAPON_PAGE[WHIP_TIP];
    }
    hit_without_spark(x, y);
}

/* ... which stands between the whip's tip and the middle of what was hit, nearer to that. */
void whip_makes_spark(u8 x)
{
    int across = (hero.whip_tip_x + hero.whip_hit_x) >> 1, down = (hero.whip_tip_y + hero.whip_hit_y) >> 1;
    across = (across + hero.whip_hit_x) >> 1;
    if (view.on) {
        int hit = (s16)(HIT_PAGE << 8 | hero.whip_hit_x);
        across = (((s16)(TIP_PAGE << 8 | hero.whip_tip_x) + hit) >> 1) + hit >> 1;
    }
    tmp[0] = across;
    tmp[1] = down;
    if (obj.kind[4] != 0) return;
    u8 spark = x + 1;
    object_clear(spark);
    obj.kind[spark] = 0x16;
    obj.x[spark] = across;
    if (view.on) obj.x_page[spark] = across >> 8;
    obj.y[spark] = down;
    obj.picture[spark] = 0x7D;
    obj.sheet[spark] = 1;
    weapon_act_start(0x1A, spark, 0xDA99);
}
