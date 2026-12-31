# Distribution: the player supplies the game

The release has the port, ready to run: the game's code as C of ours (`decomp/`), and nothing from the disc: no graphics,
sound, text or levels. The player provides their own copy of the game, and Setup checks it and puts it where the port
finds it.

Up to 1.6 Setup also recompiled the game's code from the player's disc and built `rondo.exe` with a C compiler that came
with the release. The decompiled game needs none of that.

## What the player does

1. Download the RondoRecomp release and unpack it anywhere.
2. Run **RondoRecomp Setup** and choose the zip of their *Castlevania: Rondo of Blood* disc image
   ("Disc zip...", which also takes a .cue file), or the folder it is unzipped in ("Disc
   folder...": every .cue under it is checked where it is, and the first Rondo of Blood disc is
   copied in). A .7z of the image works too, as does a `.chd` (see CHD below), and so do the
   Virtual Console releases (see Virtual Console below).
3. Setup checks the disc and copies it.
4. From then on: double-click `rondo.exe`.

## The release for Windows

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang && cmake --build build
tools/package_release.sh           # dist/RondoRecomp + dist/RondoRecomp-<version>-windows-x64.zip
```

| File | |
|---|---|
| `rondo.exe` | the game |
| `RondoRecomp Setup.exe` | Setup with a window: choose the disc, watch progress, Play / Repair |
| `rondo_setup.exe` | the same steps from the command line (`--rebuild` is Repair) |
| `SDL3.dll`, `libiconv-2.dll` | window, input, audio |
| `sdk/sources.txt` | for the updaters of versions up to 1.6 (see Updates) |
| `README.txt`, `LICENSE.txt`, `THIRD_PARTY.txt`, `recomplauncher.json` | player instructions, RondoRecomp's license (MIT), third-party licenses, RecompLauncher's manifest |

The C++ library is linked in, so the programs need nothing else. The script stops if one asks for another DLL, or has a
path of the PC it was built on in it.

What Setup does (a second or two, or as long as a zip takes to unpack):

1. **Import**: read the zip (CUE with BIN, IMG, ISO and/or WAV tracks; subfolders allowed, CRC-checked, Zip64 aware), or
   check a `.chd` (kept as it is). Nothing is written until the disc checks out.
2. **Check**: PC Engine CD signature on the first data track, then a fingerprint of the boot
   program sector to recognize the release (unknown releases are refused or need explicit confirmation).
   The original Japanese disc and the English translation share the boot sector; the language
   comes from sectors 5-10 of the data track, which the translation changes (`discid_language`).
   The disc is staged in `game.tmp/`, then goes to `game/en/` or `game/ja/` by language, keeping a disc already
   installed in the other language (a single disc from Setup up to 0.6, straight in `game/`, is
   moved into its language's folder first).
3. **The game**: `rondo.exe` and its libraries go next to `game/` where that is another folder than Setup's own (the
   AppImage, the macOS app). An `icon.ico` or `icon.png` (up to 256 x 256) the player put there goes into `rondo.exe` as
   its icon (`put_icon` in `tools/setup/main.c`; none is shipped: no game artwork is included). What versions up to 1.6
   left is removed (`remove_the_builder`), and `build/version.txt` says whose game it is.

`rondo.exe` uses `game/en/` and `game/ja/` next to itself (the menu's Language switches), keeps
saves in `%APPDATA%\RondoRecomp` (`-ja` files for Japanese; in a `user` folder next to
itself if there is one: portable mode, which Setup's Portable checkbox turns on and off), and writes a log of each session to its `logs` folder (docs/runtime.md, "The log").

## Linux (and the Steam Deck)

```sh
tools/package_release_linux.sh     # on Linux or in WSL, with podman
                                   # -> dist/RondoRecomp-<version>-x86_64.AppImage
