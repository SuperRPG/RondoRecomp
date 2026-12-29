/* The file menu's STAGE SELECT: a square for each stage that Richter or Maria has reached in the file, on the castle's
 * night sky, and its title below. A red bat flies at the chosen one; a dotted line grows from there to the next stage
 * on the main route, and the boss in between blinks over the next square, even where nobody has been yet. The pad
 * moves the bat to its neighbors, I takes the stage, II goes back and leaves the old one. The steps are game.substep:
 * the way in, the choice, and then the menu's page is put together again. */
#include "file_menu.h"

enum { STAGES = 13, SQUARES_COUNT = 14 };                     /* the last square is no stage: the end after stage 8 */
/* the work RAM of a level's map is free here */
#define reached level_grid                                    /* by stage */
#define stage_before level_grid[0x10]
#define chosen_stage() rd(FILE_STAGE + game.file)
enum { GONE_BACK = 0x80 };                                    /* in the file's stage: II was pressed */

/* the slots; bosses and squares by stage. The bat is in the hero's */
enum { FLAMES = 0x0C, CANDLESTICKS = 0x0E, BOSSES = 0x10, SQUARES = 0x20, LINE = 0x30 };
#define boss_shows(stage) obj.param[BOSSES + (stage)]
#define line_kind obj.param[LINE]                             /* 1 to the right, 2 down, 3 up; 0 none */

enum { MAP_SHEET = 5, SQUARE = 0x0D };                        /* the pictures */
enum { EVERY_OTHER_SCREEN = 0x10 };                           /* (palette) half to be seen through */

enum {
    STEPS = 0xADA0,
    PLATE_PICTURES = 0xAEDF,                                  /* the page's plate, RICHTER or MARIA */
    NEIGHBORS = 0xAF49,                                       /* left, down, right, up; others for left and right */
    REACHED_BYTES = 0xAFD6, REACHED_BITS = 0xAFE3,            /* where the file has them */
    SQUARES_X = 0xAFF0, SQUARES_Y = 0xAFFE,
    CANDLESTICKS_X = 0xB049, FLAMES_X = 0xB066,
    LINE_KINDS = 0xB0EF, LINES_X = 0xB0FC, LINES_Y = 0xB109, LINE_ANIMATIONS = 0xB1CA,
    NEXT_STAGES = 0xB13B,
    BAT_FLIES = 0xB177,
    BOSS_PICTURES = 0xB1A8,
    STAGE_NUMBERS = 0xB23A, TITLES = 0xB365, TITLES_MARIA = 0xB4F8       /* texts */
};

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void stage_map_works(void)
{
    call_at(nth(STEPS, game.substep));
}

/* ---- the way in ---- */

void stage_map_set_up(void)
{
    screen_start_over();
    tiles_put_0(0x19);
    colors_animate_0(0x0F);
    stage_before = chosen_stage();
    file_finds_reached();
    stage_map_bat_set_up();
    menu_flames_set_up();
    menu_candlesticks_set_up();
    stage_map_squares_set_up();
    stage_map_shows_bosses();
    stage_map_line_set_up();
    menu_next_substep();
}

/* Which stages the file has reached, with one hero or the other. */
void file_finds_reached(void)
{
    for (int stage = 0; stage < STAGES; stage++) {
        u8 at = file_starts() + rd(REACHED_BYTES + stage);
        u8 both = rd(FILE_REACHED + at) | rd(FILE_REACHED_MARIA + at);
        reached[stage] = (both & rd(REACHED_BITS + stage)) != 0;
    }
    reached[STAGES] = 0;
}

/* The furthest of them. */
u8 file_last_stage(void)
{
    file_finds_reached();
    u8 stage = STAGES - 1;
    while (stage > 0 && !reached[stage]) stage--;
    return stage;
}

void stage_map_bat_set_up(void)
{
    object_clear(HERO);
    obj.sheet[HERO] = MAP_SHEET;
    obj.picture[HERO]++;
}

/* The two candlesticks beside the title, and their blue flames; the trouble with the backup RAM has them too. */
void menu_candlesticks_set_up(void)
{
    menu_candlestick_set_up(CANDLESTICKS, 0);
    menu_candlestick_set_up(CANDLESTICKS + 1, 1);
}

