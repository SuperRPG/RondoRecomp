#!/bin/sh
# Cross-builds RondoRecomp v2.x (rondo) for the Trimui Brick (NextUI, tg5040): aarch64, glibc 2.33, Cortex-A53.
#
# Since v2.0 the whole game is decompiled C in decomp/, part of the source: nothing is generated from the disc any more,
# so no argument is needed. The program still reads the player's disc image at run time for graphics, sound and music.
#
# Usage: platforms/trimui-brick/build_brick.sh
# Needs the patched SDL3 from setup_sdl3.sh in BRICK_PREFIX (default: platforms/trimui-brick/prefix).
# Environment: BRICK_PREFIX, WORK (default: platforms/trimui-brick/build/v21), ZIG, STRIP (llvm-strip or aarch64-linux-gnu-strip)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
R=$(CDPATH= cd -- "$HERE/../.." && pwd)
PREFIX=${BRICK_PREFIX:-$HERE/prefix}
OUT=${WORK:-$HERE/build/v21}
SDL3=$(ls "$PREFIX"/lib/libSDL3.so.0.* 2>/dev/null | grep -v '\.so\.0$' | head -n 1); SDL3=${SDL3:-$PREFIX/lib/libSDL3.so.0}
[ -f "$SDL3" ] && [ -d "$PREFIX/include/SDL3" ] || { echo "patched SDL3 missing in $PREFIX (run platforms/trimui-brick/setup_sdl3.sh first)" >&2; exit 1; }

cmake -S "$R" -B "$OUT" -DCMAKE_TOOLCHAIN_FILE="$HERE/brick.cmake" -DCMAKE_BUILD_TYPE=Release \
  -DSDL3_INCLUDE_DIR="$PREFIX/include" -DSDL3_LIBRARY="$SDL3" \
  -DCMAKE_C_FLAGS="-Wno-error=date-time -DRONDO_BRICK" -DCMAKE_CXX_FLAGS="-Wno-error=date-time" \
  -DCMAKE_EXE_LINKER_FLAGS="-Wl,-rpath,\$ORIGIN/../lib" >/dev/null
cmake --build "$OUT" -j"$(nproc 2>/dev/null || echo 4)" --target rondo

PAK=$HERE/RONDOR.pak
mkdir -p "$PAK/bin" "$PAK/lib"
if [ -z "$STRIP" ]; then
  for s in llvm-strip aarch64-linux-gnu-strip; do command -v "$s" >/dev/null 2>&1 && { STRIP=$s; break; }; done
fi
if [ -n "$STRIP" ]; then "$STRIP" -o "$PAK/bin/rondo" "$OUT/rondo"; "$STRIP" -o "$PAK/lib/libSDL3.so.0" "$SDL3"
else cp "$OUT/rondo" "$PAK/bin/rondo"; cp "$SDL3" "$PAK/lib/libSDL3.so.0"; fi
echo "built: $PAK/bin/rondo and $PAK/lib/libSDL3.so.0"
RE=$(command -v llvm-readelf || command -v readelf || true)
if [ -n "$RE" ]; then
  for f in bin/rondo lib/libSDL3.so.0; do "$RE" -d "$PAK/$f" | grep -E 'NEEDED|RUNPATH' || true; "$RE" -V "$PAK/$f" | grep -oE 'GLIBC_[0-9.]+' | sort -uV | tail -1 || true; done
fi
