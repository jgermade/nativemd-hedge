# Sonic 2: routines with C

s2disasm REV01 (fe84155). Each routine with C has a suite in `scripts/check.sh` (captured,
fuzzed and edge states, coverage of its original code) unless it waits (then the hybrid
runs check it); every check also compares hybrid runs with and without the C.

| Address | Routine | File | Suite | Notes |
|---|---|---|---|---|
| 003384 | WaitForVint | mainloop.c | hybrid runs | the frame wait (wait_until on Vint_routine) |
| 000206 | EntryPoint | boot.c | hybrid runs, checksum error | the reset: Sega's ICD_BLK4 (Sonic 1's bytes), GameProgram (REV01's DMA wait, the checksum, soft reset), GameInit |
| 000394 | MainGameLoop | boot.c | hybrid runs | the game modes ($3C mask; past the table's 11 entries, the address it lands on) |
| 0010EC | JoypadInit | boot.c | 21 states, 9 / 9 covered | |
| 00111C | ReadJoypads | boot.c | 1960 states, 23 / 23 covered | with Joypad_Read |
| 001158 | VDPSetupGame | boot.c | 31 states, 32 / 32 covered | |
| 001208 | ClearScreen | boot.c | 45 states, 59 / 59 covered | the +4 overruns kept (fixBugs = 0) |
| 000408 | V_Int | vint.c | 4172 states, 119 / 119 covered | every Vint_* routine, by the target address of Vint_SwitchTbl; DMA tables, sound queue to the Z80, teleport flash, ending fills |
| 000F54 | H_Int | vint.c | 410 states | two players' lower half (waits for HBlank) or the water palette and Do_Updates_in_H_int; its own code covered, 373 lines left are in callees without C (HudUpdate, KillCharacter, PlayMusic / PlaySound, ProcessDPLC_Pop) |
| 00135E | PlayMusic | sound.c | 58 states, 6 / 6 covered | the second music slot when the first is taken |
| 001370 | PlaySound | sound.c | 219 states, 2 / 2 covered | |
| 001376 | PlaySound2 | sound.c | 114 states, 2 / 2 covered | |
| 00137C | PlaySoundLocal | sound.c | 107 states, 4 / 4 covered | only for an object on screen |
| 00140E | PlaneMapToVRAM_H40 | sega.c | 43 states, 9 / 9 covered | |
| 00142E | PlaneMapToVRAM_H80_SpecialStage | sega.c | 42 states, 9 / 9 covered | |
| 0037B8 | SegaScreen | sega.c | hybrid runs (attract jp / us, START taps) | waits for frames; the second SEGA sound kept (fixBugs = 0) |
| 00396E | PlaneMapToVRAM_H80_Sega | sega.c | 42 states, 9 / 9 covered | |
| 003998 | TitleScreen | title.c | hybrid runs (attract, START, two players, options, the code, level select) | waits for frames; the masking sprite, the demo choice, the menu's three ways out |
| 003DB4 | TailsNameCheat | title.c | 275 states, 16 / 16 covered | up down down down up: the region flag |
| 003390 | RandomNumber | common/math.c | 567 states, 15 / 15 covered | Sonic 1's algorithm, seed at RNG_seed |
| 0033B6 | CalcSine | common/math.c | 1556 states, 7 / 7 covered | Sonic 1's code; Sine_Data's address from game_addrs.h |
| 00364E | CalcAngle | common/math.c | 3221 states, 38 / 38 covered | zeros, signs and extremes as edges |
| 0014DE | NemDec | common/decomp.c | 233 states, 101 / 101 covered | every .nem file of the ROM (204, the list from the disassembly's BINCLUDEs) |
| 0014F0 | NemDecToRAM | common/decomp.c | 218 states, 99 / 99 covered | every .nem file to $FF0000 |
| 00193A | KosDec | common/decomp.c | 103 states, 66 / 66 covered | every .kos file (63: art, blocks, chunks, collision, layouts) |
| 0017BC | EniDec | common/decomp.c | 83 states, 146 / 146 covered | every .eni file with three art-tile bases; synthetic streams for the flags no file sets (priority) |
| 00161E | LoadPLC | common/plc.c | 194 states, 17 / 17 covered | Sonic 1's AddPLC: every list, 0-16 slots taken, id $45 (outside the table) for the empty-list exit |
| 001650 | LoadPLC2 | common/plc.c | 157 states, 14 / 14 covered | Sonic 1's NewPLC |
| 00167C | ClearPLC | common/plc.c | 66 states, 5 / 5 covered | |
| 00168A | RunPLC_RAM | common/plc.c | 1708 states, 60 / 60 covered | Sonic 1's RunPLC: a queued entry for every .nem file, a decompression running or not |
| 0016E0 | ProcessDPLC | common/plc.c | 1100 states, 89 / 89 covered | Sonic 1's ProcessPLC_9Tiles with 6 tiles a frame; 1-12 tiles left |
| 0016FC | ProcessDPLC2 | common/plc.c | 1702 states, 88 / 88 covered | Sonic 1's ProcessPLC_3Tiles |
| 00178A | RunPLC_ROM | common/plc.c | 68 states, 16 / 16 covered | Sonic 1's QuickPLC: every list |
| 016380 | ObjectMoveAndFall | common/obj.c | 2200 states, 14 / 14 covered | Sonic 1's ObjectFall |
| 0163AC | ObjectMove | common/obj.c | 2246 states, 13 / 13 covered | Sonic 1's SpeedToPos |
| 0164E6 | DeleteObject | common/obj.c | 526 states, 1 / 1 covered | then DeleteObject2's loop |
| 0164E8 | DeleteObject2 | common/obj.c | 527 states, 5 / 5 covered | Sonic 1's DeleteChild |
| 0164F4 | DisplaySprite | common/obj.c | 2364 states, 11 / 11 covered | every layer at its list limits |
| 016512 | DisplaySprite2 | common/obj.c | 1067 states, 11 / 11 covered | |
| 016530 | DisplaySprite3 | objects.c | 1364 states, 8 / 8 covered | Sonic 2 only: d0 = the layer's offset |
| 016544 | AnimateSprite | objects.c | 7300 states, 59 / 59 covered | not Sonic 1's: 7-bit frames, flips from the status, $FC restarts the timer, $F9 |
| 01E596 | Find_Tile | collision.c | 3200 states, 22 / 22 covered | not Sonic 1's FindNearestTile: 128x128 chunks, a1 = $FFFF0000 + chunk * $80 + block |
| 01E7D0 | FindFloor | common/collide.c | 3200 states, 58 / 58 covered | Sonic 1's; block id $3FF, flips $400 / $800 (game_addrs.h) |
| 01E878 | FindFloor2 | common/collide.c | 3200 states, 53 / 53 covered | Sonic 1's (clobbers d4) |
| 01E910 | Ring_FindFloor | common/collide.c | 2088 states, 55 / 55 covered | Sonic 2 only: FindFloor with d1 = $10 for an empty block |
| 01E9B0 | FindWall | common/collide.c | 3200 states, 58 / 58 covered | Sonic 1's |
| 01EA58 | FindWall2 | common/collide.c | 3200 states, 53 / 53 covered | Sonic 1's (clobbers d4) |
| 01A5F8 | Obj01_UpdateSpeedOnGround | sonic.c | 3411 states, 18 / 18 covered | no direction held: the speed settles ($C as Super Sonic) |
| 01A630 | Obj01_Traction | sonic.c | 4421 states, 8 / 8 covered |  |
| 01A64E | Obj01_CheckWallsOnGround | sonic.c | 4434 states, 35 / 35 covered | a wall ahead (CalcRoomInFront) stops Sonic |
| 01A6C0 | Sonic_MoveLeft | sonic.c | 2348 states, 38 / 38 covered | with Sonic_TurnLeft: skidding, dust |
| 01A746 | Sonic_MoveRight | sonic.c | 3375 states, 35 / 35 covered | with Sonic_TurnRight |
| 01A7C6 | Sonic_RollSpeed | sonic.c | 3319 states, 61 / 61 covered | friction, stop or keep rolling (pinball mode), speeds within $1000 |
| 01A8A2 | Sonic_RollLeft | sonic.c | 2296 states, 11 / 11 covered |  |
| 01A8C6 | Sonic_RollRight | sonic.c | 2260 states, 10 / 10 covered |  |
| 01AEAA | Sonic_DoLevelCollision | sonic.c | 4456 states, 140 / 140 covered | not Sonic 1's: the collision index from top_solid_bit; walls, ceilings, landing on slopes |
| 01B0A0 | Sonic_ResetOnFloor | sonic.c | 2604 states, 44 / 44 covered (1 known unreachable, in Tails') | Tails_ResetOnFloor_Part2 for Tails |
| 01A35A | Sonic_Move | sonic.c | 4421 states, 161 / 161 covered | standing still: balancing on objects and edges (Super Sonic's own), looking up, ducking |
| 01A9D2 | Sonic_Roll | sonic.c | 3721 states, 26 / 26 covered (1 known unreachable) | |
| 01A26E | Obj01_MdNormal_Checks | sonic.c | 4022 states, 20 / 20 covered | the blink / get up animations |
| 01A2B8 | Obj01_MdNormal | sonic.c | 4022 states, 129 / 129 covered (1 known unreachable) | with Sonic_CheckSpindash / Sonic_UpdateSpindash and Sonic_Jump, which end the mode early (addq.l #4,sp) |
| 01A2E0 | Obj01_MdAir | sonic.c | 2497 states, 10 / 10 covered | |
| 01A30A | Obj01_MdRoll | sonic.c | 2920 states, 55 / 55 covered | |
| 01A330 | Obj01_MdJump | sonic.c | 3456 states, 10 / 10 covered | the same code as Obj01_MdAir |
| 01A8E8 | Sonic_ChgJumpDir | sonic.c | 2956 states, 23 / 23 covered | not Sonic 1's: Sonic_top_speed / Sonic_acceleration; falls into Obj01_Jump_ResetScr |
| 01A932 | Obj01_Jump_ResetScr | sonic.c | 2956 states, 5 / 5 covered | the camera bias back to $60 |
| 01A944 | Sonic_JumpPeakDecelerate | sonic.c | 2961 states, 16 / 16 covered (1 known unreachable) | x_vel loses 1/32 near the peak |
| 01A974 | Sonic_LevelBound | sonic.c | 2956 states, 29 / 29 covered | the right bound $40 nearer with a boss; KillCharacter past the bottom |
| 01AAF0 | Sonic_JumpHeight | sonic.c | 3256 states, 37 / 37 covered | -$200 under water; Sonic_CheckGoSuper |
| 01AB22 | Sonic_UpVelCap | sonic.c | 2097 states, 6 / 6 covered | not in pinball mode |
| 01AD96 | Sonic_SlopeResist | sonic.c | 2921 states, 17 / 17 covered | |
| 01ADCC | Sonic_RollRepel | sonic.c | 1819 states, 20 / 20 covered | |
| 01AE08 | Sonic_SlopeRepel | sonic.c | 2934 states, 20 / 20 covered | locks for $1E frames |
| 01AE4A | Sonic_JumpAngle | sonic.c | 2956 states, 34 / 34 covered | with Sonic_JumpFlip (flips) |
| 01C4CE | Tails_ChgJumpDir | sonic.c | 2598 states, 23 / 23 covered |  |
| 01C518 | Obj02_Jump_ResetScr | sonic.c | 2598 states, 5 / 5 covered | the bias of player 2 |
| 01C52A | Tails_JumpPeakDecelerate | sonic.c | 2603 states, 16 / 16 (1 known unreachable) covered |  |
| 01C55A | Tails_LevelBound | sonic.c | 2600 states, 29 / 29 covered | Tails' own bounds (Tails_Min_X_pos ...) |
| 01C6CC | Tails_JumpHeight | sonic.c | 2598 states, 13 / 13 covered | no Super form: no check at the peak |
| 01C6F8 | Tails_UpVelCap | sonic.c | 1985 states, 6 / 6 covered |  |
| 01C846 | Tails_SlopeResist | sonic.c | 2521 states, 17 / 17 covered |  |
| 01C87C | Tails_RollRepel | sonic.c | 1706 states, 20 / 20 covered |  |
| 01C8B8 | Tails_SlopeRepel | sonic.c | 2521 states, 20 / 20 covered |  |
| 01C8FA | Tails_JumpAngle | sonic.c | 2598 states, 34 / 34 covered |  |
| 01C1E8 | Obj02_UpdateSpeedOnGround | sonic.c | 3107 states, 15 / 15 covered |  |
| 01C214 | Obj02_Traction | sonic.c | 3321 states, 8 / 8 covered |  |
| 01C232 | Obj02_CheckWallsOnGround | sonic.c | 3321 states, 35 / 35 covered |  |
| 01C2A4 | Tails_MoveLeft | sonic.c | 2329 states, 38 / 38 covered |  |
| 01C32A | Tails_MoveRight | sonic.c | 3046 states, 35 / 35 covered |  |
| 01C3AA | Tails_RollSpeed | sonic.c | 2506 states, 62 / 62 covered | braking at Tails_deceleration / 4 (Sonic 1's; Sonic's is $20) |
| 01C488 | Tails_RollLeft | sonic.c | 1647 states, 11 / 11 covered |  |
| 01C4AC | Tails_RollRight | sonic.c | 1631 states, 10 / 10 covered |  |
| 01C95A | Tails_DoLevelCollision | sonic.c | 3400 states, 140 / 140 covered |  |
| 01CB50 | Tails_ResetOnFloor | sonic.c | 1639 states, 15 / 15 (1 known unreachable) covered |  |
| 01CB5C | Tails_ResetOnFloor_Part2 | sonic.c | 1648 states, 19 / 19 (1 known unreachable) covered | also from Sonic_ResetOnFloor for other objects |
| 01C0AC | Tails_Move | sonic.c | 3921 states, 82 / 82 covered | one balancing animation (no Super Sonic's two) |
| 01C5B8 | Tails_Roll | sonic.c | 2521 states, 26 / 26 (1 known unreachable) covered |  |
| 01C00A | Obj02_MdNormal | sonic.c | 2525 states, 123 / 123 (1 known unreachable) covered | no wait animations (Obj01_MdNormal_Checks) |
| 01C032 | Obj02_MdAir | sonic.c | 1885 states, 10 / 10 covered |  |
| 01C05C | Obj02_MdRoll | sonic.c | 1707 states, 52 / 52 covered |  |
| 01C082 | Obj02_MdJump | sonic.c | 2574 states, 10 / 10 covered |  |
| 019F50 | Obj01 | players.c | 1600 states, 11 / 11 covered | Sonic's object: debug placement (DebugMode), else the routine |
| 019F76 | Obj01_Init | players.c | 313 states, 42 / 42 covered | from a checkpoint or not; the 64 records; falls into Obj01_Control |
| 01A030 | Obj01_Control | players.c | 2500 states, 36 / 36 covered | debug mode with B, locked controls, the movement modes, vertical wrapping, the wind tunnel |
| 01A0C6 | Sonic_Display | players.c | 2500 states, 37 / 37 covered | blinking; invincibility and speed shoes running out (a boss, drowning, Super Sonic) |
| 01A15C | Sonic_RecordPos | players.c | 1600 states, 11 / 11 covered | x, y, buttons, status (and the byte after) |
| 01A186 | Sonic_Water | players.c | 2500 states, 70 / 70 covered | in: bubbles, slower, splash; out: faster, y speed doubled (not when hurt) |
| 01B8A4 | Obj02 | players.c | 1300 states, 9 / 9 covered | Tails' object: the bounds when Tails is alone, the routine |
| 01B8D8 | Obj02_Init | players.c | 310 states, 49 / 49 covered | alone or with Sonic; Tails' tails (Obj05); falls into Obj02_Control |
| 01B9B4 | Obj02_Control | players.c | 2400 states, 39 / 39 covered | player 1's or 2's pad, the CPU |
| 01BA56 | Tails_Display | players.c | 2200 states, 32 / 32 covered | |
| 01BAD4 | TailsCPU_Control | players.c | 4600 states, 8 / 8 covered (its entry; the states are their own labels) | the CPU: init, spawning, flying to Sonic's record 17 frames back, following his input, the panic spindash, despawning |
| 01BF38 | Tails_RecordPos | players.c | 1300 states, 7 / 7 covered | |
| 01BF52 | Tails_Water | players.c | 2200 states, 49 / 60 covered (11 in ResumeMusic, without C) | |
| 01B120 | Obj01_Hurt | players.c | 722 states, 29 / 29 covered | debug mode and B; the unused instant recovery (routine_secondary negative); falling with gravity, under water, the wrapping level |
| 01B184 | Sonic_HurtStop | players.c | 722 states, 18 / 18 covered | killed below the bottom (KillCharacter); landing: back to control, invulnerable |
| 01B1E6 | Obj01_Dead | players.c | 953 states, 13 / 13 covered |  |
| 01B21C | CheckGameOver | players.c | 953 states, 52 / 52 covered | lives, game over, time over (Obj39 texts, music, PLC); two players: back at the checkpoint |
| 01B31C | Obj01_Gone | players.c | 220 states, 6 / 6 covered | the restart countdown |
| 01B330 | Obj01_Respawning | players.c | 200 states, 8 / 8 covered | control back once the camera stops |
| 01CBC6 | Obj02_Hurt | players.c | 693 states, 14 / 14 covered |  |
| 01CC08 | Tails_HurtStop | players.c | 693 states, 18 / 18 covered | landing sets routine 2 (Sonic's subtracts 2) |
| 01CC50 | Obj02_Dead | players.c | 824 states, 6 / 6 covered |  |
| 01CC6C | Obj02_CheckGameOver | players.c | 824 states, 71 / 71 covered | Tails alone: CheckGameOver; one player: the CPU despawns; REV01's time over for either player |
| 01CD90 | Obj02_Gone | players.c | 100 states, 6 / 6 covered |  |
| 01CDA4 | Obj02_Respawning | players.c | 200 states, 8 / 8 covered |  |
| 01AB38 | Sonic_CheckGoSuper | players.c | 676 states, 22 / 22 covered | 7 emeralds and 50 rings: the transformation, stars, speeds, invincible, sound and music |
| 01ABA6 | Sonic_Super | players.c | 2500 states, 33 / 33 covered | a ring a second (redrawing the counter at 1, 10, 100); back to normal at none or when the act ends |
| 0163D2 | MarkObjGone | objects.c | 1925 states, covered | the object unloaded $80 px past the camera's coarse x (its respawn entry's bit 7 cleared); displayed otherwise; two players: displayed |
| 01640A | MarkObjGone2 | objects.c | 1176 states, covered | d0 the x to test |
| 01643E | MarkObjGone3 | objects.c | 1600 states, covered | not displayed when kept |
| 016472 | MarkObjGone_P1 | objects.c | 1000 states, covered | two players: MarkObjGone_P2 |
| 0164A6 | MarkObjGone_P2 | objects.c | 800 states, covered | kept while within $300 of either camera |
| 0019DC | PalCycle_Load | palcycle.c | 2520 states; every instruction of the zones' cycles covered (checked by address: the report does not follow the jump table) | Super Sonic's palette, then the zone's cycle: EHZ / ARZ water, wood conveyors, MTZ's three, HTZ's lava and its delays, HPZ above / under water, OOZ oil, MCZ lanterns (not during the boss), CNZ and its boss, CPZ / DEZ, WFZ / SCZ fire or belt and two lights |
| 00213E | PalCycle_SuperSonic | palcycle.c | 1900 states, covered | fading in (obj_control freed at the end), out (back to the first frame), the loop; CPZ's / ARZ's underwater blues except while fading in |
| 03FCC4 | AniArt_Load | dynart.c | 2800 states, covered; checked by address (the report does not follow the jump table) | the zone's procedure and script by PLC_DYNANM: Dynamic_Normal's scripts (global or per-frame durations), Dynamic_HTZ's mountains and clouds (odd sources byte by byte), Dynamic_CNZ / ARZ (not during a boss; CNZ's two-player script), Dynamic_Null; QueueDMATransfer stays original |
| 040804 | BuildHUD | hud.c | 1600 states, covered | SCORE / TIME / RINGS: RINGS blinks with no rings, TIME at nine minutes, on bit 3 of the frame counter |
| 04085A | BuildHUD_P1 | hud.c | 620 states, covered | the top half's frame, time, rings (no leading zeros), the loser's countdown, its icon; DrawSprite_2P_Loop stays original |
| 0409C6 | BuildHUD_P2 | hud.c | 620 states, covered | the bottom half's, $E0 lower |
| 01DD20 | Obj08 | dust.c | 2500 states, covered (by address: the report does not follow the jump tables) | ARZ's splash, the spin dash and skid dust: Init (Sonic's or Tails' dust; Tails alone keeps Sonic's art), the display modes, the skid puffs every four frames, the art's DMA by mapping frame; QueueDMATransfer stays original |
| 00F66C | Obj11 | bridge.c | 2036 states, covered | EHZ / HPZ bridge: Init (the logs in one or two child multi-sprite objects), the sag and the log stood on, the players on it (on the log's height) or getting on (PlatformObject11_cont), HPZ's log frames, the unload with the children; the logs only display |
| 013C48 | Obj34 | titlecard.c | 16296 states, covered | the level title card: Init (its six objects, scroll factors, the H scroll buffer cleared), the background / yellow / red parts' VRAM destinations in and out (one or two players), the zone name, "ZONE" and the act number sliding in (no act in SCZ / WFZ / DEZ; MTZ3's 3), the wait, the slide out, the water and animal PLCs |
| 026AE0 | Obj65 | mtzplatform.c | 1840 states, covered | MTZ's long platforms: Init (Obj65_Properties, the cog child for negative subtypes, the standalone cog), the eight behaviours (still, out on a button / timer, back on a timer / button, out while a player is near, stood on, MTZ's moving platform with MTZ_Platform_Cog_X), the solid body, the unload with the respawn bit; the cogs' frames |
| 02B140 | Obj86 | flipper.c | 960 states, covered | CNZ's flippers: the upwards one (a sloped solid by its frame; each player held rolling, slid along it, launched by a jump with the speed from CalcSine by the distance to the pivot), the horizontal one (a push bounces the player away); the animation, MarkObjGone |
| 03A790 | ObjB2 | tornado.c | 3451 states, 13 uncovered (2P art path, 3AA9A, 3B7E6 and shared helpers) | the Tornado: Init by subtype, Sky Chase's plane (moved by the player on it, solid, the camera's limits, the zone's end), WFZ's start (in, shot down, falling with smoke) and end (the scripted leader, the jumps, the ride to the ship, docking), the grabber and the helper routines; the pilot's frames |
| 0214C4 | Obj06 | corkscrew.c | 3311 states, covered | EHZ's corkscrew and MTZ's cylinder: getting on at the ends (RideObject_SetRide), riding (height and flip angle by the tables, or the cylinder's angle by CalcSine), falling off; the unload in one-player mode |
| 018888 | Obj41 | spring.c | 4400 states, covered | the springs: Init by direction and colour, each direction's solid body (one player at a time) and bounce, the twirl flip, the layer switch, the horizontal spring's push and run-in |
| 0104AC | Obj18 | platform18.c | 2848 states, covered | EHZ / ARZ platforms: Init (width, frame, ARZ's mappings, top-solid or fully solid), the sag, the behaviours (oscillating, falling with the players dropped, button, rising), the nudge, the despawn |
| 02D068 | Obj4B | buzzer.c | 2140 states, covered | Buzzer: Init with its flame, roaming, spotting a player, the shot (the original's add to a1's x when no object is free), the projectile, the flame |
| 01D320 | Obj0A | countdown.c | 4000 states, covered | the mouth bubbles and the drowning countdown: the bubbles' rise, wobble, popping and numbers (the number art by QueueDMATransfer), the countdown's warnings, music, bubbles, drowning |
| 01D81E | ResumeMusic | countdown.c | 602 states, covered | the air refilled and the level's music back (speed shoes, Super Sonic, boss) for the first player |
| 03972C | ObjAF | mechasonic.c | 4933 states, covered | DEZ's Mecha Sonic: Init and its children (the window, the spikes, the button), the pauses and every attack state (off_398F2: the dashes, the jumps, the spin, the shots), the hits (flash, hit points, the palette entry), the defeat (explosions, the camera and the music back) |
| 015900 | Obj36 | spikes.c | 4400 states, covered | the spikes: Init by subtype, upright / sideways / upside-down solids, the hurt (Touch_ChkHurt2), the moving spikes (MoveSpikes, the sound when shown) |
| 015D44 | Obj3C | breakwall.c | 1860 states, covered | the breakable wall: broken by a rolling or super player (the pieces, the push back); never placed in a level, fuzzed from Obj36's states |
| 015E18 | BreakObjectToPieces | breakwall.c | 201 states, covered | the pieces of a broken object, by its mappings, with their speeds |
| 0108BC | Obj1A | collapse.c | 3040 states, covered | the collapsing platforms: Init by zone, the wait once stood on, the fragments (create_fragments), the players dropped |
| 010A08 | Obj1F | collapse.c | 1840 states, covered | the collapsing floors (MCZ / ARZ / OOZ): the same with their own fragment tables |
| 026634 | Obj42 | steamspring.c | 620 states, covered | MTZ's steam springs: the piston's cycle, the puffs, the launch of a player on it |
| 012078 | Obj37 | lostrings.c | 2348 states, covered | the lost rings: the scatter on a hit (speeds from the table, the count), bouncing, collected (into the sparkle), the timer, the deletion |
| 01FCDC | Obj03 | planeswitch.c | 4500 states, covered | the layer switchers: Init (size, orientation), each player crossing it either way (the layer and priority bits by the subtype, the alternate bits 4 / 6 or 3 / 5), ground-only switchers, debug display |
| 01169A | Obj2D | gate.c | 660 states, covered | the one-way barrier: Init (art and width by zone, the trigger area), rising while a player is in the area, falling back, solid |
| 02A7B0 | Obj3F | fan.c | 980 states, covered | OOZ's fans: Init (horizontal, or vertical with its mappings), the on / off cycle, spinning down, the blades' frame, the horizontal push and the vertical lift (the twirl started) |
| 02BB6C | ObjD6 | slotcage.c | 1380 states, covered | CNZ's point cages: catching a player, the 16-frame rings and points, the slot machine's prize (rings, bombs along a circle), the release, the cooldown |
| 02C448 | ObjD7 | hexbumper.c | 580 states, covered | CNZ's hexagonal bumpers: the bounce by the side hit, the slide between the ends, the range in view or deleted |
| 03815C | ObjA0 | crackerclaw.c | 518 states, covered | Shellcracker's claw pieces: shoot out, pause, come back (the dropped return address), falling once the parent is gone |
| 0203AC | Obj13 | hpzwaterfall.c | 1158 states, covered | Hidden Palace's waterfall |
| 02115C | Obj84 | pinballmode.c | 5287 states, covered | the pinball mode switcher |
| 022018 | Obj19 | platform19.c | 2080 states, covered | the platforms of CPZ, OOZ and WFZ |
| 023AF4 | Obj33 | oozlid.c | 940 states, covered | OOZ's green platform (burner lid) and its flame |
| 025694 | Obj22 | arrowshooter.c | 1600 states, covered | ARZ's arrow shooter and arrows |
| 026920 | Obj64 | mtzpiston.c | 900 states, covered | MTZ's twin stompers |
| 02A000 | Obj81 | drawbridge.c | 970 states, covered | MCZ's drawbridge |
| 02C6AC | ObjD8 | saucerbumper.c | 1300 states, covered | CNZ's saucer bumpers |
| 02CA14 | Obj4A | octus.c | 920 states, covered | Octus and its bullet |
| 037BFA | Obj9D | coconuts.c | 820 states, covered | Coconuts and its coconut |
| 03873E | ObjA3 | flasher.c | 810 states, covered | Flasher |
| 012854 | Obj2E | monitoritem.c | 1151 states, covered | a monitor's contents: rising, every effect (the teleporter's swap of both players), Init with the two players' random kind |
| 01F730 | Obj44 | roundbumper.c | 620 states, covered | CNZ's round bumper: the bounce, ten hits with points |
| 024020 | Obj07 | oil.c | 700 states, covered | OOZ's oil: sinking under each player, drowning |
| 03800C | Obj9F | shellcracker.c | 1073 states, covered | Shellcracker: walking, waiting, throwing its claw |
| 03BC1C | ObjBD | beltplatform.c | 680 states, covered | WFZ's belt platforms and their spawner |
| 025A5A | Obj2B | risingpillar.c | 920 states, covered | ARZ's rising pillar: growing, broken into its pieces |
| 01188C | Obj28 | animal.c | 4230 states, covered | the animals: out of a badnik or a prison, running away; Sonic 1's ending ones |
| 02A4FC | Obj83 | tripleplatform.c | 380 states, covered | ARZ's three platforms turning around their chain |
| 02259C | Obj1E | spintube.c | 1190 states, covered | CPZ's spin tubes: the entry and main paths, the speeds between their points |
| 026104 | Obj2C | leaves.c | 1380 states, covered | ARZ's leaves: the touched areas, the falling leaves |
| 01F8A8 | Obj24 | bubbles.c | 1740 states, covered | ARZ's bubbles and their maker, the large one breathed |
| 026370 | Obj40 | springboard.c | 1140 states, covered | the springboards of CPZ, ARZ and MCZ |
| 029590 | Obj7B | pipespring.c | 760 states, covered | the springs in CPZ's pipe exits |
| 02351A | Obj32 | rock.c | 660 states, covered | HTZ's rock and CPZ's block, smashed by rolling onto them |
| 0236A8 | SmashableObject_LoadPoints | rock.c | 201 states, covered | the points of a chain of smashed objects |
| 036DAC | Obj91 | chopchop.c | 740 states, covered | Chop Chop: swimming, waiting, charging |
| 022408 | Obj1D | blueballs.c | 1220 states, covered | CPZ's blue balls, jumping in an arc or over |
| 036A76 | Obj8D | grounder.c | 860 states, covered | Grounder: behind its wall (object 8E in the open), walking |
| 036B88 | Obj8F | grounder.c | 244 states, covered | the wall in front of Grounder, its pieces |
| 036BD4 | Obj90 | grounder.c | 166 states, covered | the rocks Grounder throws |
| 0365F4 | LoadSubObject | subobjects.c | 148 states, covered | an object's data by its subtype (object 8C on) |
| 0365FA | LoadSubObject_Part2 | subobjects.c | 109 states, covered | the same, from the offset in d0 |
| 036602 | LoadSubObject_Part3 | subobjects.c | 69 states, covered | the same, from the data at a1 |
| 0366D6 | Obj_GetOrientationToPlayer | subobjects.c | 864 states, covered | the nearest player, its side and distance |
| 03671A | Obj_CapSpeed | subobjects.c | 150 states, covered | the speeds within d0, d1 |
| 036754 | Obj_MoveStop | subobjects.c | 20 states, covered | the speeds cleared |
| 036760 | Obj_AlignChildXY | subobjects.c | 260 states, covered | a child beside its parent |
| 036776 | loc_36776 | subobjects.c | 246 states, covered | moving with the scrolling of Sky Chase |
| 036788 | Obj_DeleteBehindScreen | subobjects.c | 140 states, covered | displayed, or deleted behind the camera |
| 0367AA | InheritParentXYFlip | subobjects.c | 280 states, covered | the parent's flips |
| 0367D0 | LoadChildObject | subobjects.c | 49 states, covered | a child object kept in a field |
| 03681A | Obj_CreateProjectiles | subobjects.c | 7 states, covered | objects 98 from a table |
| 036870 | AnimateSprite_Checked | subobjects.c | 900 states, covered | AnimateSprite telling when a script ends |
| 0368F8 | Obj_DeleteOffScreen | subobjects.c | 107 states, covered | displayed, or deleted out of the load range |
| 02588C | Obj23 | fallingpillar.c | 690 states, covered | ARZ's falling pillar |
| 021DAC | Obj16 | zipline.c | 580 states, covered | HTZ's lift |
| 037E16 | Obj9E | crawlton.c | 860 states, covered | Crawlton, its head and body |
| 03899C | ObjA4 | asteron.c | 620 states, covered | Asteron, exploding in spikes |
| 0376E8 | Obj98 | projectile.c | 509 states, covered | the badniks' projectiles |
| 0377C8 | Obj99 | nebula.c | 600 states, covered | Nebula, dropping its bomb |
| 037936 | Obj9A | turtloid.c | 520 states, covered | Turtloid, a platform |
| 037A06 | Obj9B | turtloid.c | 150 states, covered | Turtloid's rider |
| 037A82 | Obj9C | turtloid.c | 150 states, covered | Turtloid's and Balkiry's jets |
| 037ABE | loc_37ABE | turtloid.c | 22 states, covered | making a jet |
| 02B8EC | ObjD4 | bigblock.c | 380 states, covered | CNZ's big moving block |
| 038DBA | ObjA7 | grabber.c | 1180 states, covered | Grabber: patrol, reach, hold, explode |
| 038F66 | ObjA8 | grabber.c | 492 states, covered | Grabber's legs, holding a player |
| 039032 | ObjA9 | grabber.c | 380 states, covered | Grabber's box |
| 039066 | ObjAA | grabber.c | 340 states, covered | Grabber's thread |
| 0390A2 | ObjAB | grabber.c | 36 states, covered | an unused piece of Grabber |
| 0115C4 | Obj2A | mczpillar.c | 470 states, covered | MCZ's stomper of bricks |
| 020EE0 | Obj74 | invisibleblock.c | 270 states, covered | the invisible solid block |
| 02D394 | Obj5C | masher.c | 840 states, covered | Masher, jumping |
| 01D200 | Obj05 | tailstails.c | 1500 states, covered | Tails' tails |
| 034A5C | Obj88 | tailstails.c | 500 states, covered | Tails' tails in the special stage, their art |
| 02715C | Obj67 | teleporter.c | 1207 states, covered | MTZ's teleporters: the lift and the paths |
| 006FC0 | Obj5E | sshud.c | 172 states, covered | the special stage's names over the counters |
| 020B9E | Obj49 | ehzwaterfall.c | 500 states, covered | EHZ's waterfall |
| 024CF4 | Obj47 | button.c | 400 states, covered | the button and its trigger |
| 038AEA | ObjA5 | spiny.c | 400 states, covered | Spiny on the floor, shooting |
| 038B86 | ObjA6 | spiny.c | 300 states, covered | Spiny on a wall |
| 0208DC | Obj04 | watersurface.c | 700 states, covered | the water's surface in CPZ and ARZ, paused too |
| 0340A4 | Obj63 | ssshadow.c | 600 states, covered | the players' shadows in the special stage |
| 0297E4 | Obj7F | vineswitch.c | 1020 states, covered | MCZ's vine switch |
| 02893C | Obj72 | conveyor.c | 500 states, covered | the invisible conveyor belts |
| 020FD2 | Obj7C | cpzpylon.c | 350 states, covered | CPZ's pylon in the foreground |
| 036F0E | Obj92 | spiker.c | 486 states, covered | Spiker, throwing its drill |
| 036FE6 | Obj93 | spiker.c | 112 states, covered | Spiker's drill |
| 021088 | Obj27 | explosion.c | 431 states, covered | the explosion, with its animal |
| 011DC6 | Obj29 | explosion.c | 492 states, covered | the points |
| 01D8F2 | Obj38 | shield.c | 66 states, covered | the shield |
| 01D97E | Obj35 | shield.c | 180 states, covered | the invincibility stars, four layers |
| 01E0F0 | Obj7E | shield.c | 120 states, covered | Super Sonic's stars |
| 0111D4 | Obj1C | scenery.c | 670 states, covered | still scenery by its subtype |
| 0112F0 | Obj71 | scenery.c | 260 states, covered | animated scenery |
| 03B2DE | ObjB3 | clouds.c | 180 states, covered | SCZ's clouds |
| 03B36A | ObjB4 | propeller.c | 180 states, covered | WFZ's vertical propeller |
| 03B3FA | ObjB5 | propeller.c | 350 states, covered | WFZ's horizontal propeller, blowing the players up |
| 03B5D0 | ObjB6 | tiltplatform.c | 640 states, covered | WFZ's tilting platforms, four kinds |
| 03B8A6 | ObjB7 | tiltplatform.c | 80 states, covered | the laser of the tilting platforms |
| 03BD7A | ObjBE | tiltplatform.c | 300 states, covered | WFZ's retracting platform |
| 03B968 | ObjB8 | wallturret.c | 250 states, covered | WFZ's wall turret |
| 03BABA | ObjB9 | wfzscenery.c | 180 states, covered | the laser that shoots the Tornado down |
| 03BB4C | ObjBA | wfzscenery.c | 30 states, covered | WFZ's conveyor wheel |
| 03BB7C | ObjBB | wfzscenery.c | 30 states, covered | unused |
| 03BBBC | ObjBC | wfzscenery.c | 80 states, covered | the exhaust behind WFZ's ship |
| 03BEAA | ObjBF | wfzscenery.c | 30 states, covered | WFZ's rotating stick |
| 03C3D6 | ObjC3 | wfzscenery.c | 133 states, covered | the Tornado's smoke |
| 03BF04 | ObjC0 | speedlauncher.c | 440 states, covered | WFZ's catapult |
| 03C0AC | ObjC1 | breakplating.c | 410 states, covered | WFZ's plating to hang from |
| 03C328 | ObjC2 | breakplating.c | 210 states, covered | WFZ's rivet |
| 03CED0 | ObjC6 | eggmandez.c | 610 states, covered | DEZ's running Eggman and his wall |
| 021392 | Obj8B | palswitcher.c | 360 states, covered | WFZ's palette switcher |
| 036924 | Obj8C | whisp.c | 240 states, covered | Whisp, after the nearest player four times |
| 03EAC8 | Obj8A | creditstext.c | 96 states, covered | Sonic 1's credits text, unused |
| 037322 | Obj94 | rexon.c | 240 states, covered | Rexon's body, making its neck |
| 0373D0 | Obj97 | rexon.c | 360 states, covered | Rexon's head and neck |
| 0370FE | Obj95 | sol.c | 488 states, covered | Sol and its four fireballs |
| 03937A | ObjAC | balkiry.c | 132 states, covered | Balkiry |
| 03941C | ObjAD | balkiry.c | 64 states, covered | the cloud Clucker stands on |
| 0222AC | Obj1B | booster.c | 101 states, covered | CPZ's speed booster |
| 012670 | Obj26 | monitor.c | 1998 states, covered | the monitors |
| 03A1DC | ObjB0 | segalogo.c | 253 states, covered | Sonic across the SEGA screen |
| 03A3F8 | ObjB1 | segalogo.c | 106 states, covered | the sprites that hide the trademark |
| 03E89E | Scale_2x | segalogo.c | 83 states, covered | a piece's tiles twice as large |
| 03A68A | SegaScr_VInt | segalogo.c | 109 states, covered | the SEGA screen's part of the VBlank |
| 012E18 | Obj0E | titleintro.c | 760 states, covered | the title screen's pictures |
| 0132F0 | ObjC9 | titleintro.c | 196 states, covered | the title screen's palette changer |
| 013600 | Obj0F | titleintro.c | 148 states, covered | the title screen's menu |
| 0338EC | Obj09 | ssplayer.c | 1174 states, covered | Sonic in the special stage: every routine, hurt or not, buttons, the whole tube |
| 0347EC | Obj10 | ssplayer.c | 634 states, covered | Tails in the special stage: by the second controller or after Sonic's buttons |
| 033D02 | loc_33D02 | ssplayer.c | 360 states, covered | the shadow's angle to its player |
| 034FA0 | Obj60 | ssrings.c | 913 states, covered | the rings: near and far, behind a turn, taken, their shadows |
| 034EB0 | Obj61 | ssrings.c | 813 states, covered | the bombs |
| 0350A0 | Obj61_TestCollision | ssrings.c | 580 states, covered | a player at the ring or bomb: C and a1 |
| 0353FE | Obj5B | ssrings.c | 378 states, covered | the rings a hurt player loses |
| 035534 | SSRainbowPaletteColors | ssrings.c | 7 states, covered | both sets of colours |
| 035554 | Obj5A | ssmessages.c | 1012 states, covered | the checkpoint's rainbow, hand and messages, the rings to go |
| 03561E | Obj5A_CreateRingsToGoText | ssmessages.c | 1 states, covered |  |
| 035CE2 | Obj5A_CreateRingReqMessage | ssmessages.c | 49 states, covered | every stage's and act's rings |
| 035DAA | Obj5A_PrintPhrase | ssmessages.c | 36 states, covered | every phrase of the two player stage |
| 0361CC | SSClearObjs | ssmessages.c | 1 states, covered |  |
| 0070F0 | Obj5F | ssstart.c | 330 states, covered | the "START" banner and its letters |
| 007356 | Obj87 | ssstart.c | 620 states, covered | the ring counters, alone, together and of two players |
| 011F44 | Obj25 | ring.c | 160 states, covered | a ring: turning, taken, its sparkle; from the monitors' states |
| 0125E6 | ObjDC | ring.c | 160 states, covered | Casino Night's ring prize; from the monitors' states |
| 011FC2 | CollectRing | ring.c | 206 states, covered | counts at 100, 200 and 999, either player |
| 011FC8 | CollectRing_Sonic | ring.c | 254 states, covered |  |
| 011FD4 | CollectRing_1P | ring.c | 258 states, covered |  |
| 01201E | CollectRing_Tails | ring.c | 221 states, covered |  |
| 040D06 | AddPoints | points.c | 160 states, covered | the score's limit and the extra lives |
| 040D42 | AddPoints2 | points.c | 160 states, covered | either player of two |
| 01F624 | Obj7D | points.c | 248 states, covered | the hidden bonuses; from the monitors' states |
| 013E1C | Obj34_MoveTowardsTargetPosition | titlecard.c | 1367 states, covered | to both sides, and past 200 |
| 013F74 | Obj39 | results.c | 780 states, covered | "GAME OVER" and "TIME OVER", one or two players; from the title card's states |
| 014086 | Obj3A | results.c | 1128 states, covered | every routine, zone and count; from the title card's states |
| 0143C0 | Obj6F | results.c | 1788 states, covered | every routine, with and without emeralds, all seven; from the title card's states |
| 0191B8 | Obj0D | signpost.c | 848 states, covered | one and two players, every state; from the monitors' states |
| 019452 | Load_EndOfAct | signpost.c | 120 states, covered | every time and count of rings |
| 0383B4 | ObjA1 | slicer.c | 400 states, covered | every routine; from the monitors' states |
| 0384A2 | ObjA2 | slicer.c | 240 states, covered | following, falling; from the monitors' states |
| 039452 | ObjAE | clucker.c | 280 states, covered | every routine; from the monitors' states |
| 02009C | Obj0B | smallplatforms.c | 320 states, covered | every period, tipping with players on it; from the monitors' states |
| 020210 | Obj0C | smallplatforms.c | 360 states, covered | floating and dipping; from the monitors' states |
| 02031C | Obj12 | smallplatforms.c | 120 states, covered | from the monitors' states |
| 015CC8 | Obj3B | smallplatforms.c | 120 states, covered | from the monitors' states |
| 020DEC | Obj31 | smallplatforms.c | 120 states, covered | with and without debug mode; from the monitors' states |
| 010310 | Obj17 | spikedlog.c | 128 states, covered | helices to 16 spikes; from the monitors' states |
| 021928 | Obj14 | seesaw.c | 1080 states, covered | the ball at rest, thrown and landing; from the monitors' states |
| 00FC9C | Obj15 | swing.c | 1976 states, covered | every kind of swing, breaking off, floating; from the monitors' states |
| 022FF8 | Obj20 | lavabubble.c | 640 states, covered | every routine; from the monitors' states |
| 023300 | Obj2F | smashground.c | 576 states, covered | broken by one or both players; from the monitors' states |
| 0238DC | Obj30 | risinglava.c | 400 states, covered | every subtype, both players hurt; from the monitors' states |
| 023E40 | Obj43 | slidingspikes.c | 288 states, covered | one or two; from the monitors' states |
| 0240F8 | Obj45 | pushspring.c | 1960 states, covered | up and aside, every subtype, pushed and let go; from the monitors' states |
| 024A16 | Obj46 | pushspring.c | 720 states, covered | every routine; from the monitors' states |
| 026F58 | Obj66 | pushspring.c | 640 states, covered | touched at both sides; from the monitors' states |
| 024DD0 | Obj3D | launchers.c | 776 states, covered | broken by one or both players, then the launcher; from the monitors' states |
| 025244 | Obj48 | launchers.c | 928 states, covered | every state of both players; from the monitors' states |
| 027594 | Obj68 | mtzspikes.c | 480 states, covered | every side and phase; from the monitors' states |
| 027794 | Obj6D | mtzspikes.c | 560 states, covered | every phase; from the monitors' states |
| 027884 | Obj69 | mtzspikes.c | 800 states, covered | turned both ways, its end, its fall; from the monitors' states |
| 027AB0 | Obj6A | tileplatforms.c | 480 states, covered | Metropolis' and Mystic Cave's; from the monitors' states |
| 027D6C | Obj6B | tileplatforms.c | 1040 states, covered | all twelve types; from the monitors' states |
| 0283AC | Obj6E | tileplatforms.c | 320 states, covered | both circles and the wheel; from the monitors' states |
| 0285C0 | Obj70 | tileplatforms.c | 640 states, covered | every step of the cog; from the monitors' states |
| 028034 | Obj6C | pulleyplatform.c | 952 states, covered | the three paths, either way, and the groups; from the monitors' states |
| 0289D4 | Obj73 | mczhazards.c | 480 states, covered | 0 to 7 balls; from the monitors' states |
| 028BC8 | Obj75 | mczhazards.c | 440 states, covered | the mace, its chain and the brick; from the monitors' states |
| 028DF8 | Obj76 | mczhazards.c | 1280 states, covered | waiting, sliding out, hurting both players; from the monitors' states |
| 028F88 | Obj77 | mczhazards.c | 320 states, covered | closed, opening and open; from the monitors' states |
| 0291CC | Obj78 | stairs.c | 880 states, covered | every type and step; from the monitors' states |
| 01F0B4 | Obj79 | starpost.c | 1670 states, covered | activated by either player, the ball, the stars |
| 01F35E | Obj79_LoadData | starpost.c | 96 states, covered | with and without water; from the monitors' states |
| 0293A0 | Obj7A | pairplatform.c | 448 states, covered | one or two; from the monitors' states |
| 02997C | Obj80 | vine.c | 1200 states, covered | vines and hooks, both players; from the monitors' states |
| 02A290 | Obj82 | arzplatform.c | 1008 states, covered | every type; from the monitors' states |
| 02AB84 | Obj85 | plunger.c | 1968 states, covered | up and diagonal, got on, pulled and shot by either player; from the monitors' states |
| 02B528 | ObjD2 | cnzblocks.c | 528 states, covered | every frame, and who falls at the end; from the monitors' states |
| 02B84C | ObjD3 | cnzblocks.c | 240 states, covered | either player's rings; from the monitors' states |
| 02BA08 | ObjD5 | cnzblocks.c | 672 states, covered | both ways; from the monitors' states |
| 02C92C | ObjD9 | hangbar.c | 560 states, covered | held and let go by either player; from the monitors' states |
| 007A68 | ObjDA | continue.c | 400 states, covered | 0 to 16 continues; from the monitors' states |
| 007B82 | ObjDB | continue.c | 352 states, covered | Sonic and Tails, waiting and running; from the monitors' states |
| 02CCC8 | Obj50 | aquis.c | 864 states, covered | its body, wing and shots; from the monitors' states |
| 02D494 | Obj58 | boss.c | 250 states, covered | from the monitors' states |
| 02D57C | Boss_HandleHits | boss.c | 375 states, covered | any routine, hits and flash |
| 02D5C4 | Boss_Defeat | boss.c | 16 states, covered | any registers |
| 02D5DE | Boss_MoveObject | boss.c | 516 states, covered | any speed |
| 02D604 | AnimateBoss | boss.c | 2934 states, covered | six bosses' scripts, any animation array |
| 02D6CC | Boss_LoadExplosion | boss.c | 100 states, covered | any random seed |
| 03D23E | ObjC8 | crawl.c | 1184 states, covered | walking, guarding, either player at any side; from the monitors' states |
| 03F1E4 | Obj3E | eggprison.c | 3214 states, covered | every part; from the monitors' states |
| 02FC50 | Obj52 | htzboss.c | 1968 states, covered | its fight and fuzzed: the flamethrower, the lava balls, the end |
| 030480 | Obj89 | arzboss.c | 4366 states, covered | its fight and fuzzed: the hammer, the pillars, the arrows, the bulging eyes |
| 02EF18 | Obj56 | ehzboss.c | 5316 states, covered | its fight and fuzzed: the propeller, the car, its wheels and drill |
| 030FA4 | Obj57 | mczboss.c | 4362 states, covered | its fight and fuzzed: the drills, the falling stones and spikes |
| 0318F0 | Obj51 | cnzboss.c | 3555 states, covered | its fight and fuzzed: the claws, the electricity, the ball that bursts |
| 032940 | Obj53 | mtzboss.c | 2758 states, covered | its fight and fuzzed: the orbit, a ball on its own |
| 032288 | Obj54 | mtzboss.c | 4681 states, covered | its fight and fuzzed: every state, the laser and its shooter |
| 032F90 | Obj55 | oozboss.c | 4150 states, covered | its fight and fuzzed: the laser shooter, the chain, the waves |
| 02D734 | Obj5D | cpzboss.c | 2447 states, covered | its fight and fuzzed: the pipe, the pump, the container, the drops; not covered: no free object for the pipe |
| 03C442 | ObjC5 | wfzboss.c | 3014 states, covered | its fight, till it is beaten, and fuzzed: the laser's case, the walls, the platforms and their spikes, the laser, Robotnik |
| 03D4C8 | ObjC7 | deatheggrobot.c | 4608 states, covered | its fight, till the ending starts, and fuzzed: the body and its scripts, every part, the bombs, the sensor, the end |
| 00A1D6 | ObjCA | endingobjects.c | 1195 states, covered | the three endings and fuzzed: every state, PAL or not |
| 00A9F2 | ObjCB | endingobjects.c | 1326 states, covered | the three endings and fuzzed: the clouds, up and sideways |
| 00A3C8 | ObjCC | endingobjects.c | 954 states, covered | the three endings and fuzzed: the Tornado, every step of its tables |
| 00AAAE | ObjCD | endingobjects.c | 1326 states, covered | the three endings and fuzzed: the birds |
| 00A894 | ObjCE | endingobjects.c | 151 states, covered | the three endings and fuzzed: the other player on the wing |
| 00A988 | ObjCF | endingobjects.c | 99 states, covered | the three endings and fuzzed: the propeller |
| 00543A | PalCycle_SS | ssmode.c | 910 states, covered | the special stage's colors: the stars', the checkpoint's rainbow, the last stage's end |
| 005514 | SSLoadCurrentPerspective | ssmode.c | 300 states, covered | the perspective of the track's frame, for the objects |
| 005534 | SSObjectsManager | ssmode.c | 1126 states, covered | a new segment's rings, bombs and messages |
| 005604 | SSTrack_Draw | sstrack.c | 2690 states, covered | a fourth of the track's frame unpacked into the name table, or backwards into RAM |
| 006C0A | SSTrackSetOrientation | sstrack.c | 1180 states, covered | which way the track turns |
| 006DE4 | SS_ScrollBG | ssmode.c | 1720 states, covered | the background with the turns, the rises and the drops |
| 006C9C | ssInitTableBuffers | ssmode.c | 3 states, covered | the scroll tables of both ways |
| 006CE6 | ssLdComprsdData | ssmode.c | 3 states, covered | the track's tiles, the perspective, the layouts and the objects |
| 006D52 | SSPlaneB_Background | ssmode.c | 3 states, covered | the background's map, four times |
| 006DD4 | SSDecompressPlayerArt | ssmode.c | 3 states, covered | the players' art |
| 004F64 | SpecialStage | ssmode.c | hybrid runs (played by nobody; won, the last one too, by a ROM that asks for no rings; two players) | waits for frames; its loading, its loops, the results |
| 035FBC | Obj59 | ssrings.c | 863 states, 27 lines uncovered | the emerald: near, enough rings or not, taken; its end leaves RunObjects too (ssobjects.h) |
| 008BD4 | MenuScreen | menus.c | hybrid runs (menu_states.py: every menu and way out, the four codes) | waits for frames; 0003F0, 0003FC and 000402 jump to it |
| 007D50 | TwoPlayerResults | vsresults.c | hybrid runs (menu_states.py: the five screens, what follows each) | waits for frames |
| 007870 | ContinueScreen | continuescreen.c | hybrid runs (menu_states.py: chosen by each player, or not) | waits for frames |
| 00819A | Setup2PResults_Act | vsresults.c | 183 states, covered | an act's results: scores, times, rings and boxes, who won each |
| 0082FA | Setup2PResults_Zone | vsresults.c | 251 states, covered | a zone's three acts |
| 008328 | Setup2PResults_Game | vsresults.c | 84 states, covered | the game's twelve |
| 0083B0 | Setup2PResults_SpecialAct | vsresults.c | 125 states, covered | a special stage's three parts |
| 008452 | Setup2PResults_SpecialZone | vsresults.c | 168 states, covered | the three special stages |
| 0080BE | Obj21 | vsresults.c | 980 states, covered | "player 1 wins", "player 2 wins", "tied" |
| 008E5A | LevelSelect2P_Controls | menus.c | 405 states, covered | both pads |
| 008E7E | Update2PLevSelSelection | menus.c | 335 states, covered | the zone's box, lit |
| 008EFE | Chk2PZoneCompletion | menus.c | 360 states, covered | played already or not |
| 008F1C | ClearOld2PLevSelSelection | menus.c | 335 states, covered | the zone's box, dark |
| 008FBE | MenuScreenTextToRAM | menus.c | 396 states, covered | a text into the map |
| 0090E0 | OptionScreen_Controls | menus.c | 536 states, covered | the choices, the sound test |
| 009186 | OptionScreen_DrawSelected | menus.c | 206 states, covered | a box, lit |
| 0091F8 | OptionScreen_DrawUnselected | menus.c | 206 states, covered | a box, dark |
| 0094DC | LevSelControls | menus.c | 1192 states, covered | up and down pressed or held, the two columns, the sound test |
| 0095B8 | LevelSelect_MarkFields | menus.c | 342 states, covered | a line lit or dark |
| 00965A | LevelSelect_DrawSoundNumber | menus.c | 147 states, covered | the sound test's number |
| 009688 | LevelSelect_DrawIcon | menus.c | 208 states, covered | the zone's picture and its colors |
| 009746 | CheckCheats | menus.c | 221 states, covered | the four codes, at every step |
| 007A04 | ContinueScreen_LoadLetters | continuescreen.c | 6 states, covered | its letters |
| 0EC000 | SoundDriverLoad | sounddriver.c | 4 states, covered | the sound driver into the Z80's RAM (Saxman); every register kept |
| 03FF2C | Dynamic_Normal | dynart.c | 1262 states, covered | on the menus' script |
| 015A90 | Touch_ChkHurt2 | spikes.c | 602 states, covered | from the other files that call it |
| 00243E | Pal_FadeFromBlack.UpdateColour | palfade.c | 460 states, covered | one color up; ObjC9's too |
| 03B7BC | loc_3B7BC | tiltplatform.c | 63 states, covered | the players on an object off: the WFZ platforms, belt, boss, the Tornado |
| 041A78 | DebugMode | debugmode.c | 1037 states, covered | the player's object while Debug_placement_mode is set: the item moved, picked, placed |
| 0212C4 | loc_212C4 | pinballmode.c | 120 states, covered | the player at a1 rolls; Tails' spin dash let go too |
| 008476 | sub_8476 | results.c | 120 states, covered | an act's two players' results cleared |
| 0003CE | ChecksumError | boot.c | checksum error run | the red screen |
| 01EAF0 | ConvertCollisionArray | level.c | 14 states, covered | an rts |
| 003388 | WaitForVint_loop | mainloop.c | hybrid and native runs | where a state saved at the end of a frame goes on |
| 00A0C0 | EndgameLogoFlash | endgame.c | 348 states, covered | any frame; the ending's sequence and its credits wait for frames: hybrid runs of the three endings, one on a PAL console |
| 00B262 | ShowCreditsScreen | endgame.c | 35 states, covered | every screen |
| 00B272 | loc_B272 | endgame.c | 7 states, covered | the credits' texts, and the title's |
| 0023FE | Pal_FadeFromBlack.UpdateAllColours | palfade.c | 292 states, covered | any colors, with and without water, any part; the fades themselves wait for the frame: hybrid runs |
| 00248A | Pal_FadeToBlack.UpdateAllColours | palfade.c | 646 states, covered | as above |
| 002522 | Pal_FadeFromWhite.UpdateAllColours | palfade.c | 168 states, covered | as above |
| 0025B2 | Pal_FadeToWhite.UpdateAllColours | palfade.c | 342 states, covered | as above |
| 0025E0 | Pal_FadeToWhite.UpdateColour | palfade.c | 700 states, covered | any color |
| 002712 | PalLoad_ForFade | palfade.c | 67 states, covered | every palette |
| 00272E | PalLoad_Now | palfade.c | 72 states, covered | every palette |
| 002746 | PalLoad_Water_Now | palfade.c | 53 states, covered | every palette |
| 002764 | PalLoad_Water_ForFade | palfade.c | 53 states, covered | every palette |
| 00144E | QueueDMATransfer | dma.c | 1750 states, covered | any source, length and place in the queue, full too |
| 0014AC | ProcessDMAQueue | dma.c | 1401 states, covered | any commands, from empty to full |
| 0044E4 | UpdateWaterSurface | water.c | 1461 states, covered | any camera and frame, paused or not |
| 00450E | WaterEffects | water.c | 6642 states, covered | water that moves in each zone, the wind tunnels, the oil slides |
| 00481E | MoveSonicInDemo | demo.c | 1921 states, covered | demos and their recording's end, the special stage's too |
| 001388 | PauseGame | pause.c | 1500 states, covered | not paused or paused and left at once; its wait in the hybrids (pause, slow) |
| 0049BC | LoadCollisionIndexes | levelframe.c | 38 states, covered | every zone |
| 004A70 | OscillateNumInit | levelframe.c | 18 states, covered |  |
| 004AC6 | OscillateNumDo | levelframe.c | 2321 states, covered | any values, up and down |
| 004B64 | ChangeRingFrame | levelframe.c | 1841 states, covered | every counter at its end |
| 004BD2 | SetLevelEndType | levelframe.c | 164 states, covered | every zone and act |
| 004C48 | CheckLoadSignpostArt | levelframe.c | 2481 states, covered | any camera, zone, act, boss, two players |
| 00BFBC | LevelSizeLoad | levelsetup.c | 164 states, covered | every zone and act, from a star post or not, two players |
| 00E300 | DrawInitialBG | levelsetup.c | 44 states, covered | every zone, one or two players |
| 00E3C6 | loadZoneBlockMaps | levelsetup.c | 59 states, covered | every zone and act |
| 00E462 | loadLevelLayout | levelsetup.c | 59 states, covered | every zone and act |
| 0402D4 | LoadAnimatedBlocks | levelsetup.c | 76 states, covered | every zone |
| 0407C0 | PatchHTZTiles | levelsetup.c | 5 states, covered | from the real states only |
| 015584 | DrawLevelTitleCard | titlecardart.c | 858 states, covered | any row and side, two players |
| 0157A4 | LoadTitleCardSS | titlecardart.c | 1 states, covered |  |
| 0157B0 | LoadTitleCard0 | titlecardart.c | 16 states, covered | every zone |
| 0157D2 | LoadTitleCard | titlecardart.c | 54 states, covered | every zone |
| 040D8A | HudUpdate | hudart.c | 4408 states, covered | each number, the clocks at their edges, two players, the debug mode; not covered: TimeOver0's rts, never reached |
| 04106E | Hud_Base | hudart.c | 38 states, covered | one or two players |
| 0411A4 | ContScrCounter | hudart.c | 24 states, covered | any count |
| 01694E | BuildSprites_2P | sprites2p.c | 283 states, covered | both tables full, every flip, multi-sprite objects on either screen; its line wait in the hybrids |
| 016DA6 | ChkDrawSprite_2P | sprites2p.c | 730 states, covered | any flags, place and count |
| 016DAE | DrawSprite_2P | sprites2p.c | 2080 states, covered | every flip |
| 016DC6 | DrawSprite_2P_Loop | sprites2p.c | 730 states, covered | any place and count |
| 016D6E | Adjust2PArtPointer | sprites2p.c | 469 states, covered | any art tile |
| 016D8A | Adjust2PArtPointer2 | sprites2p.c | 76 states, covered | any art tile |
| 017178 | BuildRings | ringsdraw.c | 1711 states, covered | rings around the screen's edges, collected ones, sparkles |
| 0171F8 | BuildRings_P1 | ringsdraw.c | 450 states, covered | as above |
| 01720E | BuildRings_P2 | ringsdraw.c | 450 states, covered | as above |
| 0173BC | SpecialCNZBumpers | cnzbumpers.c | 887 states, covered | any camera, from any window, both acts, two players |
| 0174C8 | Check_CNZ_bumpers | cnzbumpers.c | 2780 states, covered | the six shapes from every side at any speed |
| 017C50 | ObjectsManager_2P_Init | objman2p.c | 13 states, covered | its own code covered by the next one's states |
| 017CCC | ObjectsManager_2P_Main | objman2p.c | 700 states, covered | 600 places in the two-player levels, each camera a block to either side, no free slot |
| 017F80 | ChkLoadObj_2P | objman2p.c | 279 states, covered | every object of a level, any respawn bits, no free slot |
| 02BF24 | SlotMachine | slotmachine.c | 3300 states, covered | every state, faces, speeds and prizes |
| 01D184 | LoadTailsTailsDynPLC | anim.c | 1421 states, covered | every frame |
| 03AF58 | ObjB2_Animate_Pilot | tornado.c | 507 states, covered | every frame of either pilot |
| 00F626 | PlayLevelMusic | events.c | 40 states, covered | any music |
| 00F62E | LoadPLC_AnimalExplosion | events.c | 68 states, covered | every zone |
| 00ABE2 | EndingSequence_LoadCharacterArt | endingobjects.c | 3 states, covered | the three endings |
| 00AC30 | EndingSequence_LoadFlickyArt | endingobjects.c | 3 states, covered | the three endings |
| 006F8E | SSAllocateObject | ssstart.c | 32 states, covered |  |
| 006FA4 | SSAllocateObjectAfterCurrent | ssstart.c | 70 states, covered | to the table's end |
| 0076FA | SSStartNewAct | ssstart.c | 91 states, covered | every stage and act, alone or not |
| 007650 | SSSetGeometryOffsets | ssstart.c | 220 states, covered | every frame of the track |
| 0077A2 | SSInitPalAndData | ssstart.c | 73 states, covered | every stage, one or two players |
| 01344C | loc_1344C | titleintro.c | 260 states, covered | a color a step down |
| 01348A | loc_1348A | titleintro.c | 160 states, covered | a color a step up |
| 0134BC | TitleScreen_SetFinalState | titleintro.c | 148 states, covered | the intro cut short by Start |
| 00DA5C | LoadTilesAsYouMove | draw.c | 2200 states, covered | the planes' strips by the scroll flags: FG (one or two players), BG1 (whole rows), BG2 / BG3 (three-block columns), CPZ's background by camera sections (DrawBlockColumn_Advanced); the full redraw; double resolution in two players |
| 00DF8A | DrawBlockRow_CustomWidth | draw.c | 634 states, covered | also the title card's rows and DrawInitialBG |
| 00DF9A | DrawBlockRow.AbsoluteXAbsoluteYCustomWidth | draw.c | 300 states, covered | the row's top line to the VDP, the bottom one buffered (EF00) and written after |
| 00E286 | CalculateVRAMAddressOfBlockForPlayer1 | draw.c | 1397 states, covered | |
| 00E2C2 | CalculateVRAMAddressOfBlockForPlayer2 | draw.c | 300 states, covered | |
| 00E2AC | CalculateVRAMAddressOfBlockForPlayer1.AbsoluteXAbsoluteY_DoubleResolution | draw.c | no suite of its own: the name is past the tools' 64 characters; LoadTilesAsYouMove's two-player states cover it | DrawInitialBG (MCZ, two players) |
| 01271C | SolidObject_Monitor | solid.c | 2458 states, own code covered; the rest in AnimateSprite's commands | solid unless rolling into it (Tails: always, in one player); standing on it; Obj26_Animate's tail (AnimateSprite, MarkObjGone) |
| 019718 | SolidObject | solid.c | 2678 states, covered | both players (Tails only on screen); the box: sides (pushing, stop), top (landing, the launcher spring's $14), bottom (squash: KillCharacter) |
| 019778 | SolidObject_Always | solid.c | 1830 states, covered | also off screen |
| 01978E | SolidObject_Always_SingleCharacter | solid.c | 1900 states, covered | |
| 0197D0 | SlopedSolid | solid.c | 1600 states, covered | a2 the slope's heights |
| 0197E6 | SlopedSolid_SingleCharacter | solid.c | 2000 states, own code covered | MvSonicOnSlope |
| 019880 | SolidObject45 | solid.c | 1700 states, own code covered | MvSonicOnPtfm inlined |
| 0199F0 | SolidObject_cont | solid.c | 2822 states, own code covered | |
| 019B92 | MvSonicOnPtfm | solid.c | 1899 states, covered | |
| 019C32 | PlatformObject | solid.c | 2300 states, covered | the top only, falling |
| 019C48 | PlatformObject_SingleCharacter | solid.c | 2300 states, covered | |
| 019C8A | SlopedPlatform | solid.c | 1500 states, covered | |
| 019CA0 | SlopedPlatform_SingleCharacter | solid.c | 1500 states, covered | |
| 019CE2 | PlatformObject2 | solid.c | 1500 states, covered | |
| 019D3A | PlatformObjectD5 | solid.c | 1500 states, covered | nothing while on another object (CNZ elevators) |
| 019D9C | PlatformObject11_cont | solid.c | 1700 states, covered | the log bridges: d2 the full width |
| 019E14 | RideObject_SetRide | solid.c | 1532 states, own code covered | off the previous object; ResetOnFloor_Part2 when landing |
| 019EF0 | DropOnFloor | solid.c | 400 states, own code covered; the rest in ChkFloorEdge2 | |
| 03F554 | TouchResponse | touch.c | 11600 states, 297 / 297 (9 known unreachable: BossCollision_Index's words) covered; the rest in Check_CNZ_bumpers and AddPoints2, without C | the player's box against the dynamic objects; rings, monitors, badniks (points, explosion, bounce), bosses' hits and boxes, special objects, Yadrin's spikes |
| 03F862 | Touch_ChkHurt | touch.c | 619 states, 8 / 8 covered | |
| 03F878 | HurtCharacter | touch.c | 608 states, 41 / 41 covered | the lost rings, the shield, the bounce, spikes' sound |
| 03F926 | KillCharacter | touch.c | 605 states, 19 / 19 covered | also at JmpTo_KillCharacter (01B89C) and JmpTo2_KillCharacter (01D318) |
| 01B0AC | Sonic_ResetOnFloor_Part2 | sonic.c | 378 states, 22 / 22 covered | its own entry (from HurtCharacter / KillCharacter) |
| 01B350 | Sonic_Animate | anim.c | 5600 states, 206 / 206 covered | the script engine ($FF / $FE / $FD); walk / run by ground speed (and Super Sonic's, with its frame offset), roll, push, the tumble |
| 01B848 | LoadSonicDynPLC | anim.c | 1800 states, 2 / 2 covered | mapping_frame into d0 |
| 01B84E | LoadSonicDynPLC_Part2 | anim.c | 1800 states, 58 / 58 covered | the frame's tiles queued for DMA (QueueDMATransfer) |
| 01CDC4 | Tails_Animate | anim.c | 5260 states, 1 / 1 covered | TailsAniData into a1 |
| 01CDCA | Tails_Animate_Part2 | anim.c | 6760 states, 165 / 165 (18 known unreachable: TAnim_Roll, no script starts with $FE) covered | Tails' (walk / run / haul-ass) and Obj05's scripts; the tails' frame against a2's speed |
| 01D1AC | LoadTailsDynPLC | anim.c | 1500 states, 2 / 2 covered | |
| 01D1B2 | LoadTailsDynPLC_Part2 | anim.c | 1562 states, 58 / 58 covered | |
| 01E234 | AnglePos | probes.c | 2200 states, 87 / 87 covered | not Sonic 1's Sonic_AnglePos: index from top_solid_bit; snaps within min(|speed| + 4, $E) px |
| 01E356 | Sonic_Angle | probes.c | 2101 states, 20 / 20 covered | not Sonic 1's: also snaps when the new angle is $20 or more away |
| 01E392 | Sonic_WalkVertR | probes.c | 1123 states, 54 / 54 covered | |
| 01E43A | Sonic_WalkCeiling | probes.c | 1041 states, 55 / 55 covered | |
| 01E4E8 | Sonic_WalkVertL | probes.c | 1113 states, 55 / 55 covered | |
| 01EB84 | CalcRoomInFront | probes.c | 2200 states, 41 / 41 covered | the room ahead at next frame's position |
| 01EC0A | CalcRoomOverHead | probes.c | 1082 states, 15 / 15 covered | falls into Sonic_CheckFloor |
| 01EC4E | Sonic_CheckFloor | probes.c | 2191 states, 43 / 43 covered | two-sided; index from top_solid_bit |
| 01ECE6 | CheckFloorDist_Part2 | probes.c | 1080 states, 11 / 11 covered |  |
| 01ED56 | ChkFloorEdge | probes.c | 1278 states, 1 / 1 covered |  |
| 01ED5A | ChkFloorEdge_Part2 | probes.c | 1278 states, 20 / 20 covered |  |
| 01EDA8 | ChkFloorEdge2 | probes.c | 1000 states, 21 / 21 covered | a1's object |
| 01EDFA | ObjCheckFloorDist | probes.c | 1344 states, 16 / 16 covered |  |
| 01EE30 | FireCheckFloorDist | probes.c | 1000 states, 11 / 11 covered | a1's object |
| 01EE56 | RingCheckFloorDist | probes.c | 1088 states, 11 / 11 covered | Ring_FindFloor |
| 01EE7C | CheckRightCeilingDist | probes.c | 1001 states, 39 / 39 covered | two-sided |
| 01EEDC | CheckRightWallDist | probes.c | 2200 states, 2 / 2 covered |  |
| 01EEE4 | CheckRightWallDist_Part2 | probes.c | 2200 states, 12 / 12 covered |  |
| 01EF00 | ObjCheckRightWallDist | probes.c | 1000 states, 13 / 13 covered |  |
| 01EF2E | Sonic_CheckCeiling | probes.c | 2198 states, 41 / 41 covered | two-sided |
| 01EF9E | CheckCeilingDist_Part2 | probes.c | 1108 states, 13 / 13 covered |  |
| 01EFBE | ObjCheckCeilingDist | probes.c | 1000 states, 17 / 17 covered |  |
| 01EFF6 | CheckLeftCeilingDist | probes.c | 1001 states, 41 / 41 covered | two-sided |
| 01F05E | CheckLeftWallDist | probes.c | 2200 states, 2 / 2 covered |  |
| 01F066 | CheckLeftWallDist_Part2 | probes.c | 2200 states, 13 / 13 covered |  |
| 01F086 | ObjCheckLeftWallDist | probes.c | 1168 states, 13 / 13 covered |  |

Engine features Sonic 2 needs beyond Sonic 1's: line waits (`--line-wait 16A7A:16A80`,
BuildSprites_P2), the HBlank status bit in HINT handlers, interlace mode 2 (two players).
| 003EC4 | Level | level.c | hybrid runs (every zone, water, checkpoint, restart, game over, demos) | the set-up, the title card, Level_MainLoop, the demo's end and fade-out; Level_Inactive_flag restarts it (bne.w Level); CNZ_saucer_data's +$C0 overrun kept; the ending demos (dummied out, their pointers crash the original) not run |
| 00436E | Level_MainLoop_AfterWait | level.c | the savestate run (EHZ: 2000 frames after a load identical, with and without the C) | the savestates' resume point: Level_MainLoop from after its WaitForVint (menu.c s2_resume: only in that wait, level.c tells) |
| 004450 | Level_SetPlayerMode | level.c | 124 states, 8 / 8 covered | |
| 00446E | InitPlayers | level.c | 160 states, 26 / 26 covered | |
| 015F9C | RunObjects | objects.c | 2148 states, 50 / 50 covered | with RunObject, RunObjectsWhenPlayerIsDead, RunObjectDisplayOnly; objects by Obj_Index (jsr (a1)), d7 read back after each (an object that changes it changes the loop, as in the original) |
| 016604 | BuildSprites | sprites.c | 2066 states, its own code covered | one player (two: BuildSprites_2P); MultiDraw; the table full ($50: the last link cleared); BuildHUD and BuildRings; edge states: 80 copies of the player, multi-sprite objects with the exact y check |
| 01680A | ChkDrawSprite | sprites.c | 2000 states, 104 / 104 covered | |
| 016812 | DrawSprite | sprites.c | 6500 states, 104 / 104 covered | every flip (the CellOffsets tables read by d4.w as the original does), x 0 written as 1 |
| 01682A | DrawSprite_Loop | sprites.c | 1700 states, covered | no flip; its own entry for BuildHUD's JmpTo |
| 00C3D0 | DeformBgLayer | scroll.c | 1800 states, its own code covered | both players' cameras (the locks, Sky Chase's camera only in debug mode, Tails alone's delay, record and bias), the copies for the VDP, then RunDynamicLevelEvents and the zone's SwScrl_* (by SwScrl_Index: C where it has it) |
| 00D6E2 | SetHorizScrollFlags | scroll.c | 2400 states, 13 / 13 covered | |
| 00D704 | ScrollHoriz | scroll.c | 3300 states, 45 / 45 covered | the spin dash delay (the position record, any even index) |
| 00D77A | ScrollVerti | scroll.c | 3850 states, 91 / 91 covered | the wrapping level, every speed, Camera_Max_Y_Pos_Changing |
| 00D878 | SetVertiScrollFlags | scroll.c | 2400 states, 13 / 13 covered | |
| 00E5D0 | RunDynamicLevelEvents | events.c | 10555 states, 30 / 30 covered; every zone's events 950 / 961 (the rest: rts stubs of zones 1-3, HPZ, zone 9, Sky Chase 2 and an unused one, and disassembly artifacts after tables; the dead code after ScrollBG left out) | the bottom edge toward its target; every zone's events: the bosses' arenas, delays and objects, MCZ's rock art to VRAM, CNZ's walls, the Tornado's speed, Hill Top's earthquakes (ScrollBG, the rising and sinking ground, its rumble and pauses), Wing Fortress' ship and its second table |
| 00E658 | LevEvents_EHZ | events.c | in RunDynamicLevelEvents' suite | |
| 00E75A | LevEvents_MTZ3 | events.c | in RunDynamicLevelEvents' suite | |
| 00F26A | LevEvents_CNZ | events.c | in RunDynamicLevelEvents' suite | SlotMachine first |
| 00F59E | LevEvents_SCZ | events.c | in RunDynamicLevelEvents' suite | the Tornado's speed |
| 00E842 | LevEvents_WFZ | events.c | in RunDynamicLevelEvents' suite | two jump tables (Dynamic_Resize_Routine, WFZ_LevEvent_Subrout) |
| 00E986 | LevEvents_HTZ | events.c | in RunDynamicLevelEvents' suite | act 2: LevEvents_HTZ2_Prepare first |
| 017AA4 | ObjectsManager | objman.c | 3302 states, all covered | by Obj_load_routine: Init, Main (one player); two players: ObjectsManager_2P_Main |
| 017AB8 | ObjectsManager_Init | objman.c | 153 states, all covered | the zone's layout (CNZ's own with two players), the respawn table cleared (clr.l reads first), the pointers past the objects behind the camera |
| 017B84 | ObjectsManager_Main | objman.c | 3302 states, all covered | objects loaded by 128-pixel chunks going forward or back, the respawn counters; every dynamic slot taken |
| 017F36 | ChkLoadObj | objman.c | 365 states, all covered | an object that remembers its state and is loaded is skipped; else a free slot gets it |
| 017FDA | AllocateObject | objman.c | 636 states, all covered | $70 dynamic slots ($28 with two players) |
| 017FFA | AllocateObjectAfterCurrent | objman.c | 122 states, all covered | from a0 to D000 |
| 018016 | AllocateObject_2P | objman.c | 78 states, all covered | the player's block of 12 (a3) |
| 016F88 | RingsManager | rings.c | 2600 states, all covered | by Rings_manager_routine: Init, Main |
| 016F9A | RingsManager_Init | rings.c | 143 states, all covered | Setup, then the window on screen |
| 016FDE | RingsManager_Main | rings.c | 2600 states, all covered | the sparkles (8 frames of 6), both players' windows |
| 0172A4 | RingsManager_Setup | rings.c | 143 states, all covered (any zone and act) | the layout's rows and columns, the perfect count, sorted by x |
| 0170BA | Touch_Rings | rings.c | 4276 states, all covered | the player against its window's rings (ducking, the hit's invulnerability); CollectRing |
| 00C51E | SwScrl_Title | bgscroll.c | 300 states, all covered | the camera one pixel right a frame, the clouds, the water's ripple (SwScrl_RippleData) |
| 00C57E | SwScrl_EHZ | bgscroll.c | 1000 states, all covered | one player and two (each half of the screen); the ground's per-line step by DIVS (its overflow kept as the 68000 does) |
| 00D666 | SwScrl_Minimal | bgscroll.c | 300 states, all covered (Metropolis' states: no zone in the captures runs it) | the BG at 1/8 x and 1/4 y |
| 00C7BA | SwScrl_WZ | bgscroll.c | 300 states (Metropolis' states) | the same code as SwScrl_Minimal |
| 00C7F2 | SwScrl_MTZ | bgscroll.c | 300 states | the same code as SwScrl_Minimal |
| 00D5DE | SwScrl_SCZ | bgscroll.c | 500 states, all covered | the camera by the Tornado's speed; debug mode: SwScrl_Minimal |
| 00C82A | SwScrl_WFZ | bgscroll.c | 500 states, all covered | the clouds in bands (A800's five speeds), two band tables (the ship's approach before x $2700) |
| 00C964 | SwScrl_HTZ | bgscroll.c | 500 states, all covered | the hills in bands stepping by a DIVS, the cliffs' columns (A800, a counter at A822); the earthquake (HTZ_Screen_Shake); two players |
| 00CBA0 | SwScrl_HPZ | bgscroll.c | 500 states, all covered (Hidden Palace's captures) | columns at A800 mirrored to A860; SwScrl_HPZ_Continued (D69E: the first block cut by the BG's y) |
| 00CC66 | SwScrl_OOZ | bgscroll.c | 500 states, all covered | from the bottom up (move.l -(a1): the low word written first), the oil's ripple, ends when 224 lines are written |
| 00CD2C | SwScrl_MCZ | bgscroll.c | 500 states, all covered | the BG's y by DIVU (overflow as the 68000 does), the screen shake, columns by the camera x / 10, bands; two players |
| 00D0C6 | SwScrl_CNZ | bgscroll.c | 500 states, all covered | columns, bands with rippling ones (a 0 height); two players (the second half's table starts a byte later) |
| 00D27C | SwScrl_CPZ | bgscroll.c | 1000 states, all covered | two BG layers (their flags merged), rows of 16 lines, row $12 the ripple |
| 00D382 | SwScrl_DEZ | bgscroll.c | 500 states, all covered | the stars by fixed steps each frame, bands; the screen shake with its timer (F660) |
| 00D4AE | SwScrl_ARZ | bgscroll.c | 1000 states, all covered | the BG by x * $119 / 256 (SetHorizScrollFlagsBG_ARZ), y at 1/2 or 1/4; the shake; columns, bands |
| 00D89A | SetHorizVertiScrollFlagsBG | bgscroll.c | 1900 states, all covered | the BG's x and y by d4 and d5, its redraw flags on 16-pixel crossings |
| 00D904 | SetHorizScrollFlagsBG | bgscroll.c | 800 states, all covered | the bit from d6 |
| 00D938 | SetVertiScrollFlagsBG | bgscroll.c | 1700 states, all covered | the bit from d6 |
| 00D940 | SetVertiScrollFlagsBG2 | bgscroll.c | 1900 states, all covered | enters at the store (d0 the new y, d3 the old) |
| 00D96C | SetHorizScrollFlagsBG_ARZ | bgscroll.c | 1600 states, all covered | the BG toward a target, 16 pixels a frame at most |
| 00D9C8 | SetHorizScrollFlagsBG2 | bgscroll.c | 1600 states, all covered | the second BG layer (EE10, EE44, EE54) |
| 00D9FC | SetHorizScrollFlagsBG3 | bgscroll.c | 1400 states, all covered (one real state) | the third BG layer (EE18, EE46, EE56); no symbol in this build: check.sh adds one |

## The Z80's programs (z80prog.c, smps.c)

| Z80 address | Program | File | Checks |
|---|---|---|---|
| 0000 | the boot's start-up code (SetupValues_Z80) | common/z80boot.c | hybrid runs from the reset |
| 0000, 0038 | the sound driver (s2.sounddriver.asm: SMPS for Z80, REV01's bugs kept) | smps.c | `scripts/smps.py`: 155 runs, 256,887 frames, 72 million accesses to the chips at the same cycles; 1601 of the original's 1616 instructions executed (15 unreachable) |

The reference is the original program interpreted (nativemd `harness/z80interp.c`). `s2-smps`
plays a script (every song to its loop, every sound alone and overlapped, commands, pauses,
fades, 1-ups, the SEGA sound, PAL, random queues, handmade tracks for the flags no song uses)
with one and the other: the same writes to the YM2612, the PSG and the bank register at the
same cycle, and the same driver RAM as each frame starts. The hybrid compares also have the
original Z80 program on the side without C.

## The host's pause menu (menu.c)

Not routines of the game: what nmd_game's menu hooks read (RAM, VRAM, CRAM off the bus and
the ROM image; no traced access). Checked by `scripts/check.sh` with `s2-menu` on each
zone's first act (Metropolis 3 included), the title and the special stage.

| Hook | What |
|---|---|
| place | the zone and act (Metropolis 3: zone 5; one act in Sky Chase, Wing Fortress, Death Egg), Special Stage, Continue, Results, Ending, Title |
| menu_allowed | not on SEGA, title, demos, Continue, the two players' results and level select, options, level select |
| place_image | the title card's words (Obj34_TitleCardData, MapUnc_TitleCards), the letters loaded as LoadTitleCard does (ArtNem_TitleCard, ArtNem_TitleCard2 by TitleCardLetters) |
| counters | lives (the HUD head of the player's archive, its box left out) and continues (the continue screen's icon) |
| status_image | the HUD's lives counter from VRAM ($7D4, $7D8); one player only |
| boxes | TouchResponse's: Sonic and Tails, the dynamic objects' Touch_Sizes on screen; one player only |