```

Built in an Ubuntu 22.04 container (`tools/linux/Containerfile`, `tools/linux/build.sh`), so it
runs on glibc 2.35 or newer (SteamOS 3, Ubuntu 22.04, Debian 12, Fedora 36, Arch). The
container builds:
- SDL3 3.4.18, the version the Windows release uses. It is a shared library whose X11,
  Wayland, PipeWire, PulseAudio, ALSA, D-Bus and udev backends load at run time, so it needs
  only libc.
- The game and the Setup programs, linked against SDL3, with zlib and the C++ library static.

The release is an AppImage: one file, which is what a Steam Deck player adds to Steam. Its
folder is put together inside the container, so the image keeps exact permissions: the
programs are 755 and everything else 644. The container hands it back as a tar, and
`tools/package_release_linux.sh` makes the squashfs image (zstd) from that tar with the
host's `mksquashfs` (squashfs-tools 4.6 or newer). The image goes after the AppImage runtime
(type2-runtime 20251108, pinned by SHA-256; it carries its own FUSE, so the system needs no
libfuse).

Inside the AppImage:

| File | |
|---|---|
| `AppRun` | what the AppImage starts (`tools/linux/AppRun`), see below |
| `rondo` | the game |
| `RondoRecomp Setup`, `rondo_setup` | Setup with a window, and from the command line |
| `libSDL3.so.0` | used by Setup and the game; both find it next to themselves (`$ORIGIN`) |
| `version.txt`, `RondoRecomp.desktop`, `rondorecomp.png` | the version; the desktop entry and its icon (`tools/linux/make_icon.py`, drawn from shapes) |

The AppImage is read-only, so Setup puts the disc and a copy of the game outside it, in a folder of their own:
`~/.local/share/RondoRecomp/install` (`RONDO_HOME` sets another). `AppRun` passes three
folders on (`tools/frontend/programs.h`): `RONDO_APPDIR`, where the image is mounted (Setup's
programs); `RONDO_HOME`, where the game is; and `RONDO_APPIMAGE`, the AppImage file.
Started without options, it starts the game there. If there is no disc yet, it opens Setup's
window. If the game there is another version's (`build/version.txt`, which Setup writes),
it first runs `rondo_setup --rebuild`, which puts this one's in its place. `--setup` opens Setup's window, and
`--setup-cli` runs `rondo_setup`.

On Linux the game and Setup's window hand over in one process: the start screen's Setup
quits the game (saving as usual), then `exec`s Setup, and Setup's Play `exec`s the game (or
the AppImage). A new process would not work. Steam closes whatever a game leaves running
when its own process ends, and the AppImage stays mounted only while a process holds the
pipe its runtime opened. `SDL_CreateProcess` closes the files a child would inherit, so a
child loses that hold. `rondo --autotest-setup` checks this: the game opens Setup, whose
`--autotest-play` plays the game's `--autotest`. Each notes its process id in
`setup_autotest.log`, and `tools/updtest/appimage.sh` checks they are the same. On Windows
Setup starts as a process of its own, and the same test runs there too.

The tests run the same on Linux (in WSL):
- the package unpacked into an empty folder
- Setup from a zip and from unzipped folders (both discs)
- `--test-achievements` through the system's libcurl
- `--autotest`, `--autotest-start` and `--autotest-features`
  (`tools/updtest/linux_regression.sh`, on the install `tools/updtest/linux.sh` makes)

## macOS

```sh
tools/package_release_mac.sh       # on a Mac with Xcode's command line tools, CMake and Ninja
                                   # -> dist/RondoRecomp-<version>-macos-arm64.zip
