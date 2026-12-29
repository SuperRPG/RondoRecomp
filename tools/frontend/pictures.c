/* See pictures.h. */
#include "pictures.h"

#include "game.h"

enum { SCRIPT = 0x7E };                              /* work RAM: where the script's next command is */
enum { SCENES = 0x6B };                              /* the bank the scenes' programs are loaded into, for $8000 on */

/* A scene's script: where it starts, or the table by hero that says where; and the table of how long each command is.
 * Command 0 puts up a picture. */
typedef struct { uint8_t scene; uint16_t start, by_hero, lengths; } Script;
enum { TITLE_ALONE = 0x9192 };                       /* the opening's last part, where RUN leads too */
static const Script SCRIPTS[] = {
    {STORY_TITLE, TITLE_ALONE, 0, 0x87F0}, {STORY_OPENING, 0x8F98, 0, 0x87F0}, {STORY_PROLOGUE, 0x8AA3, 0, 0x8030},
    {STORY_MARIA, 0x8383, 0, 0x8038}, {STORY_TERA, 0, 0x802D, 0x8042}, {STORY_IRIS, 0, 0x8031, 0x8046},
    {STORY_ANNETTE, 0, 0x802D, 0x8042}, {STORY_CAPTIVE, 0x838D, 0, 0x8030}, {STORY_CAPTIVE, 0x838D, 0, 0x8038},
    {STORY_CAPTIVE, 0x838D, 0, 0x8042}, {STORY_CAPTIVE, 0x838D, 0, 0x8046},
    {STORY_ENDING, 0x8E8A, 0, 0x8043}, {STORY_ENDING_MARIA, 0x8D9C, 0, 0x8043},
};
enum { SHOWS_PICTURE = 0, FIRST_ARGUMENT = 3, MOST_COMMANDS = 600 };

static int byte_at(const Pce *p, uint16_t at)
{
    const uint8_t *page = at >> 13 == 4 || at >> 13 == 5 ? p->page[SCENES + (at >> 13) - 4] : NULL;
    return page ? page[at & 0x1FFF] : 0;
}

/* Goes through the commands that are done; false if they don't lead to the next one (another program is in memory). */
static bool walk(const Pce *p, const Script *s, int *picture, int *put_up)
{
    uint16_t next = (uint16_t)(p->wram[SCRIPT] | p->wram[SCRIPT + 1] << 8), at = s->start;
    if (s->by_hero) {
        uint16_t entry = (uint16_t)(s->by_hero + 2 * (p->wram[RONDO_CHARACTER] & 1));
        at = (uint16_t)(byte_at(p, entry) | byte_at(p, (uint16_t)(entry + 1)) << 8);
    }
    *picture = *put_up = 0;
    for (int n = 0; at < next && n < MOST_COMMANDS; n++) {
        int command = byte_at(p, at), length = byte_at(p, (uint16_t)(s->lengths + command));
        if (length < FIRST_ARGUMENT) return false;
        if (command == SHOWS_PICTURE) {
            *picture = s->scene << 8 | byte_at(p, (uint16_t)(at + FIRST_ARGUMENT));
            *put_up = byte_at(p, (uint16_t)(at + 1)) | byte_at(p, (uint16_t)(at + 2)) << 8;
        }
        at = (uint16_t)(at + length);
    }
    return at == next;
}

static int scene_now(const Pce *p)
{
    enum { STAGE = 0x81, STAGE_2 = 4, STAGE_3_OTHER = 7, STAGE_4_OTHER = 9, LAST_STAGE = 0x10, SHIP = 0x8A };
    switch (game_state(p)) {
    case RONDO_OPENING: return STORY_OPENING;
    case RONDO_TITLE:
    case RONDO_CINEMATIC: return STORY_PROLOGUE;
    case RONDO_SCENE: break;
    default: return 0;
    }
    switch (p->wram[STAGE]) {
    case STAGE_2: return STORY_MARIA;
    case STAGE_3_OTHER: return STORY_TERA;
    case STAGE_4_OTHER: return STORY_IRIS;
    case SHIP: return STORY_CAPTIVE;
    case LAST_STAGE: return STORY_ENDING;
    default: return STORY_ANNETTE;
    }
}

