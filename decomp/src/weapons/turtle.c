/* Maria's turtle. It lends her its shell: she is safe in it and hurts what she falls on; when she comes out it breaks
 * into four pieces. With hearts to spare a small turtle drops in and rides on it.
 * In the item crash four turtles come out of the corners and meet in one big spinning shell. That flies off forward,
 * faster and faster, the pad steers it up and down, and at the first enemy it blows up. */
#include "crashes.h"

/* ---- the shell ---- */

enum { SHELL_PIECE = 9, SHELL_PIECES_END = 9 };
enum { SHELL_ON_GROUND = 1 };                                /* a step of Maria's IN_SHELL */
enum { SHELL_STANDS_STILL = 0x42 };                          /* her picture */
enum { SMALL_TURTLE_WALKS = 7 };                             /* an act */

#define left_of_maria obj.v1

/* Its box only: what is seen of it is Maria's picture. */
u8 turtle_shell_works(void)
{
    u8 x = game.self;
    if (obj.y_page[HERO] == 1) {
        object_clear(x);
        return x;
    }
    set_box(x, 4, 0x10);
    obj.box_y[x] = 0x0E;
    obj.weapon[x] = AS_CRASH;
    maria_weapon_at_hero(x);
    return x;
}

/* Two pieces fly up and two just fall. */
u8 turtle_shell_breaks(void)
{
    u8 x = game.self;
    if (obj.state[x] != 0) {
        maria_weapon_moves(x);
        add_speed_y(x, 0x0038);
        if (--obj.wait[x] == 0) object_clear(x);
        return x;
    }
    if (x == SUBWEAPONS) {
        for (int piece = SUBWEAPONS + 1; piece < SHELL_PIECES_END; piece++) {
            object_clear(piece);
            obj.kind[piece] = SHELL_PIECE;
        }
    }
    maria_weapon_faces(x);
    obj.left[x] = 0;
    maria_weapon_at_hero(x);
    set_speed_x(x, nth(0xCD96, x - SUBWEAPONS));
    if (!(x & 1)) speed_y_nth(0, x, MARIA_SPEEDS_Y);
    obj.wait[x] = 0x20;
    obj.picture[x] = 8 + x;
    obj.sheet[x] = 1;
    object_next_state(x);
    return x;
}

/* ---- the small turtle on it ---- */

u8 small_turtle_works(void)
{
    /* 0 small_turtle_waits, 1 small_turtle_falls, 2 small_turtle_sits */
    return run_state(0xCDB6);
}

/* Until the shell is on the ground; then it comes from the top of the screen. */
void small_turtle_waits(void)
{
    u8 x = game.self;
    if (obj.state[HERO] != IN_SHELL || obj.y_page[HERO] == 1) {
        object_clear(x);
        return;
    }
    if (obj.step[HERO] != SHELL_ON_GROUND) return;
    obj.x[x] = obj.x[HERO];
    set_pull(x, 0x0038);
    maria_weapon_starts(SMALL_TURTLE_WALKS, x);
}

void small_turtle_falls(void)
{
    u8 x = game.self;
    maria_weapon_faces(x);
    weapon_act_step(x, MARIA_WEAPON_ACTS);
    maria_weapon_moves(x);
    obj.x[x] = obj.x[HERO];
    weapon_falls(x);
    if (obj.y_page[x] == 1) {
        object_clear(x);
        return;
    }
    if (obj.state[HERO] != IN_SHELL || !back_at_maria(x)) return;
    small_turtle_on_shell(x);
    left_of_maria[x] = obj.x[HERO] - obj.x[x];
    object_next_state(x);
}

/* The shell is higher when it walks. (The game takes her page there without what the 10 pixels made of it.) */
void small_turtle_on_shell(u8 x)
{
    set_y(x, AT_Y(HERO) - 10);
    if (obj.picture[HERO] != SHELL_STANDS_STILL) set_y(x, (obj.y_page[HERO] << 8) + obj.y[x] - 3);
}

void small_turtle_sits(void)
{
    u8 x = game.self;
    maria_weapon_faces(x);
    if (obj.picture[HERO] != SHELL_STANDS_STILL) weapon_act_step(x, MARIA_WEAPON_ACTS);
    small_turtle_on_shell(x);
    obj.x[x] = obj.x[HERO] - left_of_maria[x];
    if (obj.state[HERO] != IN_SHELL || obj.y_page[HERO] == 1) object_clear(x);
}

/* ---- the item crash ---- */

enum { TURTLE_CRASH = 0x0F, TURTLE_BLAST = 0x0B };           /* kinds */
enum { BIG_SHELL_SPINS = 0x12, BLAST_BURNS = 0x15 };         /* acts */
enum { FIRST_SHELL = SUBWEAPONS, SHELLS_END = FIRST_SHELL + 4 };  /* the four turtles' slots */
enum { TURTLE = 0x26, SHELL = 0x27 };                        /* pictures */
enum { CORNERS = 0xD9E5, CORNER_SPEEDS = 0xD9F5 };           /* x and y, facing right and facing left; speeds x, y */
enum { BLAST_PLACES = 0xDA05 };

#define crash_wait obj.anim_wait
#define blasts obj.v5

u8 turtle_crash_works(void)
{
    /* 0 turtle_crash_starts, 1 turtle_crash_gathers, 2 turtle_crash_spins, 3 turtle_crash_flies, 4 turtle_crash_stops,
       5 turtle_crash_explodes */
    return run_state(0xD783);
}

