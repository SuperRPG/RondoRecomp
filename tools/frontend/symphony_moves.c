/* Symphony's heroes at play: what they do, and how they are drawn. See symphony.h.
 *
 * The game's own Richter is still there: his place in RAM, his state (standing, walking, crouching, jumping, falling), a
 * picture of his for each of the other's, by which the game takes his size and loads his tiles. Enemies, doors and
 * scenes see nothing else. What is new is only what the hero does in those five states, once a frame, in place of the
 * game's routine for it (hero_does). Stairs, hits, item crashes, scenes and the hero's death stay the game's, and so do
 * the subweapons: then the hero only looks different, each of Richter's pictures having one that stands for it.
 *
 * While a hero does something of these files, obj.act has MINE set, which no act of the game has. As soon as the game
 * puts its Richter to something else, that is over by itself.
 *
 * Here is what they share; what each of them can do is in symphony_richter.c, symphony_maria.c and symphony_alucard.c. */
#include "symphony_moves.h"

/* These go with save states; all 0: nothing. (The second one came later: a state of version 2.0 ends with the first.) */
SymphonyMe me;
SymphonyMore more;

int sy_who;
bool sy_run_held;
static const SymphonyMoves *const MOVES[SY_HEROES] = {&RICHTER_MOVES, &MARIA_MOVES, &ALUCARD_MOVES};
static bool on;

/* ---- his pictures ---- */

bool sy_mine(void)
{
    return obj.act[HERO] >= MINE && obj.state[HERO] == me.state && me.doing != NOTHING;
}

/* `like`: the picture of the game's that stands for all of these */
void sy_does(u8 doing, u8 state, u8 step, u8 act, u8 like)
{
    me.doing = doing;
    me.state = state;
    me.act = act;
    me.step = 0;
    me.fresh = 1;
    me.over = 0;
    me.wait = symphony_act(sy_who, act)[0].frames;
    me.picture = symphony_act(sy_who, act)[0].picture;
    obj.state[HERO] = state;
    obj.step[HERO] = step;
    obj.act[HERO] = MINE | doing;
    act_step[HERO] = 0;
    obj.wait[HERO] = 0xFF;
    obj.picture[HERO] = me.like = like;
}

void sy_goes_to_step(u8 step)
{
    const SymphonyStep *s = symphony_act(sy_who, me.act);
    if (s[step].frames == SYMPHONY_STAYS) {
        me.over = 1;
        return;
    }
    if (s[step].frames == 0) step = s[step].picture;
    me.step = step;
    me.wait = s[step].frames;
    me.picture = s[step].picture;
}

void sy_next_picture(void)
{
    if (me.fresh) me.fresh = 0;
    else if (!me.over && --me.wait == 0) sy_goes_to_step(me.step + 1);
}

/* The game goes on with him as if he had been its own all the time. (Its tables may not be in memory.) */
void sy_gives_back(void)
{
    enum { ACT_WALK = 0, ACT_STAND = 1, ACT_CROUCH = 0x0C, ACT_FALL = 0x10, NOT_THIS_JUMP = 0x80 };
    u8 state = obj.state[HERO];
    if (obj.act[HERO] < MINE) return;
    me.doing = NOTHING;
    obj.act[HERO] = state == WALKS ? ACT_WALK : state == CROUCHES ? ACT_CROUCH : state == JUMPS || state == FALLS ? ACT_FALL : ACT_STAND;
    act_step[HERO] = 0;
    obj.wait[HERO] = 1;
    if (state <= FALLS) obj.step[HERO] = 0;
    if (state == JUMPS) {
        hero.backflip = NOT_THIS_JUMP;
        hero.has_turned = 1;
    }
}

/* A wall as far as he gets in this frame: that is how far he goes, then. (The game looks for one where he is, which
 * does for its speeds.) */
bool sy_meets_wall(void)
{
    int speed = speed_x();
    if (speed == 0) return false;
    bool left = speed < 0, none = true;
    u8 state = obj.state[HERO], x = obj.x[HERO];
    obj.state[HERO] = STANDS;                                /* (so all of his height counts) */
    for (int n = 1; none && n <= (far(speed) + 0xFF) >> 8; n++) {
        int at = left ? x - n : x + n;
        if (at < 0 || at > 0xFF) break;
        obj.x[HERO] = at;
        richter_at_wall(left, &none);
        if (!none) set_speed_x(HERO, left ? -(n - 1) * 0x100 : (n - 1) * 0x100);
    }
    obj.x[HERO] = x;
    obj.state[HERO] = state;
    return !none;
}

