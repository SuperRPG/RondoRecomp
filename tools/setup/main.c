/* RondoRecomp Setup (command line): gets the game ready to play from the player's own disc image.
 *
 * usage: rondo_setup <disc.zip | disc.7z | disc.cue | disc.chd | folder | game.wad | WUP folder>
 *                    [--keys FILE] [--out DIR] [--allow-unknown]
 *        rondo_setup --rebuild [--out DIR]       (the disc installed already: checked, the game put in place again)
 *        rondo_setup --update [--check]          (the latest release from GitHub: install.c)
 *        rondo_setup --prepare [--game=DISC] [--done=FILE]   (RecompLauncher's setup step: prepare)
 *
 *   1. import    read the zip (or a .cue, or a folder with the unzipped image: its .cue files,
 *                subfolders too), find a CUE sheet whose files are all present; or a .chd,
 *                checked and copied in as it is (chd.c); or a Virtual Console
 *                release, decrypted with the key the player supplies (vc.c)
 *   2. identify  PC Engine CD signature + boot-sector fingerprint (refuses unknown discs
 *                unless --allow-unknown)
 *   3. extract   to DIR/game (staged in DIR/game.tmp, renamed only after the check passes)
 *   4. the game  rondo.exe (rondo) comes with the release, next to Setup: it goes to DIR where
 *                that is another folder (the AppImage, the macOS app), and gets the player's
 *                own icon on Windows. What the versions that built it on the player's PC left in
 *                DIR is removed (their compiler: 200 MB).
 *
 * Default: DIR = folder of this program (programs.h: rondo_home_dir).
 */
#include <SDL3/SDL.h>
#ifndef SETUP_GUI
#include <SDL3/SDL_main.h>
#endif
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pce/discid.h"
#include "../frontend/programs.h"
#include "chd.h"
#include "../frontend/child.h"
#include "portable.h"
#include "setup.h"
#include "tracks.h"
#include "vc.h"
#include "zip.h"

#define SETUP_VERSION RONDO_VERSION

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <sys/stat.h>
#include <sys/xattr.h>
#else
#include <sys/stat.h>
#endif

/* ---- output hooks (stdout for the command line; the GUI installs its own) ------------- */

static void cli_line(const char *line) { fputs(line, stdout); }
static void cli_progress(const char *what, int pct)
{
    printf("\r    %s %3d%%", what, pct);
    if (pct >= 100) printf("\n");
    fflush(stdout);
}
void (*setup_line_hook)(const char *text) = cli_line;
void (*setup_progress_hook)(const char *what, int pct) = cli_progress;

void say(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    setup_line_hook(buf);
}

#define MAX_FILES 128
#define READY "Getting the game ready"      /* put_game's progress */

char g_err[512];

static bool ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && SDL_strcasecmp(s + a - b, suffix) == 0;
}

void join(char *out, size_t n, const char *a, const char *b)
{
    size_t l = strlen(a);
    bool sep = l && (a[l - 1] == '/' || a[l - 1] == '\\');
    const char *native = strchr(a, '\\') ? "\\" : "/";   /* match the base path's separators */
    snprintf(out, n, "%s%s%s", a, (l && !sep) ? native : "", b);
}

static void dirname_of(char *out, size_t n, const char *path)
{
    snprintf(out, n, "%s", path);
    char *s = strrchr(out, '/'), *b = strrchr(out, '\\');
    if (b > s) s = b;
    if (s) s[1] = 0; else out[0] = 0;
}

static const char *basename_of(const char *path)
{
    const char *s = strrchr(path, '/'), *b = strrchr(path, '\\');
    if (b > s) s = b;
    return s ? s + 1 : path;
}

/* Absolute path with native separators, so child processes resolve it reliably. */
static void absolute(char *path, size_t n)
{
#ifdef _WIN32
    char full[1024];
    if (_fullpath(full, path, sizeof full)) snprintf(path, n, "%s", full);
    for (char *c = path; *c; c++) if (*c == '/') *c = '\\';
#else
    (void)path; (void)n;
#endif
}

/* ---- file system helpers ------------------------------------------------------ */

static SDL_EnumerationResult SDLCALL remove_visit(void *ctx, const char *dir, const char *name)
{
    (void)ctx;
    char path[1024];
    join(path, sizeof path, dir, name);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_EnumerateDirectory(path, remove_visit, NULL);
    SDL_RemovePath(path);
    return SDL_ENUM_CONTINUE;
}

void remove_tree(const char *path)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info)) return;
    if (info.type == SDL_PATHTYPE_DIRECTORY) SDL_EnumerateDirectory(path, remove_visit, NULL);
    SDL_RemovePath(path);
}