void menu_candlestick_set_up(u8 x, u8 y)
{
    object_clear(x);
    obj.sheet[x] = MAP_SHEET;
    obj.y[x] = 0xD8;
    obj.x[x] = rd(CANDLESTICKS_X + y);
    obj.picture[x] = (u8)(y + 1) ^ 3;                         /* 2, and 1 for the other: one looks to the left */
}

void menu_flames_set_up(void)
{
    menu_flame_set_up(FLAMES, 0);
    menu_flame_set_up(FLAMES + 1, 1);
}

void menu_flame_set_up(u8 x, u8 y)
{
    object_clear(x);
    obj.sheet[x] = MAP_SHEET;
    obj.y[x] = 0xC0;
    obj.x[x] = rd(FLAMES_X + y);
}

/* The squares, and the bosses that can come over them. */
void stage_map_squares_set_up(void)
{
    for (int stage = 0; stage < SQUARES_COUNT; stage++) {
        u8 square = SQUARES + stage, boss = BOSSES + stage;
        object_clear(square);
        obj.sheet[square] = obj.sheet[boss] = MAP_SHEET;
        obj.x[square] = obj.x[boss] = rd(SQUARES_X + stage);
        obj.y[square] = obj.y[boss] = rd(SQUARES_Y + stage);
        if (reached[stage]) obj.picture[square] = SQUARE;
    }
}

/* ---- the choice ---- */

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void stage_map_appears(void)
{
    stage_map_shows_title();
    menu_next_substep();
}

/* gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void stage_map_chooses(void)
{
    stage_map_bat_flies();
    menu_flames_flicker();
    stage_map_bosses_blink();
    stage_map_line_grows();
    stage_map_goes_on();
    if ((pads_pressed[0] & (PAD_I | PAD_II)) == 0) return;
    menu_next_substep();
    if (pads_pressed[0] & PAD_I) play_sound(SOUND_CHOSEN);
    else wr(FILE_STAGE + game.file, stage_before | GONE_BACK);
}

/* The bat flies to the neighbor in the pad's direction, where that stage has been reached. For left and right there
 * may be another one, on the other route.
 * gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void stage_map_goes_on(void)
{
    enum { OTHER_LEFT = 4, OTHER_RIGHT = 5 };
    if ((pads_pressed[0] & 0xF0) == 0) return;
    u8 way = 0;                                               /* left comes first, then down, right, up */
    while ((pads_pressed[0] << way & PAD_LEFT) == 0) way++;
    u8 stage = rd(nth(NEIGHBORS, way) + chosen_stage());
    if (!reached[stage]) {
        if ((pads_pressed[0] & (PAD_LEFT | PAD_RIGHT)) == 0) return;
        way = pads_pressed[0] & PAD_LEFT ? OTHER_LEFT : OTHER_RIGHT;
        stage = rd(nth(NEIGHBORS, way) + chosen_stage());
        if (!reached[stage]) return;
    }
    stage_map_hides_bosses();
    wr(FILE_STAGE + game.file, stage);
    stage_map_line_set_up();
    stage_map_shows_bosses();
    stage_map_shows_title();
    play_sound(SOUND_MOVES);
}

/* Stage 1 is the only one with two ways on: besides the next stage of the main route also this one. */
enum { STAGE_1 = 1, STAGE_2_OTHER = 3 };

/* The boss blinks over the square its way leads to. A stage that hasn't been reached gets its square for that long, a
 * pale one. */
static void boss_appears(u8 stage)
{
    boss_shows(stage)++;
    if (reached[stage]) return;
    obj.picture[SQUARES + stage] = SQUARE;
    obj.palette[SQUARES + stage] = EVERY_OTHER_SCREEN;
}

static void boss_disappears(u8 stage)
{
    boss_shows(stage) = 0;
    if (!reached[stage]) obj.picture[SQUARES + stage] = 0;
}

void stage_map_shows_bosses(void)
{
    if (chosen_stage() == STAGE_1) boss_appears(STAGE_2_OTHER);
    boss_appears(rd(NEXT_STAGES + chosen_stage()));
}

void stage_map_hides_bosses(void)
{
    if (chosen_stage() == STAGE_1) boss_disappears(STAGE_2_OTHER);
    boss_disappears(rd(NEXT_STAGES + chosen_stage()));
}