/* ---- the pad ---- */

static void reads_pad(void)
{
    u8 raw = scripted_for[HERO] != 0 ? 0 : pads_held[0];
    me.taps = raw & ~me.raw;
    me.raw = raw;
    MOVES[sy_who]->reads_pad();
    if (me.tap_wait != 0) me.tap_wait--;
}

/* Command n: these ways, one after the other, each no more than `time` frames after the one before. The first counts
 * when nothing has been held. Is all of it in? */
bool sy_command(int n, const u8 *ways, int count, int time)
{
    u8 way = game.pad & WAYS, before = game.pad_before & WAYS;
    if (more.command_wait[n] != 0 && --more.command_wait[n] == 0) more.command[n] = 0;
    if (way == ways[0] && before == 0) more.command[n] = 1;
    else if (more.command[n] != 0 && more.command[n] < count && (way & ways[more.command[n]]) == ways[more.command[n]]) more.command[n]++;
    else return more.command[n] == count;
    more.command_wait[n] = time;
    return more.command[n] == count;
}
void sy_forget_command(int n) { more.command[n] = more.command_wait[n] = 0; }

/* ---- a blow with all of him: the slide, the kick, the dash, the rise ----
 *
 * To what it hits it is the whip, so it does as much harm. It is an object in the whip's slot that isn't seen. */

void sy_body_ends(void)
{
    if (me.body && obj.kind[WHIP_SLOT] == 0) object_clear(WHIP_SLOT);
    me.body = 0;
    me.body_rests = 0;
    me.body_hit = 0;
}

/* What came of the last frame's. After a hit it does nothing for a while, and what was hit can't hurt him. */
void sy_body_has_hit(void)
{
    enum { RESTS = 12 };
    if (!me.body) return;
    if (obj.kind[WHIP_SLOT] != 0) {
        me.body = 0;
        return;
    }
    u8 what = obj.hit[WHIP_SLOT];
    obj.hit[WHIP_SLOT] = 0;
    if (what < WEAPONS_END || obj.side[what] < AN_ENEMY) return;
    whip_makes_spark(WHIP_SLOT);
    me.body_hit = 1;
    me.body_rests = RESTS;
    if (safe_for[HERO] < RESTS + 4) safe_for[HERO] = RESTS + 4;
}

/* The middle of what strikes, from his own, and half its size. */
void sy_body_strikes(int ahead, int down, u8 half_w, u8 half_h)
{
    if (!me.body) {
        object_clear(WHIP_SLOT);
        me.body = 1;
    }
    if (me.body_rests != 0) me.body_rests--;
    obj.side[WHIP_SLOT] = me.body_rests == 0;
    obj.weapon[WHIP_SLOT] = AS_WHIP;
    obj.left[WHIP_SLOT] = obj.left[HERO];
    set_x(WHIP_SLOT, AT_X(HERO));
    set_y(WHIP_SLOT, AT_Y(HERO));
    obj.box_x[WHIP_SLOT] = ahead;
    obj.box_y[WHIP_SLOT] = down;
    obj.box_w[WHIP_SLOT] = half_w;
    obj.box_h[WHIP_SLOT] = half_h;
}

/* ---- the ground and the air ---- */

/* Is there ground, no further down than a slope takes it? He goes onto it. */
bool sy_on_ground(int slope)
{
    u8 foot;
    int y = AT_Y(HERO);
    for (int n = 0; n <= slope; n++) {
        hero_feels_ground(RICHTER_FEET);
        if (hero_finds_ground(&foot) && hero_lands_there(foot, RICHTER_FEET)) {
            richter_comes_up_by(foot);
            return true;
        }
        add_y(HERO, 1);
    }
    set_y(HERO, y);
    return false;
}

/* On his way up nothing below him counts; only where a slope rises faster than he does it takes him along. (The
 * game's Richter never gets far into one before he comes down again.) */