```

Apple silicon only, macOS 11 or newer: the script works the app's minimum
(`LSMinimumSystemVersion`) out from the programs inside. The script builds:
- SDL3 3.4.18, shared and for macOS 11, since Homebrew's is only for the Mac that built it;
- the game and Setup against it (zlib is macOS's own).

It then puts `RondoRecomp.app` together and zips it with `ditto`:

| File | |
|---|---|
| `Contents/MacOS/RondoRecomp Setup` | Setup's window, and what the app starts (`tools/mac/Info.plist`) |
| `Contents/MacOS/rondo_setup` | Setup from the command line |
| `Contents/MacOS/rondo` | the game |
| `Contents/Frameworks/libSDL3.0.dylib` | for the programs (`@executable_path/../Frameworks`; the game also looks next to itself) |
| `Contents/Resources/sdk/sources.txt` | for the updaters of versions up to 1.6 (see Updates) |
| `Contents/Resources/version.txt`, `AppIcon.icns`, `README.txt`, `THIRD_PARTY.txt` | as in the AppImage; the icon is `tools/linux/rondorecomp.png` |

It is ad-hoc signed, not notarized: the first time, the player allows it in System Settings,
Privacy & Security, Open Anyway. The app is signed, so nothing is written into it. As with
the AppImage, Setup puts the disc and a copy of the game in a folder of the player's instead,
`~/Library/Application Support/RondoRecomp/install` (`RONDO_HOME` sets another): `rondo` with
`libSDL3.0.dylib` next to it.

Setup's programs call `rondo_mac_app()` (`tools/frontend/programs.h`) first. In the app, it
sets `RONDO_APP` (the app), `RONDO_APPDIR` (its `Contents/Resources`, which is also
`SDL_GetBasePath()` in an app) and `RONDO_HOME`, for them and for the game they start.
Opened from the Finder, the Setup window does what `AppRun` does
(`tools/setup/gui.c: mac_app_start`):
- it `exec`s the game when it is this version's (`build/version.txt` against the app's
  `version.txt`);
- it puts this version's in place first when it is another's;
- it opens Setup's window when there is no disc yet, or with `--setup`.

The game and Setup hand over with `exec`, as on Linux. LaunchServices keeps the process as
the app (its bundle id, name and Dock icon) through each `exec`. `RONDO_APP` being set tells
Setup that the game started it.

**Quarantine.** A browser marks what it downloads, and unzipping marks every file in the app.
macOS runs a marked program only once the player has allowed it. The player allows the app
they open, not a copy of a program from inside it: macOS would stop that with a "Not Opened"
dialog. So Setup takes the mark off the copy of the game it puts in the player's folder
(`put_file` in `tools/setup/main.c`).

**Updates** (`update_mac_app` in `tools/setup/install.c`):
1. Download `RondoRecomp-<v>-macos-arm64.zip` into `update/`, its size and SHA-256 checked.
2. Unpack it with `ditto` next to the app (`RondoRecomp.app.new/`). Setup downloaded it
   itself, so it carries no quarantine.
3. Run its `rondo_setup --rebuild`.
4. Only then rename the old app aside and the new one into its place.

An app that macOS runs from a read-only copy cannot be replaced. That happens when a
downloaded app was left where it was unzipped (App Translocation). Setup then asks the
player to move it to Applications first.

`tools/updtest/macos.sh` tests the whole of it from the zip:
- Setup from a disc;
- the app opened with `open`, then game → Setup → game, in one process;
- the game's own update from a local server, after which the app is replaced, still
  verifies (`codesign --verify --deep --strict`), and the restarted game's `--autotest`
  passes.

The game's `--test-achievements`, `--autotest`, `--autotest-start` and `--autotest-features`
pass on macOS as on the other systems. The Japanese disc's RetroAchievements hash is game 4855's.

## CHD

A `.chd` (MAME's compressed hunks of data, as `chdman createcd` makes it) is kept as it is:
the game reads it in place (`runtime/pce/chd.c`, under `disc.c`, which takes a `.chd` wherever
it takes a `.cue`). Setup takes one on its own or in the folder chosen with "Disc folder..."
(after the `.cue` files there), checks it and copies it into `game/en` or `game/ja`; nothing
is unpacked. The Japanese disc takes 270 MB that way, against 496 MB as a cue sheet and `.bin`
tracks. Setup up to 1.1 unpacked a `.chd` to a cue sheet and tracks; those installs keep
working, and running Setup again with the `.chd` replaces them with it.

The reader handles CHD version 5 with chdman's CD codecs: `cdlz` (LZMA, the LZMA SDK's
decoder, `third_party/lzma/LzmaDec.c`), `cdzl` (Deflate: a small
decoder of its own, so the game needs no zlib) and `cdfl` (FLAC: a small decoder of its own
for the 16-bit stereo frames chdman writes). Plain `lzma` / `zlib` hunks and uncompressed ones
work too. It refuses, saying why, an older version (chdman copy updates it), another codec
(such as `cdzs`, zstd) and a `.chd` that needs a parent. Sectors whose sync header and ECC
`cdlz` / `cdzl` left out have them rebuilt, and every hunk is checked against the CRC-16 in
the map as it is read. The last 4 hunks read stay decoded (a hunk is 8 sectors), so CD audio
decodes a hunk about 9 times a second; reading runs at about 65,000 sectors a second, and the
game's largest load (352 sectors) takes about 5 ms.

The tracks sit where chdman extractcd would put them, a file per track: a pregap the `.chd`
stores (`PGTYPE:V...`) is `INDEX 00` and one it does not is a `PREGAP` gap, a postgap (never
stored) reads as zeros at the end of its track, and audio comes back as little-endian samples.

Setup reads the first data track's sectors 1 and 2 first (`discid_identify`), so a disc that
isn't Rondo of Blood is turned down at once; then every hunk is checked before the copy, so a
damaged `.chd` fails in Setup at the hunk ("hunk 14361 of 27663 does not check out") rather
than in the game.

Tested with the Redump-sourced Japanese disc (`Akumajou Dracula X - Chi no Rondo (Japan)
(FABT, FACT).chd`, 22 tracks, `cdlz,cdzl,cdfl`): `build/chd_test <disc.chd> <disc.cue>` reads
all 220,662 sectors the same as the cue sheet and tracks Setup 1.1 unpacked it to (Windows and
Linux), with the same fingerprint, language and RetroAchievements hash. Setup's check and copy
take about 3 s. `--autotest` and `--autotest-features` (into Stage 1) pass. Setup 1.1's
unpacked tracks matched a trurip dump of the disc to the byte in all 20 audio tracks and in
every data sector from `INDEX 01` on, except how the first 75 pregap sectors and the last
sector of each data track are framed (zeros in the Redump image, empty Mode 1 sectors in
trurip's), which the game never reads.

### Audio tracks that aren't CD audio

Some copies of the disc, the translated one's above all, come with MP3, Ogg Vorbis or FLAC tracks, WAVs of another
rate, or samples with their bytes swapped (`MOTOROLA`, or cdrdao's `BINARY`). The game reads its audio tracks as CD
audio, and as that they are loud noise (up to 1.6 it played them so). Setup turns them into CD audio in its own copy of the disc
(`tools/setup/tracks.c`: `NAME.cd.bin` next to the file, and the cue sheet names it), as it imports a disc and on every
repair and update, so an update mends an older install. What a file is goes by its first bytes; swapped samples show in how far apart
neighboring ones are. A disc opened without Setup plays compressed tracks as silence and `MOTOROLA` ones as they should be
(`disc_audio_kind`).

## Virtual Console

Setup also imports Rondo of Blood from the Wii's and the Wii U's Virtual Console
(`tools/setup/vc.c`): a `.wad`, or a Wii U title as a WUP (`title.tmd`, `title.tik`,
`NNNNNNNN.app`), each on its own or in a zip or 7z. A 7z is read with the LZMA SDK's decoder
(`tools/setup/sevenzip.c`, `third_party/lzma`). The Virtual Console disc becomes an ordinary
cue sheet in `game/en/`, and from then on nothing tells it from a disc.

**Keys.** Both are encrypted, and the console's common key is the player's to supply.
RondoRecomp ships no keys. Setup looks for `keys.txt`, `otp.bin`, `keys.bin` and
`common-key.bin`:
- next to the input and in the folder above it;
- next to Setup, and in the AppImage's game folder;
- in the file `--keys` or `RONDO_KEYS` names, or the one Setup's window asks for.

It tries every 32-hex-digit key in a text file (Cemu's `keys.txt` has hundreds), and every
16 bytes at a multiple of 4 in a small binary one, such as a Wii U's `otp.bin` or a Wii's
BootMii `keys.bin`. Each is tried as the common key and as the title key itself. The right
one decrypts the start of content 0 to the file system's `FST` (Wii U) or the banner's `IMET`
(Wii). With no key, `rondo_setup` exits with 4, and the window then asks for the file.

**Wii U.** Content 0 is the title's file system. Hashed contents are in 0x10000-byte blocks:
0x400 bytes of hashes, decrypted with a zero IV, then 0xFC00 bytes of data, whose IV is the
block's entry in those hashes. The game is `/content/pceemu/pce.pkg`: a u32 length, then
files, each a u32 size (little-endian), a NUL-terminated name and the data.

**Wii.** The ticket and TMD come after the header and certificates, and then the contents
(64-byte aligned; IV: the content's index). Each content is checked against the TMD's SHA-1.
The game is content 5, a U8 archive (an LZ77-compressed one, types 0x10 and 0x11, would do
too). It holds `KMCD3005.hcd` and the tracks `KMCD3005_NN.bin` and `.ogg`, plus the
emulator's files: `config.ini`, the manual, and `syscard3P.pce`, the System Card, which
RondoRecomp doesn't use. For the key test, the largest content's first block must decrypt
to the U8 or LZ77 header. Content 0 starts with the title's name (`DRACULAX.1002031`), not
the usual banner header.

**Without a key**, a `.wad` that Dolphin has installed is read from Dolphin's Wii storage.
Dolphin keeps installed titles decrypted, in `title/<id high>/<id low>/content/`. Setup
looks for the storage:
- where `NANDRootPath` in Dolphin's `Dolphin.ini` puts it;
- otherwise in the usual places: `%APPDATA%\Dolphin Emulator\Wii`,
  `Documents\Dolphin Emulator\Wii`, `~/.local/share/dolphin-emu/Wii`, and Flatpak's
  `~/.var/app/org.DolphinEmu.dolphin-emu/data/dolphin-emu/Wii`.

The contents are checked against the WAD's TMD. The player can also choose such a
`content` folder (`title.tmd` with a Wii title id) with "Disc folder...".

**The disc.** Both have a track list, `CDROM.hcd`, with one line per track:
`track02,code ,track02.bin,004040,010299` gives the number, `audio` or `code`, the file, the
start as LBA + 150, and the length in sectors. The tracks themselves are:
- data tracks: zlib blocks of 128 2048-byte sectors, with a u32 count, then count × (u32
  offset, u32 size);
- audio tracks: Ogg Vorbis at 32 kHz (stb_vorbis, `third_party/stb_vorbis`).

Setup writes:
- `Track NN.iso` for each data track (`MODE1/2048`);
- `Track NN.wav` for each audio track, resampled to 44.1 kHz with a windowed sinc
  interpolation (441 phases from 32 kHz);
- a cue sheet whose `PREGAP`s and `INDEX`es put every track where it is on the disc.

Lengths are cut at the next track's start, because the lists let some tracks overlap.

The audio track after a data track has a 2-second pregap, which the two lists show
differently:
- **Wii U:** the track starts where the data ends, so its first 150 sectors are the pregap
  (`INDEX 00`, then `INDEX 01` at 00:02:00).
- **Wii:** a gap comes before the track, so the gap is the `PREGAP`.

Either way the track starts where it does on the disc.

On both discs the second data track (22) is a copy of track 2's first 10,000 sectors. The
Wii leaves it out, and the Wii U has the untranslated one, so Setup makes track 22 from
track 2. An audio track whose file is missing becomes silence. The Wii lacks track 1, the
warning a CD player plays, which the game never plays.

What the releases hold (checked against the discs):
- **Wii U:** the English translation. Its track 2 is the English disc's to the sector: the
  "English translation" disc image is Konami's Virtual Console translation, and the import
  matches that disc in all its data. So the disc fingerprint and RetroAchievements' hash
  (game 4855) are the English disc's.
- **Wii (the USA and the European `.wad`):** the original Japanese game, untranslated. No
  translation is anywhere in the title, not in the emulator either. Track 2 is the
  Japanese disc's to the sector, and the import matches that disc in all its data. The two
  releases differ only in the manual, `TITLE.TXT` and `config.ini`.
- **The audio:** Ogg Vorbis, 32 kHz on the Wii U and 48 kHz on the Wii. The Wii U's matches
  the disc within 3 frames (40 ms) for most tracks, with a correlation of 0.98 to 0.99.
  Track 3 starts about 0.7 s early, and tracks 20 and 21 are slightly re-edited.

The full set of tests (`--test-achievements`, `--autotest`, `--autotest-start`,
`--autotest-features`) gives the same results as with the discs.

The WAD's decryption was tested on a WAD re-encrypted under a made-up key, since there's no
Wii key at hand. Its own SHA-1s check the result. The Wii releases themselves were tested
through Dolphin's installed copies.

## Updates

From 1.0, an installation updates itself from the GitHub releases
(`tools/frontend/update.h`, `tools/setup/install.c`):

1. **Check.** The game asks GitHub's API for the latest release when it starts
   (`check_updates` in settings.ini, on by default), on a thread of its own (`http.c`).
   Setup's window asks too. A release counts when its tag (`v1.1`) is newer than
   `RONDO_VERSION` and it has a package for this system. The start screen then shows a
   notice, and the Updates page shows the first points of the release notes' "New in"
   section.
2. **Download.** "Download and install" starts `rondo_setup --update` with its output
   piped back to the game, which shows one bar for the whole update, the step's name and
   the time so far. Setup turns each step's progress into a share of the whole
   (`whole_progress` in install.c), nearly all of it the download. On Windows it runs
   without a console window (`tools/frontend/child.c`).
   Setup asks GitHub again and downloads the package into `update/`. Its size and SHA-256
   are checked against the asset's `digest` in GitHub's answer.
3. **Unpack** into `update/new/`: zip on Windows; tar.gz on Linux, with the file modes
   kept. Paths that would land outside it are refused.
4. **Install.** Each top-level file and folder of the package is renamed into place. What
   was there is first renamed into `update/old/`. A rename works even for a program or DLL
   that is running, like the game and Setup itself. If anything fails, everything is put
   back.
5. **Ready.** The new `rondo_setup --rebuild` checks the installed disc, puts the player's
   icon in the game and removes what older versions left. If that fails, the old files are
   put back.
6. **Restart.**
   - The game restarts as the new version: `execv` on Linux, keeping the same process, so
     Steam keeps track of it; a new process on Windows.
   - The new game removes what is left of `update/` (the old files that were in use).

From the Linux AppImage, steps 3 to 5 are different:
1. The new AppImage is downloaded next to the old one (`<name>.new`) and checked.
2. It puts its game in place (`--setup-cli --rebuild`). If that fails, it is deleted, and the
   game is left as it was.
3. Only then is it renamed over the old AppImage, so the name Steam starts stays the same.
   The running game keeps its old, now unnamed, image until it exits.
4. The game restarts through the new AppImage, with `execv` again.

Each release has one package for each system: `RondoRecomp-<v>-windows-x64.zip`,
`RondoRecomp-<v>-x86_64.AppImage` and `RondoRecomp-<v>-macos-arm64.zip`. (A Linux installation
from a folder looks for `-linux-x86_64.tar.gz` packages, which releases no longer have.)

Versions up to 1.6, which built the game on the player's PC, update to them too:
- They look for a Windows package without their compiler first (`-update-zig<version>.zip`) and take the full one when
  there is none.
- They want `sdk/sources.txt` in a package. The packages have one, which says why it is there.
- They then run the new `rondo_setup --rebuild`, which removes the compiler, the sources and the generated code.

To test without publishing:
- `RONDO_UPDATE_URL` points the check at another release JSON, for example one served from
  `http://127.0.0.1`.
