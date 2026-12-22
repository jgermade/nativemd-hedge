# Sonic 1 routines in C

Status of the decompilation (REV01). Every routine here passes `scripts/check.sh`: its suite
on captured, fuzzed and edge states, and the hybrid-with-C vs hybrid-without-C comparison.

| Address | Routine | File | Outputs compared | States (captured + fuzzed + edge) | Calls: 6000 demo frames / 4000 game frames |
|---|---|---|---|---|---|
| $0029AC | RandomNumber | common/math.c | d0, d1, CCR | 2 + 500 | 5 / 7 |
| $0029D2 | CalcSine | common/math.c | d0, d1, CCR | 64 + 256 (every angle) | 7 860 / 2 212 |
| $002C6A | CalcAngle | common/math.c | d0–d4 | 64 + 2000 + 15 | 2 001 / 1 893 |
| $00DC40 | ObjectFall | common/obj.c | d0, d2, d3, CCR | 64 + 1000 | 2 913 / 2 435 |
| $00DC6C | SpeedToPos | common/obj.c | d0, d2, d3, CCR | 64 + 1000 | 7 194 / 6 416 |
| $00DC92 | DisplaySprite | common/obj.c | d0, a1, CCR | 64 + 1000 + 64 | 103 772 / 62 864 |
| $00DCB0 | DisplaySprite2 | common/obj.c | d0, a2, CCR | 0 + 1000 + 64 | 0 / 0 |
| $00DCCE | DeleteObject | common/obj.c | d0, d1, a1, CCR | 46 + 200 | 418 / 188 |
| $00DCD0 | DeleteChild | common/obj.c | d0, d1, a1, CCR | 57 + 200 | 43 / 44 |
| $00E11A | FindFreeObj | objects.c | d0, a1, CCR (Z = found) | 64 + 100 + 6 | 497 / 284 |
| $00E130 | FindNextFreeObj | common/obj.c | d0, a1, CCR | 0 + 129 + 48 | 48 / 0 |
| $00ADA2 | AnimateSprite | animate.c | d0, d1, a1, CCR | 55 + 1100 + 600 (synthetic scripts) | – / 10 542 |
| $00DF0C | ChkObjectVisible | animate.c | d0, d1, CCR | 81 (MZ demo) + 2000 + 28 | rare (MZ, LZ, SLZ objects) |
| $00DF34 | ChkPartiallyVisible | animate.c | d0, d1, CCR (FixBugs = 0) | 0 + 2000 + 204 | rare (MZ, LZ pushable blocks, barriers) |

### Level collision (collision.c)

Every register they write is compared (d0–d6, a1–a4, CCR): callers keep d4, a1, d3...
Edge states are synthetic level geometry (`edge_states.py`, 2000 per routine): random layout
bytes for the 3x3 chunks around the probe (blank, normal, special, the loop chunk $A8),
random chunk contents (block ids, flips, solidity), random d5 / d6 / a3 / looping bit.
FixBugs = 0: blank chunks give a1 = $FFFFFF00; FindFloor2 / FindWall2 clobber d4.
FindFloor / FindFloor2 / FindWall / FindWall2 are shared with Sonic 2 (`common/collide.c`).

| Address | Routine | States (captured + edge) | Reached in the Green Hill game |
|---|---|---|---|
| $0150C4 | FindNearestTile | 300 + 2000 | every frame; special (loop) chunks only in edge states |
| $015136 | FindFloor | 183 + 2000 | every frame |
| $0151DC | FindFloor2 | 144 + 2000 | from FindFloor |
| $015274 | FindWall | 72 + 2000 | yes; x-flipped and negative heights only in edge states |
| $01531C | FindWall2 | 72 + 2000 | from FindWall; negative heights only in edge states |
| $015580 | ObjFloorDist | 30 + 2000 | objects (badniks) |
| $015584 | ObjFloorDist2 | 35 + 2000 | objects |

### Sonic's terrain probes (probes.c)

Sonic_CalcRoomAhead, Sonic_CalcHeadroom, Sonic_FindFloor / FindWallRight / FindCeiling /
FindWallLeft, their `_Quick` and `_Quick_UsePos` forms, ObjHitWallRight / ObjHitWallLeft /
ObjHitCeiling ($015446–$0157D4), and Sonic_AnglePos with Sonic_Angle, Sonic_WalkVertR,
Sonic_WalkCeiling, Sonic_WalkVertL ($014D56–$015022). Every register compared; edge states: the level-geometry
generator plus Sonic's position, size, speed and angle (1000 per routine). FixBugs = 0:
d4 comes from the second probe, no push-sensor change when rolling, no `eori.w #$F,d3` in
ObjHitWallLeft. Sonic_AnglePos walking on the left wall (Sonic_WalkVertL) is never reached
in the game either. In the 9000-frame game Sonic_FindFloor_Quick_UsePos, Sonic_FindWallRight,
Sonic_FindCeiling_Quick_UsePos and the three ObjHit* probes are never called (edge states
only).

### Object loop and loader (loop.c)

| Address | Routine | States (captured + fuzzed + edge) | Notes |
|---|---|---|---|
| $00D9C6 | ExecuteObjects | 300 + 30 | every object is called by its code address (`jsr (a1)`, a1 kept): objects with C run as C, the rest as original code; the Sonic-dying path (display only) from captured frames with Sonic's routine set to 6 |
| $00DF68 | ObjPosLoad | 300 + 0 + 912 | FixBugs = 0: respawn list cleared twice as long, `bset` instead of `btst` on spawn, no counter fix on a failed spawn; OPL_Main far into the level, spawn failures and already-loaded objects only in edge states |

With ExecuteObjects in C, the hybrid comparisons run the whole object loop of every frame
from C.

### Sonic against objects (react.c)

| Address | Routine | States (captured + edge) | Notes |
|---|---|---|---|
| $01B59A | ReactToItem | 400 + 2384 | rings, monitors, badniks, bosses, hurting and special objects (Caterkiller, Yadrin, SYZ bumper, LZ pole); FixBugs = 0: ducking hitbox by frame, a hurting object while invincible / flashing ends the scan |
| $01B7AA | HurtSonic | 1 + 2000 | rings lost, shield, underwater bounce; the harpoon never plays the spike sound (FixBugs = 0) |
| $01B84E | KillSonic | 1 + 2000 | keeps the prototype's `move.w obY(a0),objoff_38(a0)` |

Sonic_ResetOnFloor and AddPoints are still called as original code.

### Sonic's object, leaf subroutines (sonic.c)