static void goes_over_slope(void)
{
    enum { NOT_FROM_BELOW = 10 };                            /* pixels he can be in it */
    if (far(speed_x()) <= -speed_y()) return;
    for (int n = 0; n < 2; n++) {
        hero_feels_ground(RICHTER_FEET);
        u8 at = hero.ground[0];
        if (!(at & (SLOPE | SOLID)) || hero.sunk[0] > NOT_FROM_BELOW) return;
        if (!(at & SLOPE)) {                                 /* below its surface: is that right above? */
            int above = AT_Y(HERO) + 22 - hero.sunk[0] - 1;
            tmp[0] = hero_foot(0, RICHTER_FEET, NULL, NULL) + obj.x[HERO];
            if (above < 0 || !(hero_probe_below(above, above >> 8) & SLOPE)) return;
        }
        richter_comes_up_by(0);
        if (at & SLOPE) return;
        set_y(HERO, AT_Y(HERO) - 1);
    }
}

/* On his way down: the ground, or stairs? */
bool sy_comes_down(void)
{
    u8 foot;
    if (speed_y() < 0) {
        goes_over_slope();
        return false;
    }
    hero_feels_ground(RICHTER_FEET);
    if (hero_finds_ground(&foot) && hero_lands_there(foot, RICHTER_FEET)) {
        MOVES[sy_who]->lands(foot);
        return true;
    }
    bool here = hero_catches_stairs();
    if (here || richter_catches_stairs_below()) {
        sy_body_ends();
        sy_gives_back();
        if (here) richter_onto_stairs();
        else richter_onto_stairs_below();
        return true;
    }
    richter_splashes();
    return false;
}

/* Nothing stops this game's Richter on his way up: he only never jumps high enough for it to matter. Where the other
 * gets higher than that, a ceiling is one. */
bool sy_hits_ceiling(int free)
{
    if (speed_y() >= 0 || me.from_y - AT_Y(HERO) < free) return false;
    return AT_Y(HERO) <= 8 || !richter_room_above();
}

/* ---- what they strike with ----
 *
 * Pictures of their own in slots of the weapons, which to the game are the whip: a blade in the whip's slot that goes with
 * the hero, and shots in the last ones, which fly by themselves. Their kind is 0, so the game's own work for weapons
 * passes them by. */

static bool ours(u8 slot) { return obj.kind[slot] == 0 && obj.sheet[slot] == GUEST_SHEET + sy_who; }

static void in_hand(u8 slot, u8 picture)
{
    obj.sheet[slot] = GUEST_SHEET + sy_who;
    obj.picture[slot] = picture;
    obj.palette[slot] = 0x80;                                /* the hero's */
    obj.behind[slot] = obj.behind[HERO] << 1;
}

/* The blade as it is in this frame. half_w 0: it is seen, but doesn't hit. (On stairs it is in place of the whip that the
 * game has there.) */
void sy_blade(u8 picture, int ahead, int down, u8 half_w, u8 half_h)
{
    if (obj.kind[WHIP_SLOT] == 0 && (!more.blade || !ours(WHIP_SLOT))) {
        object_clear(WHIP_SLOT);
        more.blade = 1;
    }
    in_hand(WHIP_SLOT, picture);
    obj.side[WHIP_SLOT] = half_w != 0;
    obj.weapon[WHIP_SLOT] = AS_WHIP;
    obj.left[WHIP_SLOT] = obj.left[HERO];
    set_x(WHIP_SLOT, AT_X(HERO));
    set_y(WHIP_SLOT, AT_Y(HERO));
    obj.box_x[WHIP_SLOT] = ahead;
    obj.box_y[WHIP_SLOT] = down;
    obj.box_w[WHIP_SLOT] = half_w;
    obj.box_h[WHIP_SLOT] = half_h;
}

void sy_blade_away(void)
{
    if (more.blade && ours(WHIP_SLOT)) object_clear(WHIP_SLOT);
    more.blade = 0;
}