bool make_dirs_for(const char *file)
{
    char dir[1024];
    dirname_of(dir, sizeof dir, file);
    return !dir[0] || SDL_CreateDirectory(dir);
}

/* ---- CUE sheets ---------------------------------------------------------------- */

/* Collect the file names a CUE sheet references (FILE "name" TYPE). */
static int cue_files(const char *text, char names[][512], int max)
{
    int n = 0;
    const char *p = text;
    while (*p && n < max) {
        const char *line = p;
        while (*p && *p != '\n') p++;
        const char *end = p;
        if (*p) p++;
        while (line < end && isspace((unsigned char)*line)) line++;
        if (end - line < 5 || SDL_strncasecmp(line, "FILE", 4) || !isspace((unsigned char)line[4])) continue;
        line += 4;
        while (line < end && isspace((unsigned char)*line)) line++;
        const char *s = line, *e;
        if (*s == '"') {
            s++;
            e = s;
            while (e < end && *e != '"') e++;
        } else {
            e = s;
            while (e < end && !isspace((unsigned char)*e)) e++;
        }
        size_t len = (size_t)(e - s);
        if (len == 0 || len >= 512) continue;
        memcpy(names[n], s, len);
        names[n][len] = 0;
        for (char *c = names[n]; *c; c++) if (*c == '\\') *c = '/';
        n++;
    }
    return n;
}

/* ---- import --------------------------------------------------------------------- */

static void progress(void *ctx, uint64_t done, uint64_t total)
{
    static int last = -1;
    int pct = total ? (int)(done * 100 / total) : 100;
    if (pct != last && (pct % 10 == 0 || pct == 100)) {
        setup_progress_hook((const char *)ctx, pct);
        last = pct;
    }
    if (done == total) last = -1;
}

/* Extract one candidate CUE (and its files) from the zip into `stage`; returns the staged cue path. */
static bool import_zip_cue(Zip *z, const ZipEntry *cue, const char *stage, char *cue_out, size_t cue_out_len)
{
    char *text = zip_read_text(z, cue, 1 << 16, g_err, sizeof g_err);
    if (!text) return false;
    static char names[MAX_FILES][512];
    int n = cue_files(text, names, MAX_FILES);
    char cdir[512];
    dirname_of(cdir, sizeof cdir, cue->name);
    const ZipEntry *files[MAX_FILES];
    for (int i = 0; i < n; i++) {
        char full[1100];
        snprintf(full, sizeof full, "%s%s", cdir, names[i]);
        files[i] = zip_find(z, full);
        if (!files[i]) {
            snprintf(g_err, sizeof g_err, "%s refers to \"%s\", which is not in the zip", cue->name, names[i]);
            free(text);
            return false;
        }
    }
    if (n == 0) { snprintf(g_err, sizeof g_err, "%s lists no track files", cue->name); free(text); return false; }

    remove_tree(stage);
    if (!SDL_CreateDirectory(stage)) { snprintf(g_err, sizeof g_err, "cannot create %s", stage); free(text); return false; }
    join(cue_out, cue_out_len, stage, basename_of(cue->name));
    FILE *f = fopen(cue_out, "wb");
    if (!f || fwrite(text, 1, strlen(text), f) != strlen(text)) {
        if (f) fclose(f);
        snprintf(g_err, sizeof g_err, "cannot write %s", cue_out);
        free(text);
        return false;
    }
    fclose(f);
    free(text);
    for (int i = 0; i < n; i++) {
        char dest[1100];
        join(dest, sizeof dest, stage, names[i]);
        if (!make_dirs_for(dest)) { snprintf(g_err, sizeof g_err, "cannot create folder for %s", dest); return false; }
        if (!zip_extract(z, files[i], dest, progress, (void *)names[i], g_err, sizeof g_err)) return false;
    }
    return true;
}

static bool import_cue(const char *cue_path, const char *stage, char *cue_out, size_t cue_out_len)
{
    size_t len = 0;
    char *text = SDL_LoadFile(cue_path, &len);
    if (!text) { snprintf(g_err, sizeof g_err, "cannot read %s", cue_path); return false; }
    static char names[MAX_FILES][512];
    int n = cue_files(text, names, MAX_FILES);
    SDL_free(text);
    char cdir[1024];
    dirname_of(cdir, sizeof cdir, cue_path);
    remove_tree(stage);
    if (!SDL_CreateDirectory(stage)) { snprintf(g_err, sizeof g_err, "cannot create %s", stage); return false; }
    join(cue_out, cue_out_len, stage, basename_of(cue_path));
    if (!SDL_CopyFile(cue_path, cue_out)) { snprintf(g_err, sizeof g_err, "cannot copy %s", cue_path); return false; }
    for (int i = 0; i < n; i++) {
        char src[1100], dest[1100];
        join(src, sizeof src, cdir, names[i]);
        join(dest, sizeof dest, stage, names[i]);
        say("    %s\n", names[i]);
        if (!make_dirs_for(dest) || !SDL_CopyFile(src, dest)) {
            snprintf(g_err, sizeof g_err, "cannot copy %s", src);
            return false;
        }
    }
    return true;
}

