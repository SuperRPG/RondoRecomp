# Trimui Brick (NextUI) port

Native build of **Castlevania: Rondo of Blood** (PC Engine CD), from
[gminustwo/RondoRecomp](https://github.com/gminustwo/RondoRecomp) v1.6, for the **Trimui Brick** handheld running
**NextUI**, packaged as a NextUI emulator pak, `RONDOR.pak` ("PC Engine CD Recomp"). The game is an ARM64 program
drawn by the Brick's GPU.

**No game data is included.** The program contains the game's code, which is recompiled from your own disc, so you
build it yourself from your own disc image.

## Target

| | |
| --- | --- |
| Device | Trimui Brick (Allwinner A133P, 4x Cortex-A53, PowerVR GE8300 GPU) |
| Firmware | NextUI (platform `tg5040`) |
| System | Tina Linux, aarch64, glibc 2.33 |
| Display | Linux framebuffer `/dev/fb0`, 1024x768, 32 bpp; no X11, Wayland or KMS |

## How it works

- The disc's code is recompiled to C on the PC by the host tool `rondo_gen`, and that C is compiled into the Brick
  program together with the runtime. At run time `rondo` still reads the disc image for graphics, sound and CD audio.
- SDL3 is 3.4.16 (shared, `libSDL3.so.0` in the pak) with the same small change to its `offscreen` video driver as in
  the [CPS-2 Recomp Brick port](https://github.com/SuperRPG/cps2recomp/tree/main/platforms/trimui-brick): with
  `SDL_OFFSCREEN_FBDEV=/dev/fb0` it draws with OpenGL ES 2 on the screen through EGL (PowerVR NULL window system).
  `sdl3-offscreen-fbdev.txt` is that change.
- **Quit:** the Menu button (SDL Guide), or Select+Start held for 1 second, or the game's menu (Select) > Quit.
- The recomp menu text is bigger on the Brick (`-DRONDO_BRICK`), because the normal size is tiny on the small screen.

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
| `build_brick.sh` | builds `rondo` for the Brick from the `rondo_gen` output and puts it, with `libSDL3.so.0`, into `RONDOR.pak/` |
| `prepare_disc.sh` | prepares the disc folder and the ogg music from your own disc (see above) |
| `RONDOR.pak/` | the NextUI pak: `launch.sh`, `pak.json`, `defaults/settings.ini`, and empty folders |
| `Roms/PC Engine CD Recomp (RONDOR)/` | the menu entry file |

## Building

### Prerequisites (Linux x86_64 host)

- CMake, Ninja, a C/C++ compiler, `patch`, Python 3, and `ffmpeg` (for the ogg music);
- [Zig](https://ziglang.org/) (0.17 tested), which brings its own cross C/C++ compiler and glibc 2.33 headers;
- the source of SDL 3.4.16;
- your own disc image, bin/cue with one file per track (the Japanese disc or the English fan translation).

### 1. SDL3

```sh
git clone https://github.com/SuperRPG/RondoRecomp && cd RondoRecomp
# ZIG=/path/to/zig if zig is not on PATH
platforms/trimui-brick/setup_sdl3.sh /path/to/SDL3-3.4.16
```

### 2. The game code, from your disc

Build the host tools with this project's normal CMake build (SDL3 is only needed for the windowed programs; `rondo_gen`
does not need it), then generate the C:

```sh
cmake -S . -B build-host -DCMAKE_BUILD_TYPE=Release && cmake --build build-host --target rondo_gen
build-host/rondo_gen "/path/to/your disc.cue" --out work/gen
```

`work/gen` holds game code. It stays on your computer: `work/` is ignored by Git, never commit it.

### 3. The Brick program

```sh
platforms/trimui-brick/build_brick.sh work/gen
```

The result is `platforms/trimui-brick/RONDOR.pak/bin/rondo` and `RONDOR.pak/lib/libSDL3.so.0`. The script also prints
the libraries needed and the newest glibc version used (2.33 or older).

### 4. The disc and the music

```sh
platforms/trimui-brick/prepare_disc.sh "/path/to/your disc.cue"
```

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
Saves/RONDOR/rondo/    settings.ini, backup-RAM saves (bram-*.bin), save states, music/
```

`launch.sh` finds the disc in `data/game/ja/` and keeps settings, saves and states in `Saves/RONDOR/rondo/`.
Its log is `Logs/RONDOR.txt`.

Tested on a Trimui Brick (NextUI): runs perfectly at full speed.
