/* The mirrors in the lower hall over the wheels (stage 7). As the hero walks past them their image goes along behind
 * the glass, and so does that of the whip. But the last one at the left shows no hero: there a skeleton walks in
 * their place, the kind that crawls through this very hall (skeletons_s7.c).
 *
 * An object that isn't seen itself does this with the slots after its own, one for each image. The images are drawn
 * behind the background: only where that is black, in the glass, do they show. */
#include "objects.h"

enum { IMAGES_END = 0x4F };                                  /* slots */

/* the skeleton's walk: pairs of how long and which picture, 0 at the end */
enum { SKELETON_WALKS = 0xD33E, LONG = 0, PICTURE = 1, SKELETON_SHEET = 8 };
#define walk_at obj.anim_at
#define walk_wait obj.anim_wait

static void skeleton_is_shown(u8 x, u8 image)
{
    obj.picture[image] = rd(SKELETON_WALKS + PICTURE + (u8)(walk_at[x] << 1));
    obj.sheet[image] = SKELETON_SHEET;
    if (--walk_wait[x] == 0) {
        walk_at[x]++;
        walk_wait[x] = rd(SKELETON_WALKS + LONG + (u8)(walk_at[x] << 1));
        if (walk_wait[x] == 0) {
            walk_wait[x] = 9;
            walk_at[x] = 0;
        }
    }
    mirror_image_is_placed(image, HERO);
    obj.left[image] ^= 1;
}

void mirrors_work(u8 x)
{
    enum { WEAPONS_END = 0x10 };                             /* the hero's slots, 0 to $0F */
    enum { HALL_BEGINS = 0, HALL_ENDS = 4 };                 /* the camera's screens that are no part of it */

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.picture[x] = 0;
        walk_wait[x] = 9;
        return;
    }
    if (layers.x_page[0] == HALL_ENDS || layers.x_page[0] == HALL_BEGINS) {
        for (u8 slot = x; slot != IMAGES_END; slot++) object_clear(slot);
        return;
    }
    u8 image = x + 1;
    if (mirror_is_haunted()) {
        skeleton_is_shown(x, image);
        image++;
    } else {
        for (u8 slot = HERO; slot < WEAPONS_END; slot++) {
            if (mirror_shows(image, slot) && ++image == IMAGES_END) return;
        }
    }
    do obj.picture[image] = 0; while (++image != IMAGES_END);
}

/* The last mirror: where the camera is as the hero passes it. */
bool mirror_is_haunted(void)
{
    return layers.x_page[0] == 1 && layers.x[0] >= 0xA8 && layers.x[0] < 0xE8;
}

/* True: slot x is an image of slot y now. */
bool mirror_shows(u8 x, u8 y)
{
    if (mirror_has_no_image_of(y)) return mirror_image_is_hidden(x);
    obj.side[x] = 0;
    obj.picture[x] = obj.picture[y];
    if (obj.picture[x] == 0) return mirror_image_is_hidden(x);
    obj.sheet[x] = obj.sheet[y];
    return mirror_image_is_placed(x, y);
}

/* A little to the right and higher up than what it is of. */
bool mirror_image_is_placed(u8 x, u8 y)
{
    enum { OVER_THE_MIRRORS = 0x50, OTHER_COLORS = 0x10, BEHIND = 0x80 };

    obj.y[x] = obj.y[y];
    obj.y_page[x] = obj.y_page[y];
    if (obj.y_page[x] != 0 || obj.y[x] < OVER_THE_MIRRORS) return mirror_image_is_hidden(x);
    obj.x[x] = obj.x[y];
    obj.x_page[x] = obj.x_page[y];
    if (obj.x_page[x] != 0) return mirror_image_is_hidden(x);
    obj.palette[x] = obj.palette[y] | OTHER_COLORS;
    obj.behind[x] = BEHIND;
    obj.left[x] = obj.left[y];
    add_x(x, 8);
    add_y(x, -4);
    return true;
}

bool mirror_image_is_hidden(u8 x)
{
    obj.picture[x] = 0;
    return false;
}

/* Of the hero and two kinds of weapon there is one; of Maria's, two more. */
bool mirror_has_no_image_of(u8 y)
{
    u8 kind = obj.kind[y];
    if (y == HERO || kind == 1 || kind == 7) return false;
    return game.character == 0 || !(kind == 0x0C || kind == 0x12);
}
