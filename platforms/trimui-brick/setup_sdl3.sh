#!/bin/sh
# Builds the patched SDL3 3.4.16 shared library for the Trimui Brick (installed in RONDOR.pak/lib), cross-compiled with zig.
#
# Usage: platforms/trimui-brick/setup_sdl3.sh <SDL3-3.4.16 source dir>
#   The SDL3 source is copied and patched with sdl3-offscreen-fbdev.txt; the original is not changed.
# Environment:
#   ZIG           zig binary (default: zig on PATH; 0.17 tested)
#   BRICK_PREFIX  where SDL3 is installed (default: platforms/trimui-brick/prefix)
#   WORK          build folder (default: platforms/trimui-brick/build)
set -e
SDL_SRC=${1:?SDL3-3.4.16 source directory}
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export ZIG=${ZIG:-zig}
PREFIX=${BRICK_PREFIX:-$HERE/prefix}
WORK=${WORK:-$HERE/build}
command -v "$ZIG" >/dev/null 2>&1 || [ -x "$ZIG" ] || { echo "zig not found (set ZIG=/path/to/zig)" >&2; exit 1; }
mkdir -p "$PREFIX" "$WORK"
rm -rf "$WORK/sdl3src" && cp -R "$SDL_SRC" "$WORK/sdl3src" && (cd "$WORK/sdl3src" && patch -p1 < "$HERE/sdl3-offscreen-fbdev.txt")
cmake -S "$WORK/sdl3src" -B "$WORK/sdl3-shared-build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HERE/brick.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_ALSA=ON -DSDL_ALSA_SHARED=ON -DSDL_OPENGLES=ON -DSDL_OFFSCREEN=ON \
  -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_VULKAN=OFF -DSDL_OPENGL=OFF -DSDL_LIBUDEV=OFF \
  -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF -DSDL_JACK=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
cmake --build "$WORK/sdl3-shared-build" && cmake --install "$WORK/sdl3-shared-build"
ls -l "$PREFIX/lib"
