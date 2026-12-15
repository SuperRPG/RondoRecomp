#!/bin/sh
# RONDOR.pak: Castlevania: Rondo of Blood, native recomp (gminustwo/RondoRecomp v1.6) as an ARM64 program on the Trimui Brick (NextUI, tg5040).
# SDL3 (lib/libSDL3.so.0, patched offscreen/fbdev EGL) -> GLES2 on the framebuffer.
#
# Roms/PC Engine CD Recomp (RONDOR)/<Game>.rondor is handed here as "$1".
# The disc image (your own copy) is in data/game/ja/ (cue + tracks).
# Settings, backup-RAM saves (bram-ja.bin), save states and rondo.log go to Saves/RONDOR/rondo/ (RONDORECOMP_PROFILE).
# Quit: Menu button, or hold Select+Start for 1 second, or menu (Select) > Quit.

PAK_DIR="$(dirname "$0")"
PAK_NAME="$(basename "$PAK_DIR" .pak)"

mkdir -p "$LOGS_PATH"
exec >"$LOGS_PATH/$PAK_NAME.txt" 2>&1
echo "$0" "$*"

say() {
    echo "$1"
    if command -v minui-presenter >/dev/null 2>&1; then
        minui-presenter --message "$1" --timeout 5
    fi
}

BIN="$PAK_DIR/bin/rondo"
[ -f "$BIN" ] || { say "RONDOR: program missing in $PAK_DIR/bin"; exit 1; }
chmod +x "$BIN" 2>/dev/null
DISC="$(ls "$PAK_DIR/data/game/ja/"*.cue "$PAK_DIR/data/game/ja/"*.chd 2>/dev/null | head -n 1)"
[ -n "$DISC" ] && [ -f "$DISC" ] || { say "RONDOR: disc image missing in $PAK_DIR/data/game/ja"; exit 1; }

SAVE_DIR="$SAVES_PATH/$PAK_NAME/rondo"
mkdir -p "$SAVE_DIR"
export RONDORECOMP_PROFILE="$SAVE_DIR/"
[ -f "$SAVE_DIR/settings.ini" ] || cp "$PAK_DIR/defaults/settings.ini" "$SAVE_DIR/settings.ini"
# Replacement CD music (Ogg Vorbis): copied into the profile's music/ folder only when the file is missing there.
mkdir -p "$SAVE_DIR/music"
for f in "$PAK_DIR/defaults/music/"*.ogg; do
    [ -f "$f" ] || continue
    [ -f "$SAVE_DIR/music/$(basename "$f")" ] || cp "$f" "$SAVE_DIR/music/"
done
export HOME="$SAVE_DIR"
[ -f "$USERDATA_PATH/.asoundrc" ] && cp -f "$USERDATA_PATH/.asoundrc" "$HOME/.asoundrc"

export LD_LIBRARY_PATH="$PAK_DIR/lib:/usr/trimui/lib:/usr/lib:$LD_LIBRARY_PATH"
export SDL_VIDEO_DRIVER=offscreen        # (patched SDL3: with SDL_OFFSCREEN_FBDEV, an EGL window surface on the screen)
export SDL_OFFSCREEN_FBDEV=/dev/fb0
export SDL_RENDER_DRIVER=opengles2
export SDL_RENDER_VSYNC=1
export SDL_AUDIO_DRIVER=alsa

cd "$SAVE_DIR" || exit 1
"$BIN" "$DISC"
RC=$?
echo "rondo exited with $RC"
[ "$RC" -ne 0 ] && say "RONDOR: rondo stopped ($RC), see Logs/$PAK_NAME.txt"
exit 0
