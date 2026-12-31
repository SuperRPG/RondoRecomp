# Rondo of Blood decompilation

C that does what the code of *Castlevania: Rondo of Blood* (*Akumajou Dracula X: Chi no Rondo*, PC Engine Super CD-ROM²,
Japan) does, written from the game's own instructions and checked against them. [RondoRecomp](../README.md), the PC port,
runs it.

It includes no assets from the game: no graphics, sound, text, levels or tables, which the C reads from the player's own
disc as the game does. Checking it, as building the port, takes your own copy. RondoRecomp's MIT license covers the port,
not this folder: the game is Konami's.

To build the port from it you need nothing of the below: `src/`, `include/` and `port/` are ordinary C, compiled with the
rest.

## What runs it

This is the game the port runs, all of it: the logo, the opening, the menus, the story's scenes, the levels and the endings,
the waits for the next screen and the interrupts, for the Japanese disc and the English patch alike (what the patch does
its own way is in `src/system/english.c`). `src/runtime.c` starts it at power-on.

The game loads its code from the disc a part at a time and finds what to call in tables on the disc, by address. Those
addresses become functions here in `port/bindings.c`, which has the address, the length and a sum of the code of each: what
is loaded says which function it is.

A HuC6280 interpreter takes over in two cases. A save state of version 1.6 or older may be in the middle of a frame of the
original's code: it ends that frame. And code that isn't known here would run on it, which hasn't come up on either disc;
`rondo.log` says if it does.

## State (2026-12-28)

Every function that was found is written: 4,958, in 306 files. They are compared with the original by running both from the
same state of the machine, and comparing the memory, the video and sound chips and the registers after it:

- 3,259 agree in every one of 163,385 states recorded while playing;
- 1,671 others agree in states made up from those. Six differ in some of them, in states the game can't get into (a step past
  the end of its table) or by design (stage 4's swinging arm, of which a wide picture can hold two);
- 26 weren't reached by any, most of them in menus: copying files, the stage map, saving when there is no room;
- played side by side with the original, frame by frame, over a run of the whole game and every stage with both heroes, more
  than 99.9% of the frames are the same. The rest differ in how far a load had come when the frame ended.

That is strong evidence, not proof.

## Tools (`python decomp/tools/...`)

They need Python 3.10, clang (MSYS2's, or set `CC`) and your own disc image. What they make of the disc goes to
`work/decomp`, which git ignores.

- `trace_all.sh`, `map.py`: play the game and record it; find its functions in the recordings.
- `who.py`: who calls a function, and what it calls. `name.py`: gives one a name.
- `check.py`: compares every function with the original (above). Its help has the rest.
- `lockstep.py`: plays the game twice at once, original and C, and compares them after every frame.
- `times.py`: how long the original took for each function, for the game to slow down where it did.
- `lift.py --port`: writes `port/` anew, after functions were named, added or timed.
- `tour.c`: pictures of any room, as wide as you like.

`GUIDE.md` has the style of the source and the way from a draft to a finished file. `config/` has the names, all of them
ours: the game has none.
