/* See game.h. */
#include "game.h"

#include <stdio.h>
#include <string.h>

bool game_stage(const Pce *p, char *out, int cap)
{
    int step = p->wram[RONDO_STEP] & 0x3F;
    /* steps 1, 3, $0D and $0F have no areas (there is no Stage 0', 1', 6' or 7') */
    if (step > 0x10 || step == 1 || step == 3 || step == 0x0D || step == 0x0F) return false;
    if (step == 0x10) snprintf(out, (size_t)cap, "Final stage");
    else snprintf(out, (size_t)cap, "Stage %d%s", step / 2, step & 1 ? "'" : "");
    return true;
}

void game_watch_reset(GameWatch *w, const Pce *p)
{
    memset(w, 0, sizeof *w);
    w->last_state = game_state(p);
    w->last_health = p->wram[RONDO_HEALTH];
    w->last_lives = p->wram[RONDO_LIVES];
    w->last_hearts = p->wram[RONDO_HEARTS];
}

static bool menu_state(uint8_t s) { return s <= RONDO_SAVE_MENU || s == 0x08; }

/* Whether the game is counting a value down (game.h, GameTally): it went down more than 12
 * times in the last second; over once it has been quiet for 3 seconds, or the state changes. */
static bool tally_running(GameTally *t, bool state_changed, bool dropped, uint64_t frame)
{
    if (state_changed) {
        t->running = false;
        memset(t->drops, 0, sizeof t->drops);
    }
    t->drops[frame % 60] = dropped;
    t->quiet_frames = dropped ? 0 : t->quiet_frames + 1;
    int drops = 0;
    for (int i = 0; i < 60; i++) drops += t->drops[i];
    if (drops > 12) t->running = true;
    else if (t->running && t->quiet_frames > 180) t->running = false;
    return t->running;
}

void game_apply_cheats(Pce *p, const GameCheats *c, GameWatch *w)
{
    uint8_t s = game_state(p);
    uint8_t *ram = p->wram;
    bool state_changed = s != w->last_state;

    /* Health: undo any loss while playing (the game's own refills still work, and a new
     * area or character keeps the maximum the game sets), except while the game counts it
     * down at a stage's end, which would otherwise never finish. */
    if (c->health) {
        bool dropped = s == RONDO_PLAYING && w->last_state == RONDO_PLAYING && ram[RONDO_HEALTH] < w->last_health;
        if (!tally_running(&w->health_tally, state_changed, dropped, p->frame) && dropped)
            ram[RONDO_HEALTH] = w->last_health;
    }

    /* Lives: undo any loss outside the title and menus. */
    if (c->lives && !menu_state(s) && !menu_state(w->last_state) && ram[RONDO_LIVES] < w->last_lives)
        ram[RONDO_LIVES] = w->last_lives;

    /* Hearts: 99 while playing, except while the game counts them down at a stage's end. */
    if (c->hearts) {
        bool dropped = s == RONDO_PLAYING && ram[RONDO_HEARTS] < w->last_hearts;
        if (!tally_running(&w->hearts_tally, state_changed, dropped, p->frame) && s == RONDO_PLAYING &&
            ram[RONDO_HEARTS] != 0x99)
            ram[RONDO_HEARTS] = 0x99;
    }

    /* Maria: unlocked in the save record while playing (so the game's own player change
     * offers her, and a save keeps it); played from every stage load, the Prologue too,
     * by setting the character whenever a stage may be loading */
    bool loading = s != RONDO_PLAYING || ram[RONDO_SUB] == 0x00;
    if (c->maria_unlocked && s == RONDO_PLAYING) ram[RONDO_UNLOCKS] |= 0x01;
    if (c->play_maria) {
        if (loading) ram[RONDO_CHARACTER] = 1;
        w->maria_forced = true;
    } else if (w->maria_forced && loading) {
        ram[RONDO_CHARACTER] = 0;
        w->maria_forced = false;
    }

    w->last_state = s;
    w->last_health = ram[RONDO_HEALTH];
    w->last_lives = ram[RONDO_LIVES];
    w->last_hearts = ram[RONDO_HEARTS];
}

bool game_run_tapped(GameWatch *w, uint8_t pad)
{
    enum { TAP = 12, AGAIN = 12 };             /* frames: the longest tap, and the longest pause after it */
    uint8_t way = pad & (PAD_LEFT | PAD_RIGHT);
    if (way == (PAD_LEFT | PAD_RIGHT)) way = 0;
    if (way == 0) {
        if (w->tap_held != 0) w->tap_wait = w->tap_held <= TAP ? AGAIN : 0;
        else if (w->tap_wait != 0) w->tap_wait--;
        w->tap_held = 0;
        w->tap_runs = false;
    } else if (w->tap_held == 0 || way != w->tap_way) {
        w->tap_runs = w->tap_wait != 0 && way == w->tap_way;
        w->tap_way = way;
        w->tap_held = 1;
        w->tap_wait = 0;
    } else if (w->tap_held <= TAP) {
        w->tap_held++;
    }
    return w->tap_runs;
}

/* SotN: Richter walks at 1.25 and runs at 2.3 pixels a frame. */
static int run_speed(int walk) { return walk * 46 / 25; }

