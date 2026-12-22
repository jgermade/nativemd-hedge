# Test ROMs

Small Mega Drive test ROMs (ours: sources only; the built ROMs are never committed) that check the hardware facts nativemd's contract assumes
(`nativemd/docs/contract.md`). Each ROM runs one group of checks once and stops.

| ROM | Checks |
|---|---|
| `romwrite` | byte, word and long writes to ROM with no mapper have no effect |
| `movel` | MOVE.L to memory writes the high word first, except to -(An) (low word first) |
| `tas` | TAS does not write back on the Mega Drive; flags from the value read |
| `busword` | a word access to an 8-bit device (Z80 space, I/O) is one device access |

Besides the checks, `sound/sound.asm` plays one second each of an FM sine, a PSG tone, PSG
noise, a DAC square, an FM timbre (algorithm 4, feedback), an FM envelope, a PSG chord at
three attenuations and periodic noise (no checks of its own: its sound is compared).
`./sound.sh` records it on nativemd and on the reference emulators and checks nativemd's
against theirs segment by segment: levels relative to the FM sine within the references'
range, pitch within 0.1 Hz, spectral shape within 3 dB, envelope (exit status 1 if not).

## Results

- **On screen**: green background when every check gave the expected (contract) value,
  red otherwise. This is what to look at on a console or a MiSTer.
- **In RAM** at $FF0000: `NMDT` (written last), the number of checks, the number of
  mismatches, then an observed / expected word pair per check. nativemd reads this from
  emulators and from its own oracle (`nativemd/tools/refemu/run.sh`).

## Building

`./build.sh` assembles `tests/*.asm` into `build/*.bin` with this repository's toolchain
(AS and p2bin, `toolchain/`; built into `work/bin` on first use). `ASL=... P2BIN=...`
override them.

Run them on nativemd and the reference emulators from the nativemd submodule:
`test-roms/run.sh` (builds nmd-oracle and the reference emulators on first use).

## Running on hardware or a MiSTer

Copy a `.bin` to a flash cartridge or to the MiSTer Genesis core's folder and start it. The
screen turns green or red within a frame. Report the colour per ROM (and, if red, which ROM)
so the contract can be confirmed or corrected.

## Writing a test

Include `common/start.asm` first, define a `Test` subroutine that records its checks with
`CHECK Dn,#expected` (a5 points at the next result slot; d5-d7 are reserved), and include
`common/end.asm` last. Add a control check where a test could pass by accident (for
example the opposite order of a MOVE.L must give a different result).