/* The picture, and for how many frames it has been up. */
static int picture_since(const Pce *p, int *frames)
{
    enum { CLOCK = 0x7A };
    int scene = scene_now(p), picture, put_up = 0;
    if (scene == STORY_ENDING && p->wram[RONDO_CHARACTER]) scene = STORY_ENDING_MARIA;
    for (size_t i = 0; scene && i < sizeof SCRIPTS / sizeof SCRIPTS[0]; i++) {
        const Script *s = &SCRIPTS[i];
        if ((s->scene == scene || (s->scene == STORY_TITLE && scene == STORY_OPENING)) && walk(p, s, &picture, &put_up)) {
            *frames = (int16_t)((p->wram[CLOCK] | p->wram[CLOCK + 1] << 8) - put_up);
            return picture;
        }
    }
    return 0;
}

int pictures_now(const Pce *p)
{
    int frames;
    return picture_since(p, &frames);
}

/* ---- their sides ---- */

/* The map is 64 cells wide, two screens, and as many high. A picture is on one of its screens, or runs over several.
 * What the others hold beside it is often a leftover of another picture. */
typedef enum {
    PLAIN,        /* the scene's backdrop: the figures stand on one color, or it is a panel on black */
    ALONE,        /* the same, and what the game keeps ready past its screen isn't shown */
    MIRRORED,     /* a painting: mirrored at both sides, fading to black, as a level's rooms (Room sides) */
    LIGHT,        /* the same, but for the pillar of light in its middle */
    EDGE_ON,      /* the color each line ends with goes on */
    SLEEVE,       /* the hand on the sword: the arm goes on into the dark */
    WALL,         /* a wall: its pattern goes on */
    KNIGHTS,      /* along the row of knights */
    CART,         /* the trees and the meadow around the cart, and the window with Richter at home in it */
    TOWN,         /* the burning town, one and a half screens wide: all of it at once, if it fits */
    FLAMES,       /* a screen of flames, and one that has the face with the flames at both sides */
    WHIP, BALL,   /* the speeding lines with the whip, and with its ball */
    TWO_SCREENS,  /* the map's two screens, and at both ends what it ends with */
    TWO_ALONE,    /* the same, and nothing past them */
    SLIDING,      /* from one of the map's screens to the next; standing still, one alone */
    BONES,        /* Richter among the skeletons: half a big one, whose other half is its mirror image */
} Kind;
typedef struct { uint16_t picture; uint8_t kind; } Treated;
static const Treated TREATED[] = {
    /* the opening: the church, the chapel, the coffin, the knights, its lid, Dracula in the light, his castle, the title */
    {0x102, MIRRORED}, {0x103, MIRRORED}, {0x104, MIRRORED}, {0x105, KNIGHTS}, {0x106, SLEEVE}, {0x107, MIRRORED}, {0x108, EDGE_ON}, {0x109, MIRRORED}, {0x10A, MIRRORED},
    /* the prologue: the map, home and cart, the castle, the graveyard, Annette, the town, Richter in flames, the whip,
     * its ball, the headless skeleton, the others, the light */
    {0x204, MIRRORED}, {0x20C, CART}, {0x210, MIRRORED}, {0x211, MIRRORED}, {0x207, EDGE_ON}, {0x212, TOWN}, {0x213, FLAMES}, {0x202, WHIP},
    {0x203, BALL}, {0x209, TWO_SCREENS}, {0x20F, BONES}, {0x20E, MIRRORED},
    /* the heroes with a hand up */
    {0x408, ALONE}, {0x409, ALONE},
    /* Tera at the altar; Iris at the bed; Dracula behind Richter; Annette's cell, and Dracula coming to her */
    {0x400, WALL}, {0x401, WALL}, {0x500, MIRRORED}, {0x501, MIRRORED}, {0x402, SLIDING}, {0x403, SLIDING}, {0x300, LIGHT},
    {0x602, TWO_ALONE}, {0x700, MIRRORED}, {0x707, SLIDING},
    /* Maria with Annette, in frames */
    {0x60A, EDGE_ON}, {0x60B, EDGE_ON}, {0x60C, EDGE_ON}, {0x60E, EDGE_ON}, {0x60F, EDGE_ON}, {0x610, EDGE_ON},
    /* the endings: the throne, Dracula, the tower, the castle, the cliff */
    {0x800, MIRRORED}, {0x801, MIRRORED}, {0x808, MIRRORED}, {0x809, MIRRORED}, {0x80A, MIRRORED},
    {0x900, MIRRORED}, {0x901, MIRRORED}, {0x904, MIRRORED}, {0x905, MIRRORED},
};

