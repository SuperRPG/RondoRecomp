#!/bin/sh
# Builds the decompilation's tools (trace, check) into work/decomp/bin. Run from the repository's root.
set -e
CC=${CC:-clang}
OUT=${OUT:-work/decomp/bin}
mkdir -p "$OUT"
RT="runtime/cpu/huc6280.c runtime/cpu/huc6280_info.c runtime/pce/pce.c runtime/pce/video.c runtime/pce/disc.c runtime/pce/chd.c
    runtime/pce/discid.c runtime/pce/bios_hle.c runtime/pce/kanji_font.c runtime/pce/bram.c runtime/pce/sound.c runtime/pce/state.c
    runtime/recomp/dispatch.c runtime/recomp/recomp_none.c third_party/lzma/LzmaDec.c"
python decomp/tools/program.py --effects
for t in ${@:-trace}; do
    $CC -O2 -w -DPCE_FB_MAX_W=512 -Iruntime -Iwork/decomp/gen -Ithird_party/lzma decomp/tools/$t.c $RT -o "$OUT/$t.exe"
done
