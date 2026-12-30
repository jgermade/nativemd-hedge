# nativemd-hedge

*Sonic the Hedgehog* and *Sonic the Hedgehog 2* (Mega Drive / Genesis, revision 01) as C, running
natively on [nativemd](https://github.com/jgermade/nativemd): not an emulator, and no original 68000 or
Z80 code left to run. Every routine that a player can reach is C, and each one is checked against the
original, bus access by bus access.

**No ROM and nothing from the games' art or music is in this repository.** The C reads them from the
ROM, which the scripts rebuild on your machine from Sonic Retro's disassemblies. Please own the games.
Sonic the Hedgehog is SEGA's; this is a non-commercial project with no relation to SEGA. See
[LICENSE.md](LICENSE.md).

## Playing

In a browser: <https://jgermade.github.io/nativemd-hedge/>, once there is a release; it asks for your ROMs, which stay in
the browser. The [releases](https://github.com/jgermade/nativemd-hedge/releases) have the players for Linux
(both games) and a Mac app (Sonic 2, Apple silicon); they ask for your ROM too. Or built here, ROM included:

A Mac or Linux, with a C11 compiler, CMake 3.19 or later, Ninja, Python 3, Lua 5.4, git, bash 4.3 or
later and SDL2 (`brew install cmake ninja lua sdl2 bash`; `apt install cmake ninja-build lua5.4 libsdl2-dev`).

```sh
git clone --recursive https://github.com/jgermade/nativemd-hedge
cd nativemd-hedge
./play.sh sonic2            # or sonic1; the first time it builds everything, in work/
```

Esc opens the menu: video, mods, savestates. Options are kept between runs. More options of the
player: `--region jp|us|eu`, `--windowed`, `--fullscreen`, `--scale N`, `--no-vsync`, `--mod NAME[=VALUE]`.

Keys: arrows, A / S / D = A / B / C, Z / X / C = X / Y / Z (not used by Sonic 1; games see
them once nativemd has the 6-button pad), Enter = Start, Alt+Enter (Cmd+Enter on macOS) =
fullscreen, P = pause, F = frame delay (with VSync: lower input lag; V and F only with the HUD on), M = mute, Tab (held) = fast forward, Caps Lock = HUD (frames per second, region
and rate, VSync, display refresh; the frame rate is always in the title), V = VSync on / off, Esc = the menu (video settings, the mods, quit). A game controller works too
(D-pad or stick, A / B / X = A / B / C, Start).
In a two-player game the keyboard is shared, by the keys' places: player 1 R / D / F / G (up, left, down,
right), Q / A / Z = A / B / C, W / S / X = X / Y / Z, 1 = Start; player 2 the arrows, J / K / L, U / I / O,
Enter = Start; P, H and F are then not the player's own keys. Two controllers: the first is player 1's.

## Mods

Both players start with some mods on; the verification tools start with all of them off, and the
games are then the original ones.

**Sonic 2** (`s2-play` starts with them on, and fullscreen; `--mod NAME=off`): `input-early`
(lower input latency), checked by `sonic2/scripts/input_early.sh`, and widescreen (`--width 336-480`,
or `--mod width=auto` for the window's; `--mod wide-ends=black`, `--mod wide-hud=view`; in the menu,
Graphics), checked by `sonic2/scripts/widescreen.sh`, and see-through effects (`--mod shield=1-4`, 4 the smooth
pulse; `--mod waterfalls` or `waterfalls=filled`; `--mod bushes`; `--mod walls`, the
player and the shield kept behind walls; `--mod springs`, smooth caps;
`--mod fixbugs`, the original's errors), checked by `sonic2/scripts/see_through.sh`,
and the two-player game in full resolution (`--mod two-player`, s2-play's default, or `two-player=sides`), checked by
`sonic2/scripts/two_player.sh`.

**Sonic 1**: widescreen (auto by default: as wide as the window, which opens at the screen's proportion; `--width 336-480` for a fixed width, `--mod width=off` for 320; `--mod wide-hud=view` keeps the HUD where the console had
it), `--mod fixbugs` (the disassembly's FixBugs = 1, checked against that build by
`scripts/fixbugs.sh`), `--mod input-early` (the pad read when the frame's code starts:
one frame less input lag, 1 frame from the pad's sample to the picture with early display;
checked by `scripts/input_early.sh`), `--mod shield=N` and `--mod waterfalls=...` (see-through shield, Green Hill's
waterfalls). All of them can also be changed while playing, in the menu (Esc). Playing
(`s1-play`) starts with the shield's smooth shine, the waterfalls' falling drops,
the lower input latency and the bug fixes on; the verification tools start with every mod off.

**Both games**: `--mod sonic-sprites-file=PATH` takes Sonic's sprites from your own copy of the hack *Sonic 1
Definitive*, by Inferno; it is not included. In Sonic 2, lying down, the corkscrew's tumble, hanging by the
hands and Super Sonic keep the game's own; checked by `sonic2/scripts/sonic_sprites.sh`.

## In a browser

`web/build.sh VERSION` makes the page, with both games as WebAssembly, in `work/web/site` (it needs
[Emscripten](https://emscripten.org)); serve it with any web server (`python3 -m http.server -d work/web/site`).
The page also takes the ROM of *Sonic 1 Definitive*, for the mod of Sonic's sprites in both games.
`web/check.sh` runs both games as WebAssembly in node and compares them with the native build: every bus
access, the final state and the sound.

### In a launcher

Each release has `hedge.tar.gz`, both games as an engine of [@wasm-gaming/engine-specs](https://github.com/wasm-gaming/engine-specs)
(`engine/`): the SDK (`hedge.sdk.js`), which knows by the ROM which game it is, and its app (`app/app.js`). The options and
savestates are kept in the browser's private files (OPFS), in `hedge/<namespace>/`. `packaging/engine.sh VERSION` makes it, after `web/build.sh`;
`web/engine-test.cjs` tries it in a browser.

## How it is checked

```sh
sonic1/scripts/check.sh     # about 45 minutes on 4 cores
sonic2/scripts/check.sh     # about an hour, and up to 40 GB of disk while it runs
```

On a Mac they need GNU tools first in the PATH (`brew install coreutils gnu-sed grep`), and numpy for the sound.
Sonic 1's:

- every routine's suite on captured game states (pad scripts through every zone, the
  special stage, the endings, debug mode), fuzzed states and hand-built edge states
  (`edge_states.py`), comparing every bus access and the registers / RAM after;
- a coverage report: instructions reachable from each routine that no state executes
  (0); the detail in `work/s1/coverage.txt`;
- runs with the C against runs without it (`s1-hybrid --no-c`, the Z80 program in both)
  and native runs (`--native`: the engine alone): identical traces and final states over
  65 runs (title and demos, every zone, the special stage, the continue screen, both
  endings and the credits, the regions, debug mode, the checksum-error screen);
- the sound against two reference emulators (a sound test ROM, segment by segment; the
  title music).

Sonic 2's does the same with the attract mode, every zone, the boss fights, the special stages, the
endings, the menus and the sound driver. One difference is by design: the games do not slow down, as
the console's lag frames are outside the engine's contract.

## What is where

- `sonic1/`, `sonic2/`: each game's C (`src/`), scripts, and every routine with how it is checked
  (`ROUTINES.md`). `common/`: the C both share.
- `nativemd/`: the engine (git submodule).
- `web/`: the page that plays them in a browser. `engine/`: the same for launchers. `packaging/`: the releases' files.
- `.github/workflows/`: `build.yml`, each commit to main checked and built; `release.yml`, by hand, the next
  version (patch, minor or major): the same, then the GitHub release and the page.
- `toolchain/`: the assembler the disassemblies need, fetched and built.
- `test-roms/`: small ROMs of our own that check facts about the hardware.
- `AGENTS.md`, `STACK.md`: rules for who works here, agents too; `ROADMAP/`, the plan; `RECORD/`, the log.
- `sonic2/scripts/app_macos.sh VERSION`: a Mac app of Sonic 2, which asks for the ROM.

## Thanks

To [Sonic Retro](https://sonicretro.org) and everyone who worked on
[s1disasm](https://github.com/sonicretro/s1disasm) and [s2disasm](https://github.com/sonicretro/s2disasm):
the C was written from them, with their names. To flamewing (AS) and Clownacy (p2bin). To Sonic Team and
SEGA, for the games.
