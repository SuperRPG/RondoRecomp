#!/bin/sh
# Cross-builds RondoRecomp (rondo) for the Trimui Brick (NextUI, tg5040): aarch64, glibc 2.33, Cortex-A53.
#
# The game's HuC6280 code is recompiled to C from YOUR disc by the host tool rondo_gen; that C is then compiled into
# the Brick program together with the runtime. The generated C is game code: keep it local, never commit it.
#
# Usage: platforms/trimui-brick/build_brick.sh <GEN_DIR>
#   GEN_DIR: the output folder of "rondo_gen <your disc>.cue --out <GEN_DIR>" (see README.md)
# Needs the patched SDL3 from setup_sdl3.sh in BRICK_PREFIX (default: platforms/trimui-brick/prefix).
# Environment: BRICK_PREFIX, WORK (default: platforms/trimui-brick/build), STRIP (llvm-strip, aarch64-linux-gnu-strip, or none)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
R=$(CDPATH= cd -- "$HERE/../.." && pwd)
GEN=${1:?folder with the rondo_gen output (regions_*.c, table.c, regions.h)}
PREFIX=${BRICK_PREFIX:-$HERE/prefix}
OUT=${WORK:-$HERE/build}/rondo
TC=$HERE/toolchain
[ -f "$GEN/table.c" ] || { echo "no $GEN/table.c (run rondo_gen on your disc first)" >&2; exit 1; }
SDL3=$(ls "$PREFIX"/lib/libSDL3.so.0.* 2>/dev/null | grep -v '\.so\.0$' | head -n 1); SDL3=${SDL3:-$PREFIX/lib/libSDL3.so.0}
[ -f "$SDL3" ] && [ -d "$PREFIX/include/SDL3" ] || { echo "patched SDL3 missing in $PREFIX (run platforms/trimui-brick/setup_sdl3.sh first)" >&2; exit 1; }

# Same sources and defines as the list Setup compiles from (build/sdk/sources.txt), compiled from the repo tree.
C_SRCS="
third_party/lzma/LzmaDec.c
runtime/cpu/huc6280.c runtime/cpu/huc6280_info.c
runtime/pce/pce.c runtime/pce/video.c runtime/pce/disc.c runtime/pce/chd.c runtime/pce/discid.c
runtime/pce/bios_hle.c runtime/pce/kanji_font.c runtime/pce/bram.c runtime/pce/sound.c runtime/pce/state.c
runtime/recomp/dispatch.c
tools/frontend/main.c tools/frontend/locate.c tools/frontend/game.c tools/frontend/pausemenu.c tools/frontend/moves.c
tools/frontend/secret.c tools/frontend/torchglow.c tools/frontend/prompt.c tools/frontend/wide.c tools/frontend/titleart.c
tools/frontend/subpix.c tools/frontend/subtitles.c tools/frontend/subdraw.c tools/frontend/input.c tools/frontend/binds.c
tools/frontend/menu.c tools/frontend/settings.c tools/frontend/video.c tools/frontend/theme.c tools/frontend/ui_fonts.c
tools/frontend/http.c tools/frontend/achievements.c tools/frontend/update.c tools/frontend/child.c tools/frontend/showcase.c
tools/frontend/discord.c tools/frontend/music.c tools/frontend/music_codecs.c
third_party/rcheevos/src/rc_client.c third_party/rcheevos/src/rc_compat.c third_party/rcheevos/src/rc_util.c
third_party/rcheevos/src/rc_version.c
third_party/rcheevos/src/rapi/rc_api_common.c third_party/rcheevos/src/rapi/rc_api_info.c
third_party/rcheevos/src/rapi/rc_api_runtime.c third_party/rcheevos/src/rapi/rc_api_user.c
third_party/rcheevos/src/rcheevos/alloc.c third_party/rcheevos/src/rcheevos/condition.c
third_party/rcheevos/src/rcheevos/condset.c third_party/rcheevos/src/rcheevos/consoleinfo.c
third_party/rcheevos/src/rcheevos/format.c third_party/rcheevos/src/rcheevos/lboard.c
third_party/rcheevos/src/rcheevos/memref.c third_party/rcheevos/src/rcheevos/operand.c
third_party/rcheevos/src/rcheevos/richpresence.c third_party/rcheevos/src/rcheevos/runtime.c
third_party/rcheevos/src/rcheevos/runtime_progress.c third_party/rcheevos/src/rcheevos/trigger.c
third_party/rcheevos/src/rcheevos/value.c
third_party/rcheevos/src/rhash/cdreader.c third_party/rcheevos/src/rhash/hash.c
third_party/rcheevos/src/rhash/hash_disc.c third_party/rcheevos/src/rhash/md5.c
"
CPP_SRCS="tools/frontend/savesync.cpp third_party/recomp_saves/recomp_saves_client.cpp third_party/recomp_saves/recomp_saves_sync.cpp"

rm -rf "$OUT/obj"; mkdir -p "$OUT/obj"
INC="-I$R/runtime -I$PREFIX/include -I$GEN -I$R/third_party/rcheevos/include -I$R/third_party/lzma -I$R/third_party/stb_vorbis -I$R/third_party/dr_libs -I$R/third_party/recomp_saves -I$R/tools/recomp"
DEF="-DRONDO_BRICK -DRC_NO_THREADS -DRC_HASH_NO_ROM -DRC_HASH_NO_ZIP -DRC_HASH_NO_ENCRYPTED -D_DEFAULT_SOURCE"
cd "$R"
n=0; objs=""
for s in $C_SRCS "$GEN"/*.c; do
  n=$((n+1)); o="$OUT/obj/$(printf %03d $n).o"
  "$TC/cc" -O2 -std=c11 -w $DEF $INC -c "$s" -o "$o"
  objs="$objs $o"
done
for s in $CPP_SRCS; do
  n=$((n+1)); o="$OUT/obj/$(printf %03d $n).o"
  "$TC/c++" -O2 -std=c++17 -w $DEF $INC -c "$s" -o "$o"
  objs="$objs $o"
done
"$TC/c++" -O2 $objs "$SDL3" -lm -Wl,-rpath,'$ORIGIN/../lib' -o "$OUT/rondo"

PAK=$HERE/RONDOR.pak
mkdir -p "$PAK/bin" "$PAK/lib"
if [ -z "$STRIP" ]; then
  for s in llvm-strip aarch64-linux-gnu-strip; do command -v "$s" >/dev/null 2>&1 && { STRIP=$s; break; }; done
fi
if [ -n "$STRIP" ]; then "$STRIP" -o "$PAK/bin/rondo" "$OUT/rondo"; "$STRIP" -o "$PAK/lib/libSDL3.so.0" "$SDL3"
else cp "$OUT/rondo" "$PAK/bin/rondo"; cp "$SDL3" "$PAK/lib/libSDL3.so.0"; fi
echo "built: $PAK/bin/rondo and $PAK/lib/libSDL3.so.0  ($n objects)"
if command -v llvm-readelf >/dev/null 2>&1 || command -v readelf >/dev/null 2>&1; then
  RE=$(command -v llvm-readelf || command -v readelf)
  for f in bin/rondo lib/libSDL3.so.0; do "$RE" -d "$PAK/$f" | grep NEEDED || true; "$RE" -V "$PAK/$f" | grep -oE 'GLIBC_[0-9.]+' | sort -uV | tail -1 || true; done
fi
