/* What else there is in the caves of stage 3': hands that reach out of the pits and pull the hero down, Tera at her
 * gravestone, and small things about the background. cave_ground.c has the ground that gives way. */
#include "objects.h"

enum { HERO_TOUCHES = 1, HERO_TOUCHES_END = 3, WEAPONS = 5 };                /* obj.hit_by */
enum { SCENERY_SHEET = 6 };                                  /* obj.sheet */

/* ---- the hands in the pits ---- */

#define puppet_slot obj.param                                /* where the hero is shown; bit 0: which way it reaches */

/* Whoever falls among them is held and pulled down, slowly. From then on an object of scenery shows the hero in their
 * place, behind the hands; they themselves can't be seen, nor do anything. */
void pit_hand_works(u8 x)
{
    enum { REACHES = 1, GRABS };                             /* states; after them it pulls */
    enum { SCENERY = 0xA0 };
    u8 puppet = puppet_slot[x];

    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        obj.left[x] = puppet_slot[x] & 1;
        return;
    }
    animate(x, 0xD25D);
    if (obj.state[x] == REACHES) {
        if (obj.hit_by[x] < HERO_TOUCHES || obj.hit_by[x] >= HERO_TOUCHES_END) return;
        play_sound(0xAE);
        obj.state[x]++;
        return;
    }
    if (obj.state[x] == GRABS) {
        object_clear(puppet);
        obj.side[HERO] = 0;
        set_speed_y(x, 0x0180);
        set_speed_y(puppet, 0x0180);
        object_make(SCENERY, HERO, puppet);
        obj.state[x]++;
        return;
    }
    object_moves_y(x);
    object_moves_y(puppet);
    obj.v1[HERO] = 0x10;                                     /* the pad is held so long, with nothing pressed */
    obj.v2[HERO] = 0;
    if (obj.picture[HERO] != 0) {
        obj.picture[puppet] = obj.picture[HERO];
        obj.sheet[puppet] = obj.sheet[HERO];
    }
    obj.left[puppet] = obj.left[HERO];
    obj.picture[HERO] = 0;
    copy_place(x, HERO);
}

/* ---- Tera ---- */

enum { TERA_IS_FREE = 2 };                                   /* progress[0] */

/* She kneels at a gravestone with green hair falling over her dress. When the hero comes down to her the music fades,
 * and two seconds later comes the scene of her rescue. */
void tera_prays(u8 x)
{
    enum { WAITS = 1 };                                      /* a state */
    enum { FLOOR_AT = 0xAA, MUSIC_FADES = 0x0C };
    enum { WANTS_RESCUE = 2, ROOM_AFTER_RESCUE = 0x0E };     /* game.continued; room */

    switch (obj.state[x]) {
    case 0:
        object_set_up(x, NULL);
        obj.sheet[x] = SCENERY_SHEET;
        obj.picture[x] = 0x29;
        return;
    case WAITS:
        if (obj.y[HERO] != FLOOR_AT) return;
        card_15(MUSIC_FADES);
        obj.state[x]++;
        return;
    }
    obj.timer[x] -= 2;
    if (obj.timer[x] != 0) return;
    game.continued |= WANTS_RESCUE;
    game.room_after = ROOM_AFTER_RESCUE;
}

#define stairs_slot obj.param
#define exit_room obj.v1                                     /* of the exit at the stairs (level/room_change.c) */

/* Once she is free, the stairs down to her lead to another room. */
void stairs_lead_past_tera(u8 x)
{
    enum { ROOM_WITHOUT_HER = 0x0F };

    if (obj.state[x] != 0) return;
    object_set_up(x, NULL);
    if (progress[0] & TERA_IS_FREE) exit_room[stairs_slot[x]] = ROOM_WITHOUT_HER;
}

/* ---- 50 hearts ---- */

/* A big heart that is worth more than others, unless the stage's flag is set: then it is an ordinary one. (The flag
 * must be meant to say that it has been taken, but it is set only where it is set already. No room has been found that
 * has this object.) */
void fifty_hearts_work(u8 x)
{
    enum { WAS_TAKEN = 1 };                                  /* game.stage_flag */
    enum { BIG_HEART = 0x84, MOST = 0x99 };

    if (obj.state[x] == 0) {
        if (game.stage_flag & WAS_TAKEN) {
            obj.kind[x] = BIG_HEART;
            game.stage_flag |= WAS_TAKEN;
            return;
        }
        object_set_up(x, NULL);
        obj.y[x] = 0x32;
        return;
    }
    if (obj.hit_by[x] == 0 || obj.hit_by[x] >= WEAPONS) return;
    play_sound(0x0D);
    u8 had = game.hearts;
    game.hearts = bcd_add_carry(had, 0x50, 0) ? MOST : bcd_add(had, 0x50, 0);
    status_puts_gold();                                      /* (which hasn't changed) */
    object_clear(x);
}

/* ---- the background ---- */

#define ends_at_right obj.param

/* The hero walks behind the pillars at the bottom of the cave; the second of these objects lets them come out in front
 * at its right end. */
void hero_behind_pillars(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    bool past = ends_at_right[x] != 0 && (layers.x_page[0] >= 3 || layers.x[0] >= 0xC8);
    obj.behind[HERO] = past ? 0 : 0x80;
}

/* Eight tiles next to the stairs down get another shape: obj.param, 0 where nothing is to stop the hero. All rooms of
 * the area share the list of shapes. */
void tiles_change_shape(u8 x)
{
    enum { SHAPES = 0x7E70 };

    for (int n = 7; n >= 0; n--) wr(SHAPES + n, obj.param[x]);
    mark_gone(x);
    object_clear(x);
}

/* A big screw that turns under one of the platforms over the mud. */
void cave_drill_turns(u8 x)
{
    if (obj.state[x] == 0) {
        object_set_up(x, NULL);
        return;
    }
    animate(x, 0xD279);
}

/* The wall far behind the cave is one pattern of four by two tiles. It moves at a speed of its own, that of layer 1,
 * by being drawn anew: there are eight versions of it in video RAM, each a pixel further, and the tiles in a row
 * change places. */
void far_pattern_moves(u8 x)
{
    if (obj.state[x] == 0) object_set_up(x, NULL);
    u16 at = (layers.x[1] << 8 | layers.x_part[1]) - (layers.speed_x[1] << 8 | layers.speed_x_part[1]);
    far_pattern_drawn(((at + 0x80) >> 8) + 8 & 0x1F);
}

/* gives tmp[2] */
void far_pattern_drawn(u8 pixels)
{
    enum { TILES = 0xD569, VERSIONS = 0xD579 };              /* where they are in video RAM */
    enum { COLUMNS = 4, COUNT = 8, HALF_TILE = 8 };          /* only half of a tile's 16 words are used */
    u16 version = nth(VERSIONS, pixels & 7);
    u8 columns = pixels >> 3;

    for (u8 n = 0; n < COUNT; n++) {
        vdc_step_1();
        vdc_select_read();
        io_wr(0x0002, rd(version + 2 * n));
        io_wr(0x0003, rd(version + 2 * n + 1));
        vdc_select_write();
        u8 tile = (n & ~(COLUMNS - 1)) | (n + columns & COLUMNS - 1);
        io_wr(0x0002, rd(TILES + 2 * tile));
        io_wr(0x0003, rd(TILES + 2 * tile + 1));
        vdc_select_data();
        for (int word = 0; word < HALF_TILE; word++) {
            io_wr(0x0002, io_rd(0x0002));
            io_wr(0x0003, io_rd(0x0003));
        }
    }
    tmp[2] = COUNT;                                          /* (left there: it counted the tiles) */
}