static void blade_has_hit(void)
{
    if (!more.blade || !ours(WHIP_SLOT)) return;
    u8 what = obj.hit[WHIP_SLOT];
    obj.hit[WHIP_SLOT] = 0;
    if (what >= WEAPONS_END && obj.side[what] >= AN_ENEMY) whip_makes_spark(WHIP_SLOT);
}

static int camera_x(void) { return (s16)(layers.x_page[0] << 8 | layers.x[0]); }
static int camera_y(void) { return (s16)(layers.y_page[0] << 8 | layers.y[0]); }
enum { FIRST_SHOT = WEAPONS_END - SY_SHOTS };

static int free_shot(void)
{
    int s = 0;
    while (s < SY_SHOTS && (more.shot[s].act != 0 || obj.kind[FIRST_SHOT + s] != 0)) s++;
    return s;
}
bool sy_can_shoot(void) { return free_shot() < SY_SHOTS; }

/* One more, from so far ahead of the hero and below: `act` is how it looks, for so many frames. False: all are out. */
bool sy_shoots(u8 act, int ahead, int down, int speed, int speed_down, u8 half_w, u8 half_h, u8 lasts, u8 flags)
{
    int s = free_shot();
    if (s == SY_SHOTS) return false;
    bool left = obj.left[HERO] != 0;
    more.shot[s] = (SymphonyShot){
        .act = act + 1, .wait = symphony_act(sy_who, act)[0].frames, .left = left, .lasts = lasts, .flags = flags, .half_w = half_w, .half_h = half_h,
        .x = (camera_x() + AT_X(HERO) + (left ? -ahead : ahead)) * 256, .y = (camera_y() + AT_Y(HERO) + down) * 256,
        .speed_x = left ? -speed : speed, .speed_y = speed_down,
    };
    object_clear(FIRST_SHOT + s);
    return true;
}

static void shot_ends(int s)
{
    if (ours(FIRST_SHOT + s)) object_clear(FIRST_SHOT + s);
    more.shot[s].act = 0;
}

static void shots_fly(void)
{
    for (int s = 0; s < SY_SHOTS; s++) {
        SymphonyShot *shot = &more.shot[s];
        u8 slot = FIRST_SHOT + s;
        if (shot->act == 0) continue;
        const SymphonyStep *steps = symphony_act(sy_who, shot->act - 1);
        if (more.room != game.room || obj.kind[slot] != 0) {        /* (the game needs the slot) */
            shot_ends(s);
            continue;
        }
        u8 what = ours(slot) ? obj.hit[slot] : 0;
        obj.hit[slot] = 0;
        bool has_hit = what >= WEAPONS_END && obj.side[what] >= AN_ENEMY;
        if (has_hit && obj.kind[WHIP_SLOT + 1] == 0) whip_makes_spark(WHIP_SLOT);
        if ((has_hit && !(shot->flags & SY_GOES_THROUGH)) || (shot->lasts != 0 && --shot->lasts == 0)) {
            shot_ends(s);
            continue;
        }
        if (shot->wait != 0 && steps[shot->step].frames != SYMPHONY_STAYS && --shot->wait == 0) {
            shot->step++;
            if (steps[shot->step].frames == SYMPHONY_STAYS) {
                if (shot->flags & SY_ENDS_WITH_ACT) {
                    shot_ends(s);
                    continue;
                }
                shot->step--;
            } else if (steps[shot->step].frames == 0) {
                shot->step = steps[shot->step].picture;
            }
            shot->wait = steps[shot->step].frames;
        }
        shot->x += shot->speed_x;
        shot->y += shot->speed_y;
        int x = (shot->x >> 8) - camera_x(), y = (shot->y >> 8) - camera_y();
        if (x < -32 - view.left || x > 256 + 32 + view.right || y < -32 || y > 256) {
            shot_ends(s);
            continue;
        }
        in_hand(slot, steps[shot->step].picture);
        obj.side[slot] = shot->half_w != 0;
        obj.weapon[slot] = AS_WHIP;
        obj.left[slot] = shot->left;
        set_x(slot, x);
        set_y(slot, y);
        obj.box_x[slot] = obj.box_y[slot] = 0;
        obj.box_w[slot] = shot->half_w;
        obj.box_h[slot] = shot->half_h;
    }
}

static void all_away(void)
{
    sy_blade_away();
    for (int s = 0; s < SY_SHOTS; s++) shot_ends(s);
}

