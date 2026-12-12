/* Subtitle tests (tools/frontend/subtitles.c), without a disc: subtitle_test [--list]
 *
 * Each sound with subtitles is played through on paper (how far it is, stepped a frame at a
 * time): its lines come in order, each once, long enough to read, in letters the font has, and
 * only on the Japanese disc.
 */
#include <stdio.h>
#include <string.h>

#include "subtitles.h"

static Pce pce;
static int failures;

#define CHECK(cond, ...)                                     \
    do {                                                     \
        if (!(cond)) {                                       \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);      \
            printf(__VA_ARGS__);                             \
            printf("\n");                                    \
            failures++;                                      \
        }                                                    \
    } while (0)

static bool list;

/* the sound at `t` seconds: a voice streamed from `sector`, or audio track `track` */
static void at(int sector, int track, double t)
{
    memset(&pce.snd, 0, sizeof pce.snd);
    memset(&pce.cdda, 0, sizeof pce.cdda);
    if (sector) {
        pce.cd_base[0] = 3665;
        pce.snd.ad_playing = pce.snd.ad_stream = true;
        pce.snd.ad_rate = 14;
        pce.snd.ad_len = 400 * 2048;
        uint32_t done = (uint32_t)(t * 8000);
        pce.snd.ad_left = pce.snd.ad_len - done;
        pce.snd.ad_stream_lba = 3665 + sector + (int)(done / 2048);
    } else {
        pce.disc.n_tracks = 1;
        pce.disc.tracks[0] = (DiscTrack){.number = track, .lba = 1000, .sectors = 20000};
        pce.cdda.playing = true;
        pce.cdda.start_lba = 1000;
        pce.cdda.end_lba = 21000;
        pce.cdda.pos = 1000 * 588 + (int64_t)(t * 44100);
    }
}

static void play(const char *name, int sector, int track, int want)
{
    const char *seen[64] = {0}, *was = NULL;
    int n = 0;
    double since = 0;
    bool above;
    float fade;
    if (list) printf("%s\n", name);
    for (double t = 0; t < 125; t += 1 / 59.826) {
        at(sector, track, t);
        CHECK(!subtitles_line(&pce, false, &above, &fade), "%s: a line on the English disc at %.1f s", name, t);
        const char *l = subtitles_line(&pce, true, &above, &fade);
        CHECK(!l || (fade >= 0 && fade <= 1), "%s: fade %f", name, fade);
        if (l == was) continue;
        if (was) {
            double up = t - since;
            CHECK(up > 0.65 && up > (double)strlen(was) / 30, "%s: \"%s\" is up for %.2f s", name, was, up);
            if (list) printf("  %5.2f s  %4.1f letters/s  %s\n", up, (double)strlen(was) / up, was);
        }
        if (l) {
            for (int i = 0; i < n; i++) CHECK(seen[i] != l, "%s: \"%s\" comes twice", name, l);
            for (const char *c = l; *c; c++) CHECK(*c >= 32 && *c < 127, "%s: a letter the font lacks in \"%s\"", name, l);
            CHECK(strlen(l) <= 90, "%s: \"%s\" is too long", name, l);
            if (n < 64) seen[n++] = l;
        }
        was = l;
        since = t;
    }
    CHECK(n == want, "%s: %d lines, not %d", name, n, want);
}

int main(int argc, char **argv)
{
    list = argc > 1 && !strcmp(argv[1], "--list");
    play("opening", 0, 3, 10);
    play("Dracula and Annette", 0, 19, 24);
    play("ending, Richter", 0, 20, 21);
    play("ending, Maria", 0, 21, 15);
    play("Maria, by Richter", 0x2257, 0, 13);
    play("Tera, by Richter", 0x24BE, 0, 8);
    play("Tera, by Maria", 0x2402, 0, 10);
    play("Iris, by Richter", 0x215A, 0, 13);
    play("Iris, by Maria", 0x20C8, 0, 13);
    play("Annette, by Richter", 0x1F51, 0, 22);
    play("Annette, by Maria", 0x1E71, 0, 19);
    play("a stage's music", 0, 7, 0);
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("subtitles: all checks passed\n");
    return 0;
}