/* ---- the game's program ------------------------------------------------------------ */

#ifdef _WIN32
static const char *const libraries[] = {"SDL3.dll", "libiconv-2.dll"};
#elif defined(__APPLE__)
static const char *const libraries[] = {"libSDL3.0.dylib"};
#else
static const char *const libraries[] = {"libSDL3.so.0"};
#endif

/* A file of the release into DIR, if it isn't there itself: a program running now gives way (install.c). */
static bool put_file(const char *from, const char *out, const char *name)
{
    char to[1100], fresh[1200], a[1100], b[1100];
    join(to, sizeof to, out, name);
    snprintf(a, sizeof a, "%s", from);
    snprintf(b, sizeof b, "%s", to);
    absolute(a, sizeof a);
    absolute(b, sizeof b);
    if (!SDL_strcasecmp(a, b)) return true;
    snprintf(fresh, sizeof fresh, "%s.new", to);
    if (!SDL_CopyFile(from, fresh)) {
        snprintf(g_err, sizeof g_err, "cannot copy %s: %s", from, SDL_GetError());
        return false;
    }
#ifndef _WIN32
    chmod(fresh, 0755);
#endif
#ifdef __APPLE__
    removexattr(fresh, "com.apple.quarantine", 0);   /* (the player has allowed the app it comes from) */
#endif
    return setup_replace(out, fresh, to);
}

#ifdef _WIN32
/* The player's own icon for rondo.exe: icon.ico, else icon.png, next to Setup (RondoRecomp
 * ships none: no game artwork is included), put into the program as Windows keeps icons: the
 * images, and a group that lists them. A PNG is taken as it is. Windows only: on Linux the
 * launcher or Steam gives the game its picture. Without an icon, or with one that isn't good,
 * the program stays as it is. */
static void put_icon(const char *out)
{
    enum { MAX_IMAGES = 32, HEAD = 6, IN_FILE = 16, IN_GROUP = 14 };
    char path[1100], exe[1100], made[1100];
    const char *name = "icon.ico";
    size_t len = 0;
    join(path, sizeof path, out, name);
    uint8_t *data = SDL_LoadFile(path, &len);
    if (!data) {
        join(path, sizeof path, out, name = "icon.png");
        data = SDL_LoadFile(path, &len);
    }
    if (!data) return;

    uint8_t group[HEAD + MAX_IMAGES * IN_GROUP] = {0, 0, 1, 0};
    struct { const uint8_t *data; DWORD len; } image[MAX_IMAGES];
    int n = 0;
    const char *wrong = NULL;
    if (len > 24 && !memcmp(data, "\x89PNG", 4)) {
        uint32_t w = (uint32_t)data[16] << 24 | data[17] << 16 | data[18] << 8 | data[19];
        uint32_t h = (uint32_t)data[20] << 24 | data[21] << 16 | data[22] << 8 | data[23];
        if (w == 0 || h == 0 || w > 256 || h > 256) wrong = "must be at most 256 x 256 pixels";
        uint8_t entry[12] = {(uint8_t)w, (uint8_t)h, 0, 0, 1, 0, 32, 0,
                             (uint8_t)len, (uint8_t)(len >> 8), (uint8_t)(len >> 16), (uint8_t)(len >> 24)};
        memcpy(group + HEAD, entry, sizeof entry);
        image[n].data = data;
        image[n++].len = (DWORD)len;
    } else if (len > HEAD && !memcmp(data, group, 4)) {
        int count = data[4] | data[5] << 8;
        for (int i = 0; i < count && n < MAX_IMAGES && HEAD + (size_t)(i + 1) * IN_FILE <= len; i++) {
            const uint8_t *e = data + HEAD + i * IN_FILE;
            uint32_t size = e[8] | e[9] << 8 | e[10] << 16 | (uint32_t)e[11] << 24, at = e[12] | e[13] << 8 | e[14] << 16 | (uint32_t)e[15] << 24;
            if (at > len || size > len - at || !size) continue;
            memcpy(group + HEAD + n * IN_GROUP, e, 12);
            image[n].data = data + at;
            image[n++].len = size;
        }
    }
    if (!n) wrong = "is not an icon or a PNG image";
    group[4] = (uint8_t)n;
    for (int i = 0; i < n; i++) group[HEAD + i * IN_GROUP + 12] = (uint8_t)(i + 1);

    join(exe, sizeof exe, out, GAME_PROGRAM);
    snprintf(made, sizeof made, "%s.new", exe);
    bool ok = false;
    if (!wrong && SDL_CopyFile(exe, made)) {
        wchar_t *w = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", made, strlen(made) + 1);
        HANDLE h = w ? BeginUpdateResourceW(w, FALSE) : NULL;
        ok = h != NULL;
        for (int i = 0; ok && i < n; i++)
            ok = UpdateResourceW(h, MAKEINTRESOURCEW(3), MAKEINTRESOURCEW(i + 1), 0, (void *)image[i].data, image[i].len);     /* RT_ICON */
        ok = ok && UpdateResourceW(h, MAKEINTRESOURCEW(14), MAKEINTRESOURCEW(1), 0, group, (DWORD)(HEAD + n * IN_GROUP));       /* RT_GROUP_ICON */
        if (h) ok = EndUpdateResourceW(h, !ok) && ok;
        SDL_free(w);
        if (ok) ok = setup_replace(out, made, exe);
        else SDL_RemovePath(made);
        if (!ok) wrong = "could not be put into it";
    }
    SDL_free(data);
    if (ok) say("  " GAME_PROGRAM " has your icon (%s)\n", name);
    else say("  %s %s; " GAME_PROGRAM " keeps the icon it has\n", name, wrong ? wrong : "could not be put into it");
}
#endif

