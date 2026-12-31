/* Richter's key, which he holds out in front of him. It opens the doors to the prisoners and is used up then. It
 * hurts nobody, but an enemy it has touched keeps him from wondering: where there is nothing to open, a question mark
 * shows over his head (over Maria's too; her key is in doves' claws, dove_key_works). */
#include "weapons.h"

enum { QUESTION = 3, KEY_SHOWS = 5 };                        /* the kind; the step of the hero's act */
#define key_touched obj.timer                                /* an enemy */

void key_works(void)
{
    u8 x = game.self;
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return;
    }
    if (obj.step[HERO] == 1) {                               /* he strikes */
        if (obj.state[x] != 0) {
            obj.picture[x] = rd(0xCB5F + obj.state[HERO]);
            u8 what = obj.hit[x];
            if (!key_touched[x] && what >= WEAPONS_END && obj.side[what] >= AN_ENEMY) key_touched[x]++;
            weapon_at_hero(x);
            return;
        }
        if (act_step[HERO] != KEY_SHOWS) return;
        obj.picture[x] = rd(0xCB5F + obj.state[HERO]);
        obj.sheet[x] = 1;
        weapon_faces(x);
        weapon_strikes(x);
        obj.weapon[x] = AS_KEY;
        weapon_at_hero(x);
        object_next_state(x);
        return;
    }
    if (hero.key_used) {
        hero.key_used = 0;
        game.subweapon = 0;
    } else if (key_touched[x]) {
        hero.key_used = 0;
        if (obj.kind[EFFECTS] == QUESTION) object_clear(EFFECTS);
        else if (obj.kind[EFFECTS + 1] == QUESTION) object_clear(EFFECTS + 1);
    } else {
        hero_wonders();
    }
    object_clear(x);
}

/* ---- the question mark ---- */

void hero_wonders(void)
{
    u8 x = EFFECTS;
    if (obj.kind[x] == QUESTION) return;
    if (obj.kind[x] != 0) x++;
    if (obj.kind[x] != 0) return;
    object_clear(x);
    obj.kind[x] = QUESTION;
}

/* Over the hero's head, for two seconds. */
static void question_works(u8 x, u8 sheet, u8 picture)
{
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return;
    }
    if (obj.state[x] == 0) {
        weapon_behind_as_hero(x);
        weapon_at_hero(x);
        obj.sheet[x] = sheet;
        obj.picture[x] = picture;
        obj.anim_wait[x] = 0x80;
        object_next_state(x);
        return;
    }
    weapon_at_hero(x);
    weapon_flickers(x);
    if (--obj.anim_wait[x] == 0) object_clear(x);
}

void richter_question_works(void)
{
    question_works(game.self, 3, 0x14);
}

void maria_question_works(void)
{
    question_works(game.self, 1, 0x2B);
}