- `RONDO_UPDATE_FROM` makes the installation pretend to be an older version.
- `rondo --autotest-update DIR` goes through the start screen and the Updates page,
  installs the update, then restarts into `--autotest`.

`tools/updtest/windows.sh` and `tools/updtest/linux.sh` run this against a local server for
each case:
- `good`: a normal update
- `badsum`: a wrong SHA-256, which is refused
- `broken`: a package without the game, which is refused
- `fails`: a package whose Setup cannot run: the old version is put back
- `github`: the real latest release on GitHub

`FROM=<an older release's package>` starts from an installation of that release.

`tools/updtest/linux.sh` tests a Linux folder installation, from the tar.gz packages releases had
before the AppImage. `tools/updtest/appimage.sh` tests the AppImage, in WSL too:
- Setup imports a disc through it.
- The game starts through it.
- The game updates itself from a local server offering the same AppImage, and restarts
  through the new one.

## RecompLauncher

RecompLauncher (recomplauncher.com) installs the releases and starts the game. Up to 1.5.1 the
Windows release told it nothing: before Setup has run the only program in it that is not a
setup was the compiler those versions came with, which then got started instead of a game (issue #29:
its help text and "closed with code 1 after 0 s"). `recomplauncher.json`, at the top of the Windows zip, in
the AppImage and next to the app in the macOS zip, now says how to set the game up and what to
start (the format: github.com/elripalda/RecompLauncher-SDK, `docs/guide.md`):

- It asks for the disc (`.cue`, `.chd` or `.zip`) and runs `rondo_setup --prepare --game=DISC
  --done=FILE` (`prepare` in `tools/setup/main.c`; AppRun and the macOS app pass `--prepare` on
  to it). That prints `progress 0.42 Copying your disc` lines, says `wrong-input game <why>` for a disc
  it refuses, and leaves FILE in the launcher's data folder when the game is ready.
- The launcher runs the step again after each new release. A disc installed already is not read
  again (`build/disc.txt`: which file it came from), so the step goes by `game/`, without
  the player's copy too (`keeps_copy`); a game this version got ready is left as it is.
- It starts `rondo.exe --play` (on Linux and macOS the AppImage or the app with `--play`).
- Started by it (`RECOMPLAUNCHER` set), the game and Setup do not look for updates: it installs
  them (`rondo_launcher`, `tools/frontend/programs.h`).
- `saves` and `folders` name the profile folder's places on each system.
