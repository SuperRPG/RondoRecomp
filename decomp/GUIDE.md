# How the decompiled source is written

The C in `src/` is the game's code: every function there does what the original's does, down to what it leaves in the machine's memory,
and is checked for that against the original (below). Within that, it should read like the source of a game, not like a listing.

## Where things are

| | |
|---|---|
| `src/system/` | start, modes of the game, interrupts, disc, video chip |
| `src/objects/` | what all objects share: the loop over them, making, moving, animating, hits, the sprite table |
| `src/hero/`, `src/weapons/` | the two heroes; whips, subweapons, item crashes |
| `src/enemies/`, `src/items/`, `src/scenery/` | objects of several stages: one file for each kind, or for several that belong together |
| `src/stage0/` ... `src/stage7/`, `src/final/` | each stage's own code, enemies and bosses, as the disc has it: it is loaded with the stage. An `x` is the other route: `src/stage2x/` |
| `src/level/` | rooms, the camera, backgrounds and their layers, raster effects, tiles and colors |
| `src/scenes/` | openings and endings of stages, menus, texts |
| `src/sound/` | the sound driver |
| `config/functions.tsv` | the functions' names, by id: bank, address and a hash of the original's bytes |
| `config/ram.tsv` | the names of the work RAM; `include/ram.h` is made from it |
| `config/*.tsv` | what the tools have to be told: registers, times, kinds of objects, code for the wide picture |
| `tools/` | the lifter, the drafts and the checker |

Names are given with `tools/name.py`, which turns down what is taken:

    python decomp/tools/name.py fn 70_BAF3_071a eye_sleeps
    python decomp/tools/name.py ram 3BD3 1 hero.crouches "1 while the hero crouches"

## From a draft to source

`tools/draft.py` turns each function of the game into a draft: plain C that is right already, with names where there are some.

1. `python decomp/tools/who.py FUNCTION` says who calls it, what it calls and which objects it belongs to; `--ram ADDRESS` who uses a byte.
2. Work out what the code does, and name its functions.
3. `python decomp/tools/adopt.py decomp/src/enemies/bat.c DRAFT...` starts the file, with the names given so far.
4. Make it readable (below).
5. `python decomp/tools/check.py GAME.CUE --mine decomp/src/enemies/bat.c` runs each function of the file both ways, from states
   recorded in the game and from made-up ones, and compares everything: memory, video chip, sound chip, registers.

`src/enemies/peeping_eye.c` is what a finished file looks like.

## Style

* The file starts with what this is and how it behaves, as a player sees it, in a few plain sentences.
* A function's name says what it does, with the object first: `eye_opens`, `eye_orb_swings`. Two words at least; no addresses in
  it. Many enemies have a copy of their code in each stage: a name that is taken gets the stage after the object's, `skeleton_s4_throws`.
* What an object keeps in the fields all share gets its own name at the top of the file: `#define orb_length obj.v6`, then
  `orb_length[x]`. The same for a kind, a state, a flag or a limit with a meaning: an `enum`. A number that only is a number stays one.
* `x` is the object's slot, as everywhere in the game; other slots are named for what is in them (`eye`, `orb`, `whip`).
* Places and speeds are one number where the code treats them so: `set_speed_x(x, 0x0180)`, `add_y(x, 4)`, `AT_X(x)`; two bytes of
  another kind: `set_pair(&high[x], &low[x], v)`, `add_pair(...)`.
* `tmp[]` and `arg[]` are the original's scratch bytes. They are for what one function hands to another (a draft says which: `takes`,
  `gives`); anything else is a local variable, with a name.
* Loops are `for` or `while` with a condition, not `for (;;)` with a way out in the middle; no `goto` unless everything else is worse.
  Early returns are good. Results nobody can explain (`a2`, `t3`) get a name or go away.
* What comes from the game's tables is read by address: `rd(0xBAAC + n)`, `nth(table, n)`, `rd16(p)`. A table that is used in several
  places, or whose use isn't plain, gets a name: `enum { ANGLES = 0xB2D5 };`. The table's contents never go into the source, nor does
  a listing of the original.
* The same code several times over (the game has many copies, one for each stage's bank) is written once as a `static` function, which the
  others call. Every function of the original keeps its own entry, though: they are found by their addresses.
* `SEEN_PAGE`, `SEEN_LOW`, `from_the_edge`, `view.` are the wide picture's (`view.h`): in 4:3 they are the original's plain X. They stay.
* The game's mistakes stay too, with a word about them.
* Comments say what the code doesn't: why, and what it is for the player. American English, short sentences. Lines up to 120 columns.
