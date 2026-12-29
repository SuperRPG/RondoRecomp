#!/bin/bash
# Updater test on Windows (docs/distribution.md, Updates): a fresh install of dist/'s package
# (work/updtest/A0), copied to work/updtest/A and updated by the game itself
# (rondo.exe --autotest-update) from a local server offering the same package as a newer
# release. github: the real latest release, by rondo_setup --update, as if this were 0.9.
# FROM=<a zip>: the installation is that one's, an older release's (1.6: Setup builds the game).
#   DISC=<folder with your disc's .cue> tools/updtest/windows.sh good|badsum|broken|fails|github
set -u
REPO=$(cd "$(dirname "$0")/../.." && pwd)
DISC=${DISC:-$REPO/work/release_test13/RondoRecomp/game/en}
VER=${VER:-$(sed -n 's/^#define RONDO_VERSION "\(.*\)"/\1/p' "$REPO/tools/frontend/programs.h")}
DIST=${DIST:-$REPO/dist}
FROM=${FROM:-$DIST/RondoRecomp-$VER-windows-x64.zip}
WORK=${WORK:-$REPO/work/updtest}   # with PORT, for several at once
PORT=${PORT:-8765}
mkdir -p "$WORK" && cd "$WORK"
MODE=$1
export RONDORECOMP_PROFILE=$(cygpath -m "$PWD/profile") SDL_AUDIO_DRIVER=dummy
if [ ! -x A0/RondoRecomp/rondo.exe ] || [ ! -d A0/RondoRecomp/game ]; then
    rm -rf A0 && mkdir A0 && python -m zipfile -e "$FROM" A0
    (cd A0/RondoRecomp && ./rondo_setup.exe "$DISC" > setup.log 2>&1) || { echo "setup failed"; exit 1; }
fi
rm -rf A srv shots-$MODE && cp -r A0 A && mkdir -p srv shots-$MODE
R=A/RondoRecomp
if [ "$MODE" = github ]; then
    START=$(date +%s)
    RONDO_UPDATE_FROM=0.9 $R/rondo_setup.exe --update 2>&1 | tr '\r' '\n' | grep -v '^\s*$' | awk '!/%$/ || /100%$/' | tail -32
    echo "== exit ${PIPESTATUS[0]} after $(( $(date +%s) - START ))s"
    rm -f $R/rondo.log; timeout 300 $R/rondo.exe --autotest >/dev/null 2>&1
    grep -E "^version|^frames:|^instructions|decompiled|autotest" $R/rondo.log
    exit 0
fi
python "$REPO/tools/updtest/make_server.py" srv $PORT "$VER" "$MODE" "$DIST/RondoRecomp-$VER-windows-x64.zip"
python -m http.server $PORT --bind 127.0.0.1 --directory srv > server.log 2>&1 &
SERVER=$!
sleep 2
START=$(date +%s)
RONDO_UPDATE_URL=http://127.0.0.1:$PORT/latest.json RONDO_UPDATE_FROM=0.1 timeout 900 $R/rondo.exe \
    --autotest-update "$(cygpath -w "$PWD/shots-$MODE")"
echo "== $MODE: first game exit $? after $(( $(date +%s) - START ))s"
grep autotest-update $R/rondo_update.log
if grep -q "UPDATE DID NOT INSTALL\|NO UPDATE\|TIMED OUT" $R/rondo_update.log; then
    kill $SERVER
    echo "-- not installed; the installation as it is now:"
    sleep 2
    [ -f $R/update_marker.txt ] && echo "MARKER PRESENT (files were replaced)" || echo "marker absent: old files kept"
    cmp -s $R/rondo.exe A0/RondoRecomp/rondo.exe && cmp -s $R/rondo_setup.exe A0/RondoRecomp/rondo_setup.exe && echo "the programs are the old ones" || echo "PROGRAMS CHANGED"
    ls $R/update 2>/dev/null && echo "(update/ left)"
    rm -f $R/rondo.log
    timeout 300 $R/rondo.exe --autotest >/dev/null 2>&1
    grep -E "^version|^frames:|^instructions|decompiled|autotest" $R/rondo.log
    exit 0
fi
# the game restarted as a new process: its --autotest writes rondo.log
for i in $(seq 1 150); do [ -f $R/rondo.log ] && grep -q "^frames" $R/rondo.log && break; sleep 2; done
sleep 3
kill $SERVER
echo "-- the restarted game's --autotest:"
grep -E "^version|^frames:|^instructions|decompiled|autotest" $R/rondo.log
[ -f $R/update_marker.txt ] && echo "marker: $(cat $R/update_marker.txt)" || echo "MARKER MISSING"
ls $R/update 2>/dev/null && echo "UPDATE FOLDER LEFT" || echo "update/ cleaned up"
[ -n "$(ls -d $R/sdk $R/zig $R/build/gen $R/misses.txt 2>/dev/null)" ] && echo "THE OLD BUILDER LEFT" || echo "nothing of an old builder left"