/* What the versions that built the game on the player's PC left in DIR: their compiler, their
 * sources and what came of them. */
static void remove_the_builder(const char *out)
{
    static const char *const left[][2] = {          /* what goes, if this is there */
        {"sdk", "sdk/sources.txt"}, {"zig", "zig/lib/std/std.zig"}, {"build/gen", "build/gen"}, {"build/obj", "build/obj"},
        {"build/zig", "build/zig"}, {"build/zig-cache", "build/zig-cache"}, {"build/objects.txt", "build/objects.txt"},
        {"build/rondo.rc", "build/rondo.rc"}, {"build/rondo.res", "build/rondo.res"}, {"build/icon.ico", "build/icon.ico"},
        {"misses.txt", "misses.txt"}};
    for (size_t i = 0; i < SDL_arraysize(left); i++) {
        char path[1100], sign[1100];
        join(path, sizeof path, out, left[i][0]);
        join(sign, sizeof sign, out, left[i][1]);
        if (SDL_GetPathInfo(sign, NULL)) remove_tree(path);
    }
}

/* The game's program in DIR, ready to start. */
static bool put_game(const char *out)
{
    char from[1100], stamp[1100], mine[1100];
    rondo_program(from, sizeof from, GAME_PROGRAM);
    if (!SDL_GetPathInfo(from, NULL)) {
        snprintf(g_err, sizeof g_err, "%s is missing. Unzip the whole release again (all of its files) and run Setup from there.", from);
        return false;
    }
    setup_progress_hook(READY, 0);
    if (!put_file(from, out, GAME_PROGRAM)) return false;
    for (size_t i = 0; i < SDL_arraysize(libraries); i++) {
#ifdef __APPLE__
        join(from, sizeof from, rondo_tools_dir(), rondo_app() ? "../Frameworks/" : "");
        snprintf(from + strlen(from), sizeof from - strlen(from), "%s", libraries[i]);
#else
        join(from, sizeof from, rondo_tools_dir(), libraries[i]);
#endif
        if (SDL_GetPathInfo(from, NULL) && !put_file(from, out, libraries[i])) return false;
    }
#ifdef _WIN32
    put_icon(out);
#endif
    remove_the_builder(out);
    /* Which version's it is: the AppImage puts it there again when it is another one's. The
     * AppImage's version.txt (its version and a fingerprint of its contents, tools/linux/
     * build.sh) is copied, so a new build of the same version counts as another. */
    join(stamp, sizeof stamp, out, "build/version.txt");
    make_dirs_for(stamp);
    join(mine, sizeof mine, rondo_tools_dir(), "version.txt");
    size_t len = 0;
    void *text = SDL_LoadFile(mine, &len);
    if (text) SDL_SaveFile(stamp, text, len);
    else SDL_SaveFile(stamp, RONDO_VERSION "\n", strlen(RONDO_VERSION "\n"));
    SDL_free(text);
    setup_progress_hook(READY, 100);
    return true;
}

/* ---- languages ------------------------------------------------------------------ */

/* Each disc is kept in game/en or game/ja, by the language of its text, so a player can
 * install both and switch in the game's menu. */
static const char *lang_dir(DiscLanguage l) { return l == DISC_LANG_JA ? "ja" : "en"; }
static const char *lang_name(DiscLanguage l)
{
    return l == DISC_LANG_JA ? "the Japanese original" : "the English patch (fan translation)";
}