void stage_map_bosses_blink(void)
{
    for (int stage = 0; stage < SQUARES_COUNT; stage++) {
        bool now = boss_shows(stage) != 0 && (game.ticks & 0x10) != 0;
        obj.picture[BOSSES + stage] = now ? rd(BOSS_PICTURES + stage) : 0;
    }
}

/* gives arg[2], arg[3], arg[4] */
void stage_map_bat_flies(void)
{
    animate(HERO, BAT_FLIES);
    SET16(tmp[0], 5);                                         /* up and down by so much */
    sine_times(game.ticks << 2);
    obj.y[HERO] = rd(SQUARES_Y + chosen_stage()) + arg[4];
    obj.x[HERO] = rd(SQUARES_X + chosen_stage());
}

void menu_flames_flicker(void)
{
    u8 picture = 5 + (game.ticks >> 2 & 7);
    obj.picture[FLAMES] = picture;
    obj.picture[FLAMES + 1] = picture;
}

void stage_map_line_set_up(void)
{
    object_clear(LINE);
    u8 kind = rd(LINE_KINDS + chosen_stage());
    if (kind == 0) return;
    line_kind = kind;
    obj.x[LINE] = rd(LINES_X + chosen_stage());
    obj.y[LINE] = rd(LINES_Y + chosen_stage());
    obj.sheet[LINE] = MAP_SHEET;
}

void stage_map_line_grows(void)
{
    if (line_kind != 0) animate(LINE, nth(LINE_ANIMATIONS, line_kind));
}

/* The stage's number and its title; Maria has titles of her own.
 * gives tmp[2], tmp[3], arg[2], arg[3], arg[4] */
void stage_map_shows_title(void)
{
    text_put(nth(STAGE_NUMBERS, chosen_stage()));
    text_put(nth(rd(FILE_HERO + game.file) == PLAYS_MARIA ? TITLES_MARIA : TITLES, chosen_stage()));
}

/* ---- back to the menu: a piece of it in each step ---- */

void stage_map_leaves(void)
{
    screen_start_over();
    tiles_put_0(0x0D);
    tiles_copy(0, 7);
    tiles_copy(1, 6);
    menu_next_substep();
}

/* The flames go to GAME START when a stage was taken, and stay at STAGE SELECT when not. */
void stage_map_puts_menu_back(void)
{
    enum { GAME_START = 0x13, STAGE_SELECT = 0x15 };          /* items */
    tiles_put_0(0x0F);
    menu_puts_figures(0);
    u8 stage = chosen_stage(), item = GAME_START;
    if (stage & GONE_BACK) {
        wr(FILE_STAGE + game.file, stage & ~GONE_BACK);
        item = STAGE_SELECT;
    }
    menu_flames_put_at(item);
    menu_next_substep();
}

void stage_map_puts_list_back(void)
{
    file_list_shows();
    tiles_put_0(file_has_choice(file_starts()) ? 0x13 : 0x12);
    menu_next_substep();
}

/* The file's page, a picture to the right of the list: what it says, the heroes, the maidens who are free. */
void stage_map_puts_page_back(void)
{
    enum { PAGE_ENTRY = 6 };                                  /* the page's own places for name and percentage */
    enum { BOTH_HEROES = 0x33, PLATE = 0x34 };                /* slots */
    static const u8 maidens[] = {0x31, 0x32, 0x2F, 0x30};     /* theirs, in the order of the file's bits */
    colors_animate_0(0x0E);
    file_page_shows_numbers();
    file_page_puts_number();
    file_name_put(game.file + PAGE_ENTRY);
    file_percent_put(game.file + PAGE_ENTRY);
    menu_puts_figures(file_has_choice(file_starts()) ? 3 : 5);
    u8 who = rd(FILE_HERO + game.file);
    obj.param[BOTH_HEROES] = who;
    obj.timer[BOTH_HEROES] = who;
    if (file_has_choice(file_starts())) obj.picture[PLATE] = rd(PLATE_PICTURES + who);
    for (int n = 0; n < 4; n++)
        if ((rd(FILE_MAIDENS + file_starts()) >> n & 1) == 0) obj.picture[maidens[n]] = 0;
    for (int x = 0x10; x < 0x40; x++) obj.x_page[x]--;
    if (third_hero_ready) file_page_third_starts();
    layers.x_high[0]++;
    menu_goes_to(FILE_PAGE);
}