| Address | Routine | States (captured + fuzzed + edge) | Notes |
|---|---|---|---|
| $013BA8 | Sonic_SlopeResistWalk | 186 + 1756 | |
| $013BDE | Sonic_SlopeResistRoll | 38 + 1756 | rolling only in the `ghz-mix` run; derived states for the rest |
| $013C1A | Sonic_SlopeRepel | 186 + 1756 + 88 | edge: ground speeds at the $280 limit in every quadrant |
| $013C5C | Sonic_JumpAngle | 200 + 1756 | |
| $013E74 | Sonic_ResetOnFloor | 14 + 1756 | FixBugs = 0: walking animation only when leaving a roll |
| $013584 | Sonic_Move | 400 + 1000 + 399 | ground movement, balancing, looking up / down, camera shift, slowing down, speed along the surface |
| $0136E0 | Sonic_WallSpeedAdjust | 400 + 1000 | stopping at walls: only in edge states (random level geometry) |
| $013752 | Sonic_MoveLeft | 50 + 1000 + 399 | FixBugs = 0: the skid check uses d0 with its low byte overwritten by the angle |
| $0137BE | Sonic_MoveRight | 400 + 1000 + 399 | same |
| $013824 | Sonic_RollSpeed | 38 + 1500 + 563 | rolling friction, standing up at speed 0, X speed capped at ±$1000 (FixBugs = 0: Y not capped, no camera reset); water slide only in synthetic states |
| $0138D6 | Sonic_RollLeft | 0 + 1500 + 563 | never called in the runs (left is not held while rolling) |
| $0138FA | Sonic_RollRight | 17 + 1500 + 563 | |
| $01391C | Sonic_JumpDirection | 400 + 1500 + 210 | air control, camera back to $60, air drag (with Sonic_JumpMove, Sonic_RollJumpLock, Sonic_AirDrag); the drag test is unsigned (FixBugs = 0) |
| $0139D8 | Sonic_LevelBound | 400 + 1500 + 94 | side limits (64 px more without the boss lock), bottomless pits (tail jump to KillSonic), SBZ2 -> SBZ3 |
| $013A58 | Sonic_Roll | 386 + 1500 + 226 | with Sonic_ChkRoll; the speed-0 case is unreachable (unreachable.txt) |
| $013B6C | Sonic_JumpHeight | 400 + 1500 + 88 | FixBugs = 0: the -$FC0 cap only when not jumping |
| $013C78 | Sonic_Floor | 400 + 1500 + 2100 | landing / bumping in the four directions (Sonic_FloorDown / Left / Up / Right), wall grazing, the landing depth limit, slope speed transfer; unused RAM stores kept (UnusedOptimization = 0). Edge: random level geometry, and sweeps around three captured landings (flat, steep) |
| $013EC6 | Sonic_Hurt | 171 + 1000 + 2647 | routine 4: knock-back gravity ($30, $10 under water), then HurtStop, LevelBound, position record, animation, graphics, display |
| $013EFA | Sonic_HurtStop | 171 + 1000 + 2647 | FixBugs = 0: the kill line test is unsigned (Sonic dies leaving the top of the level); landing ends the hurt state with 2 s of flashing |
| $013F36 | Sonic_Death | 80 + 1000 + 88 | routine 6 |
| $013F52 | Sonic_HandleDeath | 80 + 1000 + 88 | below limitbtm2 + $100 (FixBugs = 0): a life lost, game over / time over cards, music and patterns (AddPLC runs as original code) |
| $013FD6 | Sonic_ResetLevel | 60 + 1000 + 10 | routine 8 |
| $013432 | Sonic_RecordPosition | 500 + 300 + 64 | |
| $014098 | Sonic_Animate | 500 + 1500 + 2056 | every animation script position and end code; walk / run angles and flips; roll and push durations |
| $014312 | Sonic_LoadGfx | 500 + 500 + 176 | every frame's DPLC (MOVEM copies of the tiles into the DMA buffer) |
| $013FEA | Sonic_Loops | 300 + 1000 + 1215 | GHZ / SLZ loops and roll tunnels (enters Sonic_ChkRoll); the edge states set the chunk under Sonic |
| $01344C | Sonic_Water | 300 + 1000 + 96 | LZ only: never in LZ in the runs (captured states return at once); entering / leaving the water only in synthetic states |
| $0132AC | SonicPlayer | 450 + 1000 + 10 | the object's entry (with Sonic_Normal): debug mode (original code) or the routine table, read as the original reads it |
| $0132D0 | Sonic_Main | 2 + 1000 + 42 | routine 0, falls through into Sonic_Control |
| $013312 | Sonic_Control | 450 + 1000 + 1168 | routine 2: debug cheat, pad copy, the mode table, display, position record, water, angle buffers, wind tunnel, animation, object reactions, loops, graphics |
| $0133A2 | Sonic_Display | 450 + 1000 + 203 | flashing after a hit, end of invincibility (music back, SBZ3 = SBZ) and of speed shoes |
| $0134EC | Sonic_MdNormal | 314 + 1000 + 1042 | with Sonic_Jump (no entry of its own: it drops its return address on a jump, so the mode returns at once) |
| $013510 | Sonic_MdJump | 24 + 1000 + 1042 | |
| $01353A | Sonic_MdRoll | 38 + 1000 + 1042 | with Sonic_Jump (roll jump) |
| $01355A | Sonic_MdJump2 | 447 + 1000 + 1042 | |

### Rings and sound queue (rings.c)

| Address | Routine | States (captured + fuzzed + edge) | Notes |
|---|---|---|---|
| $00138E | QueueSound1 | 1 + 50 | |
| $001394 | QueueSound2 | 31 + 50 | |
| $00139A | QueueSound3 | 0 + 50 | never called in the runs |
| $00A2F4 | CollectRing | 7 + 300 + 84 | 100 / 200 extra lives only in fuzzed / edge states |

### Solid objects and platforms (solid.c)

Every register compared (d0–d7, a0–a4, CCR). Edge states (2000 per routine): Sonic on a grid
around the object's box, speeds, status bits, the object's standing / pushing / on-screen
state, lock / dying / debug flags; a random heightmap for SolidObject_Heightmap. FixBugs = 0
(REV01): stand-on check one pixel too wide, walk-jump bug (`move.w #id_Run,obAnim(a1)`),
pushed out from below only while moving up.

| Address | Routine | States (captured + edge) | Reached in the Green Hill game |
|---|---|---|---|
| $010062 | SolidObject | 400 + 2000 | yes; squash, below, side-right paths only in edge states |
| $0100A8 | SolidObject_NoRenderChk | 0 + 2000 | no |
| $0100EE | SolidObject_Heightmap | 0 + 2000 | no (MZ grass platforms) |
| $0102B8 | Solid_ResetFloor | 1 + 2000 | landing on a solid object; leaving a previous one only in edge |
| $0081A0 | MvSonicOnPtfm | 4 + 2000 | yes |
| $0081AC | MvSonicOnPtfm2 | 0 + 2000 | no |
| $007C3E | ExitPlatform | 2 + 2000 | yes |
| $007C40 | ExitPlatform2 | 13 + 2000 | yes |
| $007B2C | Plat_NoCheck | 4 + 2000 | monitors; shares its code with Solid_ResetFloor in C |

### Level main loop, per frame (level.c, sprites.c)

Every register is compared (d0–d7, a0–a4, CCR). States: captured (9000-frame GHZ game,
every 37th call; title screen for PalCycle_Title; the level-select zones) + fuzzed + edge.

| Address | Routine | States | Notes |
|---|---|---|---|
| $004170 | OscillateNumDo | 480 + 1968 | sweeps of a value across its middle in both directions, Sonic's routine |
| $004208 | SynchroAnimate | 480 + 2792 | every timer and wrapping frame swept |
| $004276 | SignpostArtLoad | 480 + 2397 | tail call to NewPLC (original code); camera at limit - $100, left limit locked, signed compares |
| $001934 | PaletteCycle | 480 + 633 | GHZ in C; other zones' cycles (jump table) run as original code |
| $00195C | PalCycle_GHZ | 228 + 633 | |
| $001954 | PalCycle_Title | 52 + 633 | shares PCycGHZ_Go with PalCycle_GHZ |
| $00DCEC | BuildSprites | 480 + 3600 + 1820 | edge: synthetic queues and mappings in RAM (screen edges, flips, X wrap, sprite limit, deleted objects, full layers); BuildSpr_Normal (Special Stage) has no entry yet |

### Camera and background scrolling (scroll.c)

Every register is compared (d0–d7, a0–a4, CCR); FixBugs = 0 (the original wrap bugs). States:
captured (9000-frame GHZ game, every 37th call; the level-select zones) + fuzzed + sweeps.

| Address | Routine | States | Notes |
|---|---|---|---|
| $00626E | DeformLayers | 480 + 1500 | DynamicLevelEvents and the other zones' deformation run as original code (`--hybrid`); every zone fuzzed |
| $0062BC | Deform_GHZ | 480 + 1578 | camera Y limit swept; camera - bg2 X swept across the `divs.w #$68` overflow (Musashi: V set, d2 kept) |
| $0068DA | ScrollHoriz | 480 + 3923 | with MoveScreenHoriz: 144 / 160 px sweet spot, 16 px cap, unsigned wrap past 0, both limits |
| $006972 | ScrollVertical | 480 + 4481 | every scroll speed's limits (ground, rolling, air, look shift), ground speed across $800, moving bottom limit, both wraps |
| $006B94 | BGScroll_Block1 | 80 (MZ, SYZ, SBZ) + 600 | |
| $006BC8 | BGScroll_Block2 | 480 + 600 | |
| $006BFC | BGScroll_Block3 | 480 + 600 | |

### HUD counters (hud.c)

Every register is compared (d0–d7, a0–a4, a6, CCR) and the VDP writes are in the traces.

| Address | Routine | States | Notes |
|---|---|---|---|
| $01CE84 | HUD_Update | 400 (VBlank, 9000-frame GHZ game) + 4620 | score, rings (and the __0 reset), time and time over (KillSonic), lives, bonuses, debug HUD; sweeps of every time unit across its limit, lives, rings, digit limits |
| $01CFEE | Hud_Base | 8 (level starts) + 300 | ContScrCounter (continue screen) has no C yet: no run reaches it |

### The level frame loop (mainloop.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $003ADE | Level_MainLoop | hybrid runs only | never returns while the level runs (a restart jumps back to GM_Level, original code that falls into it again): no routine suite; checked by the six hybrid comparisons (title demos to their fade-out, GHZ, mixed moves, LZ, SBZ2, pauses) |
| $0029A0 | WaitForVBlank | 0 + 50 (VBlank already done) | the wait point (`wait_until`); the wait itself: hybrid runs |
| $0013A0 | PauseGame | 200 + 600 | game over, no pause; the pause loop (21 instructions in `unreachable.txt`, as "behind a wait point"): the ghz-pause hybrid run (18 pauses) |
| $003FD2 | MoveSonicInDemo | 300 (attract demos) + 1056 | demo, ending demos, Start held, special stage, credits pages, the button timer swept |
| $00379E | GM_Level | hybrid runs only | the level start (fades, title-card loop, four VBlanks: waits); with Level_MainLoop a loop in C (set-up, frame loop, again after a restart); LZWaterFeatures and Lamp_LoadInfo as original code |