/* The disc installed in game/<sub>, if there is one: its .cue, or its .chd (a .chd is kept
 * as it is). */
static bool installed_cue(const char *game, const char *sub, char *out, size_t n)
{
    char dir[1100];
    join(dir, sizeof dir, game, sub);
    bool ok = false;
    for (int pass = 0; pass < 2 && !ok; pass++) {
        int count = 0;
        char **cues = SDL_GlobDirectory(dir, pass ? "*.chd" : "*.cue", SDL_GLOB_CASEINSENSITIVE, &count);
        for (int i = 0; cues && i < count && !ok; i++) {
            if (strchr(cues[i], '/') || strchr(cues[i], '\\')) continue;     /* this folder only */
            join(out, n, dir, cues[i]);
            ok = true;
        }
        SDL_free(cues);
    }
    return ok;
}

typedef struct { const char *from, *to; bool ok; } MoveCtx;

static SDL_EnumerationResult SDLCALL move_visit(void *userdata, const char *dir, const char *name)
{
    MoveCtx *m = userdata;
    char src[1100], dst[1100];
    join(src, sizeof src, dir, name);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(src, &info) || info.type != SDL_PATHTYPE_FILE) return SDL_ENUM_CONTINUE;
    join(dst, sizeof dst, m->to, name);
    if (!SDL_RenamePath(src, dst)) m->ok = false;
    return SDL_ENUM_CONTINUE;
}

/* Setup up to 0.6 extracted its one disc straight into game/: move those files into the
 * disc's language folder, so a second language can be added next to it. */
static bool migrate_single_disc(const char *game)
{
    char cue[1200];
    if (!installed_cue(game, "", cue, sizeof cue)) return true;
    DiscLanguage l = discid_language(cue);
    if (l == DISC_LANG_UNKNOWN) l = DISC_LANG_EN;
    char to[1100];
    join(to, sizeof to, game, lang_dir(l));
    remove_tree(to);
    if (!SDL_CreateDirectory(to)) return false;
    MoveCtx m = {game, to, true};
    SDL_EnumerateDirectory(game, move_visit, &m);
    say("  moved the %s disc installed earlier to %s\n", l == DISC_LANG_JA ? "Japanese" : "English", to);
    return m.ok;
}

/* a disc that is installed: the English one, else the Japanese one */
static bool any_disc(const char *game, char *out, size_t n)
{
    return installed_cue(game, "en", out, n) || installed_cue(game, "ja", out, n) || installed_cue(game, "", out, n);
}

/* ---- main --------------------------------------------------------------------- */

/* A Virtual Console release (vc.c) rather than a disc image: a .wad or a .7z, or a zip or
 * folder with a WUP or .wad and no .cue */
