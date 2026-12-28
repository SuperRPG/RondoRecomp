/* Maria's songbook. Eight notes come out of it one after another and wave their way forward; each strikes once. In the
 * item crash ten notes rise from it to their places at the top of the screen, and as long as they hang there time
 * stands still, as with Richter's stopwatch. */
#include "crashes.h"

enum { NOTE = 8, CRASH_NOTE = 0x13 };                        /* kinds */
enum { FIRST_NOTE = SUBWEAPONS, NOTES = 8, CRASH_NOTES = 10, LAST_CRASH_NOTE = FIRST_NOTE + CRASH_NOTES - 1 };

/* what the notes differ in: when they come, how they wave, which act; and for the crash their places, acts and times */
enum { NOTE_WAITS = 0xD253, NOTE_WAVES = 0xD25B, NOTE_ACTS = 0xD263 };
enum { NOTE_PLACES_X = 0xDBB5, NOTE_PLACES_Y = 0xDBBF, CRASH_NOTE_ACTS = 0xDBC9, NOTE_TIMES = 0xDBD3 };

#define note_wait obj.anim_wait
#define note_wave obj.timer                                  /* the angle of its waving */

/* ---- the songbook ---- */

static void song_note_comes(u8 x)
{
    if (x == FIRST_NOTE) {
        for (int n = 1; n < NOTES; n++) obj.kind[FIRST_NOTE + n] = NOTE;
        play_sound(0x0A);
    }
    maria_weapon_faces(x);
    put_at_hero(x, 2, -2);
    set_box(x, 5, 8);
    strikes_as(x, AS_DAGGER);
    speed_x_nth(0x0F, x, MARIA_SPEEDS_X);
    turn_speed_x_if_left(x);
    u8 n = x - FIRST_NOTE;
    note_wave[x] = rd(NOTE_WAVES + n);
    note_wait[x] = rd(NOTE_WAITS + n);
    obj.left[x] = 0;
    maria_weapon_starts(rd(NOTE_ACTS + n), x);
}

u8 song_works(void)
{
    u8 x = game.self;
    if (obj.state[x] == 0) {
        song_note_comes(x);
        return x;
    }
    if (note_wait[x] != 0) {
        obj.picture[x] = 0;
        note_wait[x]--;
        weapon_scrolls(x);
        return x;
    }
    SET16(tmp[0], 0x0080);
    cosine_times(note_wave[x]);
    note_wave[x] += 4;
    set_speed_y(x, PTR(arg[4]));
    maria_weapon_moves(x);
    if (obj.side[obj.hit[x]] == AN_ENEMY && (weapon_hit[x] == WENT_IN || weapon_hit[x] == BOUNCED_OFF)) {
        obj.wait[x] = 1;                                     /* on to the end of its act: it fades */
        weapon_hit[x] = 0;
        obj.side[x] = 0;
        return x;
    }
    if (weapon_act_ended(x, MARIA_WEAPON_ACTS)) {
        hero.subweapon_unloaded = 1;
        object_clear(x);
    }
    return x;
}

/* ---- the item crash ---- */

u8 song_crash_works(void)
{
    /* 0 song_crash_starts, 1 song_note_rises, 2 song_note_stands, 3 song_note_falls, 4 song_note_waits,
       5 song_note_ends */
    return run_state(0xDA83);
}

void song_crash_starts(void)
{
    u8 x = game.self;
    if (x == FIRST_NOTE) {
        for (int n = 1; n < CRASH_NOTES; n++) obj.kind[FIRST_NOTE + n] = CRASH_NOTE;
    }
    set_box(x, 5, 8);
    strikes_as(x, AS_RAIN);
    maria_weapon_faces(x);
    put_at_hero(x, 2, -2);
    obj.left[x] = 0;
    maria_weapon_starts(rd(CRASH_NOTE_ACTS + (u8)(x - FIRST_NOTE)), x);
}

/* When the last one is in its place, time stops. */
void song_note_rises(void)
{
    u8 x = game.self;
    u8 n = x - FIRST_NOTE;
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    song_note_heads(x);
    object_moves_yx(x);
    if (obj.y[x] >= rd(NOTE_PLACES_Y + n)) return;
    if (x == LAST_CRASH_NOTE) {
        play_sound(0x5F);
        game.slowed = 1;
        game.music_pauses = 1;
        game.cannot_pause = 1;
    }
    note_wait[x] = rd(NOTE_TIMES + n);
    weapon_stops(x);
    object_next_state(x);
}

/* In a curve to its place. */
void song_note_heads(u8 x)
{
    u8 n = x - FIRST_NOTE;
    tmp[2] = angle_to_place(x, rd(NOTE_PLACES_X + n), rd(NOTE_PLACES_Y + n));
    tmp[0] = 8;
    tmp[1] = course[x];
    course[x] = turn_angle_towards() & 0xF8;
    set_speed_at(x, course[x], 0x0100);
}

void song_note_stands(void)
{
    u8 x = game.self;
    if (!(game.frame & 1) && --note_wait[x] == 0) {
        speed_y_nth(0x0F, x, MARIA_SPEEDS_Y);
        set_pull(x, -0x0038);
        object_next_state(x);
        return;
    }
    weapon_act_step(x, MARIA_WEAPON_ACTS);
}

/* Down and up again, a last time. */
void song_note_falls(void)
{
    u8 x = game.self;
    object_moves_yx(x);
    weapon_falls(x);
    if (++note_wait[x] != 0x20) return;
    obj.act[x] -= 3;                                         /* the act of the songbook's notes, */
    act_step[x] = 2;                                         /* where they fade */
    object_next_state(x);
}

void song_note_waits(void)
{
    if (obj.state[LAST_CRASH_NOTE] == 4) object_next_state(game.self);
}

void song_note_ends(void)
{
    u8 x = game.self;
    if (!weapon_act_ended(x, MARIA_WEAPON_ACTS)) return;
    game.slowed = 0;
    game.music_pauses = 2;
    object_clear(x);
}
