#!/bin/sh
# Prepares RONDOR.pak/data/game/ja/ from YOUR Rondo of Blood disc image (bin/cue, one file per track), to save space:
# the cue and the data tracks are copied; each audio track file is left out and replaced by "<file>.len", a text file
# with its size in bytes, so the disc layout stays exactly as on the original disc. The audio tracks are also
# converted to Ogg Vorbis in RONDOR.pak/defaults/music/trackNN.ogg (the game's "Custom music" feature), which
# launch.sh copies to Saves/RONDOR/rondo/music/ on the first start.
#
# Usage: platforms/trimui-brick/prepare_disc.sh <your disc>.cue [--keep-audio]
#   --keep-audio: copy the audio track files too (no .len files, no ogg conversion needed)
# Needs: python3; ffmpeg (for the ogg files, unless --keep-audio).
set -e
CUE=${1:?path to your disc .cue}
KEEP=0; [ "${2:-}" = "--keep-audio" ] && KEEP=1
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
OUT="$HERE/RONDOR.pak/data/game/ja"
MUS="$HERE/RONDOR.pak/defaults/music"
[ -f "$CUE" ] || { echo "no such file: $CUE" >&2; exit 1; }
if [ $KEEP = 0 ]; then command -v ffmpeg >/dev/null 2>&1 || { echo "ffmpeg not found (needed to make the ogg music; or use --keep-audio)" >&2; exit 1; }; fi
mkdir -p "$OUT" "$MUS"
python3 - "$CUE" "$OUT" "$MUS" "$KEEP" <<'PY'
import os, re, shutil, subprocess, sys
cue, out, mus, keep = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4] == "1"
src = os.path.dirname(os.path.abspath(cue))
shutil.copy2(cue, os.path.join(out, os.path.basename(cue)))
cur_file, tracks = None, []   # tracks: (file, track number, is_audio)
for line in open(cue, encoding="latin-1"):
    m = re.match(r'\s*FILE\s+"(.*)"', line) or re.match(r'\s*FILE\s+(\S+)', line)
    if m:
        cur_file = m.group(1); continue
    m = re.match(r'\s*TRACK\s+(\d+)\s+(\S+)', line)
    if m and cur_file:
        tracks.append((cur_file, int(m.group(1)), m.group(2).upper() == "AUDIO"))
files = []
for f, n, a in tracks:
    if f not in [x[0] for x in files]:
        files.append((f, []))
    [x for x in files if x[0] == f][0][1].append((n, a))
for f, ts in files:
    path = os.path.join(src, f)
    if not os.path.isfile(path):
        sys.exit("track file not found: " + path)
    audio_only = all(a for _, a in ts)
    if audio_only and not keep:
        with open(os.path.join(out, f + ".len"), "w") as w:
            w.write("%d\n" % os.path.getsize(path))
        dst = os.path.join(mus, "track%02d.ogg" % ts[0][0])
        subprocess.check_call(["ffmpeg", "-nostdin", "-loglevel", "error", "-y", "-f", "s16le", "-ar", "44100", "-ac", "2",
                               "-i", path, "-c:a", "libvorbis", "-q:a", "5", dst])
        print("audio  track %02d -> %s (+ %s.len)" % (ts[0][0], os.path.basename(dst), f))
    else:
        shutil.copy2(path, os.path.join(out, f))
        print("%s  %s" % ("audio " if audio_only else "data  ", f))
PY
echo "done: $OUT"