static bool virtual_console(const char *input)
{
    if (ends_with(input, ".wad") || ends_with(input, ".7z")) return true;
    SDL_PathInfo info;
    bool dir = SDL_GetPathInfo(input, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
    if (!dir && !ends_with(input, ".zip")) return false;
    bool cue = false;
    if (dir) {
        int count = 0;
        char **files = SDL_GlobDirectory(input, "*.cue", SDL_GLOB_CASEINSENSITIVE, &count);
        cue = files && count > 0;
        SDL_free(files);
        if (!cue) {   /* (the pattern is matched against the whole relative path: subfolders too) */
            files = SDL_GlobDirectory(input, NULL, 0, &count);
            for (int i = 0; files && i < count && !cue; i++) cue = ends_with(files[i], ".cue");
            SDL_free(files);
        }
    } else {
        Zip z;
        char err[256];
        if (!zip_open(&z, input, err, sizeof err)) return false;
        for (int i = 0; i < z.n && !cue; i++) cue = ends_with(z.entries[i].name, ".cue");
        zip_close(&z);
    }
    return !cue && vc_detect(input);
}

static const char *failed_step;   /* what the last failure was doing (prepare) */

static int fail(const char *step)
{
    failed_step = step;
    say("\nSetup failed while %s:\n  %s\n", step, g_err);
    return 1;
}

/* ---- RecompLauncher's setup step ------------------------------------------------- */

/* Its lines (github.com/elripalda/RecompLauncher-SDK, docs/guide.md): "progress 0.42 Copying your disc",
 * over the whole setup */
static void prepare_progress(const char *what, int pct)
{
    static int last = -1;
    int from = 0, to = 95;                       /* the disc: unpacked, checked, copied */
    if (!strcmp(what, READY)) { from = 95; to = 99; }
    else what = "Copying your disc";             /* (named for each of its files) */
    int whole = from + (to - from) * (pct < 0 ? 0 : pct > 100 ? 100 : pct) / 100;
    if (whole <= last) return;
    last = whole;
    printf("progress %.2f %s\n", whole / 100.0, what);
    fflush(stdout);
}

int setup_main(int argc, char **argv);

static bool same_file_text(const char *path, const char *text)
{
    char *t = SDL_LoadFile(path, NULL);
    bool same = t && !strcmp(t, text);
    SDL_free(t);
    return same;
}

/* --prepare [--game=DISC] [--done=FILE], which recomplauncher.json gives RecompLauncher to run
 * before the game's first start and after each new release: nothing is asked, and how far it is
 * goes to stdout. A disc installed already is not read again (build/disc.txt: which file it
 * came from), and a game this version got ready is left as it is. Without --game the disc
 * installed earlier is used. FILE is made once the game is ready, and is gone until then. */
static int prepare(char *program, const char *disc, const char *done)
{
    char home[1024], path[1100], mine_path[1100], from_path[1100], from[1400] = "", cue[1200];
    snprintf(home, sizeof home, "%s", rondo_home_dir());
    absolute(home, sizeof home);
    if (done) SDL_RemovePath(done);
    setup_progress_hook = prepare_progress;

    char game[1100];
    join(game, sizeof game, home, "game");
    bool installed = any_disc(game, cue, sizeof cue);
    join(from_path, sizeof from_path, home, "build/disc.txt");
    if (disc) {
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(disc, &info)) {
            printf("wrong-input game It isn't there any more: %s\n", disc);
            return 1;
        }
        snprintf(from, sizeof from, "%s\n%llu %lld\n", disc, (unsigned long long)info.size, (long long)info.modify_time);
        if (installed && !same_file_text(from_path, from)) installed = false;   /* another disc */
    } else if (!installed) {
        printf("wrong-input game Pick your copy of the game: none is set up yet.\n");
        return 1;
    }

    /* the version whose game it is (put_game's stamp) */
    join(mine_path, sizeof mine_path, rondo_tools_dir(), "version.txt");
    char *mine = SDL_LoadFile(mine_path, NULL);
    join(path, sizeof path, home, "build/version.txt");
    bool ready = installed && same_file_text(path, mine ? mine : RONDO_VERSION "\n");
    SDL_free(mine);
    join(path, sizeof path, home, GAME_PROGRAM);
    ready = ready && SDL_GetPathInfo(path, NULL);
    if (ready) {
        printf("progress 1 Already set up\n");
    } else {
        join(path, sizeof path, home, "build/version.txt");
        SDL_RemovePath(path);                    /* (one cut short is not this version's) */
        char *args[] = {program, installed ? "--rebuild" : (char *)disc, NULL};
        int r = setup_main(2, args);
        if (r != 0) {
            const char *s = failed_step ? failed_step : "";
            if (!installed && (!strcmp(s, "importing") || !strcmp(s, "opening the zip") || !strcmp(s, "checking the disc")))
                printf("wrong-input game %s\n", g_err);
            return r;
        }
        if (disc) SDL_SaveFile(from_path, from, strlen(from));
        printf("progress 1 Ready\n");
    }
    if (done && (!make_dirs_for(done) || !SDL_SaveFile(done, RONDO_VERSION "\n", strlen(RONDO_VERSION "\n")))) {
        fprintf(stderr, "cannot write %s\n", done);
        return 1;
    }
    return 0;
}

