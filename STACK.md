# STACK.md

What is particular to this project; the generic rules are in [AGENTS.md](AGENTS.md).

## Rules

- Never commit ROM images, art or music from the games, captured states (`*.nmds`), traces or build
  outputs.
- Game C is written against the nativemd contract (`nativemd/docs/contract.md`). Every routine that
  gets C gets a suite in its game's `scripts/check.sh`: captured states, fuzzed states and edge
  cases, plus runs with the C compared with runs of the original code.
- Mods are off in the verification tools, and a mod that is off changes nothing: not one bus access.
- No ROM leaves a CI job: not in an artifact, nor in a cache.
- Engine changes go to nativemd, not here; update the `nativemd` submodule afterwards.

## Verification commands

- `sonic1/scripts/check.sh`: ends with `sonic1: all checks pass`.
- `sonic2/scripts/check.sh`: ends with `sonic2: all checks pass` (up to 40 GB of disk while it runs).
- `web/check.sh`: ends with `web: all checks pass` (after a change to the engine or the build; it needs Emscripten).
- `node web/engine-test.cjs`: ends with `engine: all checks pass` (after a change to `engine/` or `packaging/engine.sh`; it needs
  Playwright, both ROMs built, and `web/build.sh` and `packaging/engine.sh` run before; not in CI).
- After a change to a mod: that game's scripts for it (`sonic1/scripts/mods.sh`, `sonic2/scripts/see_through.sh`,
  `widescreen.sh`, `two_player.sh`, `input_early.sh`, `sonic_sprites.sh`; this one needs the player's own copy of
  Sonic 1 Definitive, `work/s1/s1definitive.bin`).

On a Mac, with bash 4.3 or later and the GNU tools first in the PATH (README.md).
