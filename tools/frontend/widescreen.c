/* See widescreen.h. */
#include "widescreen.h"

#include <string.h>

#include "../../decomp/include/view.h"
#include "changes.h"
#include "level.h"
#include "pce/state.h"
#include "port.h"

enum {
    /* work RAM */
    STATE = 0x30, SUBSTATE = 0x31, BUSY = 0x33, ROOM = 0x83, AREA = 0xA2,
    CAMERA_LOW = 0x1E08, CAMERA_HIGH = 0x1E10, CAMERA_PAGE = 0x1E96,
    CAMERA_Y_PAGE = 0x1E8E, GRID = 0x1D00,
    KINDS = 0x0750, STATES = 0x07A8, FRAMES = 0x0A68,        /* what each object is, does, and the sprites it is drawn with */
    WAITS = 0x0F90,                  /* frames until it does anything */
    OBJECTS = 0x58, BOSS = 0x10,
    LEFTMOST_PAGE = 0x1EBE, RIGHTMOST_PAGE = 0x1EC6, RIGHTMOST_LOW = 0x1EC7,         /* where the camera may go */
    PLAYING = 5, IN_ROOM = 1, LEAVING = 3,       /* the state; its substate: the picture scrolls on through a door */
    GAME_OVER = 7,                   /* (1-3: over the level as it was left) */
    DEMO = 3, IS_LEVEL = 0x35,       /* a level played by itself, with the buttons that were pressed then; or the prologue */
    WORLD = 4096,                    /* the level is as wide, and its ends meet */
    SETTLING = 8,                    /* frames after a room's start in which its limits may still be put right */
    EASE = 6,                        /* pixels a frame the picture moves over when the walls change */
};

static Pce *machine;
static int wanted;                   /* the picture's extra pixels on each side */
static ViewOptions options;

/* What the picture shows of the room, kept in the game's unused work RAM: it goes with save states. */
enum { IS_KNOWN = 0x5A };
typedef struct {
    uint8_t known, room, age, easing, leaving;
    uint8_t arena;                   /* an open arena is on, or the camera is still where it was left */
    int16_t left, right;             /* the room's walls */
    int16_t old_left, old_right;     /* those before, while easing */
    int16_t side;                    /* how far the picture reaches past the game's screen on the left */
    int16_t door_camera, door_side;  /* leaving: the camera's place and `side` as it began */
} Room;
_Static_assert(sizeof(Room) <= VIEW_LAYERS - VIEW_ROOM, "it runs into the next one's (view.h)");
#define ROOM_NOW ((Room *)(machine->wram + 0x0600 + VIEW_ROOM))

static struct { int side, x0, x1, left, room_left, room_right, carriage, carriage_dx, wanted; bool runs_round, moon, past_ends; } next, shown;       /* the picture being made; on the screen */

