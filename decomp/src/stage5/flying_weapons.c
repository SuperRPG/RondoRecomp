/* The living weapons in the ship's armory: thirteen of them, hung up in an arch, come alive as the hero walks under
 * them. They hover high up in the room, each around one of eight places, and dive at the hero one at a time, each when
 * it is its turn. The red sword leads them. It keeps the turns, and when it is beaten the others fly off at once. The
 * room is locked until then. */
#include "objects.h"

enum { WEAPON = 0x36, FLAMES = 0x9B, LARGE_FLAMES };         /* kinds */
enum { DEAD = 0x80 };                                        /* obj.traits */
enum { FLICKERS = 0x10 };                                    /* obj.palette */
enum { HOVERS = 2, DIES = 4 };                               /* states */
enum { FIRST = 0x11, END = 0x1E, SWORD = FIRST };            /* slots; obj.param counts them from 0 */

/* the sword's, for all of them */
#define whose_turn obj.v9                                    /* a weapon's obj.param; NOBODY in all other frames */
#define next_turn_in obj.v5                                  /* frames */
#define turns_taken obj.v8                                   /* where they are in the order */
enum { NOBODY = 0xFF };

#define angle obj.timer
#define dive_speed obj.v1
#define dive_speed_part obj.v2
#define hovers_at obj.v3                                     /* which of the eight places */
#define other_place_in obj.v4                                /* frames */
#define frames_left obj.v6
#define hover_speed_angle obj.v7                             /* it hovers faster and slower, as a wave does */

void flying_weapon_works(u8 x)
{
    flying_weapons_take_turns(x);
    flying_weapon_dies_when_beaten(x);
    /* 0 flying_weapon_set_up, 1 flying_weapon_appears, 2 flying_weapon_hovers, 3 flying_weapon_attacks,
     * 4 flying_weapon_dies */
    u16 routine = go(nth(0xBF86, obj.state[x]));             /* (its high byte is still in A then) */
    call_regs(routine, (Regs){.a = routine >> 8, .x = x});
}

/* The next one's turn, or, if that one is gone, the one after it right away. */
void flying_weapons_take_turns(u8 x)
{
    enum { ORDER = 0xBFD2, TURNS = 14 };

    if (obj.param[x] != 0 || obj.state[x] < HOVERS) return;
    whose_turn[x] = NOBODY;
    if (--next_turn_in[x] != 0) return;
    next_turn_in[x] = 0xE0;
    u8 weapon = rd(ORDER + turns_taken[x]);
    whose_turn[x] = weapon;
    if (obj.kind[(u8)(weapon + FIRST)] != WEAPON) next_turn_in[x] = 1;
    if (++turns_taken[x] >= TURNS) turns_taken[x] = 0;
}

void flying_weapon_dies_when_beaten(u8 x)
{
    if (obj.state[x] >= DIES || !(obj.traits[x] & DEAD)) return;
    if (x == SWORD) {
        play_sound(0xDE);
        play_sound(0xFE);
        for (u8 other = FIRST + 1; other < END; other++) {
            obj.hit_by[other] = 5;
            obj.weapon[other] = 1;
        }
    }
    obj.side[x] = 0;
    set_speed_x(x, 0);
    set_speed_y(x, 0);
    obj.state[x] = DIES;
    obj.step[x] = 0;
}

/* There are none if the hero has come from the other side. */
void flying_weapon_set_up(u8 x)
{
    enum { BOXES = 0xC065 };                                 /* four bytes for each */

    if (way_to_hero(x) & 1) {
        object_clear(x);
        return;
    }
    object_set_up(x, NULL);
    hover_speed_angle[x] = obj.param[x] << 4;
    next_turn_in[x] = 0xA0;
    u16 box = BOXES + (u8)(obj.param[x] << 2);
    obj.box_x[x] = rd(box);
    obj.box_y[x] = rd(box + 1);
    obj.box_w[x] = rd(box + 2);
    obj.box_h[x] = rd(box + 3);
    obj.act[SWORD] = 3;                                      /* it takes hits in its own way */
}