void game_apply_run(Pce *p, bool held, GameWatch *w)
{
    uint8_t *ram = p->wram;
    if (game_state(p) != RONDO_PLAYING) { w->run_from = 0; return; }
    int v = (int16_t)(ram[RONDO_PLAYER_VX_LO] | ram[RONDO_PLAYER_VX_HI] << 8);
    int mag = v < 0 ? -v : v;
    bool forward = v != 0 && (v < 0) == (ram[RONDO_PLAYER_FACING] != 0);
    bool maria = ram[RONDO_CHARACTER] == 1;
    int walk = maria ? 0x160 : 0x140, jump = maria ? 0x160 : 0x150;   /* 8.8 px a frame */
    int to = -1;
    if (held && forward && (mag == walk || mag == jump)) {
        w->run_from = mag;
        to = run_speed(mag);
    } else if (!held && w->run_from && mag == run_speed(w->run_from)) {
        to = w->run_from;                  /* let go: back to the game's own speed */
        w->run_from = 0;
    } else if (mag == 0) {
        w->run_from = 0;
    }
    if (to >= 0) {
        int nv = v < 0 ? -to : to;
        ram[RONDO_PLAYER_VX_LO] = (uint8_t)nv;
        ram[RONDO_PLAYER_VX_HI] = (uint8_t)(nv >> 8);
        mag = to;
    }
    /* legs to match: the walk cycle's frame timer counts down 6..1; take an extra step
     * off it on 5 frames out of 6 (never past 1, where the game moves to the next frame) */
    if (w->run_from == walk && mag == run_speed(walk) && ram[RONDO_PLAYER_ANIM_TIMER] > 1 && p->frame % 6)
        ram[RONDO_PLAYER_ANIM_TIMER]--;
}

/* The game's save file: "DRACULA X", 0x90 bytes, two players' records 0x30 apart ($27 is the
 * one in use, bit 7: none). A record: 00 the unlocks byte ($1F40), 01-14 the areas visited and
 * cleared ($1F43-$1F56), 1D-1E the continue count ($1F41-$1F42), 1F-21 the total score (BCD). */
const char *game_save_progress(Pce *p)
{
    static const uint8_t NAME[12] = {0x58, 0x20, 'D', 'R', 'A', 'C', 'U', 'L', 'A', ' ', 'X', ' '};
    const uint8_t *r = p->wram;
    if (!game_playing(p) || r[RONDO_SUB] != 0x01) return "Only while playing a stage.";
    if (r[0x27] & 0x80) return "No save file in use.";
    uint8_t buf[0x90];
    int done = 0;
    if (bram_read(p, NAME, buf, sizeof buf, 0, &done) || done != (int)sizeof buf) return "The game's save file was not found.";
    int x = r[0x27] ? 0x30 : 0x00;
    /* the score ($96-$97, BCD) added to the total, 999999 at most */
    int carry = 0;
    for (int k = 0; k < 3; k++) {
        int a = k < 2 ? r[0x96 + k] : 0, b = buf[x + 0x1F + k];
        int lo = (a & 0x0F) + (b & 0x0F) + carry, hi;
        carry = lo > 9;
        if (carry) lo -= 10;
        hi = (a >> 4) + (b >> 4) + carry;
        carry = hi > 9;
        if (carry) hi -= 10;
        buf[x + 0x1F + k] = (uint8_t)(hi << 4 | lo);
    }
    if (carry) buf[x + 0x1F] = buf[x + 0x20] = buf[x + 0x21] = 0x99;
    buf[x + 0x00] = r[0x1F40];
    buf[x + 0x1D] = r[0x1F41];
    buf[x + 0x1E] = r[0x1F42];
    memcpy(&buf[x + 0x01], &r[0x1F43], 0x14);
    if (bram_write(p, NAME, buf, sizeof buf, 0)) return "Writing the save file failed.";
    return NULL;
}

/* Maria, thrown by a hit that holds her, lands on a floor marked as a ledge: her two routines for
 * it (bank $6D, $B5F7 and $B601) set her fall speed and play her landing's sound by a JSR, as
 * Richter's do, but the JSR's address is the first routine's own, so it calls itself without end
 * and the game freezes. The sound's routine is the one the BRA after the JSR goes to (Richter's
 * plays it twice, by a JSR and a BRA to it), so the JSR is sent there. Found in the decompilation
 * github.com/jeff-strutb/rondoofblood (MariaHurtHeldLanding). */
void game_fixes(Pce *p)
{
    enum { AT = 0x15F7, LEN = 10 };   /* LDA #2, STA $2E30, JSR $B5F7, BRA sound: 10 bytes, twice */
    uint8_t *bank = p->page[0x6D];
    if (!bank) return;
    for (int k = 0; k < 2; k++) {
        uint8_t *c = bank + AT + k * LEN;
        if (c[0] != 0xA9 || c[1] != 0x02 || c[2] != 0x8D || c[3] != 0x30 || c[4] != 0x2E || c[5] != 0x20 || c[6] != 0xF7 ||
            c[7] != 0xB5 || c[8] != 0x80)
            continue;
        int to = 0xA000 + AT + k * LEN + LEN + (int8_t)c[9];
        pce_patch(p, 0x6D, AT + k * LEN + 6, (uint8_t[2]){(uint8_t)to, (uint8_t)(to >> 8)}, 2);
    }
}
