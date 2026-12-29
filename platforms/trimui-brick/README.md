# Trimui Brick (NextUI) port

Native build of **Castlevania: Rondo of Blood** (PC Engine CD), from
[gminustwo/RondoRecomp](https://github.com/gminustwo/RondoRecomp) v2.1, for the **Trimui Brick** handheld running
**NextUI**, packaged as a NextUI emulator pak, `RONDOR.pak` ("PC Engine CD Recomp"). The game is an ARM64 program
drawn by the Brick's GPU.

**No game data is included.** Since v2.0 the game's code is the decompilation in `decomp/`, part of the source, so the
program can be built without a disc; at run time it still needs your own disc image for graphics, sound and music.

## Target

| | |
| --- | --- |
| Device | Trimui Brick (Allwinner A133P, 4x Cortex-A53, PowerVR GE8300 GPU) |
| Firmware | NextUI (platform `tg5040`) |
| System | Tina Linux, aarch64, glibc 2.33 |
| Display | Linux framebuffer `/dev/fb0`, 1024x768, 32 bpp; no X11, Wayland or KMS |

## How it works

- SDL3 is 3.4.16 (shared, `libSDL3.so.0` in the pak) with the same small change to its `offscreen` video driver as in
  the [CPS-2 Recomp Brick port](https://github.com/SuperRPG/cps2recomp/tree/main/platforms/trimui-brick): with
  `SDL_OFFSCREEN_FBDEV=/dev/fb0` it draws with OpenGL ES 2 on the screen through EGL (PowerVR NULL window system).
  `sdl3-offscreen-fbdev.txt` is that change.
- **Quit:** the Menu button (SDL Guide), or Select+Start held for 1 second, or the game's menu (Select) > Quit.
- The recomp menu text is bigger on the Brick (`-DRONDO_BRICK`), because the normal size is tiny on the small screen.
- The screen is 4:3: widescreen stays off (its default), aspect 4:3, sharp filter.
- **Symphony's heroes** (Richter, Maria, Alucard) are read by the game from a Symphony of the Night disc image, through a
  system file dialog that the Brick does not have. If the SotN `.cue`/`.chd` is in the profile folder
  (`Saves/RONDOR/rondo/`) the game reads it without asking. `symphony_extract.c` does the same reading on a PC and writes
  the small `symphony_*.bin` files, which can be copied into the profile folder instead.

## CD music as Ogg Vorbis (saves space)

A bin/cue disc is about 500 MB, mostly CD audio. To save space on the SD card, `prepare_disc.sh`:

- copies the cue and the data tracks;
- leaves out each audio track file and writes `<file>.len` next to where it was, a text file with its original size
  in bytes. The Brick change in `runtime/pce/disc.c` reads that size, so the track layout stays exactly as on the disc;
- converts the audio tracks to `defaults/music/trackNN.ogg`. The game's own **Custom music** feature plays them in
  place of the disc audio; `launch.sh` copies them to `Saves/RONDOR/rondo/music/` when they are missing there.

Keep **Audio > Custom music** on. With it off, or with an ogg deleted, that track is silent (the audio is not on the
card any more). With `--keep-audio` the audio tracks are copied as they are instead.

## Files

| File | What |
| --- | --- |
| `sdl3-offscreen-fbdev.txt` | the SDL 3.4.16 offscreen driver change (a unified diff) |
| `brick.cmake` | CMake toolchain file: zig cc/c++ targeting `aarch64-linux-gnu.2.33`, `-mcpu=cortex_a53` |
| `toolchain/` | wrappers `cc`, `c++`, `ar`, `ranlib` that call `zig` (or `$ZIG`) |
| `setup_sdl3.sh` | builds the patched shared SDL3 with zig |
| `build_brick.sh` | builds `rondo` for the Brick with CMake and puts it, with `libSDL3.so.0`, into `RONDOR.pak/` |
| `prepare_disc.sh` | prepares the disc folder and the ogg music from your own disc (see above) |
| `symphony_extract.c` | host tool: writes `symphony_richter.bin`, `symphony_maria.bin`, `symphony_alucard.bin` from your own SotN disc |
| `RONDOR.pak/` | the NextUI pak: `launch.sh`, `pak.json`, `defaults/settings.ini`, and empty folders |
| `Roms/PC Engine CD Recomp (RONDOR)/` | the menu entry file |

## Building

### Prerequisites (Linux x86_64 host)

- CMake, a C/C++ compiler, `patch`, Python 3, and `ffmpeg` (for the ogg music);
- [Zig](https://ziglang.org/) (0.17 tested), which brings its own cross C/C++ compiler and glibc 2.33 headers;
- the source of SDL 3.4.16;
- your own disc image, bin/cue with one file per track (the Japanese disc or the English fan translation).

### 1. SDL3

```sh
git clone https://github.com/SuperRPG/RondoRecomp && cd RondoRecomp
# ZIG=/path/to/zig if zig is not on PATH
platforms/trimui-brick/setup_sdl3.sh /path/to/SDL3-3.4.16
```

### 2. The Brick program

```sh
platforms/trimui-brick/build_brick.sh
```

The result is `platforms/trimui-brick/RONDOR.pak/bin/rondo` and `RONDOR.pak/lib/libSDL3.so.0`. The script also prints
the libraries needed and the newest glibc version used (2.33 or older).

### 3. The disc and the music

```sh
platforms/trimui-brick/prepare_disc.sh "/path/to/your disc.cue"
```

### 4. Symphony's heroes (optional)

```sh
cmake -S . -B build-host -DCMAKE_BUILD_TYPE=Release && cmake --build build-host --target decomp
cc -O2 -Itools/frontend -Iruntime -Idecomp/include -Idecomp/port platforms/trimui-brick/symphony_extract.c \
   build-host/libdecomp.a build-host/libpce.a build-host/libhucpu.a build-host/liblzmacore.a -lm -o symphony_extract
./symphony_extract "/path/to/your Symphony of the Night.cue" symphony-out
```

Copy the `symphony_*.bin` files it writes to `Saves/RONDOR/rondo/` on the SD card. They are game data: never commit them.

## Installing on NextUI

1. Copy `platforms/trimui-brick/RONDOR.pak/` to `Emus/tg5040/RONDOR.pak/` on the SD card.
2. Copy `platforms/trimui-brick/Roms/PC Engine CD Recomp (RONDOR)/` to `Roms/`.
3. Restart NextUI (or rescan). The game appears under **PC Engine CD Recomp (RONDOR)** as
   **Castlevania - Rondo of Blood**.

Pak layout on the SD card:

```
Emus/tg5040/RONDOR.pak/
  launch.sh, pak.json
  bin/rondo
  lib/libSDL3.so.0
  data/game/ja/        your disc: the .cue, the data tracks, and a .len file for each audio track left out
  defaults/settings.ini
  defaults/music/      trackNN.ogg
Saves/RONDOR/rondo/    settings.ini, backup-RAM saves (bram-*.bin), save states, music/, symphony_*.bin
```

`launch.sh` finds the disc in `data/game/ja/` and keeps settings, saves and states in `Saves/RONDOR/rondo/`.
Its log is `Logs/RONDOR.txt`; the game's own session logs are in `Saves/RONDOR/rondo/logs/`.