/* ---- a frame ---- */

static bool moves(void)
{
    const SymphonyMoves *theirs = MOVES[sy_who];
    more.picture = 0;
    reads_pad();
    blade_has_hit();
    shots_fly();
    more.room = game.room;
    if (theirs->always) theirs->always();
    if (!sy_mine()) {
        sy_body_ends();
        sy_blade_away();
        me.doing = NOTHING;
        if (obj.act[HERO] >= MINE) obj.act[HERO] = 1;        /* (hit in the middle of it) */
    }
    if (hero.in_scene || game.demo != 0) {
        all_away();
        sy_gives_back();
        return false;
    }
    if (hero.fell_out || hero.on_stairs) return false;
    if (!sy_mine() && !theirs->takes_over()) return false;
    sy_body_has_hit();
    theirs->goes_on();
    if (sy_mine()) {
        sy_next_picture();
        if (theirs->shown) theirs->shown();
        obj.picture[HERO] = me.like;                         /* (a scene may have hidden him) */
    }
    return true;
}

/* ---- how they look ---- */

enum { CRASHES = 0x69, CRASHES_TOO = 0x6B };                 /* these the game has 8 pixels lower */

enum { DEMO = 3, PLAY = 5, OVER = 7 };                        /* game.mode; before DEMO the logo and the title */
static bool is_richter(void)
{
    return (game.mode == PLAY || game.mode == DEMO || game.mode == OVER) && game.character == 0 && game.hero_loaded == 0;
}

/* where a picture of his goes: its top left corner, from his place */
static int picture_x(const SymphonyPicture *p, bool left) { return left ? -p->x - p->w - 1 : p->x + 1; }
static int picture_y(const SymphonyPicture *p, bool low) { return p->y + (low ? 6 : -2); }

static void shadows(u8 picture)
{
    if (me.room != game.room) {
        me.room = game.room;
        for (int n = 0; n < SHADES; n++) me.shade[n].picture = 0;
    }
    if (me.last_frame != game.frame) {
        me.last_frame = game.frame;
        for (int n = 0; n < SHADES; n++)
            if (me.shade[n].picture && ++me.shade[n].age >= SHADE_LASTS) me.shade[n].picture = 0;
        if (me.shade_wait != 0) me.shade_wait--;
        if (picture && MOVES[sy_who]->leaves_shadows() && me.shade_wait == 0) {
            int n = me.shade_next;
            me.shade[n].x = camera_x() + AT_X(HERO);
            me.shade[n].y = camera_y() + AT_Y(HERO);
            me.shade[n].picture = picture;
            me.shade[n].left = obj.left[HERO] != 0;
            me.shade[n].behind = obj.behind[HERO] & 0x80;
            me.shade[n].age = 0;
            me.shade_next = (n + 1) % SHADES;
            me.shade_wait = SHADE_EVERY;
        }
    }
    /* the newest first: it is in front */
    for (int k = 1; k <= SHADES; k++) {
        int n = (me.shade_next + SHADES - k) % SHADES;
        const SymphonyPicture *p = symphony_picture(sy_who, me.shade[n].picture);
        if (!p || me.shade[n].age == 0) continue;
        int x = (s16)(me.shade[n].x - camera_x()), y = (s16)(me.shade[n].y - camera_y());
        if (x < -512 || x > 768 || y < -128 || y > 384) continue;
        vdc_shade(y + 0x40 + picture_y(p, false), x + 0x20 + picture_x(p, me.shade[n].left), symphony_painting(sy_who, me.shade[n].picture),
                  (me.shade[n].left ? 0x0800 : 0) | (0x80 ^ me.shade[n].behind), 1 + me.shade[n].age / SHADE_EVERY);
    }
}

