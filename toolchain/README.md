# Toolchain

The tools that rebuild the Sonic disassemblies bit-perfect. `build.sh` fetches their sources from
GitHub at pinned commits and builds them into `$WORK/bin` (default `./work/bin`).

| Tool | Source | Licence |
|---|---|---|
| AS (`asl`) | `flamewing/asl-releases` @ `4d342b19` (tag `snapshot-v1.4.2.20261010-run38090250819`) | GPL-2.0 |
| `p2bin` | `Clownacy/p2bin` @ `396d050f`, with its submodules `accurate-kosinski`, `clownlzss` and `clowncommon` | 0BSD (p2bin); see each |

The official AS (build 317) does not assemble s1disasm; the fork is required. These are build tools
only: nothing from them is in this repository or linked into the games' C.

Sonic 2's saxman (the compressor of its sound driver) is built by `sonic2/scripts/build_rom.sh` from
the sources s2disasm ships (`build_tools/source_code`, at the pinned commit); the disassembly's
bundled binaries are replaced by ours before the build.
