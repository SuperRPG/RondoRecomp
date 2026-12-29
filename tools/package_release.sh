#!/bin/bash
# Assembles the release folder dist/RondoRecomp and dist/RondoRecomp-<version>-windows-x64.zip.
# The release contains no game material: players provide their own disc image to Setup.
#
# usage: tools/package_release.sh [version]   (default: RONDO_VERSION, tools/frontend/programs.h)
#   DIST=<folder> (default dist), BUILD=<CMake's folder> (default build)
set -euo pipefail
cd "$(dirname "$0")/.."
VER=${1:-$(sed -n 's/^#define RONDO_VERSION "\(.*\)"/\1/p' tools/frontend/programs.h)}
B=${BUILD:-build}
DIST=${DIST:-dist}
LIC=/c/msys64/ucrt64/share/licenses

# (first gone: one left from before must not pass for one that was built)
rm -f "$B/rondo.exe" "$B/rondo_setup.exe" "$B/RondoRecomp Setup.exe"
cmake --build "$B"

OUT=$DIST/RondoRecomp
ZIP=$DIST/RondoRecomp-$VER-windows-x64.zip
rm -rf "$OUT" "$ZIP"
mkdir -p "$OUT/sdk" "$DIST/symbols"
cp "$B/rondo.exe" "$DIST/symbols/rondo-$VER-windows-x64.exe"   # with its symbols, for the crash reports (docs/runtime.md, "The log")
cp "$B/rondo.exe" "$B/RondoRecomp Setup.exe" "$B/rondo_setup.exe" "$B/SDL3.dll" "$B/libiconv-2.dll" "$OUT/"
strip "$OUT/rondo.exe" "$OUT/RondoRecomp Setup.exe" "$OUT/rondo_setup.exe"
# nothing from the toolchain but SDL3 and what it needs, and no path of this PC's in the programs
for f in rondo.exe "RondoRecomp Setup.exe" rondo_setup.exe; do
    if objdump -p "$OUT/$f" | sed -n 's/.*DLL Name: //p' | grep -viE '^(kernel32|user32|gdi32|advapi32|shell32|ole32|winhttp|ws2_32|bcrypt|SDL3|api-ms-win-.*)\.dll$'; then
        echo "$f needs the DLL above"; exit 1
    fi
    if strings -a "$OUT/$f" | grep -iE '[A-Z]:[/\\\\](Users|Games)[/\\\\]'; then echo "$f has the path above in it"; exit 1; fi
done
# what versions up to 1.6, which built the game on the player's PC, want to see in an update
# (tools/frontend/update.h); the new Setup removes it
echo "Up to 1.6 RondoRecomp built the game on your PC from the files in this folder. It no longer does; this is for updating from those versions, and can be deleted." > "$OUT/sdk/sources.txt"
cp docs/PLAYER_README.txt "$OUT/README.txt"
cp LICENSE "$OUT/LICENSE.txt"
cp recomplauncher.json "$OUT/"   # how RecompLauncher sets the game up and starts it

{
    echo "Third-party software included with RondoRecomp"
    echo "==============================================="
    echo
    echo "SDL 3 (SDL3.dll): zlib license"
    echo "    https://libsdl.org"
    echo "zlib (statically linked into the Setup programs): zlib license"
    echo "    https://zlib.net"
    echo "GNU libiconv (libiconv-2.dll, used by SDL3.dll): LGPL 2.1 or later"
    echo "    https://www.gnu.org/software/libiconv - source: https://packages.msys2.org"
    echo "stb_truetype (built into the game, draws the menus' text): public domain"
    echo "    (or MIT), Sean Barrett - https://github.com/nothings/stb"
    echo "Cinzel, Cinzel Decorative, UnifrakturMaguntia and Alegreya fonts (built into"
    echo "the game for the menus and subtitles): SIL Open Font License 1.1 - the Cinzel and Alegreya Project Authors,"
    echo "Natanael Gama; j. 'mach' wust, Peter Wiegel. https://github.com/google/fonts"
    echo "Shinonome Gothic 12 and 16 dot bitmap fonts (built into the game, the Japanese text of"
    echo "the original disc): public domain, The Electronic Font Open Laboratory"
    echo "    http://openlab.jp/efont/shinonome/"
    echo "rcheevos 12.5.0 (built into the game for RetroAchievements): MIT,"
    echo "    RetroAchievements - https://github.com/RetroAchievements/rcheevos"
    echo "LZMA SDK 26.05 (7z and LZMA decoder: built into the Setup programs for .7z files, and its LZMA"
    echo "    decoder into the game for .chd files): public domain, Igor Pavlov -"
    echo "    https://www.7-zip.org/sdk.html"
    echo "stb_vorbis 1.22 (built into the Setup programs for discs' audio tracks, and"
    echo "    into the game for custom music in Ogg Vorbis): public domain (or MIT), Sean Barrett -"
    echo "    https://github.com/nothings/stb"
    echo "dr_mp3, dr_flac and dr_wav (built into the same, for discs' tracks and custom music in MP3, FLAC"
    echo "    and WAV; dr_mp3 is based on minimp3, CC0, lieff): public domain (or MIT-0), David Reid -"
    echo "    https://github.com/mackron/dr_libs"
    echo
    echo "The license texts follow."
    for f in "$LIC/SDL3/LICENSE.txt" "$LIC/zlib/LICENSE" "$LIC/libiconv/COPYING.LIB" tools/fonts/OFL-*.txt third_party/rcheevos/LICENSE; do
        [ -f "$f" ] || continue
        echo
        echo "---------------------------------------------------------------------------"
        echo "$f" | sed 's|.*/licenses/||; s|tools/fonts/||; s|third_party/||'
        echo "---------------------------------------------------------------------------"
        cat "$f"
    done
} > "$OUT/THIRD_PARTY.txt"

python -c '
import os, sys, zipfile
top, name = sys.argv[1:]
with zipfile.ZipFile(name, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for root, dirs, files in os.walk(top):
        dirs.sort()
        for f in sorted(files):
            p = os.path.join(root, f)
            z.write(p, "RondoRecomp/" + os.path.relpath(p, top).replace(os.sep, "/"))
' "$OUT" "$ZIP"
echo "release: $OUT ($(du -sh "$OUT" | cut -f1)), $ZIP ($(du -sh "$ZIP" | cut -f1))"
