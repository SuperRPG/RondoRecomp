/* The log of a play session: logs/RondoRecomp_<date>_<time>.log in the profile folder (locate.h),
 * a file for each start, the newest 10 kept. All that goes to stderr is in it, each line with the
 * clock time and the seconds since the start; the player's home folder is written as ~
 * (%USERPROFILE% on Windows). A crash writes its report there; a log without an "exit:" line at
 * its end is of a game that crashed or was stopped. */
#pragma once

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __GNUC__
#define LOG_PRINTF __attribute__((format(printf, 1, 2)))
#else
#define LOG_PRINTF
#endif

/* Starts it (dir: the profile folder, ending in a separator), with the lines on the program and the PC.
 * From the main thread: the one the crash reports and the watchdog are about. */
void log_start(const char *dir);
/* The log's last line and the end of it: stderr is what it was before. Without a call, the program's exit does it. */
void log_end(const char *how);
/* the file ("" without one) */
const char *log_file(void);
/* a word never to be written (an account's name): "(hidden)" stands in its place */
void log_hide(const char *word);
void log_line(const char *fmt, ...) LOG_PRINTF;

/* the window, its display and what draws in it; then only what changed, once it has settled */
void log_display(SDL_Window *win, SDL_Renderer *ren);
void log_audio(SDL_AudioStream *audio);
void log_gamepad(SDL_JoystickID id, bool came);
/* The settings, as settings.ini has them (settings_text): those that aren't `defaults`, or with
 * `before`, the changes since. The account and the discs' places are left out. */
void log_settings(const char *defaults, const char *before, const char *now);
/* Where the player is: written when it changes, and in a crash's report. `detail` comes along with it, a change of
 * that alone writes nothing. */
void log_where(const char *where, const char *detail);

/* What the main thread is at, for the frame times and the watchdog. */
typedef enum LogStage { LOG_EVENTS, LOG_GAME, LOG_SOUND, LOG_PICTURE, LOG_PRESENT, LOG_WAIT, LOG_ASIDE, LOG_STAGES } LogStage;
/* LOG_ASIDE: a file dialog, a message box: may take as long as it likes */
void log_stage(LogStage s);
/* A frame is done: every 30 s a line on them, and one at once on each that took over 100 ms. late: over 1.5 frame
 * times after the last; dry: the sound had run out. */
void log_frame(bool late, bool dry);