static bool looks(u8 x, HeroLook *look)
{
    if (guest_plays == 0 || !is_richter() || (x != HERO && x < WEAPONS_END)) return false;
    const SymphonyMoves *theirs = MOVES[sy_who];
    bool in_move = x == HERO && sy_mine();
    u8 his = obj.picture[x], picture = in_move ? me.picture : x == HERO && more.picture ? more.picture : his < theirs->stands_for_n ? theirs->stands_for[his] : 0;
    const SymphonyPicture *p = symphony_picture(sy_who, picture);
    if (x == HERO) shadows(p ? picture : 0);
    if (!p) return true;
    look->picture = symphony_painting(sy_who, picture);
    look->without_whip = theirs->without_whip;
    look->x = picture_x(p, obj.left[x] != 0);
    look->y = picture_y(p, !in_move && his >= CRASHES && his <= CRASHES_TOO);
    return true;
}

/* ---- */

void symphony_moves_go_with_states(void)
{
    pce_add_state_extra(&me, sizeof me);
    pce_add_state_extra(&more, sizeof more);
}

/* ---- among those to choose from ---- */

static void at_work_on(const Pce *p)
{
    G = (Pce *)p;
    ram = G->wram;
}

/* a picture of the port's own: a hero's (on a file's page; what one strikes with), or a plate */
static bool own_picture(u8 sheet, u8 picture, bool left, HeroLook *look)
{
    if (sheet == PLATE_SHEET) {
        look->picture = SYMPHONY_FIRST_PLATE + picture - 1;
        look->x = -32;
        look->y = -7;
        return picture != 0 && look->picture < SYMPHONY_PAINTINGS;
    }
    int who = sheet - GUEST_SHEET;
    const SymphonyPicture *p = who < SY_HEROES ? symphony_picture(who, picture) : NULL;
    if (!p) return false;
    look->picture = symphony_painting(who, picture);
    look->x = picture_x(p, left);
    look->y = game.mode == PLAY ? picture_y(p, false) : p->y;
    return true;
}

const char *symphony_player(int player)
{
    return player >= PLAYERS ? "" : is_guest(player) ? SYMPHONY[player - PLAYS_GUEST].plate : player == PLAYS_MARIA ? "MARIA" : "RICHTER";
}

bool symphony_can_be_chosen(void) { return guests_ready != 0; }

int symphony_who_plays(const Pce *p)
{
    at_work_on(p);
    return who_plays();
}

int symphony_next(int player, bool maria, int way) { return next_player((u8)player, maria, way); }

int symphony_at_game_over(const Pce *p)
{
    enum { MENU_WORKS = 5, PLAYER_CHANGE = 2 };
    at_work_on(p);
    return guests_ready != 0 && game.mode == OVER && game.phase == MENU_WORKS && game.choice == PLAYER_CHANGE && player_wanted < PLAYERS ? player_wanted : -1;
}

void symphony_change(int player) { player_asked = player < 0 ? NO_PLAYER : (u8)player; }
bool symphony_changing(void) { return player_asked != NO_PLAYER; }

void symphony_state_loaded(Pce *p)
{
    at_work_on(p);
    if (guests_ready >> SY_RICHTER & 1 && guest_plays == 0 && is_richter() && sy_mine()) guest_plays = SY_RICHTER + 1;
}

/* ---- */

void symphony_moves_on(Pce *p, unsigned ready, bool run)
{
    at_work_on(p);
    guests_ready = (u8)ready;
    guest_stands = ready ? symphony_stands : NULL;
    port_picture = ready ? own_picture : NULL;
    guest_says = ready ? symphony_guest_says : NULL;
    if (game.holds & 1) symphony_quiet();                    /* (the pause: the game's own voices end with it, too) */
    if (game.mode <= DEMO) guest_plays = 0;                  /* the title, and the recordings it plays, are for the others */
    on = guest_plays >= 1 && guest_plays <= SY_HEROES && ready >> (guest_plays - 1) & 1;
    if (on) sy_who = guest_plays - 1;
    if (on && more.who != guest_plays) {                     /* another one than so far */
        all_away();
        more = (SymphonyMore){.who = guest_plays};
    }
    sy_run_held = run;
    hero_looks = on ? looks : NULL;
    hero_does = on ? moves : NULL;
    hero_whips = on ? MOVES[sy_who]->whips : NULL;
    file_page_guests_go();
    if (!on && is_richter()) all_away();
    /* another one, or a state from a time when it was he */
    if (!on && is_richter() && obj.act[HERO] >= MINE && obj.state[HERO] <= FALLS) sy_gives_back();
}
