/* The hero across the screen, and the camera that follows: it keeps the hero in the middle, as far as the room goes.
 *
 * Places and speeds are pixels and 256ths: the hero's X on the screen B_2BC8 and B_2C20, speed B_2D80 and B_2DD8; the
 * camera's place in the level B_3E96 (page), B_3E08 and B_3E00, and how far it goes this frame B_3E86 and B_3E7E. */
#include "view.h"
#include "lifted.h"

enum { MIDDLE = 0x80, LEFT_EDGE = 0x10, RIGHT_EDGE = 0xF0 };

/* Where the camera may go: the room's first page and its last page and X; an open arena has its own (view.h). */
static int rightmost(void) { return view.arena ? view.arena_right & 0xFFF : B_3EC6 << 8 | B_3EC7; }

static void hero_at(u8 x, u8 part)
{
    B_2BC8 = x;
    B_2C20 = part;
}
static void camera_goes(u8 pixels, u8 part)
{
    B_3E86 = pixels;
    B_3E7E = part;
}

/* Where the hero would be with the camera standing still (B_2005, B_2004), */
void f_6A_66EF_3f0a(void)
{
    int part = B_2DD8 + B_2C20;
    B_2004 = part;
    B_2005 = B_2D80 + B_2BC8 + (part >> 8);
}
/* and how far that is from the middle (B_2001, B_2000). */
void f_6A_68DC_6c92(void)
{
    B_2000 = B_2004;
    B_2001 = B_2005 - MIDDLE;
}

/* Right of the middle, or in it: there, and here. */
bool f_6A_68B8_7836(void)
{
    return B_2005 >= MIDDLE;
}
bool f_6A_68C9_3ac5(void)
{
    return B_2BC8 >= MIDDLE;
}

/* The hero moves, the camera doesn't; or stands at an edge of the screen. */
void f_6A_694F_34cb(void)
{
    hero_at(B_2005, B_2004);
}
void f_6A_68AF_8f0d(void)
{
    hero_at(RIGHT_EDGE, 0);
}
void f_6A_6A06_5cb7(void)
{
    hero_at(LEFT_EDGE, 0);
}

/* Would the camera, on page a at B_2003, be as far right as it may go, or further? */
bool f_6A_68EA_b8be(u8 a, bool *r_z)
{
    int at = a << 8 | B_2003, most = rightmost();
    if (r_z) *r_z = at == most;
    return at >= most;
}

/* The camera's place after moving by pixels and part (B_2003, B_2002 and the page, which is given back). */
static u8 camera_after(u8 pixels, u8 part, int way)
{
    int parts = part + B_3E00, x = pixels + B_3E08 + (parts >> 8);
    B_2002 = parts;
    B_2003 = x;
    return B_3E96 + (way < 0 ? 0xFF : 0) + (x >> 8);
}

/* To the right. */
void f_6A_6803_e424(u8 a, u8 x)
{
    if (!f_6A_67BB_f841(a, x)) return;           /* a wall */
    camera_goes(0, 0);
    f_6A_66EF_3f0a();
    if (B_2005 >= RIGHT_EDGE) {
        f_6A_68AF_8f0d();
        return;
    }
    if (!f_6A_68B8_7836()) {
        f_6A_694F_34cb();
        return;
    }
    bool there;
    B_2003 = B_3E08;
    f_6A_68EA_b8be(B_3E96, &there);
    if (there) {
        f_6A_694F_34cb();
        return;
    }
    f_6A_68DC_6c92();
    bool from_middle = f_6A_68C9_3ac5();
    if (from_middle) {
        B_2000 = B_2DD8;
        B_2001 = B_2D80;
    }
    if (!f_6A_68EA_b8be(camera_after(B_2001, B_2000, 1), NULL)) {
        if (!from_middle) hero_at(MIDDLE, 0);
        camera_goes(B_2001, B_2000);
        return;
    }
    /* the camera as far as it may, the hero the rest */
    camera_goes((u8)rightmost() - B_3E08 - (0 < B_3E00), 0 - B_3E00);
    u8 part = B_2004;
    hero_at(B_2005 - B_3E86 - (part < B_3E7E), part - B_3E7E);
}

/* To the left; and the frame's walk for a hero the camera follows. */
void f_6A_678E_5f9f(u8 x, u8 y)
{
    x = f_6A_65F4_f75d(x, y);
    camera_goes(0, 0);
    u8 a = B_2D80 | B_2DD8;
    if (a) {
        a = B_2D80;
        if ((s8)a >= 0) {
            f_6A_6803_e424(a, x);
            return;
        }
    } else if (!(B_20C9 & 4)) {
        if (B_20C9 & 2) f_6A_6803_e424(a, x);
        return;
    }
    bool open;
    f_6A_68F5_c524(a, x, NULL, &open);
    if (!open) return;                           /* a wall */
    f_6A_66EF_3f0a();
    if (B_2005 <= LEFT_EDGE) {
        f_6A_6A06_5cb7();
        return;
    }
    if (f_6A_68B8_7836()) {
        f_6A_694F_34cb();
        return;
    }
    f_6A_68DC_6c92();
    bool from_middle = f_6A_68C9_3ac5();
    /* (a room's left wall is a page's beginning, an arena's anywhere) */
    if (view.arena || B_3E96 == B_3EBE) {
        int least = view.arena ? view.arena_left & 0xFFF : B_3EBE << 8;
        if ((B_3E96 << 8 | B_3E08) == least && B_3E00 == 0) {
            f_6A_694F_34cb();
            return;
        }
        u8 page = from_middle ? camera_after(B_2001, B_2000, -1) : camera_after(B_2D80, B_2DD8, -1);
        int past = (s16)((page << 8 | B_2003) - least);
        if (past < 0) {
            /* the camera as far as it may, the hero the rest */
            camera_goes((u8)least - B_3E08 - (0 < B_3E00), 0 - B_3E00);
            int part = B_2C20 + B_2002;
            hero_at(B_2BC8 + past + (part >> 8), part);
            return;
        }
    }
    if (from_middle) {
        hero_at(MIDDLE, 0);
        camera_goes(B_2001, B_2000);
    } else {
        camera_goes(B_2D80, B_2DD8);
    }
}