static struct { Kind kind; int side; bool mirrors; int opened; bool wings; } shown;

enum { SCREEN = 32, MAP = 64, NOTHING = VDC_SIDE_NONE };

static int between(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

/* The map's cell for a column (counted on past the map's sides) and a row of its upper or lower screens. */
static uint16_t cell(const uint16_t *map, int scroll, int column, int row, int low)
{
    const uint16_t *up = &map[(row & 31) * MAP], *down = &map[((row & 31) + SCREEN) * MAP], *own = low ? down : up;
    int along = column + (low ? SCREEN : 0);         /* the pictures that go on in the lower screens, a screen further */
    switch (shown.kind) {
    case KNIGHTS:
        /* (three of them, again and again; the tall one holds his sword the other way every other time) */
        return along >= MAP && along < MAP + 16 ? down[along - SCREEN] : up[along & (MAP - 1)];
    case WHIP:
        return along < 0 || along >= MAP + SCREEN ? down[MAP - 2 + (along & 1)] : along < SCREEN ? up[along] : down[along - SCREEN];
    case BALL:
        if (!low) return own[column & (MAP - 1)];
        /* fall through */
    case TWO_SCREENS:
        return own[column < 0 ? column & 1 : column >= MAP ? MAP - 2 + (column & 1) : column];
    case BONES:
    case TWO_ALONE: return column < 0 || column >= MAP ? NOTHING : own[column];
    case SLIDING: {
        int from = scroll >> 8 << 5;
        return !(scroll & 255) || column < from || column >= from + 2 * SCREEN ? NOTHING : own[column & (MAP - 1)];
    }
    case FLAMES: return own[column & (SCREEN - 1)];
    case WALL: return own[column < 0 ? column & 7 : column >= SCREEN ? SCREEN - 8 + (column & 7) : column];
    case CART: return low || (row > 11 && row < 21) ? NOTHING : own[column & (MAP - 1)];      /* (the cart between trees and meadow) */
    case TOWN: return column < 0 || column >= SCREEN + 16 ? NOTHING : own[column];
    default: return NOTHING;
    }
}

static bool beside(const Vdc *d, int line, int scroll, int map_y, VdcSideLine *out)
{
    static uint16_t cells[(256 + 2 * VDC_WIDE_MAX) / 8 + 2];
    scroll &= MAP * 8 - 1;
    int at = scroll - shown.side;                    /* the map's column (a pixel) at the picture's left */
    out->from = 0;
    out->to = 256;
    out->end_left = 0;
    out->end_right = 256;
    out->past = VDC_PAST_NONE;
    Kind kind = shown.kind;
    switch (kind) {
    case ALONE: out->past = VDC_PAST_BACKDROP; break;
    case LIGHT: out->turn = 48;
        /* fall through */
    case MIRRORED:
        out->past = shown.mirrors && shown.opened > 0 ? VDC_PAST_MIRROR : VDC_PAST_BLACK;
        out->fade = shown.opened;
        break;
    case EDGE_ON: out->past = VDC_PAST_EDGE; break;
    case SLEEVE: {
        enum { FROM = 25, TO = 124, GONE_BY = 96 };              /* its lines on the map; pixels */
        out->past = map_y >= FROM && map_y < TO ? VDC_PAST_EDGE : VDC_PAST_BLACK;
        out->fade = GONE_BY;
        break;
    }
    case BONES:
        out->end_left = -scroll;
        out->end_right = 256 + VDC_WIDE_MAX;
        out->past = VDC_PAST_MIRROR;
        break;
    case TOWN: {
        enum { TOWN_WIDE = 384, GOES = TOWN_WIDE - 256 };
        int wide = 256 + 2 * shown.side, over = TOWN_WIDE - wide;
        at = over > 0 ? between(scroll, 0, GOES) * over / GOES : over / 2;
        out->from = out->to = 0;
        out->end_left = -shown.side - at;
        out->end_right = out->end_left + TOWN_WIDE;
        out->past = shown.mirrors ? VDC_PAST_MIRROR : VDC_PAST_BLACK;
        break;
    }
    case CART:
        if (map_y >= SCREEN * 8) out->past = VDC_PAST_BLACK;
        break;
    default: break;
    }
    int first = at >> 3;
    for (int i = 0; i < (int)(sizeof cells / sizeof cells[0]); i++) cells[i] = cell(d->vram, scroll, first + i, map_y >> 3, map_y >= SCREEN * 8);
    out->cells = cells;
    out->n = (int)(sizeof cells / sizeof cells[0]);
    out->x = -shown.side - (at & 7);
    out->row = map_y & 7;
    return true;
}

bool pictures_wide(const Pce *p, int side, bool mirrors, bool *sprites_beside)
{
    enum { LOGO = 0, WIDE_64 = 1 };
    uint8_t state = game_state(p);
    bool story = state == LOGO || state == RONDO_OPENING || state == RONDO_CINEMATIC || state == RONDO_SCENE;
    int frames = 0, picture = state == LOGO ? 0 : picture_since(p, &frames);
    if (state == RONDO_TITLE && picture) story = true;       /* (the prologue as a demo) */
    if (side <= 0 || !story) return false;
    bool two_by_two = (p->vdc.reg[9] >> 4 & 3) == WIDE_64 && (p->vdc.reg[9] & 0x40);
    shown.side = side;
    shown.mirrors = mirrors;
    shown.kind = state == LOGO ? EDGE_ON : PLAIN;
    for (size_t i = 0; i < sizeof TREATED / sizeof TREATED[0]; i++)
        if (TREATED[i].picture == picture) shown.kind = (Kind)TREATED[i].kind;
    if (!two_by_two && shown.kind != EDGE_ON) shown.kind = PLAIN;
    /* the dark in front of Dracula's castle opens to both sides, a pixel a frame: on past the game's screen */
    enum { TITLE = 0x10A, OPEN = 0x40 + 0x68 + 4, DRACULA = 0x108 };
    bool opening = picture == TITLE && (p->wram[SCRIPT] | p->wram[SCRIPT + 1] << 8) < TITLE_ALONE;
    shown.opened = opening ? between(frames - OPEN, 0, side) : side;
    shown.wings = picture == DRACULA;
    *sprites_beside = shown.kind != MIRRORED && shown.kind != LIGHT && shown.kind != EDGE_ON && shown.kind != SLEEVE && shown.kind != ALONE;
    vdc_set_side_source(beside);
    return true;
}

/* Dracula leaves as a bat whose wings end where the game's screen does: their tips, thinner and thinner. */
void pictures_after_frame(Pce *p)
{
    enum { TIP = 48, WHOLE = 30 };
    static int whole[2];                             /* how high a wing is at the screen's edge */
    Vdc *d = &p->vdc;
    if (!shown.wings || d->fb_wide != shown.side || game_state(p) != RONDO_OPENING) return;
    const uint8_t *sprites = vdc_sprite_pixels();
    for (int right = 0; right < 2; right++) {
        int edge = shown.side + (right ? 255 : 0), top = -1, bottom = -1;
        for (int y = 0; y < d->fb_h; y++) {
            if (!sprites[y * PCE_FB_MAX_W + edge] || (d->fb[y * PCE_FB_MAX_W + edge] & 0xFFFFFF)) continue;
            if (top < 0) top = y;
            bottom = y;
        }
        if (top < 0) continue;
        if (top > 0 || whole[right] < bottom + 1) whole[right] = bottom + 1 - top;
        int high = whole[right], tip = TIP * (high < WHOLE ? high : WHOLE) / WHOLE;
        for (int y = top; y <= bottom; y++) {
            int up = bottom + 1 - y, out = tip * up * up / (high * high);
            for (int k = 1; k <= out && k <= shown.side; k++) d->fb[y * PCE_FB_MAX_W + (right ? edge + k : edge - k)] = 0xFF000000u;
        }
    }
}
