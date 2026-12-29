/* See tracks.h. */
#include "tracks.h"

#include <SDL3/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pce/disc.h"
#include "setup.h"

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"        /* the decoders' code is in tools/frontend/music_codecs.c */
#include "dr_flac.h"
#include "dr_mp3.h"
#include "dr_wav.h"

enum { CD_RATE = 44100, CD_FRAME = 4, PIECE = 4096 };        /* a frame: two 16-bit samples */

/* ---- one file ---- */

typedef struct Out {
    SDL_AudioStream *to_cd;
    SDL_IOStream *file;
    Sint64 bytes;
    bool ok;
} Out;

static void out_take(Out *o)
{
    static uint8_t b[PIECE * CD_FRAME];
    int n;
    while (o->ok && (n = SDL_GetAudioStreamData(o->to_cd, b, sizeof b)) > 0) {
        o->ok = SDL_WriteIO(o->file, b, (size_t)n) == (size_t)n;
        o->bytes += n;
    }
}

static bool out_open(Out *o, const char *path, int channels, int rate)
{
    SDL_AudioSpec from = {SDL_AUDIO_S16, channels, rate}, to = {SDL_AUDIO_S16LE, 2, CD_RATE};
    *o = (Out){.to_cd = SDL_CreateAudioStream(&from, &to), .file = SDL_IOFromFile(path, "wb")};
    o->ok = o->to_cd && o->file;
    return o->ok;
}

static void out_put(Out *o, const int16_t *samples, size_t frames, int channels)
{
    if (o->ok) o->ok = SDL_PutAudioStreamData(o->to_cd, samples, (int)(frames * (size_t)channels * 2));
    out_take(o);
}

/* The rest, then silence to the end of the last sector. */
static bool out_close(Out *o)
{
    if (o->to_cd) SDL_FlushAudioStream(o->to_cd);
    out_take(o);
    static const uint8_t zeros[DISC_AUDIO_SECTOR];
    size_t more = (size_t)((DISC_AUDIO_SECTOR - o->bytes % DISC_AUDIO_SECTOR) % DISC_AUDIO_SECTOR);
    if (o->ok && more) o->ok = SDL_WriteIO(o->file, zeros, more) == more;
    if (o->file && !SDL_CloseIO(o->file)) o->ok = false;
    SDL_DestroyAudioStream(o->to_cd);
    return o->ok && o->bytes > 0;
}

static bool decode(const uint8_t *d, size_t n, DiscAudio kind, const char *to)
{
    static int16_t s[PIECE * 8];
    Out o = {0};
    int ch = 0;
    size_t got;
    if (kind == DISC_AUDIO_MP3) {
        static drmp3 m;
        if (!drmp3_init_memory(&m, d, n, NULL)) return false;
        ch = (int)m.channels;
        if (out_open(&o, to, ch, (int)m.sampleRate))
            while ((got = (size_t)drmp3_read_pcm_frames_s16(&m, PIECE, s)) > 0) out_put(&o, s, got, ch);
        drmp3_uninit(&m);
    } else if (kind == DISC_AUDIO_FLAC) {
        drflac *f = drflac_open_memory(d, n, NULL);
        if (!f) return false;
        ch = f->channels;
        if (ch <= 8 && out_open(&o, to, ch, (int)f->sampleRate))
            while ((got = (size_t)drflac_read_pcm_frames_s16(f, PIECE, s)) > 0) out_put(&o, s, got, ch);
        drflac_close(f);
    } else if (kind == DISC_AUDIO_OGG) {
        int err;
        stb_vorbis *v = stb_vorbis_open_memory(d, (int)n, &err, NULL);
        if (!v) return false;
        stb_vorbis_info in = stb_vorbis_get_info(v);
        ch = in.channels;
        if (ch <= 8 && out_open(&o, to, ch, (int)in.sample_rate))
            while ((got = (size_t)stb_vorbis_get_samples_short_interleaved(v, ch, s, PIECE * ch)) > 0) out_put(&o, s, got, ch);
        stb_vorbis_close(v);
    } else if (kind == DISC_AUDIO_WAV) {
        drwav w;
        if (!drwav_init_memory(&w, d, n, NULL)) return false;
        ch = w.channels;
        if (ch <= 8 && out_open(&o, to, ch, (int)w.sampleRate))
            while ((got = (size_t)drwav_read_pcm_frames_s16(&w, PIECE, s)) > 0) out_put(&o, s, got, ch);
        drwav_uninit(&w);
    } else {                                                 /* CD audio, its bytes the other way round */
        ch = 2;
        if (out_open(&o, to, ch, CD_RATE))
            for (size_t at = 0; at + CD_FRAME <= n; at += got * CD_FRAME) {
                got = SDL_min((n - at) / CD_FRAME, (size_t)PIECE);
                for (size_t i = 0; i < got * 2; i++) s[i] = (int16_t)(d[at + i * 2] << 8 | d[at + i * 2 + 1]);
                out_put(&o, s, got, ch);
            }
    }
    return out_close(&o);
}

/* A WAV the game can play as it is. */
static bool wav_is_cd_audio(const uint8_t *d, size_t n)
{
    drwav w;
    if (!drwav_init_memory(&w, d, n, NULL)) return false;
    bool yes = w.translatedFormatTag == DR_WAVE_FORMAT_PCM && w.channels == 2 && w.sampleRate == CD_RATE && w.bitsPerSample == 16;
    drwav_uninit(&w);
    return yes;
}