/* a distance across the level, the shorter way round */
static int across(int d) { return ((d + WORLD / 2) & (WORLD - 1)) - WORLD / 2; }
static int least(int a, int b) { return a < b ? a : b; }
static int most(int a, int b) { return a > b ? a : b; }
static int between(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static bool in_demo(const uint8_t *r) { return r[STATE] == DEMO && r[IS_LEVEL]; }
bool view_in_play(const Pce *p)
{
    const uint8_t *r = p->wram;
    return r[STATE] == PLAYING || (r[STATE] == GAME_OVER && r[SUBSTATE] <= 3) || in_demo(r);
}
static bool playing(void) { return wanted > 0 && view_in_play(machine); }

/* How far left of the game's screen the picture begins, for a room from `left` to `right` as the camera at 0 sees
 * it: the screen in the middle, but no further than the room goes on; a room narrower than the picture stands
 * in its middle. */
static int side_for(int left, int right)
{
    int width = 256 + 2 * wanted, from = -wanted;
    if (options.keep_centered) return wanted;
    if (right - left <= width) from = (left + right - width) / 2;
    else from = between(from, left, right - width);
    return between(-from, 0, 2 * wanted);
}

/* Where a room's left wall is, seen from the camera: in it, however long it is; else the shorter way round. */
static int wall_from(int camera, int left, int right)
{
    int in = (camera - left) & (WORLD - 1);
    return in <= right - left ? -in : across(left - camera);
}

/* The carriage in the forest: one screen, past which the scenery runs round the whole map. The carriage is on a layer
 * of its own, which waits a screen to the left, comes in, goes along, and leaves to the right: here from as far as
 * the picture's edges are. */
enum { FOREST = 0x0A, CARRIAGE_LAYER = 1, CARRIAGE_ROW = 0x80, CARRIAGE_ROW_END = 0xB9, GONE = 256 };
static bool runs_round(void) { return machine->wram[AREA] == FOREST && machine->wram[ROOM] == 0; }

static int carriage_layer(void) { return (machine->wram[CAMERA_PAGE + CARRIAGE_LAYER] & 15) << 8 | machine->wram[CAMERA_LOW + CARRIAGE_LAYER]; }
static int carriage_place(void)
{
    int x = carriage_layer();
    return x == 0 ? -256 : x >= 0xE00 ? 0xF00 - x : GONE;
}
static int carriage_further(int place)
{
    if (place < 0) return place * wanted / 256;
    return place <= 128 ? 0 : least(place - 128, 128) * wanted / 128;
}

/* How many screens the level goes on for beyond a wall: for a door, the next room's first ones. */
static int screens_beyond(const uint8_t *r, int wall, int way)
{
    const uint8_t *row = r + GRID + (r[CAMERA_Y_PAGE] & 15) * 16;
    int n = 0;
    while (n < 4 && row[((way > 0 ? wall >> 8 : (wall >> 8) - 1) + n * way) & 15]) n++;
    return n;
}

/* Two boss rooms (the minotaur's, the succubus's) have half a screen of nothing before their right wall, until the
 * game moves it in: the wall is where the room is drawn to. */
static bool half_a_screen_short(const uint8_t *r)
{
    return r[ROOM] == 1 && (r[AREA] == 0x06 || r[AREA] == 0x1C) && !r[RIGHTMOST_LOW];
}

/* Bosses fought on one screen, the camera held still, with more of the level at its sides and no wall between: opened,
 * the hero can go wherever the picture shows, from one place in the level to another. */
typedef struct {
    uint8_t area, room, page;
    int from, to;
    uint8_t quiet[3], quiet_from;    /* objects that go, and the boss's state (slot $10) from which on */
    uint8_t asleep;                  /* objects that do nothing until it is over: the level needs them after that */
} Arena;
static const Arena ARENAS[] = {
    /* Stage 3's skull; without the bats and the mudmen, that the 4:3 fight never sees. (What sends the mudmen sleeps:
     * the one of the mud ahead is there already.) */
    {0x14, 0, 3, 0, WORLD, {0x34, 0x36}, 0, 0x35},
    {0x0E, 0, 2, 0, 0x300},                          /* Stage 1's wyvern: the ground ends there */
    {0x10, 1, 3, 0, WORLD},                          /* the port's own (secret.c) */
    /* Dracula, first and once more: his throne room and the hall, up to its steps; the hall's candles
     * don't stay for his second form, which comes with a place of its own */
    {0x2E, 1, 1, 0x100, 0x300, {0x81}, 3},
    {0x2E, 5, 1, 0x100, 0x300, {0x81}, 3},
};
enum { NO_ARENA, ARENA_ON, ARENA_OVER };

static const Arena *arena_here(const uint8_t *r, int lo, int hi)
{
    if (!options.open_arenas || hi != lo + 256) return NULL;
    for (size_t i = 0; i < sizeof ARENAS / sizeof ARENAS[0]; i++) {
        const Arena *a = &ARENAS[i];
        if ((r[AREA] & 0xFE) == a->area && r[ROOM] == a->room && lo == a->page << 8) return a;
    }
    return NULL;
}

static void remove_quiet(const Arena *a)
{
    uint8_t *kind = machine->wram + KINDS, *frame = machine->wram + FRAMES, *wait = machine->wram + WAITS;
    for (int i = BOSS; i < OBJECTS; i++) if (a->asleep && kind[i] == a->asleep) wait[i] = 2;
    if (machine->wram[STATES + BOSS] < a->quiet_from) return;
    for (int i = BOSS; i < OBJECTS; i++)
        for (size_t k = 0; k < sizeof a->quiet && a->quiet[k]; k++)
            if (kind[i] == a->quiet[k]) kind[i] = frame[i] = 0;
}

/* The camera's place in the level. What shakes the picture moves its two scroll bytes, and not the page the level
 * goes by. */
static int camera_at(const uint8_t *r)
{
    int low = r[CAMERA_LOW], page = r[CAMERA_PAGE] & 15;
    if ((r[CAMERA_HIGH] ^ page) & 1) page += low >= 0x80 ? -1 : 1;
    return page << 8 | low;
}

static View of_a_scene;              /* a story scene's: only how far its sprites are made */
void view_of_scene(int side) { view = view_drawn = of_a_scene = (View){.scene = side > 0, .left = side, .right = side}; }

static int door_camera_now;          /* while leaving: the camera's place at the last frame */

static void camera_moved(bool room_starts)
{
    static uint64_t frame;
    const uint8_t *r = machine->wram;
    bool in_a_new_frame = machine->frame != frame;
    frame = machine->frame;
    if (!playing()) {
        view = view_drawn = of_a_scene;
        next.side = 0;
        return;
    }
    Room *room = ROOM_NOW;
    if (room_starts) changes_room_starts();
    int camera = camera_at(r);
    int lo = r[LEFTMOST_PAGE] << 8, hi = (r[RIGHTMOST_PAGE] << 8 | r[RIGHTMOST_LOW]) + 256;
    if (hi < lo + 256) hi = lo + 256;
    if (half_a_screen_short(r)) hi -= 128;
    bool same_again = room->leaving && r[SUBSTATE] == IN_ROOM;                       /* (a door to the same room) */
    if (room_starts || room->known != IS_KNOWN || room->room != r[ROOM] || same_again) {
        /* (scrolled into through a door: the picture goes on from where it is) */
        int moved = across(door_camera_now - room->door_camera), side = room->side;
        bool scrolled = room->known == IS_KNOWN && room->leaving && (moved > 200 || moved < -200);
        *room = (Room){.known = IS_KNOWN, .room = r[ROOM], .left = lo, .right = hi};
        memset(LAYERS_AHEAD, 0, 8 * sizeof *LAYERS_AHEAD);
        if (!room_starts) room->age = SETTLING;
        if (scrolled) {
            room->easing = 1;
            room->side = side;
            room->old_left = lo;
            room->old_right = hi;
        }
    } else if (r[SUBSTATE] == LEAVING) {
        if (!room->leaving) {
            room->leaving = 1;
            room->easing = 0;
            room->door_camera = camera;
            room->door_side = room->side;
        }
    } else if (room->left != lo || room->right != hi) {
        if (room->age < SETTLING) {
            room->left = lo;
            room->right = hi;
        } else if (hi - lo > 256 || lo < room->left || hi > room->right) {
            /* on into the next part, or the room closed off (else: only the camera is held, for a boss) */
            room->old_left = room->left;
            room->old_right = room->right;
            room->left = lo;
            room->right = hi;
            room->easing = 1;
        }
    }
    if (in_a_new_frame && room->age < SETTLING) room->age++;
    int left = wall_from(camera, room->left, room->right), right = left + room->right - room->left;
    int side = side_for(left, right);
    if (room->leaving) {
        /* on the way through a door: over the 256 pixels the camera goes, the picture moves to where the next
         * room will want it, and the wall it goes through opens */
        int moved = across(camera - room->door_camera), way = moved > 0 ? 1 : -1, gone = least(moved * way, 256);
        door_camera_now = camera;
        if (gone > 0) {
            int next = screens_beyond(r, way > 0 ? room->right : room->left, way) * 256;
            int then = way > 0 ? side_for(0, most(next, 256)) : side_for(256 - most(next, 256), 256);
            side = room->door_side + (then - room->door_side) * gone / 256;
            if (way > 0) right = most(right, least(right + next, 256 + (2 * wanted - side) * gone / 256));
            else left = least(left, most(left - next, -side * gone / 256));
        }
    } else if (room->easing) {
        int step = side - room->side;
        if (step >= -EASE && step <= EASE) room->easing = 0;
        side = room->side + between(step, -EASE, EASE);
        int old = wall_from(camera, room->old_left, room->old_right);
        left = least(left, old);
        right = most(right, old + room->old_right - room->old_left);
    }
    const Arena *arena = room->leaving ? NULL : arena_here(r, lo, hi);
    if (arena) room->arena = ARENA_ON;
    else if (room->arena == ARENA_ON) room->arena = ARENA_OVER;
    if (room->arena == ARENA_OVER && (room->leaving || (camera >= lo && camera <= hi - 256))) room->arena = NO_ARENA;
    if (arena) {
        /* the picture as it was with the camera in its place */
        int then = side_for(room->left - lo, room->right - lo);
        side = between(then + camera - lo, 0, 2 * wanted);
        view.arena_left = least(camera, most(most(lo - then, room->left), arena->from));
        view.arena_right = most(camera, least(least(lo - then + 256 + 2 * wanted, room->right), arena->to) - 256);
        remove_quiet(arena);
    } else {
        /* (from where the camera was left it can only go back between the room's own walls) */
        view.arena_left = least(camera, lo);
        view.arena_right = most(camera, hi - 256);
    }
    view.arena = room->arena != NO_ARENA;
    view.held = room->arena == ARENA_ON;
    view.gone = view.held ? camera - lo : 0;
    if (runs_round()) {
        side = wanted;
        left = -wanted;
        right = 256 + wanted;
        next.carriage = carriage_place();
        view.riding = carriage_further(next.carriage);
        next.carriage += view.riding;
    } else {
        view.riding = 0;
    }
    room->side = side;
    /* (the game's own 256 pixels are always shown) */
    left = least(left, 0);
    right = most(right, 256);
    view.on = true;
    view.side_left = side;
    view.side_right = 2 * wanted - side;
    view.left = least(side, -left);
    view.right = least(view.side_right, right - 256);
    view.near = options.near_spawns;
    next.side = side;
    next.x0 = side - view.left;
    next.x1 = side + 256 + view.right;
    next.left = camera - side;
    next.room_left = room->left;
    next.room_right = room->right;
    view_drawn = view;
    if (in_demo(r)) view = (View){0};
}

/* `shown`, as the video chip has it */
static void show(void)
{
    machine->vdc.wide = wanted;
    machine->vdc.wide_x0 = shown.x0;
    machine->vdc.wide_x1 = shown.x1;
    vdc_set_wide_shift(wanted - shown.side);
    if (shown.runs_round) {
        level_runs_round(true, CARRIAGE_ROW, CARRIAGE_ROW_END, shown.carriage);
        vdc_set_bg_dx(shown.carriage_dx, CARRIAGE_ROW, CARRIAGE_ROW_END, -1);
    } else {
        level_runs_round(false, 0, 0, 0);
        vdc_set_bg_dx(0, 0, 0, -1);
    }
    if (shown.moon) vdc_set_mirror_without(96, 160, 24, 88, 48);
    else vdc_set_mirror_without(0, 0, 0, 0, 0);
    level_past_ends(shown.past_ends);
}

/* the picture that is made is the next one shown, from the vertical blank that hands it on */
static void at_blank(Pce *p)
{
    if (!p->wram[BUSY] && playing()) changes_at_blank(view_drawn.left, view_drawn.right);
    level_at_blank(p);
    if (p->wram[BUSY] || !playing()) return;
    shown = next;
    shown.wanted = wanted;
    shown.past_ends = ROOM_NOW->arena != NO_ARENA;
    shown.runs_round = runs_round();
    /* (the game shows the layer's own place in the level; its map holds the carriage and a screen of nothing) */
    shown.carriage_dx = between(-shown.carriage, -256, 256) - (carriage_layer() + 256);
    shown.moon = p->wram[AREA] == 0x02 && p->wram[ROOM] == 1;
    show();
}

static u16 cell_at(int x, int y) { return level_cell(machine, x >> 3, y >> 3); }

void view_tell_sprites(void (*come)(int slot)) { sprites_come = come; }
void view_tell_hero(void (*did)(void)) { hero_did = did; }
void view_play_sound(int id) { port_sound = id; }

int view_extent(double window_aspect, double picture_aspect)
{
    int side = (int)((256.0 * window_aspect / picture_aspect - 256.0) / 2.0);
    return between(side, 0, VDC_WIDE_MAX) & ~1;
}

static bool with_state = true;       /* the state had them */
void view_start(void)
{
    pce_add_state_extra(&with_state, sizeof with_state);
    changes_go_with_states();
    level_goes_with_states();
    pce_add_state_extra(&next, sizeof next);
    pce_add_state_extra(&shown, sizeof shown);
    pce_add_state_extra(&door_camera_now, sizeof door_camera_now);
    pce_add_state_extra(&view, sizeof view);
    pce_add_state_extra(rounds, sizeof rounds);
    vdc_sprites_go_with_states();
}

void view_frame(Pce *p, const ViewOptions *o)
{
    bool on = o->side > 0;
    machine = p;
    options = *o;
    if (in_demo(p->wram)) options.open_arenas = false;
    wanted = o->side;
    pce_set_blank_hook(on ? at_blank : NULL);
    pce_set_top_hook(on ? level_at_top : NULL);
    level_sides(p, on);
    changes_keep(p, on, in_demo(p->wram));
    view_camera_moved = on ? camera_moved : NULL;
    view_cell = on ? cell_at : NULL;
    vdc_set_walls_hide(on);
    vdc_set_walls_mirror(on && !o->walls_black);
    static uint32_t loaded;
    bool is_loaded = loaded != pce_restores;
    loaded = pce_restores;
    if (is_loaded) changes_loaded();
    if (on && playing() && !p->wram[BUSY] && (!with_state || shown.wanted != wanted)) {
        /* loaded from a version that didn't know of it, or from another width */
        ram = p->wram;
        camera_moved(false);
        shown = next;
        shown.wanted = wanted;
        level_at_blank(p);
        is_loaded = true;
    }
    with_state = true;
    if (on && playing() && is_loaded) show();
    if (!playing()) {
        view_of_scene(0);
        level_runs_round(false, 0, 0, 0);
        if (on) vdc_set_bg_dx(0, 0, 0, -1);
        p->vdc.wide = 0;
        vdc_set_wide_shift(0);
    }
}

ViewPlace view_place(void) { return (ViewPlace){shown.room_left, shown.room_right, shown.left, shown.side}; }