int setup_main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--prepare")) {
        const char *disc = NULL, *done = NULL;
        for (int i = 2; i < argc; i++) {
            if (!strncmp(argv[i], "--game=", 7)) disc = argv[i] + 7;
            else if (!strncmp(argv[i], "--done=", 7)) done = argv[i] + 7;
        }
        return prepare(argv[0], disc, done);
    }
    const char *input = NULL, *out_arg = NULL, *portable_arg = NULL;
    bool allow_unknown = false, rebuild = false, update = false, check = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--out") && i + 1 < argc) out_arg = argv[++i];
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) vc_keys_file = argv[++i];
        else if (!strcmp(argv[i], "--allow-unknown")) allow_unknown = true;
        else if (!strcmp(argv[i], "--rebuild")) rebuild = true;
        else if (!strcmp(argv[i], "--update")) update = true;
        else if (!strcmp(argv[i], "--check")) check = true;
        else if (!strcmp(argv[i], "--portable") && i + 1 < argc) portable_arg = argv[++i];
        else input = argv[i];
    }
    if (update) {
        char dir[1024];
        snprintf(dir, sizeof dir, "%s", out_arg ? out_arg : rondo_home_dir());
        absolute(dir, sizeof dir);
        return setup_update(dir, check);
    }
    if (portable_arg && (!strcmp(portable_arg, "on") || !strcmp(portable_arg, "off"))) {
        /* portable.h: the user folder next to the game, the settings and saves copied over */
        bool on = !strcmp(portable_arg, "on");
        say("RondoRecomp Setup " SETUP_VERSION " (portable mode %s)\n", on ? "on" : "off");
        if (on ? portable_enable(true) : portable_disable()) return 0;
        return fail(on ? "turning portable mode on" : "turning portable mode off");
    }
    if (!input && !rebuild) {
        fprintf(stderr, "usage: rondo_setup <disc.zip | disc.7z | disc.cue | disc.chd | folder | game.wad | WUP folder> [--keys FILE]\n"
                        "                   [--out DIR] [--allow-unknown]\n       rondo_setup --rebuild [--out DIR]\n"
                        "       rondo_setup --update [--check] [--out DIR]\n       rondo_setup --portable on|off\n"
                        "       rondo_setup --prepare [--game=DISC] [--done=FILE]\n");
        return 2;
    }
    char out[1024], stage[1100], game[1100], cue[1100];
    snprintf(out, sizeof out, "%s", out_arg ? out_arg : rondo_home_dir());
    SDL_CreateDirectory(out);
    absolute(out, sizeof out);
    join(stage, sizeof stage, out, "game.tmp");
    join(game, sizeof game, out, "game");

    char game_cue[1200] = "";
    DiscKind kind = DISC_INVALID;
    uint64_t fp = 0;

    if (rebuild) {
        say("RondoRecomp Setup " SETUP_VERSION "\n\n[1/3] Using the disc in %s\n", game);
        if (!migrate_single_disc(game)) { snprintf(g_err, sizeof g_err, "cannot rearrange %s", game); return fail("getting the game ready"); }
        if (!any_disc(game, game_cue, sizeof game_cue)) { snprintf(g_err, sizeof g_err, "no extracted disc in %s; run Setup with your zip first", game); return fail("getting the game ready"); }
        say("\n[2/3] Checking the disc\n");
        kind = discid_identify(game_cue, &fp);
        if (kind == DISC_INVALID) { snprintf(g_err, sizeof g_err, "%s is not a readable PC Engine CD image", game_cue); return fail("checking the disc"); }
        say("  %s (fingerprint %016llX)\n", kind == DISC_RONDO ? "Castlevania: Rondo of Blood" : "unknown release",
               (unsigned long long)fp);
        /* (a disc installed by a Setup that took its audio tracks as they were) */
        for (int i = 0; i < 2; i++) {
            char installed[1200];
            if (installed_cue(game, i ? "ja" : "en", installed, sizeof installed) && ends_with(installed, ".cue") && !tracks_to_cd_audio(installed))
                say("  %s\n", g_err);
        }
    } else {
        say("RondoRecomp Setup " SETUP_VERSION "\n\n[1/3] Importing %s\n", input);
        SDL_PathInfo info;
        bool vc = virtual_console(input);
        if (vc) {
            bool need_key = false;
            if (!vc_import(input, stage, cue, sizeof cue, &need_key)) {
                remove_tree(stage);
                fail("importing");
                return need_key ? 4 : 1;   /* 4: Setup's window asks for the key file */
            }
            kind = discid_identify(cue, &fp);
        } else if (ends_with(input, ".zip")) {
            Zip z;
            if (!zip_open(&z, input, g_err, sizeof g_err)) return fail("opening the zip");
            int cues = 0;
            for (int i = 0; i < z.n && kind != DISC_RONDO; i++) {
                if (!ends_with(z.entries[i].name, ".cue")) continue;
                cues++;
                say("  found %s\n", z.entries[i].name);
                if (!import_zip_cue(&z, &z.entries[i], stage, cue, sizeof cue)) { say("  skipped: %s\n", g_err); continue; }
                kind = discid_identify(cue, &fp);
                if (kind == DISC_PCE_UNKNOWN && allow_unknown) break;
                if (kind != DISC_RONDO) say("  skipped: not a recognized Rondo of Blood disc\n");
            }
            zip_close(&z);
            if (!cues) { snprintf(g_err, sizeof g_err, "the zip contains no .cue file"); remove_tree(stage); return fail("importing"); }
        } else if (ends_with(input, ".cue")) {
            if (!import_cue(input, stage, cue, sizeof cue)) { remove_tree(stage); return fail("importing"); }
            kind = discid_identify(cue, &fp);
        } else if (ends_with(input, ".chd")) {
            /* identified before the rest of it is checked */
            kind = chd_identify(input, &fp);
            if (kind == DISC_INVALID) return fail("importing");
            if (kind == DISC_RONDO || allow_unknown) {
                if (!chd_install(input, stage, cue, sizeof cue)) { remove_tree(stage); return fail("importing"); }
                kind = discid_identify(cue, &fp);
            }
        } else if (SDL_GetPathInfo(input, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
            /* the unzipped image: its .cue files (subfolders too), each checked where it is
             * before anything is copied; then its .chd files, if no .cue is the game */
            int count = 0, n_cues = 0;
            char **files = SDL_GlobDirectory(input, NULL, 0, &count);   /* the whole tree ("*" stops at a folder) */
            char found[1100] = "";
            bool found_chd = false;
            for (int pass = 0; pass < 2; pass++) {
                for (int i = 0; files && i < count && kind != DISC_RONDO; i++) {
                    if (!ends_with(files[i], pass ? ".chd" : ".cue")) continue;
                    n_cues++;
                    char path[1100];
                    join(path, sizeof path, input, files[i]);
                    say("  found %s\n", files[i]);
                    DiscKind k = pass ? chd_identify(path, &fp) : discid_identify(path, &fp);
                    if (k == DISC_RONDO || (k == DISC_PCE_UNKNOWN && allow_unknown && !found[0])) {
                        snprintf(found, sizeof found, "%s", path);
                        found_chd = pass;
                        kind = k;
                    } else {
                        say("  skipped: %s\n", k == DISC_PCE_UNKNOWN ? "not a recognized Rondo of Blood disc"
                                               : pass ? g_err : "not a readable PC Engine CD image (are its track files next to it?)");
                    }
                }
            }
            SDL_free(files);
            if (!n_cues) { snprintf(g_err, sizeof g_err, "no .cue or .chd file in %s", input); return fail("importing"); }
            if (found[0]) {
                if (!(found_chd ? chd_install(found, stage, cue, sizeof cue) : import_cue(found, stage, cue, sizeof cue))) {
                    remove_tree(stage);
                    return fail("importing");
                }
                kind = discid_identify(cue, &fp);
            }
        } else {
            snprintf(g_err, sizeof g_err, "expected a .zip, .7z, .cue, .chd or .wad file, or a folder");
            return fail("importing");
        }

        say("\n[2/3] Checking the disc\n");
        if (kind == DISC_INVALID || (kind == DISC_PCE_UNKNOWN && !allow_unknown)) {
            remove_tree(stage);
            snprintf(g_err, sizeof g_err, kind == DISC_INVALID
                     ? "no readable PC Engine CD image found"
                     : "this PC Engine CD is not a recognized Rondo of Blood release (fingerprint %016llX); "
                       "use --allow-unknown to try it anyway", (unsigned long long)fp);
            return fail("checking the disc");
        }
        if (ends_with(cue, ".cue") && !tracks_to_cd_audio(cue)) { remove_tree(stage); return fail("importing"); }
        DiscLanguage lang = discid_language(cue);
        if (lang == DISC_LANG_UNKNOWN) lang = DISC_LANG_EN;
        say("  %s, %s (fingerprint %016llX)\n", kind == DISC_RONDO ? "Castlevania: Rondo of Blood" : "unknown release",
            !vc ? lang_name(lang) : lang == DISC_LANG_JA ? "the Japanese original (from the Virtual Console)"
                                                        : "English (Konami's translation, from the Virtual Console)",
            (unsigned long long)fp);
        SDL_CreateDirectory(game);
        if (!migrate_single_disc(game)) {
            remove_tree(stage);
            snprintf(g_err, sizeof g_err, "cannot rearrange %s", game);
            return fail("extracting");
        }
        char dest[1200];
        join(dest, sizeof dest, game, lang_dir(lang));
        remove_tree(dest);
        if (!SDL_RenamePath(stage, dest)) {
            snprintf(g_err, sizeof g_err, "cannot move %s to %s: %s", stage, dest, SDL_GetError());
            return fail("extracting");
        }
        say("  extracted to %s\n", dest);
        char other[1200];
        DiscLanguage ol = lang == DISC_LANG_JA ? DISC_LANG_EN : DISC_LANG_JA;
        if (installed_cue(game, lang_dir(ol), other, sizeof other))
            say("  the %s disc installed earlier is kept: both languages are available (the game's menu,\n"
                "  Language)\n", ol == DISC_LANG_JA ? "Japanese" : "English");
        else
            say("  to have %s as well, run Setup again with that disc's zip\n", ol == DISC_LANG_JA ? "Japanese" : "English");
    }

    say("\n[3/3] Getting the game ready\n");
    if (!put_game(out)) return fail("getting the game ready");
    char done[1100];
    join(done, sizeof done, out, GAME_PROGRAM);
    say("\nDone: %s\n", done);
    return 0;
}

#ifndef SETUP_GUI
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);   /* keep progress and errors in order */
#ifdef __APPLE__
    rondo_mac_app();   /* in RondoRecomp.app: its folders (programs.h) */
#endif
    return setup_main(argc, argv);
}
#endif