/* How far apart neighboring samples are, read either way round: music is smooth only the right way. */
static bool is_swapped(const uint8_t *d, size_t n)
{
    double as_is = 0, swapped = 0;
    for (size_t at = 0; at + 6 <= n; at += CD_FRAME) {
        as_is += abs((int16_t)(d[at] | d[at + 1] << 8) - (int16_t)(d[at + 4] | d[at + 5] << 8));
        swapped += abs((int16_t)(d[at] << 8 | d[at + 1]) - (int16_t)(d[at + 4] << 8 | d[at + 5]));
    }
    return as_is > 4 * swapped;
}

/* ---- the cue sheet ---- */

/* A line's first word, and FILE's or TRACK's two values. */
typedef struct { char cmd[16], a[512], b[32]; } Words;

static const char *word(const char *s, const char *end, char *out, size_t n)
{
    while (s < end && isspace((unsigned char)*s)) s++;
    bool quoted = s < end && *s == '"';
    if (quoted) s++;
    size_t k = 0;
    while (s < end && (quoted ? *s != '"' : !isspace((unsigned char)*s))) {
        if (k + 1 < n) out[k++] = *s;
        s++;
    }
    out[k] = 0;
    return s < end && quoted ? s + 1 : s;
}

static Words words_of(const char *line, const char *end)
{
    Words w;
    line = word(line, end, w.cmd, sizeof w.cmd);
    line = word(line, end, w.a, sizeof w.a);
    word(line, end, w.b, sizeof w.b);
    return w;
}

static const char *line_end(const char *p)
{
    while (*p && *p != '\n') p++;
    return p;
}

/* No data track in the file whose line ends at `p`. */
static bool only_audio(const char *p)
{
    bool any = false;
    while (*p) {
        const char *s = p + (*p == '\n');
        p = line_end(s);
        Words w = words_of(s, p);
        if (!SDL_strcasecmp(w.cmd, "FILE")) break;
        if (SDL_strcasecmp(w.cmd, "TRACK")) continue;
        if (SDL_strcasecmp(w.b, "AUDIO")) return false;
        any = true;
    }
    return any;
}

/* The file's new line in `line`; false: it stays as it is. */
static bool track_file(const char *dir, const Words *w, char *line, size_t line_n, bool *failed)
{
    char path[1100], name[600], to[1100];
    join(path, sizeof path, dir, w->a);
    size_t n = 0;
    uint8_t *d = SDL_LoadFile(path, &n);
    if (!d) {
        snprintf(g_err, sizeof g_err, "cannot read the audio track %.400s", w->a);
        *failed = true;
        return false;
    }
    DiscAudio kind = disc_audio_kind(d, n, w->a, w->b);
    bool declared_wav = !SDL_strcasecmp(w->b, "WAVE"), change = false;
    if (kind == DISC_AUDIO_WAV && wav_is_cd_audio(d, n)) {
        if (!declared_wav) {
            snprintf(line, line_n, "FILE \"%s\" WAVE", w->a);
            change = true;
        }
    } else if (kind != DISC_AUDIO_PLAIN || is_swapped(d, n)) {
        if (kind == DISC_AUDIO_PLAIN) kind = DISC_AUDIO_SWAPPED;
        snprintf(name, sizeof name, "%s.cd.bin", w->a);
        join(to, sizeof to, dir, name);
        say("  %s: made into CD audio\n", w->a);
        if (decode(d, n, kind, to)) {
            snprintf(line, line_n, "FILE \"%s\" BINARY", name);
            change = true;
        } else {
            snprintf(g_err, sizeof g_err, "the audio track %.400s is damaged, or of an unknown kind", w->a);
            SDL_RemovePath(to);                              /* (what there is of it) */
            *failed = true;
        }
    }
    SDL_free(d);
    return change;
}

bool tracks_to_cd_audio(const char *cue)
{
    char *text = SDL_LoadFile(cue, NULL);
    if (!text) {
        snprintf(g_err, sizeof g_err, "cannot read %s", cue);
        return false;
    }
    char dir[1100];
    snprintf(dir, sizeof dir, "%s", cue);
    char *slash = strrchr(dir, '/'), *back = strrchr(dir, '\\');
    if (back > slash) slash = back;
    if (slash) *slash = 0;
    else snprintf(dir, sizeof dir, ".");

    size_t cap = strlen(text) * 2 + 65536, len = 0;
    char *sheet = SDL_malloc(cap);
    bool changed = false, failed = false;
    for (const char *p = text; sheet && *p && !failed;) {
        const char *end = line_end(p);
        char line[700];
        Words w = words_of(p, end);
        for (char *c = w.a; *c; c++) if (*c == '\\') *c = '/';
        if (!SDL_strcasecmp(w.cmd, "FILE") && only_audio(end) && track_file(dir, &w, line, sizeof line, &failed)) {
            len += (size_t)snprintf(sheet + len, cap - len, "%s\n", line);
            changed = true;
        } else {
            size_t n = (size_t)(end - p) + (*end == '\n');
            if (len + n >= cap) { failed = true; break; }
            memcpy(sheet + len, p, n);
            len += n;
        }
        p = end + (*end == '\n');
    }
    if (sheet && changed && !failed) {
        char fresh[1200];
        snprintf(fresh, sizeof fresh, "%s.new", cue);
        if (!SDL_SaveFile(fresh, sheet, len) || !SDL_RenamePath(fresh, cue)) {
            snprintf(g_err, sizeof g_err, "cannot write %s", cue);
            failed = true;
        }
    }
    SDL_free(sheet);
    SDL_free(text);
    return !failed;
}
