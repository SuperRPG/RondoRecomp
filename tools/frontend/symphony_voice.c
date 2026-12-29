/* Symphony's heroes speak: their own voices, as symphony_disc.c took them from the player's disc, where this game's
 * Richter has something to say, and for the moves they have brought along. See symphony.h.
 *
 * Who says what when is as in their own game: a grunt with every other blow or throw, by chance; a shout for the leaps
 * and kicks that have one; a cry when hit, by how it hits them. They are mixed over the game's sound, as loud as its own
 * voices are, and nothing of the game knows of them: it only doesn't play its Richter's. */
#include <stdlib.h>                  /* (these first: the game's names for its RAM are common words) */
#include <string.h>

#include "symphony_kept.h"
#include "symphony_moves.h"

static struct {
    SymphonyKeptVoices kept;
    int16_t *samples;                /* NULL: the hero has none, and this game's Richter speaks for them */
} voices[SY_HEROES];

/* what is heard now */
static struct {
    const int16_t *from;             /* NULL: nothing */
    uint32_t n;
    uint64_t at, step;               /* samples, in 2^32nds */
    int matters;
} now;

/* ---- the file ---- */

void symphony_voices_load(int who, FILE *f)
{
    SymphonyKeptVoices k;
    int16_t *s = NULL;
    bool ok = f && fread(&k, sizeof k, 1, f) == 1 && !memcmp(k.magic, SYMPHONY_VOICES_MAGIC, sizeof k.magic) && k.samples > 0 &&
              k.samples <= SYMPHONY_VOICES_ROOM && (s = malloc(k.samples * sizeof *s)) && fread(s, sizeof *s, k.samples, f) == k.samples;
    for (int n = 0; ok && n < SYMPHONY_VOICES; n++)
        ok = (uint64_t)k.voice[n].at + k.voice[n].n <= k.samples && k.voice[n].rate <= SYMPHONY_FASTEST_VOICE &&
             (k.voice[n].n == 0 || k.voice[n].rate > 0);
    if (!ok) {
        free(s);
        s = NULL;
    }
    now.from = NULL;
    free(voices[who].samples);
    voices[who].samples = s;
    if (s) voices[who].kept = k;
}

bool symphony_speaks(int who) { return voices[who].samples != NULL; }

/* ---- */

/* One at a time: what matters less doesn't cut off what matters more. */
static int matters(int what) { return what == SV_DEATH ? 2 : what <= SV_ATTACK_D ? 0 : 1; }

static bool says(int who, int what)
{
    if (!voices[who].samples || voices[who].kept.voice[what].n == 0) return false;
    if (now.from && matters(what) < now.matters) return true;
    now.from = voices[who].samples + voices[who].kept.voice[what].at;
    now.n = voices[who].kept.voice[what].n;
    now.at = 0;
    now.step = ((uint64_t)voices[who].kept.voice[what].rate << 32) / SYMPHONY_VOICE_RATE;
    now.matters = matters(what);
    return true;
}

/* One of so many. (The game's own dice are left alone: what happens in it must not depend on this.) */
static int one_of(int n)
{
    static uint32_t dice = 1;
    dice = dice * 1664525u + 1013904223u;
    return (int)((dice >> 16) % (unsigned)n);
}

void sy_says(int what) { says(sy_who, what); }

/* With a blow or a throw. */
static bool grunts(int who)
{
    int n = one_of(who == SY_ALUCARD ? 8 : 6);
    if (n < (who == SY_ALUCARD ? 4 : 3)) says(who, SV_ATTACK_A + n);
    return true;
}
void sy_grunts(void) { grunts(sy_who); }

/* ---- where this game's Richter speaks ---- */

static bool is_hurt(int who)
{
    u8 was = state_before[HERO];
    if (who == SY_ALUCARD) return says(who, SV_HURT_A + one_of(2));
    if (was == CROUCHES || was == LANDS) return says(who, SV_HURT_B);
    return says(who, who == SY_MARIA && (was == JUMPS || was == FALLS) ? SV_HURT_C : SV_HURT_A);
}

static bool is_thrown(int who)
{
    enum { THROWN_HARD = 9 };                                /* hero_hurt.c */
    bool hard = obj.step[HERO] == THROWN_HARD;
    return says(who, who == SY_ALUCARD && !hard ? SV_HURT_C + one_of(2) : SV_THROWN);
}

static bool crashes(int who)
{
    enum { CROSS = 3, HOLY_WATER };
    int what = game.subweapon == HOLY_WATER ? SV_CRASH_WATER : game.subweapon == CROSS ? SV_CRASH_CROSS : SV_CRASH;
    return says(who, what) || says(who, SV_CRASH) || says(who, SV_ATTACK_D);
}

bool symphony_guest_says(int who, u8 what)
{
    if (who < 0 || who >= SY_HEROES || !voices[who].samples) return false;
    switch (what) {
    case SAYS_NOTHING: return grunts(who);
    case SAYS_CURSED: return says(who, SV_CURSED);
    case SAYS_HURT: return is_hurt(who);
    case SAYS_THROWN: return is_thrown(who);
    case SAYS_DEAD: return says(who, SV_DEATH);
    case SAYS_CRASH: return crashes(who);
    case SAYS_HERE: return says(who, SV_CRASH) || says(who, SV_ATTACK_D);
    }
    return false;
}

/* ---- the sound ---- */

void symphony_quiet(void) { now.from = NULL; }

void symphony_voice_mix(int16_t *out, int frames)
{
    enum { GAIN = 64 };                                      /* of 256: so they are as loud as the game's own voices */
    for (int i = 0; i < frames && now.from; i++, now.at += now.step) {
        uint32_t n = (uint32_t)(now.at >> 32), part = (uint32_t)now.at >> 17;
        if (n + 1 >= now.n) {
            now.from = NULL;
            break;
        }
        int a = now.from[n], b = now.from[n + 1], v = (a + (b - a) * (int)part / 0x8000) * GAIN / 256;
        for (int side = 0; side < 2; side++) {
            int s = out[2 * i + side] + v;
            out[2 * i + side] = (int16_t)(s < -32768 ? -32768 : s > 32767 ? 32767 : s);
        }
    }
}