/* Until the hero is here they are only part of the background. */
void flying_weapon_appears(u8 x)
{
    enum { ROOM_PAGE = 4, FIRST_PICTURE = 0x9C };

    if (obj.step[x] == 0) {
        if (layers.x_page[0] != ROOM_PAGE) return;
        play_sound(0x57);
        layers.first_page[0] = ROOM_PAGE;
        obj.picture[x] = obj.param[x] + FIRST_PICTURE;
        obj.palette[x] |= FLICKERS;
        frames_left[x] = 0x20;
        obj.step[x]++;
        return;
    }
    if (--frames_left[x] != 0) return;
    obj.side[x] = 2;
    obj.palette[x] = 0;
    obj.state[x]++;
    obj.step[x] = 0;
}

/* The angle turned by `by` toward tmp[2]. */
static u8 angle_turned(u8 x, u8 by)
{
    tmp[0] = by;
    tmp[1] = angle[x];
    return turn_angle_towards();
}

/* Its turn passes unused if it is too far down just then. */
void flying_weapon_hovers(u8 x)
{
    enum { PLACES = 0xC16F };                                /* across and down on the screen */

    u8 turn = whose_turn[SWORD];
    bool is_high_up = (s8)obj.y_page[x] < 0 || obj.y[x] < 0x40;
    if ((s8)turn >= 0 && turn == obj.param[x] && is_high_up) {
        obj.state[x]++;
        obj.step[x] = 0;
        return;
    }
    if (other_place_in[x] == 0) {
        random_next(NULL);
        other_place_in[x] = (game.random & 0x3F) + 0x40;
        random_next(NULL);
        hovers_at[x] = game.random & 7;
    }
    other_place_in[x]--;
    SET16(tmp[0], 0x00C0);
    cosine_times(hover_speed_angle[x]);
    SET16(tmp[0], PTR(arg[4]) + 0x0120);
    set_speed_by_angle(angle[x], x);
    object_moves(x);
    hover_speed_angle[x]++;
    u16 place = PLACES + (u8)(hovers_at[x] << 2);
    SET16(tmp[8], rd16(place));
    SET16(tmp[0xA], rd16(place + 2));
    tmp[2] = angle_to_point(x);
    angle[x] = angle_turned(x, 2) & 0xFE;
}

/* A dive past the hero, faster and faster: at a point beside them, half of the weapons at the one on the left. */
void flying_weapon_attacks(u8 x)
{
    if (obj.step[x] == 0) {
        angle[x] = angle_to_hero(x);
        dive_speed[x] = 1;
        dive_speed_part[x] = 0;
        frames_left[x] = 0x60;
        obj.step[x]++;
        return;
    }
    tmp[0] = dive_speed_part[x];
    tmp[1] = dive_speed[x];
    set_speed_by_angle(angle[x], x);
    object_moves(x);
    SET16(tmp[8], nth(0xC203, obj.param[x] & 1));
    SET16(tmp[0xA], 0x0010);
    tmp[2] = angle_to_hero_offset(x);
    angle[x] = angle_turned(x, 1);
    add_pair(&dive_speed[x], &dive_speed_part[x], 6);
    if (--frames_left[x] == 0) obj.state[x]--;
}

/* It falls burning, or flies off up out of the screen when the sword is beaten. The sword itself opens the room. */
void flying_weapon_dies(u8 x)
{
    u8 flames;

    obj.palette[x] |= FLICKERS;
    if (obj.y_page[x] != 0) {
        if (obj.param[x] == 0) layers.last_page = 6;
        object_clear(x);
        return;
    }
    if (obj.weapon[x] != 0) {
        add_speed_y(x, -0x0020);
        object_moves_y(x);
        return;
    }
    add_speed_y(x, 0x0020);
    object_moves_y(x);
    if ((obj.param[x] & 3) != (game.frame & 3) || !free_slot_from_30(&flames, NULL)) return;
    object_make(obj.param[x] == 0 ? LARGE_FLAMES : FLAMES, x, flames);
    random_next(NULL);
    obj.speed_x[flames] = (game.random & 0x0F) - 8;
    object_moves_x(flames);
}