This is the one deliberate exception to "every routine has a suite": a routine that waits
or never returns cannot run in routine mode. `scripts/hybrid_mutate.sh` is its mutation check
(the frame counter, the scroll condition, the order of the per-frame calls, the demo fade-out
timer and palette dimming, the unpause button, the paused VBlank routine, the interrupt mask:
all caught; the fade-out only once the title run was made long enough, 6000 frames, for the
demos to end).

### VBlank (vblank.c)

Every register is compared (d0–d7, a0–a6, CCR); VBlank runs with `--irq` (exception frame,
`RTE`; the C side with M68K saved and restored as the engine does) and `--max-cycles
40000000` (the sound driver's "SEGA" PCM busy loop).

| Address | Routine | States | Notes |
|---|---|---|---|
| $000B10 | VBlank | 300 (title, demos) + 300 (GHZ) + zones + 700 | with VBlank_Lag, VBlank_Paused and VBlank_Levels (LZ's deferred updates: no sound driver that frame); other VBlank routines, ReadJoypads, the sound driver as original code; every routine id, water state, water line (swept across 96), lag frames per game mode and zone |
| $000D84 | VBlank_UpdateScreen | 300 + zones + 300 | also entered from HBlank (deferred updates) |

### Level drawing (draw.c)

Every register is compared (d0–d7, a0–a6, CCR); the VDP writes are in the traces.

| Address | Routine | States | Notes |
|---|---|---|---|
| $006C5C | LoadTilesAsYouMove | 400 (GHZ) + title demos + zones + 1300 | every redraw flag byte and camera copy fuzzed from bases in every zone; SBZ flag byte swept; MZ / SBZ background Y kept where BG_ScrollBlockMap_* is defined |
| $006C30 | LoadTilesAsYouMove_BGOnly | 125 (title) + 856 | title flags and positions; the SBZ path swept with the zone set to SBZ |

| $0071AC | LoadTilesFromStart | 220 | both planes at the level start, the REV01 GHZ / MZ / SBZ 1 background rows; random camera positions in every zone (MZ / SBZ background Y in their BG_ScrollBlockMap ranges) |
| $0071F8 | DrawChunks | 83 | also the title screen (and the ending's flowers); random camera positions |

### Platform checks (bridge.c)

Every register is compared (d0–d7, a0–a5, CCR); `--hybrid` (other objects' routines).

| Address | Routine | States | Notes |
|---|---|---|---|
| $007ACA | PlatformObject | 400 + 800 + 776 | GHZ platforms (object $18); edges: both X limits, every pixel of the landing window, moving up, control off, dying, landing from the air, on another object |
| $007B9E | SlopeObject | 400 + 800 + 1016 | collapsing ledges (object $1A); x-flipped heightmaps |
| $007BDA | PlatformObject_CustomHeight | 0 + 800 + 1296 | swinging platforms: no run reaches them (synthetic only) |

### Level start: decompressors and pattern load cues (common/decomp.c, common/plc.c)

Shared with Sonic 2 (its addresses and Sonic 1's FixBugs mods in `src/game_addrs.h`);
ProcessPLC_9Tiles is `abi_ProcessPLC_Frame` (9 tiles here, 6 in Sonic 2).

Every register is compared (d0–d7, a0–a6, CCR); the VDP writes are in the traces. States:
the GHZ game from boot to the level start (every call, at most 300) and every zone's level
start (level select), plus edge and derived states. NemDecToRAM is never called (no C).

| Address | Routine | States | Notes |
|---|---|---|---|
| $001438 | NemDec | 213 | every Nemesis file of the ROM (147, XOR mode included) from a captured state |
| $001894 | KosDec | 41 | every Kosinski file (the zones' chunks, the ending's flowers) to $FF0000; the DAC driver to Z80 RAM (captured) |
| $001716 | EniDec | 75 | every Enigma file (blocks, Sega / title / special stage maps) with three art-tile bases |
| $001578 | AddPLC | 171 | every PLC list; 0-16 slots taken; the empty-list exit (id $2B, outside the table: no list is empty) |
| $0015AA | NewPLC | 129 | the same |
| $0015D6 | ClearPLC | 84 | random queue contents |
| $0015E4 | RunPLC | 1014 | a queued entry for every Nemesis file, with and without a decompression running |
| $00163A | ProcessPLC_9Tiles | 1131 | decompressions caught mid-way with 1-12 tiles left (the queue shifts on the first, the last or a later tile of the frame) |
| $001656 | ProcessPLC_3Tiles | 1125 | the same (VBlank in levels) |
| $0016E4 | QuickPLC | 32 (synthetic) | every PLC list; `--max-cycles 100000000` (the special stage's list) |

### Level start: level data (levelload.c)

Every register is compared; LevelSizeLoad (Lamp_LoadInfo) and LevelDataLoad (PalLoad_Fade)
run with `--hybrid`.

| Address | Routine | States | Notes |
|---|---|---|---|
| $005ECC | LevelSizeLoad | 738 | with BgScrollSpeed: every zone (and the ending) and act, credits demos (every page), lampposts with random saved positions and bottom limit (signed / unsigned camera limits) |
| $00735C | LevelLayoutLoad | 138 | every zone and act (FixBugs = 0: clears $800 bytes) |
| $0072F0 | LevelDataLoad | 130 | every zone and act (the SBZ 2 / SBZ 3 / FZ palettes) |
| $0040F2 | ColIndexLoad | 17 | every zone |
| $00411A | OscillateNumInit | 10 | the oscillation baselines (level.c) |
| $0153B4 | ConvertCollisionArray | 10 | a disabled development routine: returns at once |

### Screen setup and palettes (screen.c)

Every register is compared (d0–d7, a0–a6, CCR).

| Address | Routine | States | Notes |
|---|---|---|---|
| $0012C4 | ClearScreen | 54 | two DMA fills (the busy-bit poll reads once: the engine's DMA is immediate), FixBugs = 0 clears one long past each buffer |
| $0020F4 | PalLoad_Fade | 56 | every palette id |
| $002110 | PalLoad | 45 | every palette id |
| $002128 | PalLoad_Fade_Water | 22 | every palette id |
| $002144 | PalLoad_Water | 22 | every palette id (no run calls it at the level starts captured) |
| $001DDC | FadeIn_FromBlack | 808 | random palettes (any word or BGR), every start and size, LZ or not, colours one step from their target |
| $001E6A | FadeOut_ToBlack | 830 | the same; the water palette fades even outside LZ |
| $001F02 | WhiteIn_FromWhite | 300 (synthetic) | the special stage only |
| $001F94 | WhiteOut_ToWhite | 300 (synthetic) | the special stage only |
| $001DA4 | PaletteFadeIn | hybrid runs only | 22 frames, each a wait for VBlank; with PalFadeIn_Alt ($001DAA) |
| $001E4A | PaletteFadeOut | hybrid runs only | 22 frames |
| $001EC8 | PaletteWhiteIn | hybrid runs only | 22 frames from white (the special stage); with PalWhiteIn_Alt ($001ECE) |
| $001F74 | PaletteWhiteOut | hybrid runs only | 22 frames to white (into and out of the special stage) |

PaletteWhiteIn / PalWhiteIn_Alt / PaletteWhiteOut (special stage; no hybrid run reaches
them) have no C yet.

### Sega and title screens (screens.c, titlescreen.c, vblank.c)

Every register is compared. GM_Sega and GM_Title wait for VBlank throughout: hybrid runs
only (the title run with its demos, GHZ, the pauses, LZ and SBZ 2 through the level select,
and two title runs of their own: `title-tour` — the cheat with C presses, the level select's
sound test, wrap-arounds, repeat delay, the special stage line — and `title-late` — Start
during the pre-demo delay), and the title on overseas consoles (`--region us`, `eu`: "TM",
the US cheat code with `title-tour:us`, PAL). Not reached by any run: the sound test's
ending / credits entries (they need the hidden-credits cheat).

| Address | Routine | States | Notes |
|---|---|---|---|
| $002DD2 | GM_Sega | hybrid runs only | the light scan, the chant, the post-chant timer |
| $002002 | PalCycle_Sega | captured + sweeps | the light scan at every position (and before it starts), the fade-in at every step and delay |
| $001418 | TilemapToVRAM | captured + 200 | every size from the captured sources |
| $00134A | DACDriverLoad | captured | the Z80 sound driver into Z80 RAM |
| $002EF4 | GM_Title | hybrid runs only | "SONIC TEAM PRESENTS", the title, cheats, pre-demo delay, level select, PlayLevel |
| $00ACA6 | TitleSonic (object $0E) | captured + random | every routine, the rise across its stop |
| $00AD26 | PSBTM (object $0F) | captured + random | "PRESS START", "TM", the torso mask |
| $017A10 | CreditsText (object $8A) | captured + random | on and off the title, the hidden-credits cheat |
| $00345C | LevSelControls | captured + random + sweeps | every pad byte, line and sound, the repeat delay across 0 |
| $0034E2 | LevSelTextLoad | captured + sweeps | every line and sound |

VBlank_Sega, VBlank_SegaPCM, VBlank_Title, VBlank_PaletteFade, VBlank_StandardTransfers and
ReadJoypads have C inside VBlank's dispatch (no entries of their own): VBlank's suite covers
them.

### Level events and score (dle.c, hud.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $0073B6 | DynamicLevelEvents | captured + random + sweeps (every camera X step in each GHZ act) + every zone | GHZ's acts and act 3's boss arena in C; the other zones' handlers original code (`--hybrid`), their routine numbers within each table |
| $01CE42 | AddPoints | captured + random | the 9 999 990 cap, the extra life every 50 000 (Japanese console only) |

### Boot (boot.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $000388 | MainGameLoop | hybrid runs only (never returns) | the game mode loop as an entry: runs resumed from a state start here (`--state S --pc MainGameLoop`, A7 = $FFFE00) |
| $000206 | EntryPoint (reset) | hybrid runs only (never returns) | TMSS, VDP registers, the Z80's idle program, RAM / CRAM / VSRAM clears, PSG; then GameProgram, CheckSumCheck, GameInit and MainGameLoop (no entries of their own); CheckSumError stays original code |
| $001222 | VDPSetupGame | captured + random | also called by the game modes without C |
| $0011B6 | JoypadInit | captured + random | |

### Sound driver (sound.c, sound_core.c, sound_play.c)

The whole 68000 driver (s1.sounddriver.asm, SMPS 68k type 1b): UpdateMusic from VBlank, the
DAC / FM / PSG track updaters, every coordination flag, the voices, the queue, the music /
SFX / special SFX players and stops, fades, tempo, pause. The driver leaves routines by
dropping return addresses (`addq.w #4/#8,sp`: NoteTimeoutUpdate, DoModulation, some
coordination flags, Sound_PlayBGM, PlaySegaSound); the C returns how many callers to leave.
Entries: UpdateMusic, the YM2612 / PSG writers, note on / off, SetVoice, SendVoiceTL and
each command; the track updaters and flags are reached through UpdateMusic's suite.

| States | Notes |
|---|---|
| captured (title, GHZ, the end of act) + fuzzed | UpdateMusic with every kind of sound ID the game has (music $81-$93, SFX $A0-$CF, special $D0, commands $E0-$E4; FixBugs = 0 also takes $94-$9F and $D1-$DF, with pointers past the tables: not fuzzed), the queue, pause / unpause, the 1-up; the commands with tracks playing (`edge_states.py sound_tracks`); loud voices (SendVoiceTL's skipped TL overflow) |

Not reachable by a suite: UpdateMusic's retry while the Z80 reports busy (hybrid runs), the
special SFX PSG track ($D0 has none). Mutations (15): the coordination flag limit, the
tempo divider, the FM / PSG note offsets, modulation's reversal, the carrier volume, the
skipped TL overflow (caught once loud states were added), the queue's priority, the fade
limits, StopSFX's noise channel, the unpause loop, the ring's speakers — caught; the PSG
clamp at $10 vs $0F is equivalent (the same volume; only d6's unused upper bits differ),
the BGM limit only differs for the IDs the game never sends.

### The Z80's programs (z80prog.c)

C against nativemd's `z80.h`: the entry at Z80 address 0000 runs the program the 68000 left in Z80 RAM (recognised by its
first bytes): the boot's start-up code (`SetupValues_Z80`: Z80 RAM from $26 cleared, $E9 at
0000, a jump to itself) or the DAC driver (sound/z80.asm: DPCM drums from the table in Z80
RAM, whose timpani pitch the 68000 patches; the "SEGA" PCM voice through the bank window).
The DAC driver's writes come at the original's cycles (`z80_delay`; a read through the bank
window takes 3 more, which the voice's pitch hears). Checked: `scripts/dac.py` plays scripts
(the drums, the timpani's pitches, the voice, samples cut by others, both consoles) with the C
and with the original program interpreted (`s1-dac`, nativemd `harness/z80interp.c`): the same
writes at the same cycles, its 104 instructions all executed. The start-up code is in
`common/z80boot.c`, shared with Sonic 2. The hybrid runs with and without the 68000 C both run them (`s1-hybrid --no-c`); the sound against Genesis
Plus GX and BlastEm (`test-roms/sound.sh`; the title music's spectrogram 0.87-0.93 with
either, which agree at 0.945). PlaySegaSound's busy loop (2.15 s inside VBlank, the voice
playing meanwhile) is `stall_cycles` in sound_core.c: 129 frames, as the hybrid runs without
C stall.

### Labyrinth's water (lzwater.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $003BCC | LZWaterFeatures | captured (LZ1, GHZ) + `edge_states.py lz_water` + threshold sweeps | the water height and HBlank line, LZDynamicWater in every act (SBZ 3 included), wind tunnels, water slides |

Mutations (10): the act thresholds, the HBlank line, the sound rates, the slide chunk count,
the slide lock time, the tunnel direction, the water's step — caught (two after sweeps over
LZ 3's $1E00 and $1770). Equivalent: the 223 clamp (at 223 both write 223) and the tunnel
mouth's `subi.w #128` (FixBugs = 0: d0 there is Sonic's X high byte with the VBlank byte
or the sound ID, never near a tunnel's edge).

VBlank_TitleCards (also the ending's) has C inside VBlank's dispatch.

### Animated level art (aniart.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $01C7DA | AnimateLevelGfx | captured + random | GHZ's waterfall and flowers, the giant ring's tiles (AniArt_GiantRing), LoadTiles; MZ, SBZ and the ending stay original code (`--hybrid`) |

## Whole objects

Reached by address from ExecuteObjects with a0 = the object. Their suites run with
`--hybrid` (anything they call without C yet would run as original code); the state
compared at the end includes everything that follows (RememberState, DisplaySprite,
DeleteObject).

| Address | Object | File | States (captured + fuzzed + edge) | Calls in 4000 game frames |
|---|---|---|---|---|
| $00FD38 | RememberState | objects.c | 250 + 1000 + 104 | called by most objects; Chopper now runs entirely in C |
| $01CCFE | HUD (object $21) | obj_ghz.c | 300 + 400 | 3 122 |
| $00B1AA | Chopper (object $2B) | obj_ghz.c | 155 + 1200 + 14 | 1 681 (entirely in C since RememberState is) |
| $00FCA6 | Moto Bug (object $40) | obj_ghz.c | 266 + 1050 + 204 | in C with its smoke; uses ObjFloorDist, FindFreeObj, AnimateSprite, RememberState (all C) |
| $009B6E | Crabmeat (object $1F) | obj_ghz.c | 243 + 900 + 218 | walks and stops in the game; never fires in it (firing and balls only in fuzzed / edge states) |
| $009E5C | Buzz Bomber (object $22) | obj_ghz.c | 340 + 1080 + 28 | flies, fires; never turns back nor deleted via Buzz_Delete in the game |
| $009FB0 | Missile (object $23) | obj_ghz.c | 106 + 750 + 33 | Buzz Bomber missiles; Newtron's ($8) and the unused explosion only in fuzzed / edge states |
| $00E3F6 | Newtron (object $42) | obj_ghz.c | 157 (9000-frame game) + 750 + 250 | blue ones appear, drop and fly; green ones (firing) only in fuzzed / edge states |
| $00A1A4 | Rings (object $25) | 400 + 800 + 274 | groups spawn, animate, collect, sparkle; 8-ring subtypes and full object RAM only in fuzzed / edge |
| $00A334 | RingLoss (object $37) | 243 + 600 + 29 | Sonic is hit in the 9000-frame game; the 32-ring cap only in fuzzed / edge |
| $00E14C | Springs (object $41) | items.c | 400 + 0 + 2032 (synthetic) | Sonic never bounces in the game; every bounce path only in edge states |
| $00D4B6 | Spikes (object $36) | items.c | 400 + 0 + 2018 (synthetic) | upright spikes and Sonic hurt in the game; sideways and moving spikes only in edge states |
| $00A79A | Monitor (object $26) | items.c | 400 + 0 + 2008 (synthetic) | stood on and broken in the game; falling, side pushes, full object RAM only in edge states |
| $00A984 | PowerUp (object $2E) | items.c | 95 + 0 + 40 | ring and shoe monitors in the game; every other type only in edge states |
| $0079A6 | Bridge (object $11) | bridge.c | 400 + 800 + 903 | built, crossed, bent and deleted in the game; 0-16 logs with object RAM full and every log stood on only in edge states |
| $00C990 | TitleCard (object $34) | titlecard.c | 720 + 800 + 237 | every zone's title cards (captured in GHZ and the level-select zones, SBZ 3 once); positions across their targets and the $200 screen limit, the wait timer, on / off screen, routine 0 in every zone and act, SBZ 3, FZ |
| $0093E0 | ExplosionItem, Explosion (objects $27, $3F) | obj_destroy.c | captured + random + edge (object RAM full, one free slot) | a destroyed badnik or monitor; the boss explosion only in fuzzed states |
| $0095A0 | Animals (object $28) | obj_destroy.c | captured + random + edge | from badniks and the prison; the ending's animals (routines $14-$28) stay original code, reached by fuzzed states |
| $009A90 | Points (object $29) | obj_destroy.c | captured + random | FixBugs = 0: DisplaySprite after DeleteObject |
| $008E48 | Scenery, PurpleRock, WaterSound, EdgeWalls (objects $1C, $3B, $49, $44) | obj_scenery.c | captured + random + edge (on / off the edge of the screen) | GHZ's still objects and walls |
| $0084B0 | BasicPlatform (object $18) | obj_platform.c | captured + random | every movement type, stood on and not |
| $00888E | CollapseLedge (object $1A) | obj_ledge.c | captured + edge | the 25 fragments, FragmentatePlatform, SlopeObject_AssumeStoodOn; the collapsing floors ($53) stay original code |
| $0175DA | Lamppost (object $79), Lamp_LoadInfo | obj_lamp.c | captured + edge (before / after the last lamp, debug, Sonic near and far) | never touched in the hybrid runs: suites only |
| $0148C0 | ShieldItem (object $38) | obj_shield.c | captured + random | the shield and the invincibility stars' trail |
| $00F1B4 | Signpost (object $0D), GotThroughAct | obj_signpost.c | captured (`ghz-end`) + random + time sweeps | spin, sparkles, locked controls, the time and ring bonuses (every time bracket) |
| $00CC00 | GotThroughCard (object $3A) | obj_gotcard.c | captured (`ghz-end`) + random | the results: move in, count, next level (LevelOrder); the SBZ2 cutscene only in fuzzed states |
| $007FD0 | SwingingPlatform (object $15) | obj_swing.c | captured (`ghz-end`, zones) + random + edge (Sonic around / on it) | chains of 0-15 links, the giant ball, SLZ, SBZ's spiked ball; GBall_Move stays original code |
| $00A484 | GiantRing, RingFlash (objects $4B, $7C) | obj_bonus.c | captured + random | 50 rings, all emeralds, the flash's frames and Sonic's removal |
| $01790A | HiddenBonus (object $7D) | obj_bonus.c | captured + edge | within 16 px, debug, big ring, far from the camera |
| $00D7AA | SmashWall (object $3C), SmashObject | obj_bonus.c | captured + edge (rolled into from either side) + random | the $480 speed, the fragments before / after the wall's slot |

### Labyrinth, Scrap Brain, the prison and the bosses

States from the level select runs (`levsel:N`, 5000 frames, every zone) and from
teleport runs: a level state with Sonic and the camera moved next to objects off the pad
scripts' path (`scripts/teleport.py`; nmd-oracle `--state S --pc ADDR` resumes from it).
Edge states: `edge_states.py lz_object` (Sonic around the object, its timers and flags,
switches, the water line, the air, the camera far away; a routine-0 object is cleared as
ObjPosLoad leaves it), `prison`, `boss_lz`; ScrapStomp by `nmd-statefuzz` per action type.

| Address | Object | File | States | Notes |
|---|---|---|---|---|
| $01436C, $012D78, $01179A, $014A58, $013172 | DrownCount ($0A), Bubble ($64), WaterSurface ($1B), Splash ($08), Waterfall ($65) | obj_water.c | captured (LZ runs, two drowning runs) + edge | the drowning countdown, bubbles (inhaled), the surface, splashes |
| $00B264 .. $0126A8 (14 entries) | Jaws ($2C), Harpoon ($16), FlapDoor ($0C), Invisibarrier ($71), Pole ($0B), Burrobot ($2D), Gargoyle ($62), Button ($32), Orbinaut ($60), LabyrinthBlock ($61), SpikeBall ($57), MovingBlock ($52), LabyrinthConvey ($63), FloatingBlock ($56) | obj_lz.c | captured (levsel runs, 8 teleport spots in LZ 1-3) + edge | several are also MZ / SYZ / SLZ / SBZ objects (their captures from those zones) |
| $01637A | ScrapStomp ($6B) | obj_sbz.c | captured (SBZ 2, SBZ 3) + fuzzed per action type + setup with every subtype the levels use | sliding doors, both stompers, SBZ 3's ancient lift (loaded once, gone once moved) |
| $01B2D8 | Prison ($3E) | obj_prison.c | captured (teleport runs in GHZ 3, MZ 3, SYZ 3, LZ 3, SLZ 3: the switch pressed, to the next zone's title card) + edge | the body, the switch, explosions, animals, the end of the act (FixBugs = 0: half the slots checked) |
| $0185E2 | BossLabyrinth ($77) | obj_boss.c | captured (teleport run into the arena) + edge (every phase, defeated early, hit, escaping; face and flame) | Sonic is never hit nor defeats it in the captures: those paths only in edge states |
| $01800C, $018050 | BossDefeated, BossMove | obj_boss.c | BossMove captured + fuzzed; BossDefeated from the ship's states | shared by every boss |

### Marble Zone (obj_mz.c, obj_ledge.c, obj_boss.c, scroll.c, dle.c, aniart.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $006548, $0066CC, $006B64 | Deform_MZ, BGScroll_X, BGScroll_YAbsolute | captured (MZ 1-3) + random (either camera shift, any camera X: `divs.w` overflow) + Y sweep | clouds, mountains, bushes, the interior; the partial first block |
| $0075D8 | DLE_MZ (in DynamicLevelEvents) | captured + random per act + camera sweeps | act 1's stages (REV01), act 2's end, act 3's boss spawn |
| $001A3C | PalCycle_MZ | (in PaletteCycle) | `rts` |
| $01C8C8 | AniArt_MZ (in AnimateLevelGfx) | captured + random + every oscillator value | lava, the 16 magma shifts, torches |
| $00F844 .. $01709C | LavaTag ($54), MarbleBrick ($46), SmashBlock ($51), LavaWall ($4E), Basaran ($55), LavaMaker ($13), LavaBall ($14), GlassBlock ($30), GeyserMaker ($4C), LavaGeyser ($4D), ChainStomp ($31), LargeGrass ($2F), GrassFire ($35), PushBlock ($33), Caterkiller ($78) | captured (levsel zones, MZ teleport spots) + `edge_states.py lz_object` | every reachable instruction covered |
| $00899E | CollapseFloor ($53; MZ, SLZ, SBZ) | captured + edge (stood on, pieces, every zone's art) | 8 pieces, shuffled or left to right |
| $00CB42 | GameOverCard ($39) | captured (teleport: one life left / the timer at 9:59) + random | continue, Sega screen, time over |
| $0189E0, $018E54 | BossMarble ($73), BossFire ($74) | captured (teleport into the arena) + `edge_states.py boss_mz` | every phase; the fire's spread along the floor |

Mutations (`mutate.sh`, 25 mutants): ScrapStomp's stomp offset, the lift's stop X, the slide
delay; the prison's slot count (FixBugs = 0 half range), the explosion time, the animals'
spread, the held button; the boss's first target X, the distance bands to Sonic, the flash
count, the screen unlock step, BossMove's shift, BossDefeated's frame mask; Jaws' speed, the
harpoon's wait, the flapping door's period, the pole's break time, the button's sound, the
conveyor's reversal flag, the drowning countdown's second, its music threshold and the
numbers' and bubbles' rise — caught. Two survived at first and are caught since: the
LabyrinthBlock stand delay (no state had the block stood on with its timer at 0) and
SYZ 3's real block at $1BB8 (the setup with subtype $37 was never built).

### Spring Yard Zone (obj_syz.c, obj_boss.c, scroll.c, level.c, dle.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $006710, $006B2E | Deform_SYZ, BGScroll_Y | captured (SYZ 1-3) + random (either camera shift, any camera X; the Y block byte) | 8 cloud bands, mountains, buildings, 14 bush bands |
| $001A7A | PalCycle_SYZ (also in PaletteCycle) | captured + random timer / step | the black / yellow and red / white lights |
| $0077E6 | DLE_SYZ (in DynamicLevelEvents) | captured + random + one-pixel sweeps of every threshold | act 2's bottom by camera and Sonic, act 3's blocks and boss spawn |
| $00EF98 .. $01104A | SpinningLight ($12), Bumper ($47), BigSpikeBall ($58), Roller ($43), Yadrin ($50), ChkHitLeftRightWall | captured (levsel zones, 6 SYZ teleport spots) + `edge_states.py lz_object` | Roller's `bgt` despawn copy kept (FixBugs = 0); the bumper's hit count in the respawn entry; floors exactly at the -8 / $C limits |
| $01989E, $019E42 | BossSpringYard ($75), BossBlock ($76) | captured (4 teleport runs in the arena) + `edge_states.py boss_syz` | every phase and attack step; FindBlocks' half-RAM search (FixBugs = 0); ShipDelete returns into the ship's display (FixBugs = 0) |

Mutations (73 mutants on locally generated states): the bumper's force, hit cap, points
frame and status bit; the light's frame count and delay; the ball's radius, flipped offset,
speed shift and angle mask; the Roller's 256 / 48 px distances, despawn limit, wait, ledge
limits and jump; the Yadrin's pause, speed and floor limits; the wall check's frame mask and
width; Deform_SYZ's divisor, band counts and Y factor; BGScroll_Y's redraw bits; the palette
cycle's timer and target; DLE_SYZ's thresholds and boss limit; the boss's turning points,
drop window, block index shift, flash, heights, lift timers and shake bit, the speed limit,
the break and end timers, the recovery timers, the escape limit, the spike's reach and
retract step, Sonic's state test, the block search length (either way), the start X; the
blocks' grab offset, spacing, subtype step, the RAM-order test, solid width and fragment
frames — all caught. Survivors at first: the floor-distance limits (no state had the floor
exactly at -8 / $C: states placed on them now), the search length (no block in the last
slot: a case moves it there and one past it).

### Star Light Zone (obj_slz.c, obj_boss.c, scroll.c, level.c, dle.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $006640 | Deform_SLZ | captured (SLZ 1-3) + random (either camera shift, any camera X) | 28 star bands, two building rows, the bottom; falls into BGScroll_X |
| $001A3E | PalCycle_SLZ (also in PaletteCycle) | captured + random timer / step | six steps of the lights |
| $007770 | DLE_SLZ (in DynamicLevelEvents) | captured + random + one-pixel sweeps at $1E70 / $2000 per step | act 3's bottom limit and boss spawn |
| $0111A6 .. $0120CA | Elevator ($59), CirclingPlatform ($5A), Staircase ($5B), Pylon ($5C), Fan ($5D), Seesaw ($5E), Bomb ($5F) | captured (levsel zones, 8 SLZ teleport spots) + `edge_states.py lz_object` | FixBugs = 0: the elevator's spawner and set-up leave through `addq.l #4,sp`, a vanished elevator is still displayed, the fan displays before its range check, the bomb's fuse falls into the shrapnel code |
| $019068, $01947E | BossStarLight ($7A), BossSpikeball ($7B) | captured (3 teleport runs in the arena) + `edge_states.py boss_slz` | every phase; the drop exactly over a seesaw's raised end; the ball's flicker, throw, hit and fragments; the half-RAM searches (FixBugs = 0) |
| $013A80 | Sonic_ChkRoll | captured (ghz-mix) + random | called on its own by the boss's ball (Sonic launched) |

Mutations (81 mutants on locally generated states): the elevators' speed limit and step,
end test, spawn delay factor and subtype, distance scale, the diagonal halving, Sonic's
release bit; the circling radius, the 90-degree swap, the clockwise flip; the staircase's
delays, the 128 cap, the wobble shift, block spacing and solid width; the pylon's wrap and
base; the fan's ranges, base force, shift, timer and frame count; the seesaw's centre test,
landing-speed threshold, launch speed, ball height, offsets and Sonic's animation; the
bomb's 96 px ranges, timers, gravity; Deform_SLZ's divisor, band count, Y offset and mask;
the palette cycle's step count and timer; DLE_SLZ's thresholds and limit; the boss's
turning points, drop distance, bob shift, flash, timers, ball offset and search lengths,
recovery steps, escape limit, face and flame tests, start X, seesaw id and subtype test;
the ball's flicker steps, timers, landing-speed threshold, launch speed, height, half
launch, hit count, hitbox order, explosion timers, fragment gravity, the boss search and
Sonic_ChkRoll's call — all caught.

### Scrap Brain Zone (obj_scrap.c, scroll.c, level.c, dle.c, aniart.c; obj_lz.c's conveyor movement)

| Address | Routine | States | Notes |
|---|---|---|---|
| $0067BC | Deform_SBZ (act 1; act 2 and FZ: Deform_SBZ2) | captured (SBZ 1, 2) + random (either camera shift; block bytes just past a 16 px boundary) | three building layers and the clouds; act 2's plain plane |
| $001AC0 | PalCycle_SBZ (also in PaletteCycle) | captured + random scripts, timers, the conveyors' direction | per-act scripts in v_pal_buffer |
| $007888 | DLE_SBZ (in DynamicLevelEvents) | captured + one-pixel sweeps of every threshold in every step | SBZ 1's bottom limits; SBZ 2's floor and Eggman; FZ's boss and arena |
| $01C9A2 | AniArt_SBZ (in AnimateLevelGfx) | captured + random timers / frames | the two smoke puffs and the clear sky |
| $008FB2 .. $01A310 | AutoDoor ($2A), BallHog ($1E), Cannonball ($20), Junction ($66), RunningDisc ($67), Conveyor ($68), SpinPlatform ($69), Saws ($6A), VanishPlatform ($6C), Flamethrower ($6D), Electro ($6E), SpinConvey ($6F), Girder ($70), Teleport ($72), ScrapEggman ($82), FalseFloor ($83) | captured (SBZ 1-2, 12 teleport spots: SBZ 2's end, tubes, wheels) + `edge_states.py lz_object` | FixBugs = 0: the trapdoors' 256 px width, the cannonball displayed before its range check, SpinConvey's spawner deleting with no pop, Saw type 3 / 4's skipped display, Eggman's search from slot 0; Teleport's two `neg` are unreachable (unreachable.txt) |

Mutations (81 mutants on locally generated states): every object's distances, timers, speeds,
widths and frame steps, the deformation's divisor, band counts and table length, the palette
cycle's timer, mask and wrap, the level events' thresholds, the smoke art's timers, size and
VRAM address — caught, except one equivalent: SpinPlatform's sync mask $70 → $30 (no subtype in
any layout has bit 6). Survivors at first: Saw's 128 px height window and SpinConvey's SBZ 3
despawn window (states now placed on them); two mutants hit an identical line elsewhere first.

### The Final Zone (obj_boss.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $01A508, $01AC04, $01AF90 | BossFinal ($85: Eggman and his panel, legs, cockpit, empty ship, flame), EggmanCylinder ($84), BossPlasma ($86: launcher and balls) | captured (4 teleport runs in FZ; the base is SBZ 3 switched to FZ as its end does; FZ is also level select item 18, run by check.sh's `-fzl`) + `edge_states.py boss_fz` | every step of the fight and the escape at its thresholds; FixBugs = 0: no 0-hit check on a hit, the cockpit's render test, the ball's `add` past its target, the deletions that return into their callers; DLE_FZ is in DynamicLevelEvents |

Mutations (47 mutants on locally generated states): the crush pair mask, the hit width, push,
flash and score position, the arena threshold, the sound mask, every fall / run / jump / ship /
escape threshold and speed step, the screen limit, the legs' delay and frames, the panel and
cockpit frames, the flame's test, the cylinders' Eggman offsets, frame steps, extension
limits, retract speed, solid size and range, the plasma's spread factor, base, jitter mask,
timers, floor and target step — all caught; two at first after adding states (Eggman in his
jump step for the flame; cylinders just before the extension limit with the acceleration).

### The special stage (ss.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $0048A8 | SS_BGLoad | captured (1: it takes no input; everything it reads is ROM) | the 7 bird / fish canvases (the first with the checkerboard), the VDP command's wrap past $7FFF, bubbles and clouds |
| $00496E | PalCycle_SS | captured (levsel:19) + every table entry as the timer runs out (index swept 0-$3F: it wraps at $20), v_palss_index 0 / 1 + paused | the background canvas (FG / BG nametable registers, VSRAM) and both palette cycle sets; the `-1` time ($1FF) |
| $004BF0 | SS_BGAnimate | captured + every background mode (0-$C) with random scroll positions and buffers | the bubbles' wobble (CalcSine), the clouds' drift, the line scroll table |
| $0045DE | GM_Special | hybrid runs only (it waits for VBlank) | the set-up, the stage's frame loop, the demo's end, one second of white fade-out, the results screen until object $7E sets f_restart; REV01's exit from the demo |
| $01BE32 | SS_Load | captured + every last stage (0-5) with 0-6 emeralds got, any of them | the next stage without its emerald (the retry loop), Sonic's start, the layout with its padding, the block sprite settings, the animation queue |
| $01B904 | SS_ShowLayout | captured + near the sprite limit + glass in its last frame ($4E) and past it on visible cells | the 16 x 16 rotation matrix (movem.w's sign extension), the visible blocks, the sprite limit's two unlinks |
| $01BA46 | SS_AnimateBlocks | captured | wall rotation, rings, the two-frame blocks, glass, the walls' palette lines |
| $01BC70 | SS_FindFreeAnimationSlot | captured | (also through object $09's fuzz: the queue full) |
| $01BC86 | SS_ExecuteAnimationQueue | captured + every animation at its last steps, two slots + glass through its 9 steps | the six animations (rings, bumper, 1-up, R, emerald: the exit and GOAL sound, glass: the weaker block) |
| $00DDF0 | BuildSpr_Normal | captured + every X (0-$1FF: the X = 0 fix-up) | sprites.c's piece writer, unflipped |
| $01C13A | SonicSpecial (object $09) | captured + 1500 edge states (`edge_states.py special_stage`) | the pad at every speed threshold, every item and solid block (UP / DOWN with either rotation bit, timeouts, the ghost blocks), the queue full, the exit routines, debug mode (`--hybrid`: DebugMode is original code); SonicSS_JumpHeight_Unused's code after its `rts` is unreachable |
| $00CE3C | SSResult (object $7E) | captured + the set-up with 0-6 emeralds and any rings + every routine with its timer, frame and positions | FixBugs = 0: no left bound in SSR_Move; the ring bonus, the continue |
| $00CFE4 | SSRChaos (object $7F) | captured + 0-6 emeralds, any of them + the flash in every frame | |

VBlank_SpecialStage ($000DA6) and VBlank_Continue ($000FA6, also the stage's fade-out) are in
vblank.c, checked by VBlank's suite (fuzzed states in modes $0A, $16 and paused in the stage).

Mutations (19 + 21 + 24 + 14): all caught but one equivalent (PalCycle_SS's `cmpi.w #$8A` as
`#$89`: no table entry has the offset $89); SS_ShowLayout's `$4E` bound and object $09's speed
caps and 50-ring threshold only after adding states for them.

### The continue screen (cont.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $004CEC | GM_Continue | hybrid runs only (it waits for VBlank) | the countdown (`divu` of the timer, whose register's high word is whatever it holds), Sonic running off: the level again with 3 lives; the countdown's end: the Sega screen |
| $01D104 | ContScrCounter | captured + every value 0-99 | two 8x16 digits written continuously |
| $004E4E | ContScrItem (object $80) | captured (two runs from a state: `--state` / `--pc MainGameLoop`) + 0-20 continues + every blink / delete case | the text, the light, the icon; up to 15 mini Sonics (an odd count shifted 10 pixels), the last one leaves when Sonic runs |
| $004F68 | ContSonic (object $81) | captured + about the landing line, Start or not, the run's speed about its cap | |

Mutations (12): all caught.

### The ending and credits (ending.c, credits.c, obj_destroy.c, aniart.c, dle.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $0050F2 | GM_Ending | hybrid runs only (it waits for VBlank) | both endings: Sonic runs in, the emeralds, the white-out, the flowers' chunks (DrawChunks), the logo; FixBugs = 0: A held turns debug mode on without the cheat |
| $00537C | End_MoveSonic | captured (two runs from a state: `--state` / `--pc MainGameLoop`) + every step about its X thresholds | |
| $0053EE | EndSonic (object $87) | captured + every step about its timer, 5 or 6 emeralds, the emeralds' radius about its end | the good ending (emeralds, logo) and the bad one (the logo after 3.6 s) |
| $005548 | EndChaos (object $88) | captured | waits for Sonic's frame 2 (`addq.l #4,sp`: not displayed until then); the spin out and up |
| $005622 | EndSTH (object $89) | captured + about its stop and timer | REV01: 5 seconds, `jsr` then DisplaySprite |
| $0057D2 | GM_Credits | hybrid runs only | each credit, its demo's art; TryAgainEnd after the last |
| $0058A6 | EndingDemoLoad | captured + every credits number 0-9 | the fourth demo (LZ 3) starts at a lamppost |
| $0059F0 | EndEggman (object $8B) | captured + every routine | the juggle direction is a byte write to the high half of the emeralds' word |
| $005AD0 | TryChaos (object $8C) | captured + 0-5 emeralds got (any of them) + about the hand | |
| $009692 | Animals (object $28), the ending's routines | captured + every routine with Sonic far and near, rising, falling onto the floor, either half of the double hop | Anml_Main with a subtype, Anml_End_*; `--hybrid` kept |
| $01CA58 | AnimateLevelGfx: AniArt_Ending | captured | the big flower (two halves, one from the ending's chunks), the small flower, flowers 3 and 4 |

DLE_Ending is `rts` (dle.c); the ending's deformation and palette cycle are GHZ's.

### Green Hill's boss (obj_boss.c, obj_swing.c)

| Address | Routine | States | Notes |
|---|---|---|---|
| $017EAC | BossGreenHill (object $3D: ship, face, flame) | captured (GHZ 3 restarted from a lamppost before the arena: `--state` / `--pc MainGameLoop`) + `edge_states.py boss_ghz` | every step of the ship (the ball, moving, turning, exploding, recovering, escaping) about its timers; the face's `moveq #4,d1` at the turning point falls into the special check all the same; FixBugs = 0: the escaping ship animated and displayed after DeleteObject |
| $018290 | BossBall (object $48) | captured (every 5th call: the base, links and ball are six objects a frame) + `boss_ghz` | the links lowered one by one, the anchor, the swing, the flicker, the explosions when the boss is beaten |
| $0081F8 | GBall_Move | captured + the swing speed about both turns | then Swing_UpdateSwingPosition (obj_swing.c) |

Missed until the native runs: no run had reached GHZ 3's boss (the GHZ runs end at act 2),
so its two objects were still original code; `-ghz3 --native` found them. Mutations (17):
all caught but one equivalent (the face's `subq.b #6,d0` skipped: d0 is overwritten).

Full runs: hybrid with these routines in C and hybrid without C give identical traces and
equal final states over the title and demos (1500 frames, 3 395 508 accesses) and over a
real game in Green Hill driven by `scripts/make_input.py ghz-run` (9000 frames, 22 964 126
accesses) and over 8000 frames of mixed moves (`ghz-mix`: rolling, ducking, standing,
walking left; 18 212 360 accesses), and in LZ1 and SBZ2 reached through the level select
(`levsel:N:engine`, 3000 frames each: 7 756 898 and 9 444 041 accesses), with all 110
routines in C (Sonic's whole object). Captured states also come from MZ1, SYZ1, LZ1, SLZ1
and SBZ1-3 (`levsel:N`); the state counts in the tables above predate them. RAM compared everywhere except Sonic's real stack
($FFFCC0-$FFFDFF).

Note (2026-11-25): before nativemd `d2c26ef` the oracle dropped every access in the 1 KB
below the SSP ($FFFA00-$FFFDFF) as "stack", and the comparisons ignored that RAM; it holds
real variables (v_objstate at $FFFC00). Found by RememberState's suite. All results above
were re-run after the fix; the extra accesses now compared all match.

Mutation checks that the suites catch: `CalcAngle` `-$8000` edge, `FindFreeObj` reporting
"found" when every slot is full, `DisplaySprite` `>` instead of `>=` for a full layer,
`AnimateSprite` `$FB` without `clr`'s read cycle and `$FE` without its `d1` update — all
caught only by edge states (for AnimateSprite: synthetic scripts written into RAM; the real
scripts never reach those commands). `ChkPartiallyVisible` with an unsigned 320 compare is
caught by both random and edge states.
Collision: FindWall without the x-flip angle negation, the loop chunk test on $28 instead of
$29, FindWall2 without `not.w d1`, the $10 full-height test on $0F, the full-height step in
the wrong direction, no `eor.w d6,d4` — all caught only by the synthetic geometry; the
ObjFloorDist angle-snap bit is caught by captured states too. The `cmpi.b #$10` flags alone
are equivalent (always overwritten).
Moto Bug: the turn limits (`< -8`, `>= $C`) are caught only by an edge sweep of obY over
+/-40 pixels (the floor distance changes by one per pixel); random heights never hit the
exact limits. Spawning smoke with object RAM full is caught only by edge states.
Crabmeat: slope-animation angle limits (6, -6), the balls' bottom limit (`blo`), the second
ball with object RAM full, the $C ledge limit — caught only by edge states; the 32 px
look-ahead to the left also by captured states.
Buzz Bomber: the 96 px firing limit is caught by edge states (and one captured state); the
missile offset ($18) by random and edge. Missile: the explosion id test and the bottom limit
by edge states (the limit also by captured); returning before display after the parent
check (FixBugs = 1 behaviour) by all groups.
Newtron: the 128 px limit (also one captured state), the facing test, fire-once flag, missile
offset, frame-4 drop — edge states and most also random; the floor limits (-8, $C) only by
an obY sweep on a captured Newtron that is on the floor (the first base was in the air).
Rings: the 100 / 200 extra-life limits, the 8-ring cap, the respawn flag clear — edge states
(the last also captured and random). RingLoss: the shared timer reset and the d7 frame
spreading are caught by all groups; `>= 32` → `> 32` and the `addi.b #$10` carry limit are
equivalent mutations (32 rings give d5 = 32 either way; d4's low byte is always $x8).
SolidObject: the stand-on limit, the walk-jump bug's word write, the 4 px and $10 limits,
the push-out from below, dying vs no-collision; the heightmap baseline — all caught only by
the synthetic grid (several of them by a single state). `andi.w #$7F` in Solid_ResetFloor is
equivalent for valid object addresses. Chopper with `<=` instead of `<` at its starting
height is caught only by edge states; HUD with `>= 9` minutes instead of `== 9` by random ones.
Level loop: OscillateNumDo's direction limits (`bhi` vs `bhs`) and the dead-Sonic test,
SynchroAnimate's frame mask and the lost-ring rotation, SignpostArtLoad's $100 margin,
the GHZ cycle timer — caught by captured and random states. BuildSprites' right screen edge
(320) and the sprite-limit unlink offset are caught only by edge states; the assumed-height
top limit by edge and two captured states; the X = 0 fix-up by edge and one random state; the
flip-bit toggle by all groups.
Scrolling: ScrollHoriz's 144 px sweet spot and 16 px cap, ScrollVertical's rolling height and
bottom wrap, Deform_GHZ's divs overflow and cloud line count, BGScroll's redraw bit and
DeformLayers' flag clears — caught by captured and / or random states. ScrollVertical's
`ror.l #8` (as a shift), the $800 speed limit and the -$100 wrap test are caught only by the
sweeps (the last two needed sweeps of their own). The `blt` / `ble` choice at ScrollHoriz's
right limit is equivalent (both paths load the same value; the flags are overwritten).
HUD: the 9:59:59 time-over value only by the time sweeps; the 1/60 s limit by captured,
random and sweep states; the minutes cap, the leading-zero flag, the forced last lives digit
(game over), the ring reset bit, the hex digits of the debug HUD, the tile counts and VRAM
steps, Hud_Base's digit count and blanks by random and / or captured states.
Bridge and platforms: the landing window's -16 limit, `bhi` / `bhs` at the edges and the
bridge's $40 nudge limit, its parent index mask, the x-flip offset of slopes and the custom
height — caught only by edge states; the bend's +1, the log count, the parent kept until
last and the rightmost-log test also by captured and / or random states.

Level drawing: the layout row mask, the mirrored tiles' swap, the flipped-and-mirrored swap,
both plane wrap masks, the empty-chunk skip, `moveq` vs `move.w` for the strip positions, the
SBZ / MZ remaining-flags mask, the `movea` no-flags test, the third block's right edge, the
clear's read cycle and the title's bottom row — caught by captured and / or random states
(the sweeps too for the SBZ ones).

VBlank: the water line limit (96) and the lag frame's LZ test only by sweeps; the deferred
updates skipping the sound driver by the water-line sweep and random states; the palette
choice, Sonic's graphics flag clear, the scroll-flag copy, the HBlank palette flag, the
paused special stage, the VBlank counter and the generic timer by captured and / or random
states.

Level start: Nemesis's inline-data code ($FC), the bit-buffer refill limit, the XOR mode,
the short-code table spread; Kosinski's field byte order, the roxl repeat count, the "new
field" byte (1); Enigma's flag bits, the exactly-exhausted word, the incrementing inline
value; the PLC slot size, the queue shift count, the tiles per frame, RunPLC's bit counter,
QuickPLC's list loop, ClearPLC's size — caught by captured and / or derived states. AddPLC's
empty-list exit only by the out-of-table id $2B. LevelSizeLoad: the 160 px centring, the
lamppost and credits paths, SYZ's and the ending's background ratios; the signed bottom
limit only once the lamppost positions covered the whole 16-bit range; `blo` vs `bls` at the
right limit is equivalent (both paths load the same value). LevelLayoutLoad's clear size and
row index, LevelDataLoad's SBZ 2 palette and the `.l` chunk address, ColIndexLoad's index,
LoadTilesFromStart's SBZ 1 test, MZ's $200 offset, the BG row X and the ending's start row,
DrawChunks' row width — all caught.

Screen and palettes: ClearScreen's clear sizes and DMA length, the palette index stride and
the water buffer offset, the fade steps (blue first, the `bhi` at the target, the LZ test,
the water palette faded outside LZ, the white limits) — caught by captured and / or derived
states. The DMA busy poll as a single read is equivalent under the contract (DMA completes
at once). The 22-frame fades (`hybrid_mutate.sh`): the frame count, the VBlank routine id,
the RunPLC call, the whole-palette range, the black fill — all caught by all three runs.
Title cards: the screen limit ($200, only by the X sweep), the move direction (signed),
both speeds, the on-screen bit, the level name card's PLCs (explosion, the zone's animals),
the act frame (SBZ 3 keeps "3"), FZ's "FINAL", the 1 s wait and its 0 test, the zone-name
frame — caught. Dropping the `bmi` on a negative X is equivalent: a negative X is $8000 or
more unsigned, and the `bhs` against $200 returns the same way.
GM_Level (`hybrid_mutate.sh`, 16 mutants): the RAM clear sizes, the VDP background colour,
both title-card loop conditions, the extra left column, the four delay frames, the fade-in
range, the title cards' move-out, the demo timer and button timer, the HUD counters'
update flags, OscillateNumInit, the HUD object, the rings clear — caught by all three runs;
the restart loop by the GHZ and pause runs (the title run has no restart). Dropping
`enable_ints` after the VDP set-up is equivalent under the contract (interrupts are taken
only at wait points, and WaitForVBlank enables them first).
Sega and title: PalCycle_Sega's scan limits, transparent-colour skip, fade delay and fill
count; TilemapToVRAM's row step; the level select's wrap values, repeat delay, line count,
digit letters, yellow line; TitleSonic's stop, PSBTM's frame test, the credits' cheat pad
value and game-mode test — caught by captured and / or derived states. GM_Sega and GM_Title
(`hybrid_mutate.sh`, now also on `title-tour` and `title-late`, and a 10 000-frame title run
for the demo counter's wrap): the chant timer, the scan start, the tile map sizes, the PCM
VBlank routine, the title timer, the pre-demo delay and Start during it, the A-held test, the
cheat's C count, the ignored sounds $94-$9F, the special stage line, the demo counter, the
emblem's offset — caught. The title scroll's $1C00 limit is not reached by any run: the title
switches to a demo after 376 frames, long before the scroll gets there.

GHZ objects, animated art and the end of act (`mutate.sh`, 15 mutants): the signpost's touch
width, sparkle delay and right-side leeway (the leeway survived at first: a sweep of Sonic's X
across limit + 296 now catches it), the time bonus brackets and the ring bonus factor, the
results card's screen limit, blip rate and act mask, the flowers' and waterfall's timers, the
giant ring's tile count, the lamppost's touch width, the restart's centiseconds, the ledge's
fragment count, the stars' trail lag — caught.
Swinging platforms, bonus objects, DynamicLevelEvents, AddPoints (`mutate.sh`, 13 mutants):
link radius, swing scale and angle offset, the 50-ring test, the flash's end frame, the bonus
touch box, the smash speed, the fragment piece size, the score cap and life step, GHZ 1's
$1780 limit (survived at first: the X sweep now runs per act), the bottom limit's air step and
even mask — caught.