u8 turtle_crash_starts(void)
{
    u8 x = game.self;
    if (obj.state[HERO] == HURT) {
        object_clear(x);
        return x;
    }
    if (obj.picture[HERO] != MARIA_HAND_UP) return x;
    if (x == FIRST_SHELL) {
        for (int shell = FIRST_SHELL + 1; shell < SHELLS_END; shell++) obj.kind[shell] = TURTLE_CRASH;
    }
    weapon_turned_as_hero(x);
    set_box(x, 0x20, 0x20);
    strikes_as(x, AS_STRONG_CRASH);
    u8 n = (x - FIRST_SHELL) << 1;
    u16 corner = CORNERS + (obj.left[x] ? 8 : 0) + n;
    obj.x[x] = rd(corner);
    obj.y[x] = rd(corner + 1);
    set_speed_x(x, rd16(CORNER_SPEEDS + n));
    set_speed_y(x, rd16(CORNER_SPEEDS + 8 + n));
    turn_speed_x_if_left(x);
    obj.sheet[x] = 1;
    obj.picture[x] = TURTLE;
    obj.wait[x] = 0x7F;
    object_next_state(x);
    return x;
}

/* They meet: only the first one is still seen, as the big shell. */
u8 turtle_crash_gathers(void)
{
    u8 x = game.self;
    object_moves_yx(x);
    maria_weapon_flickers(x);
    if ((obj.wait[x] & 0x1F) == 1) {
        maria_crash_flashes(1);
        play_sound(0x46);
    }
    if (--obj.wait[x] == 0) {
        crash_wait[x] = 0x40;
        weapon_act_start(BIG_SHELL_SPINS, x, MARIA_WEAPON_ACTS);
        crash_circles_next(x);
        if (x != FIRST_SHELL) {
            obj.picture[x] = 0;
            obj.side[x] = 0;
        }
    }
    set_box(x, 0x18, 0x10);
    return x;
}

/* Then four shells are seen again: they start a frame apart, the three behind the first one as its trail. */
u8 turtle_crash_spins(void)
{
    u8 x = game.self;
    if (x == FIRST_SHELL) {
        maria_weapon_flickers_no_more(x);
        weapon_act_step(x, MARIA_WEAPON_ACTS);
    }
    crash_circles(x);
    course[x] -= 2;
    if (--crash_wait[x] != 0) return x;
    crash_wait[x] = x - FIRST_SHELL;
    weapon_stops(x);
    obj.speed_x[x] = 8;
    turn_speed_x_if_left(x);
    maria_crash_flashes(1);
    obj.picture[x] = SHELL;
    obj.hit[x] = 0;
    play_sound(0x1E);
    object_next_state(x);
    return x;
}

u8 turtle_crash_flies(void)
{
    u8 x = game.self;
    if (x == FIRST_SHELL && obj.side[obj.hit[x]] >= AN_ENEMY && (s8)obj.life[obj.hit[x]] >= 0) {
        crash_wait[x] = 4;
        weapon_stops(x);
        object_next_state(x);
        return x;
    }
    if (crash_wait[x] == 0) turtle_crash_moves(x);
    else crash_wait[x]--;
    return x;
}

void turtle_crash_moves(u8 x)
{
    maria_weapon_moves(x);
    add_speed_x(x, rd(0xD9E9 + obj.left[x]) << 8 | 0x80);    /* half a pixel a frame more */
    turtle_crash_steered(x);
    if (gone_past(x, (s8)obj.speed_x[x] < 0, 0x40)) object_clear(x);
}

void turtle_crash_steered(u8 x)
{
    if (game.pad & UP) obj.speed_y[x]--;
    else if (game.pad & DOWN) obj.speed_y[x]++;
}

u8 turtle_crash_stops(void)
{
    u8 x = game.self;
    if (--crash_wait[x] != 0) {
        turtle_crash_moves(x);
        return x;
    }
    for (int shell = FIRST_SHELL + 1; shell < SHELLS_END; shell++) object_clear(shell);
    crash_wait[x] = 0x80;
    maria_weapon_flickers(x);
    weapon_stops(x);
    object_next_state(x);
    return x;
}

/* An explosion every eighth frame, here and there around it. */
u8 turtle_crash_explodes(void)
{
    u8 x = game.self;
    maria_weapon_moves(x);
    if ((crash_wait[x] & 7) == 0) {
        u8 blast = FIRST_SHELL + 1;
        while (blast < WEAPONS_END && obj.kind[blast] != 0) blast++;
        if (blast < WEAPONS_END) {
            object_clear(blast);
            obj.kind[blast] = TURTLE_BLAST;
            u16 place = BLAST_PLACES + ((blasts[x] & 7) << 2);
            set_x(blast, AT_X(x) + rd16(place));
            set_y(blast, AT_Y(x) + rd16(place + 2));
            play_sound(0x15);
            blasts[x]++;
        }
    }
    if (--crash_wait[x] == 0) object_clear(x);
    return x;
}

u8 turtle_blast_works(void)
{
    u8 x = game.self;
    if (obj.state[x] != 0) {
        maria_weapon_moves(x);
        if (weapon_act_ended(x, MARIA_WEAPON_ACTS)) object_clear(x);
        return x;
    }
    set_box(x, 0x0E, 0x0E);
    strikes_as(x, AS_CRASH);
    weapon_act_start(BLAST_BURNS, x, MARIA_WEAPON_ACTS);
    obj.sheet[x] = 3;
    object_next_state(x);
    return x;
}
