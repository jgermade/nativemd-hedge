#!/usr/bin/env bash
# Verify the Sonic 1 C: capture real states on the oracle, derive fuzzed and edge states,
# run every routine's suite, compare hybrid runs with and without the C, then the sound
# with reference emulators.
# Needs scripts/build_rom.sh first. FRAMES (default 1500) sets the length of the runs; JOBS
# (default: the number of CPUs) how many oracle runs and suites run at once.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
FRAMES="${FRAMES:-1500}"
ROM="$WORK/s1/s1built.bin"
SYM="$WORK/s1/s1.sym"
IDLE=29A4:29AA            # WaitForVBlank.wait
STACK=FFFCC0-FFFDFF       # v_systemstack_end..v_systemstack: RAM that differs by design
B="$WORK/build"
[ -f "$ROM" ] || "$ROOT/sonic1/scripts/build_rom.sh"

cmake -S "$ROOT/sonic1" -B "$B" -G Ninja > /dev/null
cmake --build "$B" > "$WORK/build.log" || { tail -30 "$WORK/build.log"; exit 1; }
T="$B/nativemd"

# Independent runs go in the background, at most JOBS at once. A failing job leaves
# NAME.failed in $PAR; join waits for all of them and stops at the first failure.
JOBS="${JOBS:-$(nproc)}"
PAR="$WORK/s1/par"; rm -rf "$PAR"; mkdir -p "$PAR"
bg() {  # NAME CMD...
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || true; done
    local name=$1; shift
    { ( "$@" ) || touch "$PAR/$name.failed"; } &
}
join() {  # WHAT [PREFIX]: wait; fail if a job (whose name starts with PREFIX) failed
    wait
    local f=("$PAR"/"${2:-}"*.failed)
    [ -e "${f[0]}" ] || return 0
    echo "$1 failed: $(basename -s .failed "${f[@]}" | tr '\n' ' ')" >&2; exit 1
}
T0=$SECONDS
phase() { echo "time $1: $((SECONDS - T0)) s"; T0=$SECONDS; }

# Real states at the entry of every routine that has C. Each group is one oracle run:
# routines, frames, pad script ("" = none: title and attract-mode demos), keep every
# K-th call, at most N states per routine.
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-run 4000 > "$WORK/s1/ghz-run.txt"
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-run 9000 > "$WORK/s1/ghz-run9k.txt"   # reaches the Newtrons
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-mix 8000 > "$WORK/s1/ghz-mix.txt"     # rolls, ducks, stops...
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-pause 6000 > "$WORK/s1/ghz-pause.txt" # pauses and resumes
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-end 9500 > "$WORK/s1/ghz-end.txt"     # to the signpost and act 2
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-end:engine 11000 > "$WORK/s1/ghz-end-engine.txt"
ROUTINES=(RandomNumber CalcSine CalcAngle ObjectFall SpeedToPos DisplaySprite DisplaySprite2
          DeleteObject DeleteChild FindFreeObj FindNextFreeObj
          AnimateSprite ChkObjectVisible ChkPartiallyVisible
          RememberState HUD Chopper MotoBug Crabmeat BuzzBomber Missile Newtron
          QueueSound1 QueueSound2 QueueSound3 CollectRing Rings RingLoss
          SolidObject SolidObject_NoRenderChk SolidObject_Heightmap Solid_ResetFloor
          MvSonicOnPtfm MvSonicOnPtfm2 ExitPlatform ExitPlatform2 Springs Spikes Monitor PowerUp Plat_NoCheck
          FindNearestTile FindFloor FindFloor2 FindWall FindWall2 ObjFloorDist ObjFloorDist2)
SOLID=(SolidObject SolidObject_NoRenderChk SolidObject_Heightmap Solid_ResetFloor
       MvSonicOnPtfm MvSonicOnPtfm2 ExitPlatform ExitPlatform2 Plat_NoCheck)
COLL=(FindNearestTile FindFloor FindFloor2 FindWall FindWall2 ObjFloorDist ObjFloorDist2)
PROBES=(Sonic_CalcRoomAhead Sonic_CalcHeadroom Sonic_FindFloor Sonic_FindFloor_Quick_UsePos
        Sonic_FindFloor_Quick Sonic_FindWallRight Sonic_FindWallRight_Quick_UsePos Sonic_FindWallRight_Quick
        ObjHitWallRight Sonic_FindCeiling Sonic_FindCeiling_Quick_UsePos Sonic_FindCeiling_Quick
        ObjHitCeiling Sonic_FindWallLeft Sonic_FindWallLeft_Quick_UsePos Sonic_FindWallLeft_Quick ObjHitWallLeft
        Sonic_AnglePos Sonic_Angle Sonic_WalkVertR Sonic_WalkCeiling Sonic_WalkVertL
        Sonic_Move Sonic_WallSpeedAdjust Sonic_MoveLeft Sonic_MoveRight)
SONIC=(Sonic_SlopeResistWalk Sonic_SlopeResistRoll Sonic_SlopeRepel Sonic_JumpAngle Sonic_ResetOnFloor)
ROLL=(Sonic_RollSpeed Sonic_RollLeft Sonic_RollRight)
AIR=(Sonic_Roll Sonic_JumpHeight Sonic_JumpDirection Sonic_LevelBound Sonic_Floor)
HURT=(Sonic_Hurt Sonic_HurtStop Sonic_Death Sonic_HandleDeath Sonic_ResetLevel)
GFX=(Sonic_RecordPosition Sonic_Animate Sonic_LoadGfx)
LOOPS=(Sonic_Loops Sonic_Water)
LEVEL=(OscillateNumDo SynchroAnimate SignpostArtLoad PaletteCycle PalCycle_GHZ BuildSprites)  # level loop, per frame
# The level loop. Level_MainLoop (it never returns while the level runs) and the waits in
# WaitForVBlank / PauseGame are checked by the hybrid runs only (ghz-pause pauses 18 times);
# the suites cover the paths that return without waiting.
LOOPR=(MoveSonicInDemo WaitForVBlank PauseGame)
VB=(VBlank VBlank_UpdateScreen)                             # the VBlank handler, level screen updates
DRAW=(LoadTilesAsYouMove LoadTilesAsYouMove_BGOnly)           # level drawing (VBlank)
BRIDGE=(Bridge PlatformObject SlopeObject PlatformObject_CustomHeight)   # GHZ bridge, platform checks
HUDR=(HUD_Update Hud_Base)                                 # HUD counters (VBlank, level start)
SCROLL=(DeformLayers Deform_GHZ ScrollHoriz ScrollVertical BGScroll_Block1 BGScroll_Block2 BGScroll_Block3)
# Level start: the decompressors and the pattern load cues (run at boot, on the Sega and
# title screens and at every level start; ProcessPLC_* from VBlank while PLCs are queued).
DECOMP=(NemDec KosDec EniDec)
PLCR=(AddPLC NewPLC ClearPLC RunPLC ProcessPLC_9Tiles ProcessPLC_3Tiles QuickPLC)
# GM_Level (the level start: it waits for VBlank) has no suite: hybrid runs only.
# Screen setup and palettes. The 22-frame fades (PaletteFadeIn, PalFadeIn_Alt,
# PaletteFadeOut) wait for VBlank: hybrid runs only; their per-frame steps have suites.
SCREEN=(ClearScreen PalLoad_Fade PalLoad PalLoad_Fade_Water PalLoad_Water FadeIn_FromBlack FadeOut_ToBlack WhiteIn_FromWhite WhiteOut_ToWhite)
SEGAR=(PalCycle_Sega TilemapToVRAM DACDriverLoad)          # the Sega screen (GM_Sega waits: hybrid runs only)
TITLER=(TitleSonic PSBTM CreditsText LevSelControls LevSelTextLoad)   # title screen (GM_Title waits: hybrid runs only)
DESTROY=(ExplosionItem Explosion Animals Points)           # a destroyed badnik: explosion, animal, points
SCENERY=(Scenery PurpleRock WaterSound EdgeWalls BasicPlatform CollapseLedge Lamppost Lamp_LoadInfo ShieldItem)   # GHZ's other objects
ANIART=(AnimateLevelGfx)                                    # animated level art (GHZ in C)
ENDACT=(Signpost GotThroughAct GotThroughCard)              # the end of an act: signpost, results
GHZOBJ=(SwingingPlatform GiantRing RingFlash HiddenBonus SmashWall SmashObject AddPoints DynamicLevelEvents LZWaterFeatures)   # more GHZ
BOOT=(VDPSetupGame JoypadInit)                              # boot (EntryPoint never returns: hybrid runs only)
LZSYS=(HBlank PalCycle_LZ Deform_LZ BGScroll_XY BGScroll_YRelative ResumeMusic)   # Labyrinth: water palette, cycles, deformation
LZOBJ=(DrownCount Bubble WaterSurface Splash Waterfall Jaws Harpoon FlapDoor Invisibarrier Pole Burrobot Gargoyle
       Button Orbinaut LabyrinthBlock SpikeBall MovingBlock LabyrinthConvey FloatingBlock)   # the water and LZ objects
SBZOBJ=(ScrapStomp)                                         # Scrap Brain's objects (the stomper: also SBZ 3's lift)
ACT3=(Prison)                                               # the prison capsule (the end of the act 3s)
BOSSES=(BossLabyrinth BossMarble BossFire BossSpringYard BossBlock BossStarLight BossSpikeball BossFinal EggmanCylinder BossPlasma BossMove BossDefeated)   # the bosses (LZ; MZ: its fire $74; SYZ: its blocks $76; SLZ: its spikeballs $7B; FZ: its cylinders $84 and plasma $86) and their shared routines
MZSYS=(Deform_MZ BGScroll_X BGScroll_YAbsolute)             # Marble Zone's deformation (and its level events, art: in C)
SYZSYS=(Deform_SYZ BGScroll_Y PalCycle_SYZ)                 # Spring Yard's deformation, palette cycle (level events: in C)
SYZOBJ=(SpinningLight Bumper BigSpikeBall Roller Yadrin ChkHitLeftRightWall)   # Spring Yard's objects
SLZSYS=(Deform_SLZ PalCycle_SLZ)                            # Star Light's deformation, palette cycle (level events: in C)
SLZOBJ=(Elevator CirclingPlatform Staircase Pylon Fan Seesaw Bomb)   # Star Light's objects
SBZSYS=(Deform_SBZ PalCycle_SBZ)                            # Scrap Brain's deformation, palette cycle (events, art: in C)
SBZOBJ2=(AutoDoor Conveyor Flamethrower Electro Girder VanishPlatform SpinPlatform BallHog Cannonball Junction
         RunningDisc Saws SpinConvey Teleport ScrapEggman FalseFloor)   # Scrap Brain's other objects, SBZ 2's end
OVER=(GameOverCard)                                         # game over / time over
MZOBJ=(LavaTag MarbleBrick SmashBlock LavaWall Basaran LavaMaker LavaBall GlassBlock GeyserMaker LavaGeyser ChainStomp CollapseFloor LargeGrass GrassFire PushBlock Caterkiller)   # Marble Zone's objects
SOUND=(FMSilenceAll FMNoteOn FMNoteOff SendFMNoteOff WriteFMIorIIMain WriteFMIorII WriteFMI WriteFMII SetPSGVolume
       PSGSendVolume VolEnvHold PSGNoteOff SendPSGNoteOff PSGSilenceAll UpdateMusic SetVoice SendVoiceTL
       TempoWait SpeedUpMusic SlowDownMusic CycleSoundQueue StopAllSound InitMusicPlayback PauseMusic
       Sound_PlaySFX Sound_PlaySpecial StopSFX StopSpecialSFX FadeOutMusic DoFadeOut DoFadeIn)   # the sound driver
CARDS=(TitleCard)                                          # object $34, the zone title cards
LOADR=(LevelSizeLoad LevelLayoutLoad LevelDataLoad ColIndexLoad LoadTilesFromStart DrawChunks OscillateNumInit ConvertCollisionArray)  # level data, whole planes
SSR=(SS_BGLoad PalCycle_SS SS_BGAnimate SS_Load SS_ShowLayout SS_AnimateBlocks SS_FindFreeAnimationSlot
     SS_ExecuteAnimationQueue BuildSpr_Normal SonicSpecial SSResult SSRChaos)   # the special stage (objects $09, $7E, $7F)
GHZBOSS=(BossGreenHill BossBall GBall_Move)              # Green Hill's boss ($3D) and wrecking ball ($48)
DEBUGR=(DebugMode Helix RollingBall)                     # debug mode; GHZ 3's helix ($17), the blank ball ($19, debug list)
ENDR=(End_MoveSonic EndSonic EndChaos EndSTH EndEggman TryChaos EndingDemoLoad)   # the ending and credits ($87-$89, $8B, $8C)
CONTR=(ContScrCounter ContScrItem ContSonic)               # the continue screen (objects $80, $81)
MODES=(SonicPlayer Sonic_Main Sonic_Control Sonic_Display Sonic_MdNormal Sonic_MdJump Sonic_MdRoll Sonic_MdJump2)
ROUTINES+=("${PROBES[@]}" ExecuteObjects ObjPosLoad ReactToItem HurtSonic KillSonic "${SONIC[@]}" "${ROLL[@]}" "${AIR[@]}" "${HURT[@]}" "${GFX[@]}" "${LOOPS[@]}" "${MODES[@]}" "${LEVEL[@]}" PalCycle_Title "${SCROLL[@]}" "${HUDR[@]}" "${BRIDGE[@]}" "${DRAW[@]}" "${VB[@]}" "${LOOPR[@]}" "${DECOMP[@]}" "${PLCR[@]}" "${LOADR[@]}" "${SCREEN[@]}" "${CARDS[@]}" "${SEGAR[@]}" "${TITLER[@]}" "${DESTROY[@]}" "${SCENERY[@]}" "${ANIART[@]}" "${ENDACT[@]}" "${GHZOBJ[@]}" "${BOOT[@]}" "${SOUND[@]}" "${LZSYS[@]}" "${LZOBJ[@]}" "${SBZOBJ[@]}" "${ACT3[@]}" "${BOSSES[@]}" "${MZSYS[@]}" "${MZOBJ[@]}" "${SYZSYS[@]}" "${SYZOBJ[@]}" "${SLZSYS[@]}" "${SLZOBJ[@]}" Sonic_ChkRoll "${SBZSYS[@]}" "${SBZOBJ2[@]}" "${OVER[@]}" "${SSR[@]}" "${CONTR[@]}" "${ENDR[@]}" "${GHZBOSS[@]}" "${DEBUGR[@]}")
ST="$WORK/s1/states"; rm -rf "$ST"; mkdir -p "$ST"
ncap=0
capture() {  # "routines..." frames input every max (in the background)
    ncap=$((ncap + 1))
    bg "capture$ncap" capture_run "$ncap" "$@"
}
capture_run() {
    local log="$PAR/capture$1.log" caps=() inp=(); shift
    for r in $1; do caps+=(--capture "$r"); done
    [ -n "$3" ] && inp=(--input "$3")
    "$T/nmd-oracle" "$ROM" --frames "$2" "${inp[@]}" --sym "$SYM" --idle "$IDLE" "${caps[@]}" \
        --capture-dir "$ST" --capture-every "$4" --capture-max "$5" 2> "$log" ||
        { cat "$log" >&2; echo "capture failed: $1" >&2; return 1; }
}
capture_mix() {
    "$T/nmd-oracle" "$ROM" --frames 8000 --input "$WORK/s1/ghz-mix.txt" --sym "$SYM" --idle "$IDLE" \
        $(for r in "${SONIC[@]}" "${ROLL[@]}" "${AIR[@]}" "${GFX[@]}" "${MODES[@]}" ReactToItem Sonic_Move Sonic_WallSpeedAdjust Sonic_MoveLeft Sonic_MoveRight; do
            echo --capture $r; done) --capture-dir "$ST/mix" \
        --capture-every 7 --capture-max 200 2> "$PAR/capture-mix.log" ||
        { cat "$PAR/capture-mix.log" >&2; echo "capture failed: ghz-mix" >&2; return 1; }
}
capture "RandomNumber CalcSine CalcAngle ObjectFall SpeedToPos DisplaySprite DisplaySprite2
         DeleteObject DeleteChild FindFreeObj FindNextFreeObj" "$FRAMES" "" 1 64
capture "AnimateSprite" 4000 "$WORK/s1/ghz-run.txt" 200 250          # a real game in Green Hill
capture "ChkObjectVisible ChkPartiallyVisible" 9000 "" 5 250         # Marble Zone demo objects
capture "HUD Chopper" 4000 "$WORK/s1/ghz-run.txt" 10 300              # whole objects, in the game
capture "MotoBug" 4000 "$WORK/s1/ghz-run.txt" 5 400
capture "Crabmeat" 4000 "$WORK/s1/ghz-run.txt" 3 400
capture "BuzzBomber Missile" 4000 "$WORK/s1/ghz-run.txt" 2 400
capture "Newtron" 9000 "$WORK/s1/ghz-run9k.txt" 2 400
capture "${ANIART[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 3 300   # the waterfall and flowers
capture "${ENDACT[*]}" 9500 "$WORK/s1/ghz-end.txt" 1 400     # the signpost: Green Hill 1's end
capture "${GHZOBJ[*]}" 9500 "$WORK/s1/ghz-end.txt" 3 400     # swinging platforms
capture "${BOOT[*]}" 9500 "$WORK/s1/ghz-end.txt" 1 20       # boot, level starts
capture "${SOUND[*]}" 9500 "$WORK/s1/ghz-end.txt" 7 300     # music and sounds: title, GHZ, the end of act
capture "Springs Spikes" 9000 "$WORK/s1/ghz-run9k.txt" 3 400
capture "Monitor PowerUp" 9000 "$WORK/s1/ghz-run9k.txt" 2 400
capture "${SOLID[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 5 400            # SolidObject_* never called there
capture "Rings RingLoss CollectRing QueueSound1 QueueSound2 QueueSound3" 9000 "$WORK/s1/ghz-run9k.txt" 7 400
capture "RememberState" 4000 "$WORK/s1/ghz-run.txt" 20 300
capture "${SONIC[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 11 200
capture "${ROLL[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 3 200
capture "Sonic_ChkRoll" 8000 "$WORK/s1/ghz-mix.txt" 1 300                  # rolls (also SLZ's boss: launched Sonic)
capture "${AIR[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 11 200
capture "${HURT[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 1 200
capture "${GFX[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 23 300
capture "${LOOPS[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 23 300   # Sonic_Water: never in LZ there
capture "${MODES[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 19 250
mkdir -p "$ST/mix"                                                     # the same from the mixed moves
bg capture-mix capture_mix
capture "ReactToItem HurtSonic KillSonic" 9000 "$WORK/s1/ghz-run9k.txt" 13 400
capture "ExecuteObjects ObjPosLoad" 9000 "$WORK/s1/ghz-run9k.txt" 25 300
capture "${PROBES[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 13 300           # several never called in GHZ
capture "${LEVEL[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 37 200
capture "PalCycle_Title" 9000 "" 29 200
capture "LoadTilesAsYouMove_BGOnly" 9000 "" 13 200                      # title screen
capture "VBlank" 9000 "" 31 300                                          # title, demos (every VBlank routine there)
capture "MoveSonicInDemo" 9000 "" 11 300                                 # the attract-mode demos
capture "PauseGame" 9000 "$WORK/s1/ghz-run9k.txt" 37 200   # WaitForVBlank: derived (at entry it always waits)
capture "${VB[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 23 300
capture "LoadTilesAsYouMove" 9000 "$WORK/s1/ghz-run9k.txt" 11 400
capture "${BRIDGE[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 3 400       # CustomHeight (swinging platforms): zones only
capture "${HUDR[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 7 400
capture "${SCROLL[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 37 200              # BGScroll_Block1: MZ, SYZ, SBZ only                    # title screen
capture "${DECOMP[*]} ${PLCR[*]} ${LOADR[*]} ${SCREEN[*]} ${CARDS[*]} ${SEGAR[*]} ${TITLER[*]} ${DESTROY[*]} ${SCENERY[*]}" 9000 "$WORK/s1/ghz-run9k.txt" 1 300   # boot to the GHZ level start
capture "${COLL[*]}" 4000 "$WORK/s1/ghz-run.txt" 50 300               # Sonic and objects on the level
# Other zones, reached through the level select cheat (make_input.py levsel:N): the same
# routines in MZ, SYZ, LZ (water), SLZ, SBZ 1-3. Two oracle runs per zone (at most 64
# --capture each), into their own directories, renamed to ROUTINE.<zone>NNNN.
ZONE_A=("${MODES[@]}" "${LOOPS[@]}" "${AIR[@]}" "${HURT[@]}" "${GFX[@]}" "${ROLL[@]}" "${SONIC[@]}"
        ReactToItem HurtSonic KillSonic ExecuteObjects ObjPosLoad "${COLL[@]}" "${SOLID[@]}"
        Rings RingLoss CollectRing Spikes Springs Monitor PowerUp "${BRIDGE[@]}")
ZONE_B=("${PROBES[@]}" AnimateSprite DisplaySprite DisplaySprite2 ObjectFall SpeedToPos DeleteObject
        DeleteChild FindFreeObj FindNextFreeObj ChkObjectVisible ChkPartiallyVisible RememberState
        CalcSine CalcAngle RandomNumber QueueSound1 QueueSound2 "${LEVEL[@]}" "${SCROLL[@]}" "${HUDR[@]}" LoadTilesAsYouMove "${VB[@]}")
ZONES=(mz:3 syz:6 lz:9 lz2:10 lz3:11 slz:12 sbza:15 sbzb:16 sbzc:17)
capture_zone() {  # TAG GROUP EVERY MAX routines... ($ZF frames, default 3000)
    local tag=$1 grp=$2 every=$3 max=$4 frames=${ZF:-3000} inp=$WORK/s1/levsel-$1.txt; shift 4
    [ "$frames" = 3000 ] || inp=$WORK/s1/levsel-$tag-$frames.txt
    local caps=(); for r in "$@"; do caps+=(--capture "$r"); done
    mkdir -p "$ST/$tag$grp"
    "$T/nmd-oracle" "$ROM" --frames "$frames" --input "$inp" --sym "$SYM" --idle "$IDLE" \
        "${caps[@]}" --capture-dir "$ST/$tag$grp" --capture-every "$every" --capture-max "$max" 2> "$PAR/capture-$tag$grp.log" ||
        { cat "$PAR/capture-$tag$grp.log" >&2; echo "capture failed: $tag$grp" >&2; return 1; }
}
for z in "${ZONES[@]}"; do
    tag=${z%%:*}
    python3 "$ROOT/sonic1/scripts/make_input.py" "levsel:${z##*:}" 3000 > "$WORK/s1/levsel-$tag.txt"
    bg "capture-$tag-a" capture_zone "$tag" a 5 40 "${ZONE_A[@]}"
    bg "capture-$tag-b" capture_zone "$tag" b 5 40 "${ZONE_B[@]}"
    bg "capture-$tag-c" capture_zone "$tag" c 1 60 "${DECOMP[@]}" "${PLCR[@]}" "${LOADR[@]}" "${SCREEN[@]}" "${CARDS[@]}" "${TITLER[@]}" "${DESTROY[@]}" "${SCENERY[@]}" "${ANIART[@]}" "${GHZOBJ[@]}" "${LZSYS[@]}"   # the zone's level start (and the level select)
    # The water, LZ and SBZ objects (several are in MZ, SYZ, SLZ too): 5000 frames
    python3 "$ROOT/sonic1/scripts/make_input.py" "levsel:${z##*:}" 5000 > "$WORK/s1/levsel-$tag-5000.txt"
    ZF=5000 bg "capture-$tag-d" capture_zone "$tag" d 7 120 "${LZOBJ[@]}" "${SBZOBJ[@]}" "${MZSYS[@]}" "${MZOBJ[@]}" "${SYZSYS[@]}" "${SYZOBJ[@]}" "${SLZSYS[@]}" "${SLZOBJ[@]}"
done
for z in mz2:4 mz3:5; do   # MZ 2 and 3: their objects only (the rest is MZ 1's)
    tag=${z%%:*}
    python3 "$ROOT/sonic1/scripts/make_input.py" "levsel:${z##*:}" 5000 > "$WORK/s1/levsel-$tag-5000.txt"
    ZF=5000 bg "capture-$tag-d" capture_zone "$tag" d 7 120 "${MZSYS[@]}" "${MZOBJ[@]}"
done
for z in syz2:7 syz3:8; do   # SYZ 2 and 3: their objects only (the rest is SYZ 1's)
    tag=${z%%:*}
    python3 "$ROOT/sonic1/scripts/make_input.py" "levsel:${z##*:}" 5000 > "$WORK/s1/levsel-$tag-5000.txt"
    ZF=5000 bg "capture-$tag-d" capture_zone "$tag" d 7 120 "${SYZSYS[@]}" "${SYZOBJ[@]}"
done
for z in sbza:15 sbzb:16; do   # SBZ 1 and 2: their own group (group d is at the 64-capture limit)
    tag=${z%%:*}
    ZF=5000 bg "capture-$tag-e" capture_zone "$tag" e 7 150 "${SBZSYS[@]}" "${SBZOBJ2[@]}"
done
for z in slz2:13 slz3:14; do   # SLZ 2 and 3: their routines only (the rest is SLZ 1's)
    tag=${z%%:*}
    python3 "$ROOT/sonic1/scripts/make_input.py" "levsel:${z##*:}" 5000 > "$WORK/s1/levsel-$tag-5000.txt"
    ZF=5000 bg "capture-$tag-d" capture_zone "$tag" d 7 120 "${SLZSYS[@]}" "${SLZOBJ[@]}"
done
# The special stage (levsel:19), the demo's stage.
python3 "$ROOT/sonic1/scripts/make_input.py" levsel:19 4000 > "$WORK/s1/levsel-ss.txt"
capture "${SSR[*]}" 4000 "$WORK/s1/levsel-ss.txt" 3 300   # SonicSpecial: every 3rd frame
join captures capture
# Objects off the level select runs' path: a level state from a levsel run (TPB: tag, menu
# item, frames), Sonic and the camera moved (teleport.py), then the oracle resumes from it
# (--pc: the idle loop). TP: base, Sonic's X and Y, pad script (explore: mixed moves;
# still: none; right / left held), states per routine, frames, the routines captured (lz:
# LZ and SBZ objects; act3: the prison; boss: the bosses, lava balls; mz: MZ objects;
# over: the game over card), teleport.py options. LZ's poles, harpoons, conveyors
# and invisible barriers; drowning (deep water: entering it resets the air to 30 seconds, so
# these runs are longer); the prison
# capsules of the act 3s (a locked screen, the level events past the boss: the switch,
# explosions, animals, the end of the act); Labyrinth's boss arena (the boss rises with
# Sonic up the shaft) and MZ's (its fire on the floor); MZ's sideways and falling lava balls, its lava geysers (Sonic above
# a maker), its push blocks (pushed into lava, off ledges, over the geysers); game over
# (one life left, Sonic below the level) and time over (the timer at 9:59).
python3 "$ROOT/sonic1/scripts/make_input.py" explore 3000 > "$WORK/s1/explore.txt"
printf '0\n%.0s' $(seq 1500) > "$WORK/s1/still.txt"   # no pad (yes | head: SIGPIPE under pipefail)
printf '8\n%.0s' $(seq 1500) > "$WORK/s1/right.txt"  # right held (pushing blocks)
printf '4\n%.0s' $(seq 1500) > "$WORK/s1/left.txt"
TPB=(lz:9:3000 lz2:10:3000 lz3:11:1800 ghz3:2:1800 mz2:4:1800 mz3:5:1800 syz:6:1800 syz2:7:1800 syz3:8:1800 slz:12:1800 slz2:13:1800 slz3:14:1800 sbz:15:1800 sbz2:16:1800 sbz3:17:1800)
TP=(lz:F90:590:explore:150:1500:lz lz:13F0:220:explore:150:1500:lz lz:1000:240:explore:150:1500:lz
    lz2:D00:470:explore:150:1500:lz lz3:EC0:640:explore:150:1500:lz lz3:7F0:5D0:explore:150:1500:lz
    lz3:C30:3C0:explore:150:1500:lz lz3:18D0:3D0:explore:150:1500:lz
    lz:1000:5A0:still:300:2600:lz lz2:9F0:6B0:still:300:2600:lz
    ghz3:2B60:340:still:400:1500:act3:--lock,FFF742.b=4 mz3:1A00:240:still:400:1500:act3:--lock,FFF742.b=2
    syz3:2DE0:4E0:still:400:1500:act3:--lock,FFF742.b=4 lz3:20D0:80:still:400:1500:act3:--lock,FFF742.b=2
    slz3:2200:260:still:400:1500:act3:--lock,FFF742.b=4 lz3:1DA0:5A0:explore:400:1500:boss
    mz2:220:4A0:explore:150:1500:mz mz3:6D0:300:explore:150:1500:mz mz3:620:390:explore:150:1500:mz
    mz3:14A8:2B0:explore:150:1500:mz mz2:380:420:still:200:1500:mz mz2:1050:520:still:200:1500:mz
    mz2:4F0:480:right:300:1500:mz mz3:2D0:680:right:300:1500:mz mz2:E10:440:right:300:1500:mz
    mz3:320:680:left:300:1500:mz mz3:1340:540:left:300:1500:mz
    mz3:1880:2A0:explore:400:3000:boss mz2:380:7F0:still:300:2000:over:FFFE12.b=1
    mz2:380:420:still:300:2000:over:FFFE12.b=1,FFFE23.b=9,FFFE24.b=3B,FFFE25.b=30
    syz:680:240:right:200:1500:syz syz:AE0:380:right:200:1500:syz syz:1A80:1B0:explore:200:1500:syz
    syz2:640:2B0:explore:200:1500:syz syz2:BA0:E0:still:200:1500:syz syz2:1C80:3B0:right:200:1500:syz
    syz3:2D50:550:still:600:4500:boss syz3:2CB0:550:still:600:4500:boss syz3:2C80:540:explore:600:4500:boss
    syz3:2D00:540:explore:600:4500:boss
    slz:1CD8:340:still:200:1500:slz slz:1E48:2C0:still:200:1500:slz slz3:1328:5C0:still:200:1500:slz
    slz2:1728:140:still:200:1500:slz slz2:1B28:3C0:still:200:1500:slz slz:1D28:640:still:200:1500:slz
    slz2:1940:250:explore:200:1500:slz slz3:1E10:3D0:explore:200:1500:slz
    slz3:2070:2B0:explore:600:4500:boss slz3:2100:2B0:explore:600:4500:boss slz3:20D0:2B0:still:600:4500:boss
    sbz:1EB0:4C0:explore:200:1500:sbz sbz2:14E0:280:explore:200:1500:sbz sbz:E40:370:still:200:1500:sbz
    sbz:1B40:5F0:explore:200:1500:sbz sbz:540:460:right:200:1500:sbz sbz:C80:7B0:right:200:1500:sbz
    sbz2:794:680:still:200:1500:sbz sbz2:1194:380:still:200:1500:sbz sbz2:894:180:still:200:1500:sbz:FFFE20.w=50
    sbz2:2020:5C0:still:200:1500:sbz:FFF742.b=2 sbz2:20E0:5C0:still:200:1500:sbz:FFF742.b=2
    sbz2:2100:5C0:still:200:1500:sbz:FFF742.b=2
    fz:2140:5AC:explore:600:4500:boss fz:2560:5A0:explore:600:4500:boss fz:2560:5A0:still:600:4500:boss
    fz:2500:5A0:explore:600:4500:boss)
tp_base() {  # TAG ITEM FRAMES: the level state at the end of FRAMES frames of levsel:ITEM
    python3 "$ROOT/sonic1/scripts/make_input.py" "levsel:$2" "$3" > "$WORK/s1/tp-$1.txt"
    "$T/nmd-oracle" "$ROM" --frames "$3" --input "$WORK/s1/tp-$1.txt" --sym "$SYM" --idle "$IDLE" \
        --state-out "$ST/tp-$1.nmds" 2> /dev/null
}
tp_run() {  # N BASE X Y INPUT MAX FRAMES GROUP [OPTIONS]
    mkdir -p "$ST/tp$1"
    python3 "$ROOT/sonic1/scripts/teleport.py" "$ST/tp-$2.nmds" "$ST/tp$1/start.nmds" "$3" "$4" ${9//,/ }
    local caps=() group=()
    case $8 in
        lz) group=("${LZOBJ[@]}" "${SBZOBJ[@]}") ;;
        act3) group=("${ACT3[@]}") ;;
        boss) group=("${BOSSES[@]}" LavaBall) ;;
        mz) group=("${MZOBJ[@]}") ;;
        syz) group=("${SYZOBJ[@]}") ;;
        slz) group=("${SLZOBJ[@]}") ;;
        sbz) group=("${SBZOBJ2[@]}") ;;
        over) group=("${OVER[@]}") ;;
    esac
    for r in "${group[@]}"; do caps+=(--capture "$r"); done
    "$T/nmd-oracle" "$ROM" --state "$ST/tp$1/start.nmds" --pc "${IDLE%%:*}" --frames "$7" --input "$WORK/s1/$5.txt" \
        --sym "$SYM" --idle "$IDLE" "${caps[@]}" --capture-dir "$ST/tp$1" --capture-every 7 --capture-max "$6" \
        2> "$PAR/capture-tp$1.log" || { cat "$PAR/capture-tp$1.log" >&2; return 1; }
    rm "$ST/tp$1/start.nmds"
}
for b in "${TPB[@]}"; do IFS=: read -r tag item fr <<< "$b"; bg "capture-tpbase-$tag" tp_base "$tag" "$item" "$fr"; done
join "teleport bases" capture-tpbase
# The Final Zone (no level select item): SBZ 3's state with the zone set to FZ and the level
# restarted, as SBZ 3's end does, run on until FZ has loaded.
python3 "$ROOT/sonic1/scripts/teleport.py" "$ST/tp-sbz3.nmds" "$ST/tp-fzgo.nmds" D00 10 FFFE10.w=502 FFFE02.w=1
"$T/nmd-oracle" "$ROM" --state "$ST/tp-fzgo.nmds" --pc "${IDLE%%:*}" --frames 400 --input "$WORK/s1/still.txt" \
    --sym "$SYM" --idle "$IDLE" --state-out "$ST/tp-fz.nmds" 2> /dev/null
# The same state as the start of the FZ hybrid runs: entered at MainGameLoop (A7 at the
# initial SSP), whose game mode (the level) loads FZ.
"$T/nmd-statefuzz" "$ST/tp-fzgo.nmds" --out "$WORK/s1" --name fz-start --count 1 --value a7=FFFE00 > /dev/null
mv "$WORK/s1/fz-start.00000.nmds" "$WORK/s1/fz-start.nmds"
# The continue screen: MZ 2's level state switched to the continue game mode with 3
# continues, entered at MainGameLoop (also the start of its hybrid runs). Two runs: no pad
# (the countdown to 0, then the Sega screen) and Start at frame 400 (Sonic runs, MZ 2 again).
"$T/nmd-statefuzz" "$ST/tp-mz2.nmds" --out "$WORK/s1" --name cont-start --count 1 --value a7=FFFE00 \
    --value FFF600.b=14 --value FFFE18.b=3 > /dev/null
mv "$WORK/s1/cont-start.00000.nmds" "$WORK/s1/cont-start.nmds"
python3 -c "print('0\n' * 3000, end='')" > "$WORK/s1/cont-still.txt"
python3 -c "print('0\n' * 400 + '80\n' * 4 + '0\n' * 2596, end='')" > "$WORK/s1/cont-go.txt"
cont_capture() {  # TAG INPUT
    mkdir -p "$ST/cont$1"
    local caps=(); for r in "${CONTR[@]}"; do caps+=(--capture "$r"); done
    "$T/nmd-oracle" "$ROM" --state "$WORK/s1/cont-start.nmds" --pc MainGameLoop --frames 1000 --input "$2" \
        --sym "$SYM" --idle "$IDLE" "${caps[@]}" --capture-dir "$ST/cont$1" --capture-every 2 --capture-max 200 \
        2> "$PAR/capture-cont$1.log" || { cat "$PAR/capture-cont$1.log" >&2; return 1; }
}
bg capture-tpcont-s cont_capture s "$WORK/s1/cont-still.txt"
# The ending: the same level state switched to the ending ($18), with no emeralds (the bad
# ending, TRY AGAIN with all six juggled) and with all six (the good ending, END); 16000
# frames: the ending, the credits and their eight demos, the last screen, the Sega screen.
for k in 0 6; do
    "$T/nmd-statefuzz" "$ST/tp-mz2.nmds" --out "$WORK/s1" --name "end$k-start" --count 1 --value a7=FFFE00 \
        --value FFF600.b=18 --value "FFFE57.b=$k" --value FFFE58.l=00010203 --value FFFE5C.w=0405 > /dev/null
    mv "$WORK/s1/end$k-start.00000.nmds" "$WORK/s1/end$k-start.nmds"
done
end_capture() {  # EMERALDS
    mkdir -p "$ST/end$1"
    local caps=(); for r in "${ENDR[@]}" Animals AnimateLevelGfx; do caps+=(--capture "$r"); done
    "$T/nmd-oracle" "$ROM" --state "$WORK/s1/end$1-start.nmds" --pc MainGameLoop --frames 16000 \
        --sym "$SYM" --idle "$IDLE" "${caps[@]}" --capture-dir "$ST/end$1" --capture-every 5 --capture-max 200 \
        2> "$PAR/capture-end$1.log" || { cat "$PAR/capture-end$1.log" >&2; return 1; }
}
bg capture-tpend-0 end_capture 0
# Green Hill 3's boss: GHZ 3's level state restarted from a lamppost just before the arena
# (v_lastlamp, its position, camera, bottom limit; the level events at the boss step),
# entered at MainGameLoop (also the start of the -ghz3 hybrid runs); mixed moves. Two
# captures: every 4th call (the ship, face and flame) and every 5th (the ball's six objects).
"$T/nmd-statefuzz" "$ST/tp-ghz3.nmds" --out "$WORK/s1" --name ghz3-start --count 1 --value a7=FFFE00 \
    --value FFF600.b=0C --value FFFE30.w=0101 --value FFFE32.w=2780 --value FFFE34.w=0360 --value FFFE3C.b=2 \
    --value FFFE3E.w=0300 --value FFFE40.w=26E0 --value FFFE42.w=0300 --value FFFE44.w=0 --value FFFE46.w=0 \
    --value FFFE38.l=0 > /dev/null
mv "$WORK/s1/ghz3-start.00000.nmds" "$WORK/s1/ghz3-start.nmds"
python3 "$ROOT/sonic1/scripts/make_input.py" explore 6000 > "$WORK/s1/explore6k.txt"
ghz3_capture() {  # TAG EVERY ROUTINES...
    local tag=$1 every=$2 caps=(); shift 2
    for r in "$@"; do caps+=(--capture "$r"); done
    mkdir -p "$ST/$tag"
    "$T/nmd-oracle" "$ROM" --state "$WORK/s1/ghz3-start.nmds" --pc MainGameLoop --frames 6000 \
        --input "$WORK/s1/explore6k.txt" --sym "$SYM" --idle "$IDLE" "${caps[@]}" --capture-dir "$ST/$tag" \
        --capture-every "$every" --capture-max 400 2> "$PAR/capture-$tag.log" || { cat "$PAR/capture-$tag.log" >&2; return 1; }
}
bg capture-tpghz3a ghz3_capture ghzba 4 BossGreenHill GBall_Move
# Debug mode: GHZ 3's start state with the debug cheat flag (f_debugcheat) set; A held as the
# level starts turns debug mode on, B enters it; the script (make_input.py debug) moves to
# the bounds, cycles every item both ways, places objects until no slot is free, leaves and
# re-enters. The camera reaches GHZ 3's helixes, which no other run does. Also the -debug
# hybrid runs' start.
"$T/nmd-statefuzz" "$WORK/s1/ghz3-start.nmds" --out "$WORK/s1" --name debug-start --count 1 --value FFFFE2.b=1 > /dev/null
mv "$WORK/s1/debug-start.00000.nmds" "$WORK/s1/debug-start.nmds"
python3 "$ROOT/sonic1/scripts/make_input.py" debug 4500 > "$WORK/s1/debug.txt"
debug_capture() {
    mkdir -p "$ST/dbg"
    "$T/nmd-oracle" "$ROM" --state "$WORK/s1/debug-start.nmds" --pc MainGameLoop --frames 4500 \
        --input "$WORK/s1/debug.txt" --sym "$SYM" --idle "$IDLE" --capture DebugMode --capture Helix \
        --capture RollingBall --capture-dir "$ST/dbg" --capture-every 3 --capture-max 400 \
        2> "$PAR/capture-dbg.log" || { cat "$PAR/capture-dbg.log" >&2; return 1; }
}
bg capture-tpdebug debug_capture
bg capture-tpghz3b ghz3_capture ghzbb 5 BossBall
bg capture-tpend-6 end_capture 6
bg capture-tpcont-g cont_capture g "$WORK/s1/cont-go.txt"
for k in "${!TP[@]}"; do
    IFS=: read -r tag x y inp max fr grp opts <<< "${TP[$k]}"
    bg "capture-tp$k" tp_run "$k" "$tag" "$x" "$y" "$inp" "$max" "$fr" "$grp" "$opts"
done
join "teleport captures" capture-tp
for k in "${!TP[@]}"; do
    for f in "$ST/tp$k"/*.nmds; do [ -e "$f" ] || continue; b=$(basename "$f" .nmds); mv "$f" "$ST/${b%%.*}.tp$k${b##*.}.nmds"; done
done
for k in end0 end6 ghzba ghzbb dbg; do
    for f in "$ST/$k"/*.nmds; do [ -e "$f" ] || continue; b=$(basename "$f" .nmds); mv "$f" "$ST/${b%%.*}.$k${b##*.}.nmds"; done
done
for k in s g; do
    for f in "$ST/cont$k"/*.nmds; do [ -e "$f" ] || continue; b=$(basename "$f" .nmds); mv "$f" "$ST/${b%%.*}.cont$k${b##*.}.nmds"; done
done
rm -f "$ST"/tp-*.nmds
for f in "$ST"/mix/*.nmds; do b=$(basename "$f" .nmds); mv "$f" "$ST/${b%%.*}.mix${b##*.}.nmds"; done
for z in "${ZONES[@]}" mz2:4 mz3:5 syz2:7 syz3:8 slz2:13 slz3:14; do
    tag=${z%%:*}
    for f in "$ST/$tag"a/*.nmds "$ST/$tag"b/*.nmds "$ST/$tag"c/*.nmds "$ST/$tag"d/*.nmds "$ST/$tag"e/*.nmds; do
        [ -e "$f" ] || continue
        b=$(basename "$f" .nmds); mv "$f" "$ST/${b%%.*}.$tag${b##*.}.nmds"
    done
done
phase captures

# Fuzzed and edge states (see nativemd docs/harness.md, "Fuzzing").
FZ="$WORK/s1/fuzz"; rm -rf "$FZ"; mkdir -p "$FZ"
# Every generator writes its own files: all of them run in the background (bg, JOBS at once).
nfz=0
fuzz()  { fuzzb "$ST/$1.0000.nmds" "${@:2}"; }
fuzzb() { nfz=$((nfz + 1)); bg "fuzz$nfz" fuzz_run "$@"; }
fuzz_run() { "$T/nmd-statefuzz" "$1" --out "$FZ" --name "$2" --delta "${@:3}" > /dev/null; }   # deltas: ~100 bytes each
edge()  { nfz=$((nfz + 1)); bg "edge$nfz" edge_run "$@"; }
edge_run() { python3 "$ROOT/sonic1/scripts/edge_states.py" "$@" > /dev/null; }
fuzz RandomNumber RandomNumber --count 500 --rand FFF636.l=0-FFFFFFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 11
fuzz CalcSine CalcSine --sweep d0.b=0-FF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 7
fuzz CalcAngle CalcAngle --count 2000 --rand d1.w=0-FFFF --rand d2.w=0-FFFF --rand d0=0-FFFFFFFF \
     --rand d3=0-FFFFFFFF --rand d4=0-FFFFFFFF --seed 13
i=0
for xy in "0 0" "0 1" "1 0" "0 FFFF" "FFFF 0" "1 1" "FFFF FFFF" "8000 0" "0 8000" "8000 8000" \
          "7FFF 7FFF" "7FFF 8000" "8000 7FFF" "100 100" "FF00 100"; do
    set -- $xy
    fuzz CalcAngle "CalcAngle-edge$i" --count 1 --value "d1.w=$1" --value "d2.w=$2" --rand d0=0-FFFFFFFF --seed $((20 + i))
    i=$((i + 1))
done

# The special stage. PalCycle_SS: every entry of its 32-entry table (index swept past $1F:
# it wraps) at the moment the timer runs out, both values of v_palss_index; paused.
# SS_BGAnimate: every background mode with the scroll positions and buffers at random.
fuzz PalCycle_SS PalCycle_SS --sweep FFF79A.w=0-3F --value FFF79C.w=0 --rand FFF79E.w=0-1 --seed 5
fuzz PalCycle_SS PalCycle_SS-pause --count 8 --value FFF63A.w=1 --rand FFF79C.w=0-FFFF --seed 6
fuzz SS_BGAnimate SS_BGAnimate --sweep FFF7A0.w=0-C:2 --rand FFF70C.w=0-FFFF --rand FFF718.w=0-FFFF \
     --rand FFF708.w=0-FFFF --seed 7
fuzz SS_BGAnimate SS_BGAnimate-rand --count 64 --rand FFF7A0.w=0-C:2 --rand FFF70C.w=0-FFFF \
     --rand FFF718.w=0-FFFF --rand FFF708.w=0-FFFF --rand FFAA00.l=0-FFFFFFFF --rand FFAA04.l=0-FFFFFFFF \
     --rand FFAA24.l=0-FFFFFFFF --rand FFAB00.l=0-FFFFFFFF --rand FFAB18.l=0-FFFFFFFF --seed 8
# SS_ShowLayout: near the sprite limit (d5 = sprites so far); a glass block in its last
# frame ($4E, the highest ID drawn) and one past it on visible cells (the camera of the
# captured state at $330 / $270: the grid starts at $FF0D22). SS_ExecuteAnimationQueue:
# every animation in its last steps, two slots; glass through all 9 steps. SS_Load: every
# last stage and collected emeralds (v_lastspecial is 0-5 on entry). BuildSpr_Normal: every
# X (the X = 0 fix-up).
fuzz SS_ShowLayout SS_ShowLayout --count 64 --rand d5.b=40-50 --seed 3
fuzz SS_ShowLayout SS_ShowLayout-glass --count 16 --rand FF112A.b=4D-50 --rand FF1129.b=4D-50 --rand FF11AA.b=4D-50 --seed 9
fuzz SS_ExecuteAnimationQueue SS_ExecuteAnimationQueue --sweep FF4400.b=1-6 --value FF4402.b=0 --rand FF4403.b=0-4 \
     --value FF4404.l=00FF1234 --seed 4
fuzz SS_ExecuteAnimationQueue SS_ExecuteAnimationQueue-end --count 200 --rand FF4400.b=1-6 --rand FF4402.b=0-1 \
     --rand FF4403.b=0-4 --value FF4404.l=00FF1234 --rand FF4408.b=0-6 --rand FF440A.b=0-1 --rand FF440B.b=0-4 \
     --value FF440C.l=00FF1300 --seed 5
fuzz SS_ExecuteAnimationQueue SS_ExecuteAnimationQueue-glass --sweep FF4403.b=0-8 --value FF4400.b=6 --value FF4402.b=0 \
     --value FF4404.l=00FF1234 --seed 6
fuzz SS_Load SS_Load --count 300 --rand FFFE16.b=0-5 --rand FFFE57.b=0-6 --rand FFFE58.b=0-5 --rand FFFE59.b=0-5 \
     --rand FFFE5A.b=0-5 --rand FFFE5B.b=0-5 --rand FFFE5C.b=0-5 --rand FFFE5D.b=0-5 --seed 7
fuzz BuildSpr_Normal BuildSpr_Normal --sweep d3.w=0-1FF --seed 8
# The results screen: its set-up with 0-6 emeralds, any rings, the art still loading or not;
# every routine of the text objects with their timer, frame, position and target, rings
# about the continue threshold, the ring bonus near its end, any VBlank count. The emeralds:
# 0-6 got, any of them; the flash in every frame.
fuzz SSResult SSResult-main --count 200 --rand FFFE57.b=0-6 --rand FFFE20.w=0-63 --rand FFF680.l=0-1 --seed 21
fuzzb "$ST/SSResult.0100.nmds" SSResult-r --count 1500 --rand "(a0+24).b=2-14:2" --rand "(a0+1E).w=0-2" \
     --rand "(a0+1A).b=0-8" --rand "(a0+8).w=0-220" --rand "(a0+30).w=0-220" --rand FFFE20.w=30-63 \
     --rand FFF7D4.w=0-14 --rand FFFE0F.b=0-FF --seed 22
fuzz SSRChaos SSRChaos --count 200 --rand FFFE57.b=0-6 --rand FFFE58.b=0-5 --rand FFFE59.b=0-5 --rand FFFE5A.b=0-5 \
     --rand FFFE5B.b=0-5 --rand FFFE5C.b=0-5 --rand FFFE5D.b=0-5 --seed 23
fuzz SSRChaos SSRChaos-flash --sweep "(a0+1A).b=0-7" --value "(a0+24).b=2" --rand "(a0+1C).b=0-5" --seed 24
# The continue screen: the mini Sonics for 0-20 continues (at most 15 drawn), each with the
# blink, Sonic's routine and speed; Sonic about his landing line, Start or not, his run's
# speed about its cap; every counter value.
fuzzb "$ST/ContScrItem.contg0000.nmds" ContScrItem-mini --sweep FFFE18.b=0-14 --value "(a0+24).b=4" \
      --rand FFFE0F.b=0-FF --rand FFD024.b=0-8:2 --rand FFD010.w=0-1 --seed 41
fuzzb "$ST/ContScrItem.contg0000.nmds" ContScrItem-show --count 300 --value "(a0+24).b=6" --rand "(a0+28).b=0-1" \
      --rand FFFE0F.b=0-FF --rand FFD024.b=0-8:2 --rand FFD010.w=0-1 --rand "(a0+1A).b=6-7" --seed 42
fuzzb "$ST/ContSonic.contg0010.nmds" ContSonic --count 400 --rand "(a0+24).b=2-6:2" --rand "(a0+C).w=198-1A8" \
      --rand FFF605.b=0-FF --rand "(a0+14).w=7C0-820:20" --seed 43
fuzzb "$ST/ContScrCounter.contg0000.nmds" ContScrCounter --sweep d1.l=0-63 --seed 44
# The ending and credits: End_MoveSonic about its three X thresholds in each step; the
# ending Sonic in every step about its timers, the emeralds' radius at its end, with 5 or 6
# emeralds; the logo about its stop and timer; Eggman in every routine; the juggled emeralds
# set up for 0-5 got (any of them) and juggling about the hand; every credits number; the
# ending's animals in every routine (Sonic far and near, rising, falling onto the floor,
# either half of the double hop).
fuzzb "$ST/End_MoveSonic.end00000.nmds" End_MoveSonic --count 300 --rand FFD008.w=88-A8 --rand FFF7D7.b=0-8:2 --seed 51
fuzzb "$ST/EndSonic.end60000.nmds" EndSonic --count 400 --rand "(a0+25).b=0-12:2" --rand "(a0+30).w=0-2" \
      --rand FFFE57.b=5-6 --rand FFD43C.w=1FE0-2000:20 --seed 52
fuzzb "$ST/EndSTH.end60000.nmds" EndSTH --count 200 --rand "(a0+24).b=0-4:2" --rand "(a0+8).w=A0-C0:10" \
      --rand "(a0+30).w=0-2" --seed 53
fuzzb "$ST/EndEggman.end00000.nmds" EndEggman --count 300 --rand "(a0+24).b=0-6:2" --rand "(a0+1C).b=0-1" \
      --rand "(a0+30).w=0-1" --rand FFFE57.b=5-6 --seed 54
fuzzb "$ST/TryChaos.end00000.nmds" TryChaos-load --count 200 --rand FFFE57.b=0-5 --rand FFFE58.b=0-5 --rand FFFE59.b=0-5 \
      --rand FFFE5A.b=0-5 --rand FFFE5B.b=0-5 --rand FFFE5C.b=0-5 --seed 55
fuzzb "$ST/TryChaos.end00001.nmds" TryChaos-jug --count 300 --rand "(a0+3E).w=0-2" --rand "(a0+1E).b=0-2" \
      --rand "(a0+26).b=7E-82" --seed 56
fuzzb "$ST/EndingDemoLoad.end00000.nmds" EndingDemoLoad --sweep FFFFF4.w=0-9 --seed 57
fuzzb "$ST/Animals.end00000.nmds" Animals-end --count 800 --rand "(a0+24).b=14-28:2" --rand FFD008.w=0-300 \
      --rand "(a0+12).w=0-400" --rand "(a0+29).b=0-1" --rand "(a0+1E).b=0-1" --seed 58
fuzzb "$ST/Animals.end00000.nmds" Animals-endup --count 400 --rand "(a0+24).b=14-28:2" --rand FFD008.w=0-300 \
      --rand "(a0+12).w=FC00-FFFF" --rand "(a0+1E).b=0-1" --seed 59
fuzzb "$ST/Animals.end00000.nmds" Animals-land --count 600 --rand "(a0+24).b=14-28:2" --rand FFD008.w=D34-DF4 \
      --rand "(a0+C).w=1B2-1D2" --rand "(a0+12).w=0-300" --rand "(a0+29).b=0-1" --seed 60
fuzzb "$ST/Animals.end00000.nmds" Animals-land2 --count 300 --rand "(a0+24).b=26-28:2" --rand FFD008.w=D34-DF4 \
      --rand "(a0+C).w=1B2-1D2" --rand "(a0+12).w=0-300" --rand "(a0+29).b=FE-FF" --seed 61
# Green Hill's boss: edge_states.py boss_ghz (every step of the ship about its timers and
# targets, hit or beaten, the face and flame, the ball's links, swing and explosion); the
# swing's speed about both turns.
caps=("$ST"/BossGreenHill.ghzba*.nmds)
edge BossGreenHill "${caps[0]}" "$FZ" 2000 33 $(printf '%s\n' "${caps[@]}" | awk 'NR % 7 == 1')
caps=("$ST"/BossBall.ghzbb*.nmds)
edge BossBall "${caps[0]}" "$FZ" 2000 36 $(printf '%s\n' "${caps[@]}" | awk 'NR % 5 == 1')
# Debug mode: buttons, item index, move speed and timer, zone (its list; 6: the ending's),
# game mode (level / special stage), position near the bounds, debug state (init / action).
caps=("$ST"/DebugMode.dbg*.nmds)
fuzzb "${caps[$(( ${#caps[@]} / 2 ))]}" DebugMode --count 2000 --rand FFF604.b=0-FF --rand FFF605.b=0-FF \
    --rand FFFE06.b=0-1F --rand FFFE0A.b=0-3 --rand FFFE0B.b=0-FF --rand FFFE10.b=0-6 --rand FFF600.b=0C-10:4 \
    --rand "(a0+0C).w=0-7FF" --rand "(a0+08).w=0-40" --rand FFFE08.w=0-2:2 --seed 41
# ...left at the left edge and down at the bottom bound ($7FF), at every speed.
fuzzb "${caps[$(( ${#caps[@]} / 2 ))]}" DebugMode-left --count 200 --value FFF604.b=04 --value FFF605.b=04 \
    --value FFFE08.w=2 --rand FFFE0B.b=0-FF --rand FFFE0A.b=0-3 --rand "(a0+08).l=0-1FFFFF" --seed 42
fuzzb "${caps[$(( ${#caps[@]} / 2 ))]}" DebugMode-down --count 200 --value FFF604.b=02 --value FFF605.b=02 \
    --value FFFE08.w=2 --rand FFFE0B.b=0-FF --rand FFFE0A.b=0-3 --rand "(a0+0C).l=7E00000-7FFFFFF" --seed 44
# Helix: a parent with the camera anywhere (deleted with its children when far) and any length.
caps=("$ST"/Helix.dbg*.nmds)
fuzzb "${caps[0]}" Helix-far --count 300 --value "(a0+24).b=2" --rand FFF700.w=0-FFFF --rand "(a0+28).b=0-10" --seed 43
fuzzb "$ST/GBall_Move.ghzba0000.nmds" GBall_Move --count 200 --rand "(a0+3D).b=0-1" --rand "(a0+3E).w=1F0-210:8" --seed 34
fuzzb "$ST/GBall_Move.ghzba0000.nmds" GBall_Move-n --count 100 --rand "(a0+3D).b=0-1" --rand "(a0+3E).w=FDF0-FE10:8" --seed 35
# VBlank in the special stage's modes: the stage ($0A), its fade-out ($16, as the continue
# screen's), paused in the stage ($10 with the game mode $10); Sonic's art to send or not.
for v in 0A 16 10; do
    fuzz VBlank "VBlank-ss$v" --count 24 --value "FFF62A.b=$v" --value FFF600.b=10 --rand FFF767.b=0-1 \
         --rand FFF614.w=0-2 --rand FFF79C.w=0-1 --rand FFF79A.w=0-3F --seed "3$v"
done

# Object routines. Some are never called in the first frames (DisplaySprite2,
# FindNextFreeObj): their states are derived from a sibling's captured state.
SLOTS=FFFFD000-FFFFEFC0:40
base() { for r in "$@"; do [ -f "$ST/$r.0000.nmds" ] && { echo "$ST/$r.0000.nmds"; return; }; done; echo "no captured state for $*" >&2; exit 1; }
OBJ=(--rand "(a0+8).l=0-FFFFFFFF" --rand "(a0+C).l=0-FFFFFFFF" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF")
fuzzb "$(base ObjectFall)" ObjectFall --count 1000 --rand a0=$SLOTS "${OBJ[@]}" --rand d0=0-FFFFFFFF --seed 31
fuzzb "$(base SpeedToPos)" SpeedToPos --count 1000 --rand a0=$SLOTS "${OBJ[@]}" --seed 32
QUEUES=(); for l in 0 1 2 3 4 5 6 7; do QUEUES+=(--rand "FF$(printf %04X $((0xAC00 + l * 0x80))).w=0-7C:2"); done
fuzzb "$(base DisplaySprite)" DisplaySprite --count 1000 --rand a0=$SLOTS --rand "(a0+18).w=0-FFFF" "${QUEUES[@]}" --rand d0=0-FFFFFFFF --seed 33
fuzzb "$(base DisplaySprite2 DisplaySprite)" DisplaySprite2 --count 1000 --rand a1=$SLOTS --rand "(a1+18).w=0-FFFF" "${QUEUES[@]}" --rand d0=0-FFFFFFFF --rand a2=0-FFFFFFFF --seed 34
fuzzb "$(base DeleteObject)" DeleteObject --count 200 --rand a0=$SLOTS --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 35
fuzzb "$(base DeleteChild)" DeleteChild --count 200 --rand a1=$SLOTS --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 36
fuzzb "$(base FindFreeObj)" FindFreeObj --count 100 --rand d0=0-FFFFFFFF --rand a1=0-FFFFFFFF --seed 37
fuzzb "$(base FindNextFreeObj FindFreeObj)" FindNextFreeObj --sweep a0=FFFFD000-FFFFF000:40 --rand d0=0-FFFFFFFF --seed 38
for r in FindFreeObj FindNextFreeObj; do edge $r "$(base $r FindFreeObj)" "$FZ" > /dev/null; done
for r in DisplaySprite DisplaySprite2; do edge $r "$(base $r DisplaySprite)" "$FZ" > /dev/null; done

# AnimateSprite: synthetic scripts for every command (edge), real scripts with random
# object fields (several captured bases). Visibility checks: screen-edge and random states.
edge AnimateSprite "$(base AnimateSprite)" "$FZ" > /dev/null
i=0
for b in $(ls "$ST"/AnimateSprite.*.nmds | awk 'NR % 5 == 1'); do
    fuzzb "$b" "AnimateSprite-r$i" --count 100 --rand "(a0+1E).b=0-FF" --rand "(a0+1B).b=0-1F" \
          --rand "(a0+1D).b=0-FF" --rand "(a0+22).b=0-FF" --rand "(a0+1).b=0-FF" --rand "(a0+24).b=0-FF" \
          --rand "(a0+25).b=0-FF" --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed $((40 + i))
    i=$((i + 1))
done
VIS=(--rand a0=$SLOTS --rand "(a0+8).w=0-FFFF" --rand "(a0+C).w=0-FFFF" --rand FFF700.w=0-FFFF
     --rand FFF704.w=0-FFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF)
fuzzb "$(base ChkObjectVisible)" ChkObjectVisible --count 2000 "${VIS[@]}" --seed 61
fuzzb "$(base ChkPartiallyVisible ChkObjectVisible)" ChkPartiallyVisible --count 2000 "${VIS[@]}" --rand "(a0+19).b=0-FF" --seed 62
for r in ChkObjectVisible ChkPartiallyVisible; do
    edge $r "$(base $r ChkObjectVisible)" "$FZ" > /dev/null
done

# RememberState: object vs screen position, respawn index and its flag; window boundaries.
fuzzb "$(base RememberState)" RememberState --count 1000 --rand a0=$SLOTS --rand "(a0+8).w=0-FFFF" \
      --rand FFF700.w=0-FFFF --rand "(a0+23).b=0-BF" --rand "(a0+18).w=0-FFFF" --rand d0=0-FFFFFFFF \
      --rand d1=0-FFFFFFFF --rand a2=0-FFFFFFFF --seed 91
i=0
for x in 0F00 0F7F 0F80 0FFF 1000 11FF 1200 127F 1280 12FF 1300 FFFF 0000; do
    for n in 00 01 05 BF; do
        for bit in 00 80; do
            fuzzb "$(base RememberState)" "RememberState-edge$i" --count 1 --value a0=FFFFD400 \
                  --value FFF700.w=1000 --value "(a0+8).w=$x" --value "(a0+23).b=$n" \
                  --value "FFFC$(printf %02X $((0x02 + 0x$n))).b=$bit" --rand "(a0+18).w=0-FFFF" --seed $((100 + i))
            i=$((i + 1))
        done
    done
done

# Objects: HUD (rings / frame counter / minutes), Chopper (position, origin, velocity,
# animation fields; far positions reach RememberState's delete path) and its boundaries.
fuzzb "$(base HUD)" HUD --count 400 --rand FFFE20.w=0-1 --rand FFFE05.b=0-FF --rand FFFE23.b=8-A \
      --rand "(a0+24).b=0-2:2" --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 71
CH=(--rand "(a0+C).w=100-500" --rand "(a0+30).w=100-500" --rand "(a0+12).w=0-FFFF" --rand "(a0+1C).b=0-2"
    --rand "(a0+1D).b=0-3" --rand "(a0+1B).b=0-3" --rand "(a0+1E).b=0-FF" --rand "(a0+24).b=0-2:2"
    --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF)
fuzzb "$(base Chopper)" Chopper --count 1000 "${CH[@]}" --seed 72
fuzzb "$(base Chopper)" Chopper-far --count 200 "${CH[@]}" --rand "(a0+8).w=0-FFFF" --seed 73
i=0
for spec in "300 300 0" "300 301 0" "300 2FF 0" "300 240 0" "300 241 0" "300 23F 0" "300 240 FFE8" \
            "300 240 FFE7" "300 300 7FFF" "300 300 8000" "C0 0 0" "BF 0 0" "0 0 0" "FFFF FFFF FFFF"; do
    set -- $spec   # chop_origY, obY, obVelY
    fuzzb "$(base Chopper)" "Chopper-edge$i" --count 1 --value "(a0+30).w=$1" --value "(a0+C).w=$2" \
          --value "(a0+12).w=$3" --value "(a0+24).b=2" --rand "(a0+1E).b=0-FF" --seed $((80 + i))
    i=$((i + 1))
done

# Moto Bug: routines, ledge / smoke timers, facing, height above the floor (so floor
# distances on both sides of -8 and $C), speed; drive with object RAM full (edge).
MB=$(ls "$ST"/MotoBug.*.nmds | awk 'NR % 40 == 20')
i=0
for b in $MB; do
    fuzzb "$b" "MotoBug-r$i" --count 150 --rand "(a0+24).b=0-6:2" --rand "(a0+25).b=0-2:2" \
          --rand "(a0+30).w=0-3" --rand "(a0+33).b=0-2" --rand "(a0+22).b=0-1" --rand "(a0+1C).b=0-2" \
          --rand "(a0+C).w=200-480" --rand "(a0+10).w=0-FFFF" --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF \
          --seed $((120 + i))
    i=$((i + 1))
done
edge MotoBug "$(echo $MB | cut -d' ' -f1)" "$FZ" > /dev/null

# Crabmeat: every routine (balls included), timers, flags, on/off screen, facing, floor
# angle, height, bottom limit; edge: firing with object RAM full, angle limits, obY sweep,
# balls at the bottom limit (edge_states.py).
CB=$(ls "$ST"/Crabmeat.*.nmds | awk 'NR % 40 == 20')
i=0
for b in $CB; do
    fuzzb "$b" "Crabmeat-r$i" --count 150 --rand "(a0+24).b=0-8:2" --rand "(a0+25).b=0-2:2" \
          --rand "(a0+30).w=0-2" --rand "(a0+32).b=0-3" --rand "(a0+1).b=0-FF" --rand "(a0+22).b=0-1" \
          --rand "(a0+26).b=0-FF" --rand "(a0+1C).b=0-7" --rand "(a0+C).w=200-480" --rand "(a0+12).w=0-FFFF" \
          --rand FFF72E.w=0-600 --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed $((140 + i))
    i=$((i + 1))
done
edge Crabmeat "$(echo $CB | cut -d' ' -f1)" "$FZ" > /dev/null

# Buzz Bomber and its missile: routines, timers, states, facing, on/off screen, Sonic's X,
# parent pointer (any object slot), subtype (Newtron's missiles), status, bottom limit.
i=0
for b in $(ls "$ST"/BuzzBomber.*.nmds | awk 'NR % 40 == 20'); do
    fuzzb "$b" "BuzzBomber-r$i" --count 120 --rand "(a0+24).b=0-4:2" --rand "(a0+25).b=0-2:2" \
          --rand "(a0+32).w=0-2" --rand "(a0+34).b=0-3" --rand "(a0+22).b=0-1" --rand "(a0+1).b=0-FF" \
          --rand FFD008.w=0-FFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed $((160 + i))
    i=$((i + 1))
done
for b in $(ls "$ST"/Missile.*.nmds | awk 'NR % 20 == 10'); do
    fuzzb "$b" "Missile-r$i" --count 150 --rand "(a0+24).b=0-8:2" --rand "(a0+32).w=0-1" \
          --rand "(a0+28).b=0-1" --rand "(a0+1).b=0-FF" --rand "(a0+22).b=0-7F" --rand "(a0+3C).l=$SLOTS" \
          --rand "(a0+C).w=200-480" --rand FFF72E.w=0-600 --rand d0=0-FFFFFFFF --seed $((160 + i))
    i=$((i + 1))
done
edge BuzzBomber "$(base BuzzBomber)" "$FZ" > /dev/null
edge Missile "$(base Missile)" "$FZ" > /dev/null

# Newtron: every action routine, blue / green, frames, fired flag, facing, Sonic's X,
# height; edge: distance limit, green firing, floor sweep, drop (edge_states.py).
i=0
for b in $(ls "$ST"/Newtron.*.nmds | awk 'NR % 30 == 15'); do
    fuzzb "$b" "Newtron-r$i" --count 150 --rand "(a0+24).b=0-4:2" --rand "(a0+25).b=0-8:2" \
          --rand "(a0+28).b=0-1" --rand "(a0+1A).b=0-5" --rand "(a0+32).b=0-1" --rand "(a0+22).b=0-1" \
          --rand "(a0+C).w=200-480" --rand FFD008.w=0-FFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF \
          --seed $((180 + i))
    i=$((i + 1))
done
edge Newtron "$(base Newtron)" "$FZ" "$ST"/Newtron.*.nmds > /dev/null

# Sound queues (QueueSound3 is never called: derived from QueueSound2); CollectRing (ring
# count, extra-life flags, lives); ring groups (routine, subtype, respawn data, screen
# position) and spilled rings (count, speed, timers, frame counter, d7, bottom limit).
fuzzb "$(base QueueSound1)" QueueSound1 --count 50 --rand d0=0-FFFFFFFF --seed 201
fuzzb "$(base QueueSound2)" QueueSound2 --count 50 --rand d0=0-FFFFFFFF --seed 202
fuzzb "$(base QueueSound3 QueueSound2)" QueueSound3 --count 50 --rand d0=0-FFFFFFFF --seed 203
fuzzb "$(base CollectRing)" CollectRing --count 300 --rand FFFE20.w=0-FFFF --rand FFFE1B.b=0-FF \
      --rand FFFE12.b=0-FF --rand FFFE1C.b=0-FF --rand FFFE1D.b=0-FF --rand d0=0-FFFFFFFF --seed 204
i=0
for b in $(ls "$ST"/Rings.*.nmds | awk 'NR % 50 == 25'); do
    fuzzb "$b" "Rings-r$i" --count 100 --rand "(a0+24).b=0-8:2" --rand "(a0+28).b=0-FF" \
          --rand "(a0+23).b=0-BF" --rand "(a0+34).b=0-7" --rand FFF700.w=0-FFFF --rand FFFEC3.b=0-FF \
          --rand FFFC10.l=0-FFFFFFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed $((210 + i))
    i=$((i + 1))
done
for b in $(ls "$ST"/RingLoss.*.nmds | awk 'NR % 40 == 20'); do
    fuzzb "$b" "RingLoss-r$i" --count 100 --rand "(a0+24).b=0-8:2" --rand FFFE20.w=0-30 \
          --rand "(a0+12).w=0-FFFF" --rand "(a0+C).w=200-480" --rand FFFEC6.b=0-2 --rand FFFE0F.b=0-FF \
          --rand d7=0-7F --rand FFF72E.w=0-600 --rand d0=0-FFFFFFFF --seed $((210 + i))
    i=$((i + 1))
done
for r in CollectRing Rings RingLoss; do
    edge $r "$(base $r)" "$FZ" > /dev/null
done

# Solid objects and platforms: Sonic on a grid around the object's box, speeds, status
# bits, standing / pushing / on-screen state, lock / dying / debug flags (edge_states.py).
# The entries never called in the game take their base from a SolidObject state.
i=0
for r in "${SOLID[@]}"; do
    edge $r "$(base $r SolidObject MvSonicOnPtfm)" "$FZ" 2000 $((300 + i)) > /dev/null
    i=$((i + 1))
done

# Springs: every subtype through Spring_Main; each kind of spring in each routine with
# Sonic on a grid around it (edge_states.py). Sonic never bounces in the 9000-frame game.
edge Springs "$(base Springs)" "$FZ" 2000 400 > /dev/null
edge Spikes "$(base Spikes)" "$FZ" 2000 401 > /dev/null   # same for spikes
for r in Monitor PowerUp; do                                                                   # and monitors
    edge $r "$(base $r)" "$FZ" 2000 402 > /dev/null
done

# The object loop: Sonic dying (reserved objects run, level objects only display), from
# captured frames. The loader: camera positions for OPL_Main, camera moves left / right
# with object RAM full or free and random respawn flags (edge_states.py).
i=0
for b in $(ls "$ST"/ExecuteObjects.*.nmds | awk 'NR % 30 == 15'); do
    fuzzb "$b" "ExecuteObjects-r$i" --count 3 --value FFD024.b=6 --seed $((720 + i))
    i=$((i + 1))
done
edge ObjPosLoad "$(ls "$ST"/ObjPosLoad.*.nmds | awk 'NR == 150')" "$FZ" 900 701 > /dev/null

# Sonic's ground movement: boundary sweeps (skid speed, balance edges on an object and at a
# floor edge) from a captured state of Sonic on the floor (edge_states.py sonic_move).
for r in Sonic_Move Sonic_MoveLeft Sonic_MoveRight; do
    edge "$r-move" "$(base Sonic_Move)" "$FZ" > /dev/null
done

# Sonic against objects: one object of each collision kind around Sonic, Sonic's states
# (rolling, ducking, flashing, invincible, shield, rings, combo), debug flags.
i=0
for r in ReactToItem HurtSonic KillSonic; do
    edge $r "$(base ReactToItem)" "$FZ" 2000 $((800 + i)) > /dev/null
    i=$((i + 1))
done

# Sonic's leaf subroutines: angle (random and every value), ground speed, gear flag, lock
# time, status bits; ground speeds at SlopeRepel's $280 limit for every quadrant.
i=0
for r in "${SONIC[@]}"; do
    b="$(base $r Sonic_SlopeResistWalk)"
    fuzzb "$b" "$r-r" --count 1500 --rand "(a0+26).b=0-FF" --rand "(a0+14).w=0-FFFF" --rand "(a0+38).b=0-1" \
          --rand "(a0+3E).w=0-2" --rand "(a0+22).b=0-FF" --rand d0=0-FFFFFFFF --seed $((900 + i))
    fuzzb "$b" "$r-s" --sweep "(a0+26).b=0-FF" --rand "(a0+14).w=0-FFFF" --value "(a0+3E).w=0" \
          --value "(a0+38).b=0" --seed $((950 + i))
    i=$((i + 1))
done
j=0
for v in 0000 0001 027F 0280 0281 FD7F FD80 FD81 FFFF 8000 7FFF; do
    for a in 00 20 40 60 80 A0 C0 E0; do
        fuzzb "$(base Sonic_SlopeRepel)" "Sonic_SlopeRepel-edge$j" --count 1 --value "(a0+14).w=$v" \
              --value "(a0+26).b=$a" --value "(a0+3E).w=0" --value "(a0+38).b=0" --seed $((990 + j))
        j=$((j + 1))
    done
done

# Level collision: random geometry around the probed point (layout bytes, chunk contents,
# block flips / solidity / height maps) and random probe inputs; see edge_states.py.
i=0
for r in "${COLL[@]}"; do
    edge $r "$(base $r)" "$FZ" 2000 $((200 + i)) > /dev/null
    i=$((i + 1))
done
# Sonic's probes: the same geometry plus Sonic's position, size, speed and angle (d0).
i=0
for r in "${PROBES[@]}"; do
    edge $r "$(base Sonic_FindFloor)" "$FZ" 1000 $((500 + i)) > /dev/null
    i=$((i + 1))
done

# Suites: routine, output registers (and flags) to compare.
declare -A REGS=([RandomNumber]=d0,d1,ccr [CalcSine]=d0,d1,ccr [CalcAngle]=d0,d1,d2,d3,d4,ccr
                 [ObjectFall]=d0,d2,d3,ccr [SpeedToPos]=d0,d2,d3,ccr
                 [DisplaySprite]=d0,a1,ccr [DisplaySprite2]=d0,a2,ccr
                 [DeleteObject]=d0,d1,a1,ccr [DeleteChild]=d0,d1,a1,ccr
                 [FindFreeObj]=d0,a1,ccr [FindNextFreeObj]=d0,a1,ccr
                 [AnimateSprite]=d0,d1,a1,ccr [ChkObjectVisible]=d0,d1,ccr [ChkPartiallyVisible]=d0,d1,ccr
                 [RememberState]=d0,d1,a1,a2,ccr [HUD]=d0,d1,a1,ccr [Chopper]=d0,d1,a1,ccr
                 [MotoBug]=d0,d1,d2,d3,d4,d5,d6,a1,a2,a3,a4,ccr
                 [Crabmeat]=d0,d1,d2,d3,d4,d5,d6,a1,a2,a3,a4,ccr
                 [BuzzBomber]=d0,d1,d2,d3,d4,d5,d6,a1,a2,a3,a4,ccr [Missile]=d0,d1,d2,d3,d4,d5,d6,a1,a2,a3,a4,ccr
                 [Newtron]=d0,d1,d2,d3,d4,d5,d6,a1,a2,a3,a4,ccr)
ALL=d0,d1,d2,d3,d4,d5,d6,d7,a1,a2,a3,a4,ccr
for r in QueueSound1 QueueSound2 QueueSound3 CollectRing Rings RingLoss; do REGS[$r]=$ALL; done
for r in "${LEVEL[@]}" PalCycle_Title "${SCROLL[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,ccr; done
for r in "${BRIDGE[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a5,ccr; done
for r in "${LOOPR[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a5,a6,ccr; done
for r in "${SSR[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a5,a6,ccr; done
for r in SonicSpecial SSResult SSRChaos "${CONTR[@]}" "${ENDR[@]}" "${GHZBOSS[@]}" "${DEBUGR[@]}"; do REGS[$r]=$ALL; done
for r in "${VB[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a5,a6,ccr; done
for r in "${DRAW[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a5,a6,ccr; done
for r in "${HUDR[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a6,ccr; done
for r in "${DECOMP[@]}" "${PLCR[@]}" "${LOADR[@]}" "${SCREEN[@]}" "${CARDS[@]}" "${SEGAR[@]}" "${TITLER[@]}" "${DESTROY[@]}" "${SCENERY[@]}" "${ANIART[@]}" "${ENDACT[@]}" "${GHZOBJ[@]}" "${BOOT[@]}" "${SOUND[@]}" "${LZSYS[@]}" "${LZOBJ[@]}" "${SBZOBJ[@]}" "${ACT3[@]}" "${BOSSES[@]}" "${MZSYS[@]}" "${MZOBJ[@]}" "${SYZSYS[@]}" "${SYZOBJ[@]}" "${SLZSYS[@]}" "${SLZOBJ[@]}" Sonic_ChkRoll "${SBZSYS[@]}" "${SBZOBJ2[@]}" "${OVER[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a5,a6,ccr; done
for r in "${COLL[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,a1,a2,a3,a4,ccr; done
for r in "${PROBES[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,ccr; done
# Routines that call code without C yet: their suites run those dependencies as original code.
declare -A EXTRA=([Chopper]=--hybrid [HUD]=--hybrid [MotoBug]=--hybrid [Crabmeat]=--hybrid [BuzzBomber]=--hybrid [Missile]=--hybrid [Newtron]=--hybrid [Rings]=--hybrid [RingLoss]=--hybrid [CollectRing]=--hybrid [SignpostArtLoad]=--hybrid [PaletteCycle]=--hybrid [DeformLayers]=--hybrid [HUD_Update]=--hybrid)
for r in "${BRIDGE[@]}"; do EXTRA[$r]=--hybrid; done
# VBlank: an interrupt handler (exception frame, RTE); the sound driver's "SEGA" PCM busy
# loop takes ~16 M cycles.
EXTRA[VBlank]="--irq --hybrid --max-cycles 40000000"; EXTRA[HBlank]="--irq --max-cycles 40000000"; EXTRA[VBlank_UpdateScreen]=--hybrid
# QuickPLC: a whole PLC list at once (the special stage one: ~20 M cycles).
EXTRA[QuickPLC]="--max-cycles 100000000"
EXTRA[SonicSpecial]=--hybrid                               # debug mode: DebugMode, original code
EXTRA[Animals]=--hybrid
EXTRA[GotThroughCard]=--hybrid                             # AddPoints: original code
EXTRA[DynamicLevelEvents]=--hybrid                         # the other zones: original code
EXTRA[UpdateMusic]="--max-cycles 60000000"                   # the SEGA sound's busy loop (~16 M cycles)
EXTRA[AnimateLevelGfx]=--hybrid                            # MZ, SBZ and the ending: original code
for r in "${SOLID[@]}" Springs Spikes Monitor PowerUp ExecuteObjects ObjPosLoad ReactToItem HurtSonic KillSonic "${SONIC[@]}" "${ROLL[@]}" "${AIR[@]}" "${HURT[@]}" "${GFX[@]}" "${LOOPS[@]}" "${MODES[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,ccr; EXTRA[$r]=--hybrid; done
# Sonic rolling: random ground speed, angle, pad, lock, slide flag, speed constants, status
# (and d4 for the left / right parts, which take it from Sonic_RollSpeed); boundary sweeps
# (edge_states.py sonic_roll): friction and deceleration across the sign change, the $1000
# X speed caps, lock and slide.
i=0
for r in "${ROLL[@]}"; do
    b="$(base $r Sonic_RollSpeed Sonic_Move)"
    fuzzb "$b" "$r-r" --count 1500 --rand "(a0+14).w=0-FFFF" --rand "(a0+26).b=0-FF" --rand FFF602.b=0-FF \
          --rand "(a0+3E).w=0-2" --rand FFF7CA.b=0-1 --rand FFF760.w=0-FFF --rand FFF762.w=0-FF \
          --rand FFF764.w=0-FFF --rand "(a0+22).b=0-FF" --rand d4=0-FFFFFFFF --rand d5=0-FFFFFFFF \
          --rand d0=0-FFFFFFFF --seed $((1000 + i))
    edge "$r-roll" "$b" "$FZ"
    i=$((i + 1))
done
# Sonic_Roll, jump height and direction, level bounds: random speeds, status, pad, jump flag,
# camera shift, level limits (around Sonic), boss lock, zone; boundary sweeps
# (edge_states.py sonic_air).
i=0
for r in "${AIR[@]}"; do
    b="$(base $r Sonic_RollSpeed Sonic_Move)"
    # Sonic_Floor: random level geometry around Sonic (walls, ceilings, slopes) instead of
    # random positions in the open level; the sweeps below use the real level.
    [ $r = Sonic_Floor ] && edge Sonic_Floor "$b" "$FZ" 1500 1200
    [ $r = Sonic_Floor ] || fuzzb "$b" "$r-r" --count 1500 --rand "(a0+14).w=0-FFFF" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" \
          --rand "(a0+22).b=0-FF" --rand "(a0+3C).b=0-1" --rand FFF602.b=0-FF --rand FFF7CA.b=0-1 \
          --rand FFF73E.w=0-C8 --rand FFF760.w=0-FFF --rand FFF762.w=0-FF --rand FFF728.w=0-1000 \
          --rand FFF72A.w=0-1000 --rand FFF72E.w=0-800 --rand "(a0+C).w=0-A00" --rand FFF7AA.b=0-1 \
          --rand FFFE10.w=500-502 --seed $((1100 + i))
    if [ $r = Sonic_Floor ]; then
        edge "$r-floor" "$(base Sonic_ResetOnFloor)" "$FZ" "$ST"/Sonic_ResetOnFloor.*.nmds   # landings: 1 flat, 2 steep
    else
        edge "$r-air" "$b" "$FZ"
    fi
    i=$((i + 1))
done
# Sonic hurt, dying, waiting to restart: random speeds, Y around the kill lines, status,
# lives, time over, restart time; level geometry around Sonic (landing after a hurt);
# boundary sweeps (edge_states.py sonic_hurt).
i=0
for r in "${HURT[@]}"; do
    b="$(base $r Sonic_Hurt HurtSonic KillSonic)"
    case $r in Sonic_Hurt|Sonic_HurtStop) rt=4;; Sonic_ResetLevel) rt=8;; *) rt=6;; esac
    fuzzb "$b" "$r-r" --count 1000 --value a0=FFFFD000 --value FFD024.b=$rt --rand FFD010.w=0-FFFF \
          --rand FFD012.w=0-FFFF --rand FFD00C.w=0-800 --rand FFF72E.w=0-600 --rand FFD022.b=0-FF \
          --rand FFFE12.b=0-3 --rand FFFE1A.b=0-1 --rand FFD03A.w=0-3 --rand FFFE02.w=0-1 \
          --rand FFD030.w=0-FFFF --rand d0=0-FFFFFFFF --seed $((1200 + i))
    [ $rt = 4 ] && edge $r "$b" "$FZ" 1000 $((1250 + i))       # random geometry (Sonic_Floor)
    edge "$r-hurt" "$b" "$FZ" "$ST"/Sonic_ResetOnFloor.*.nmds
    i=$((i + 1))
done
# Sonic's position record, animation and graphics: random tracking index, animation,
# script position, timer, status, angle, speed, frame; boundary sweeps (sonic_gfx).
b="$(base Sonic_Animate Sonic_RollSpeed)"
fuzzb "$(base Sonic_RecordPosition Sonic_Animate)" Sonic_RecordPosition-r --count 300 --value a0=FFFFD000 \
      --rand FFF7A8.w=0-FC:4 --rand FFD008.w=0-FFFF --rand FFD00C.w=0-FFFF --rand d0=0-FFFFFFFF --seed 1300
fuzzb "$b" Sonic_Animate-r --count 1500 --value a0=FFFFD000 --rand FFD01C.b=0-1E --rand FFD01D.b=0-1E \
      --rand FFD01B.b=0-1F --rand FFD01E.b=0-3 --rand FFD022.b=0-FF --rand FFD026.b=0-FF \
      --rand FFD014.w=0-FFFF --rand FFD001.b=0-FF --rand FFD01A.b=0-FF --rand d3=0-FFFFFFFF --seed 1301
fuzzb "$(base Sonic_LoadGfx Sonic_Animate)" Sonic_LoadGfx-r --count 500 --value a0=FFFFD000 \
      --rand FFD01A.b=0-57 --rand FFF766.b=0-57 --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 1302
for r in "${GFX[@]}"; do edge "$r-gfx" "$(base $r Sonic_Animate)" "$FZ"; done
# Loops and water: random position, chunk ids, angle, flags, zone, water line, speeds.
i=0
for r in "${LOOPS[@]}"; do
    b="$(base $r Sonic_Animate)"
    fuzzb "$b" "$r-r" --count 1000 --value a0=FFFFD000 --rand FFD008.w=0-FFFF --rand FFD00C.w=0-7FF \
          --rand FFD026.b=0-FF --rand FFD001.b=0-FF --rand FFD022.b=0-FF --rand FFFE10.b=0-3 \
          --rand FFF646.w=0-7FF --rand FFD010.w=0-FFFF --rand FFD012.w=0-FFFF --rand FFF7AC.l=0-FFFFFFFF \
          --rand d0=0-FFFFFFFF --seed $((1400 + i))
    edge "$r-loops" "$b" "$FZ"
    i=$((i + 1))
done
# Sonic's entry, control, modes and display: random status, routine, pad, timers, flags; level
# geometry around Sonic for the modes (jump headroom, landing); sweeps (sonic_modes).
i=0
for r in "${MODES[@]}"; do
    b="$(base $r Sonic_Control Sonic_Animate)"
    rt=(--value FFD024.b=2); [ $r = SonicPlayer ] && rt=(--rand FFD024.b=0-8:2); [ $r = Sonic_Main ] && rt=(--value FFD024.b=0)
    fuzzb "$b" "$r-r" --count 1000 --value a0=FFFFD000 "${rt[@]}" --rand FFD022.b=0-FF \
          --rand FFF603.b=0-FF --rand FFF604.w=0-FFFF --rand FFD030.w=0-20 --rand FFFE2D.b=0-1 \
          --rand FFD032.w=0-3 --rand FFFE2E.b=0-1 --rand FFD034.w=0-3 --rand FFF7C8.b=0-FF \
          --rand FFF7CC.b=0-1 --rand FFD014.w=0-FFFF --rand FFD026.b=0-FF --rand FFFE14.w=A-E \
          --rand FFF7C7.b=0-1 --seed $((1500 + i))
    case $r in Sonic_Md*|Sonic_Control) edge $r "$b" "$FZ" 1000 $((1550 + i));; esac   # random geometry
    edge "$r-modes" "$b" "$FZ"
    i=$((i + 1))
done
# Level loop. OscillateNumDo: random values and rates (16 fields at most per run: two runs,
# eight entries each), Sonic's routine (6 and up: no change); sweeps of the first value's
# high byte across its middle ($10) in both directions, and of Sonic's routine.
OSC=(--rand FFFE5E.w=0-FFFF --rand FFD024.b=0-8:2 --rand d0=0-FFFFFFFF --rand d2=0-FFFFFFFF)
for half in 0 1; do
    f=(); for e in 0 1 2 3 4 5 6 7; do f+=(--rand "FFFE$(printf %02X $((0x60 + (half * 8 + e) * 4))).l=0-FFFFFFFF"); done
    fuzzb "$(base OscillateNumDo)" "OscillateNumDo-r$half" --count 600 "${OSC[@]}" "${f[@]}" --seed $((1600 + half))
done
fuzzb "$(base OscillateNumDo)" OscillateNumDo-up --sweep FFFE60.b=0-FF --value FFFE5E.w=0 --value FFD024.b=2 --rand FFFE62.w=0-FFFF --seed 1602
fuzzb "$(base OscillateNumDo)" OscillateNumDo-down --sweep FFFE60.b=0-FF --value FFFE5E.w=8000 --value FFD024.b=2 --rand FFFE62.w=0-FFFF --seed 1603
fuzzb "$(base OscillateNumDo)" OscillateNumDo-rout --sweep FFD024.b=0-FF --rand FFFE5E.w=0-FFFF --seed 1604
# SynchroAnimate: random timers, frames and the lost-ring buffer; sweeps of every timer and of
# the frames that wrap (0 and $FF around each limit).
SYN=(); for a in C0 C1 C2 C3 C4 C5 C6 C7; do SYN+=(--rand "FFFE$a.b=0-FF"); done
fuzzb "$(base SynchroAnimate)" SynchroAnimate-r --count 1000 "${SYN[@]}" --rand FFFEC8.w=0-FFFF --rand d0=0-FFFFFFFF --seed 1610
i=0
for a in C0 C1:C0 C2 C3:C2 C4 C5:C4 C6; do      # a frame with its timer at 0 (expired this frame)
    t=(); [ "${a#*:}" != "$a" ] && t=(--value "FFFE${a#*:}.b=0")
    fuzzb "$(base SynchroAnimate)" "SynchroAnimate-s$i" --sweep "FFFE${a%%:*}.b=0-FF" "${t[@]}" \
          --rand FFFEC8.w=0-FFFF --seed $((1611 + i))
    i=$((i + 1))
done
# SignpostArtLoad: debug, act, camera and limits (both signs), time flag, left limit already
# locked; sweeps of the camera across limit - $100 and of the left limit across it.
fuzzb "$(base SignpostArtLoad)" SignpostArtLoad-r --count 1500 --rand FFFE08.w=0-1 --rand FFFE11.b=0-3 \
      --rand FFF700.w=0-FFFF --rand FFF72A.w=0-FFFF --rand FFFE1E.b=0-1 --rand FFF728.w=0-FFFF \
      --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 1620
fuzzb "$(base SignpostArtLoad)" SignpostArtLoad-x --sweep FFF700.w=1E00-1F80 --value FFF72A.w=1FE0 --value FFFE08.w=0 \
      --value FFFE11.b=0 --value FFFE1E.b=1 --rand FFF728.w=1EDF-1EE1 --seed 1621
fuzzb "$(base SignpostArtLoad)" SignpostArtLoad-n --sweep FFF700.w=7F00-80FF --value FFF72A.w=8000 --value FFFE08.w=0 \
      --value FFFE11.b=1 --value FFFE1E.b=1 --value FFF728.w=0 --seed 1622
# Palette cycles: timer and cycle number (both wrap), every zone (other zones' cycles run as
# original code: --hybrid; LZ / SBZ conveyors reversed or not); timer sweep across expiry.
for r in PaletteCycle PalCycle_GHZ PalCycle_Title; do
    b="$(base $r PalCycle_GHZ)"
    fuzzb "$b" "$r-r" --count 600 --rand FFF634.w=0-FFFF --rand FFF632.w=0-FFFF --rand FFFE10.b=0-6 \
          --rand d0=0-FFFFFFFF --rand d2=0-FFFFFFFF --rand a0=0-FFFFFFFF --rand FFF7C0.b=0-1 \
          --rand FFFE04.w=0-FFFF --rand FFF650.w=0-FFFF --seed $((1630 + ${#r}))   # conveyors: reversed, phase
    fuzzb "$b" "$r-t" --sweep FFF634.w=FFF0-FFFF --rand FFF632.w=0-FFFF --value FFFE10.b=0 --seed $((1640 + ${#r}))
    fuzzb "$b" "$r-t0" --sweep FFF634.w=0-10 --rand FFF632.w=0-FFFF --value FFFE10.b=0 --seed $((1650 + ${#r}))
done
# BuildSprites: random positions, render flags, frames, widths, heights of queued objects in
# several captured states (the queues as the game left them); the camera; boundary sweeps
# (edge_states.py build_sprites): each screen edge, the sprite limit, queue lengths.
i=0
for b in $(ls "$ST"/BuildSprites.*.nmds | awk 'NR % 8 == 1'); do
    fuzzb "$b" "BuildSprites-r$i" --count 60 --rand FFF700.w=0-FFFF --rand FFF704.w=0-FFFF \
          --rand FFD001.b=0-FF --rand FFD008.w=0-FFFF --rand FFD00C.w=0-FFFF --rand FFD00A.w=0-FFFF \
          --rand FFD01A.b=0-57 --rand FFD019.b=0-FF --rand FFD016.b=0-FF --seed $((1660 + i))
    i=$((i + 1))
done
edge BuildSprites "$(base BuildSprites)" "$FZ"
# Scrolling. ScrollHoriz: Sonic and camera X, limits, block phase, flags; sweeps of Sonic
# across the 144 / 160 px sweet spot and the 16 px cap (both signs), and of the right and
# left limits across the new position.
SHF=(--rand FFD008.w=0-FFFF --rand FFF700.w=0-FFFF --rand FFF728.w=0-FFFF --rand FFF72A.w=0-FFFF
     --rand FFF74A.b=0-10:10 --rand FFF754.w=0-FFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --rand d4=0-FFFFFFFF)
fuzzb "$(base ScrollHoriz)" ScrollHoriz-r --count 2000 "${SHF[@]}" --seed 1700
fuzzb "$(base ScrollHoriz)" ScrollHoriz-x --sweep FFD008.w=0E00-1300 --value FFF700.w=1000 --value FFF728.w=0 \
      --value FFF72A.w=2000 --rand FFF74A.b=0-10:10 --seed 1701
fuzzb "$(base ScrollHoriz)" ScrollHoriz-xw --sweep FFD008.w=0-1FF --value FFF700.w=FF80 --value FFF728.w=0 \
      --value FFF72A.w=FFFF --rand FFF74A.b=0-10:10 --seed 1702           # wraps past 0 (unsigned compares)
fuzzb "$(base ScrollHoriz)" ScrollHoriz-lr --sweep FFF72A.w=1080-10C0 --value FFD008.w=10C0 --value FFF700.w=1080 \
      --value FFF728.w=0 --rand FFF74A.b=0-10:10 --seed 1703
fuzzb "$(base ScrollHoriz)" ScrollHoriz-ll --sweep FFF728.w=0FC0-1000 --value FFD008.w=1000 --value FFF700.w=1000 \
      --value FFF72A.w=2000 --rand FFF74A.b=0-10:10 --seed 1704
# ScrollVertical: Sonic Y, status (rolling, in the air), look shift, speed, the moving-bottom
# flag, camera (with subpixels), limits (including the wrapping -$100 / $800), block phase;
# sweeps of Sonic's distance across every scroll speed's limits on the ground (look shift $60
# and not, slow and fast), rolling, in the air; the wrap limits.
SVF=(--rand FFD00C.w=0-FFFF --rand FFF704.l=0-FFFFFFFF --rand FFD022.b=0-FF --rand FFF73E.w=0-C8
     --rand FFF75C.b=0-1 --rand FFD014.w=0-FFFF --rand FFF72C.w=0-FFFF --rand FFF72E.w=0-FFFF
     --rand FFF74B.b=0-10:10 --rand FFF70C.w=0-FFFF --rand FFF754.w=0-FFFF --rand d1=0-FFFFFFFF --rand d3=0-FFFFFFFF)
fuzzb "$(base ScrollVertical)" ScrollVertical-r --count 2000 "${SVF[@]}" --seed 1710
i=0
for st in "00 60 0000" "00 60 0900" "00 40 0000" "04 60 0000" "02 60 0000" "06 60 0000" "02 20 0000"; do
    set -- $st
    fuzzb "$(base ScrollVertical)" "ScrollVertical-s$i" --sweep FFD00C.w=0400-04E0 --value FFF704.l=04000000 \
          --value FFD022.b=$1 --value FFF73E.w=$2 --value FFD014.w=$3 --value FFF75C.b=0 --value FFF72C.w=0 \
          --value FFF72E.w=0700 --rand FFF74B.b=0-10:10 --seed $((1711 + i))
    i=$((i + 1))
done
for st in "FF00 0700 0000 0050" "FF00 0800 0000 0050" "0000 0800 07F8 0858" "0000 0700 0700 0758" "FF00 0800 FFF0 0030"; do
    set -- $st                                       # top, bottom, camera Y, Sonic Y range start
    fuzzb "$(base ScrollVertical)" "ScrollVertical-s$i" --sweep FFD00C.w=$4-$(printf %04X $((0x$4 + 0x80))) \
          --value FFF72C.w=$1 --value FFF72E.w=$2 --value FFF704.w=$3 --rand FFF706.w=0-FFFF --rand FFD022.b=0-2:2 \
          --value FFF73E.w=60 --rand FFF74B.b=0-10:10 --rand FFF70C.w=0-FFFF --seed $((1711 + i))
    i=$((i + 1))
done
for st in 00 02; do                                  # the bottom limit moving, in the sweet spot
    fuzzb "$(base ScrollVertical)" "ScrollVertical-b$st" --sweep FFD00C.w=0440-0480 --value FFF704.l=04000000 \
          --value FFD022.b=$st --value FFF73E.w=60 --value FFF75C.b=1 --value FFF72C.w=0 --value FFF72E.w=0700 \
          --rand FFF74B.b=0-10:10 --seed $((1760 + st))
done
for sp in 07F0 F7F0; do                              # ground speed across $800 (medium / fast), both signs
    fuzzb "$(base ScrollVertical)" "ScrollVertical-v$sp" --sweep FFD014.w=$sp-$(printf %04X $((0x$sp + 0x20))) \
          --value FFF704.l=04000000 --value FFD00C.w=046A --value FFD022.b=0 --value FFF73E.w=60 --value FFF75C.b=0 \
          --value FFF72C.w=0 --value FFF72E.w=0700 --rand FFF74B.b=0-10:10 --seed 1770
done
fuzzb "$(base ScrollVertical)" ScrollVertical-t --sweep FFF704.w=FEF0-FF30 --value FFD00C.w=FE00 --value FFD022.b=2 \
      --value FFF73E.w=60 --value FFF72C.w=0 --value FFF72E.w=0700 --rand FFF706.w=0-FFFF \
      --rand FFF74B.b=0-10:10 --seed 1771                  # moving up 16 px to near -$100 (the wrap test), top limit 0
# BGScroll_Block1/2/3: positions (both signs of the change), the redraw bit, block phase.
for r in BGScroll_Block1 BGScroll_Block2 BGScroll_Block3; do
    fuzzb "$(base $r BGScroll_Block2)" "$r-r" --count 600 --rand FFF708.l=0-FFFFFFFF --rand FFF710.l=0-FFFFFFFF \
          --rand FFF718.l=0-FFFFFFFF --rand d4=0-FFFFFFFF --rand d6=0-6:2 --rand FFF74C.b=0-10:10 \
          --rand FFF74E.b=0-10:10 --rand FFF750.b=0-10:10 --rand FFF756.l=0-FFFFFFFF --seed $((1730 + ${r: -1}))
done
# Deform_GHZ: camera shift, camera, game mode (title), cloud autoscroll, background positions;
# sweeps of the camera Y (the bg Y limit) and of camera - bg2 X across the divs overflow.
DGF=(--rand FFF73A.w=0-FFFF --rand FFF700.w=0-FFFF --rand FFF704.w=0-FFFF --rand FFF600.b=4-C:4
     --rand FFA800.l=0-FFFFFFFF --rand FFA804.l=0-FFFFFFFF --rand FFA808.l=0-FFFFFFFF --rand FFF710.l=0-FFFFFFFF
     --rand FFF718.l=0-FFFFFFFF --rand FFF74E.b=0-10:10 --rand FFF750.b=0-10:10)
fuzzb "$(base Deform_GHZ)" Deform_GHZ-r --count 1000 "${DGF[@]}" --seed 1740
fuzzb "$(base Deform_GHZ)" Deform_GHZ-y --sweep FFF704.w=0-7FF:4 --value FFF600.b=C --seed 1741
fuzzb "$(base Deform_GHZ)" Deform_GHZ-d --sweep FFF700.w=33F0-3410 --value FFF710.w=0 --value FFF73A.w=0 --seed 1742
fuzzb "$(base Deform_GHZ)" Deform_GHZ-dn --sweep FFF700.w=CBF0-CC10 --value FFF710.w=0 --value FFF73A.w=0 --seed 1743
# DeformLayers: scrolling disabled, every zone (other zones' deformation and the level events
# run as original code), camera and Sonic.
fuzzb "$(base DeformLayers)" DeformLayers-r --count 1500 --rand FFF744.b=0-1 --rand FFFE10.b=0-6 --rand FFFE11.b=0-2 \
      --rand FFD008.w=0-FFFF --rand FFD00C.w=0-FFFF --rand FFF700.w=0-FFFF --rand FFF704.w=0-FFFF \
      --rand FFF73A.w=0-FFFF --rand FFF70C.w=0-FFFF --rand FFD022.b=0-FF --seed 1750
# HUD_Update: every update flag (ring flag $80: reset to __0), the values (large scores take
# the subtraction loops far), time, pause, lives, bonuses; the debug HUD (positions, sprite
# count); sweeps: time across 9:59:59 and every unit's limit, lives and rings, digit limits
# of score and bonuses (including values with more digits than the counter).
HF=(--rand FFFE1F.b=0-1 --rand FFFE1D.b=0-FF:7F --rand FFFE1E.b=0-1 --rand FFF63A.w=0-1 --rand FFFE1C.b=0-1
    --rand FFF7D6.b=0-1 --rand FFFE26.l=0-FFFFF --rand FFFE20.w=0-FFFF --rand FFFE22.l=0-00093B3B
    --rand FFFE12.b=0-FF --rand FFF7D2.w=0-FFFF --rand FFF7D4.w=0-FFFF)
fuzzb "$(base HUD_Update)" HUD_Update-r --count 1500 --value FFFFFA.w=0 "${HF[@]}" --seed 1780
fuzzb "$(base HUD_Update)" HUD_Update-rd --count 500 --value FFFFFA.w=1 --rand FFFE1D.b=0-FF:7F --rand FFFE1C.b=0-1 \
      --rand FFF7D6.b=0-1 --rand FFF700.w=0-FFFF --rand FFF704.w=0-FFFF --rand FFD008.w=0-FFFF --rand FFD00C.w=0-FFFF \
      --rand FFF62C.b=0-FF --rand FFFE20.w=0-FFFF --rand FFFE12.b=0-FF --seed 1781
T1=(--value FFFFFA.w=0 --value FFFE1E.b=1 --value FFF63A.w=0 --value FFFE1F.b=0 --value FFFE1D.b=0 --value FFFE1C.b=0 --value FFF7D6.b=0)
fuzzb "$(base HUD_Update)" HUD_Update-tc --sweep FFFE25.b=0-FF --value FFFE22.w=0009 --value FFFE24.b=3B "${T1[@]}" --seed 1782
fuzzb "$(base HUD_Update)" HUD_Update-ts --sweep FFFE24.b=0-FF --value FFFE22.w=0009 --value FFFE25.b=3B "${T1[@]}" --seed 1783
fuzzb "$(base HUD_Update)" HUD_Update-tm --sweep FFFE23.b=0-FF --value FFFE22.b=0 --value FFFE24.w=3B3B "${T1[@]}" --seed 1784
fuzzb "$(base HUD_Update)" HUD_Update-th --sweep FFFE22.b=0-FF --value FFFE23.b=9 --value FFFE24.w=3B3B "${T1[@]}" --seed 1785
fuzzb "$(base HUD_Update)" HUD_Update-tp --count 20 --value FFF63A.w=1 --value FFFE1E.b=1 --value FFFE22.l=00093B3B \
      --value FFFFFA.w=0 --seed 1786                    # time over while paused: nothing
fuzzb "$(base HUD_Update)" HUD_Update-li --sweep FFFE12.b=0-FF --value FFFE1C.b=1 --value FFFFFA.w=0 --value FFFE1E.b=0 \
      --value FFF7D6.b=0 --value FFFE1D.b=0 --value FFFE1F.b=0 --seed 1787
fuzzb "$(base HUD_Update)" HUD_Update-ri --sweep FFFE20.w=0-3FF --value FFFE1D.b=1 --value FFFFFA.w=0 --value FFFE1E.b=0 \
      --value FFFE1C.b=0 --value FFF7D6.b=0 --value FFFE1F.b=0 --seed 1788
i=0
for v in 0 1 9 A 63 64 3E7 3E8 270F 2710 1869F 186A0 F423F F4240 98967F 98967F0; do
    fuzzb "$(base HUD_Update)" "HUD_Update-sc$i" --count 1 --value FFFE26.l=$v --value FFFE1F.b=1 --value FFFFFA.w=0 \
          --value FFFE1E.b=0 --value FFF7D6.b=1 --value FFF7D2.w=$(printf %04X $((0x$v & 0xFFFF))) \
          --value FFF7D4.w=$(printf %04X $(((0x$v >> 4) & 0xFFFF))) --seed $((1790 + i))
    i=$((i + 1))
done
fuzzb "$(base Hud_Base)" Hud_Base-r --count 300 --rand FFFE12.b=0-FF --rand a6=0-FFFFFFFF --rand d0=0-FFFFFFFF --seed 1810
# Bridge and platforms: random Sonic around the captured objects (position, speed, status,
# routine, object control), the bridge's nudge and the log stood on, the camera; edge states
# (edge_states.py bridge / platform): both edges, every pixel of the landing window, every
# log, bridges of 0-16 logs with object RAM free / nearly full / full.
PF=(--rand FFD008.w=0-FFFF --rand FFD00C.w=0-FFFF --rand FFD012.w=0-FFFF --rand FFD022.b=0-FF
    --rand FFD024.b=0-8:2 --rand FFF7C8.b=0-FF --rand FFF700.w=0-FFFF --rand d1=0-FF --rand d3=0-3F)
i=0
for b in $(ls "$ST"/Bridge.*.nmds | awk 'NR % 50 == 1'); do
    fuzzb "$b" "Bridge-r$i" --count 100 "${PF[@]}" --rand "(a0+3E).b=0-40:4" --rand "(a0+3F).b=0-B" --seed $((1820 + i))
    i=$((i + 1))
done
for r in PlatformObject SlopeObject PlatformObject_CustomHeight; do
    b="$(base $r PlatformObject)"
    fuzzb "$b" "$r-r" --count 800 "${PF[@]}" --seed $((1840 + ${#r}))
    edge $r "$b" "$FZ"
done
edge Bridge "$(base Bridge)" "$FZ" "$ST"/Bridge.*.nmds
# Level drawing: every redraw flag byte and the camera positions LoadTilesAsYouMove reads
# (the VBlank copies), from captured bases in every zone (their own layouts and chunks; the
# zone picks the MZ / SBZ background paths); the title screen's flags and positions.
# The MZ / SBZ rows and columns index BG_ScrollBlockMap_* by the background Y: it must stay
# in the range those tables cover (MZ $200-$5FF, SBZ $000-$11F), or the original reads past
# them into code and faults (odd addresses) — the game never goes there.
DF=(--rand FFFF30.b=0-FF --rand FFFF32.b=0-FF --rand FFFF34.b=0-FF --rand FFFF36.b=0-FF
    --rand FFFF10.w=0-FFFF --rand FFFF14.w=0-FFFF --rand FFFF18.w=0-FFFF --rand FFFF1C.w=0-FFFF
    --rand FFFF20.w=0-FFFF --rand FFFF28.w=0-FFFF --rand d4=0-FFFFFFFF --rand d5=0-FFFFFFFF)
i=0
for b in $(ls "$ST"/LoadTilesAsYouMove.*.nmds | awk 'NR % 40 == 1'); do
    case $b in *.mz*) by=200-5FF;; *) by=0-11F;; esac
    fuzzb "$b" "LoadTilesAsYouMove-r$i" --count 60 "${DF[@]}" --rand FFF70C.w=$by --seed $((1860 + i))
    i=$((i + 1))
done
fuzzb "$ST/LoadTilesAsYouMove.sbza0000.nmds" LoadTilesAsYouMove-sbz --sweep FFFF34.b=0-FF \
      --rand FFF70C.w=0-11F --seed 1891                     # SBZ: every flag combination
fuzzb "$(base LoadTilesAsYouMove_BGOnly)" LoadTilesAsYouMove_BGOnly-sbz --sweep FFF758.b=0-FF --value FFFE10.b=5 \
      --rand FFF70C.w=0-11F --seed 1892
fuzzb "$(base LoadTilesAsYouMove_BGOnly)" LoadTilesAsYouMove_BGOnly-r --count 600 --rand FFF756.b=0-FF \
      --rand FFF758.b=0-FF --rand FFF708.w=0-FFFF --rand FFF70C.w=0-11F --rand FFF710.w=0-FFFF \
      --rand FFF714.w=0-FFFF --rand FFFE10.b=0-5 --rand d4=0-FFFFFFFF --rand d5=0-FFFFFFFF --seed 1890
# VBlank: every VBlank routine the game sets (0 = lag frame) from level and title bases,
# the water state, Sonic's graphics flag, the water line (deferred updates below 96), PAL,
# the generic timer; sweeps: the water line across 96, the lag frame's game mode and zone.
VBF=(--rand FFF62A.b=0-18:2 --rand FFF64E.b=0-1 --rand FFF767.b=0-1 --rand FFF625.b=0-FF --rand FFFFF8.b=0-FF
     --rand FFF614.w=0-3 --rand FFF600.b=0-8C:4 --rand FFFE10.b=0-5)
i=0
for b in $(ls "$ST"/VBlank.*.nmds | awk 'NR % 60 == 1'); do
    fuzzb "$b" "VBlank-r$i" --count 50 "${VBF[@]}" --seed $((1900 + i))
    i=$((i + 1))
done
fuzzb "$(base VBlank)" VBlank-hl --sweep FFF625.b=0-FF --value FFF62A.b=8 --rand FFF64E.b=0-1 --seed 1930
i=0
for gm in 04 0C 8C 10; do
    for z in 0 1; do
        fuzzb "$(base VBlank)" "VBlank-lag$i" --count 4 --value FFF62A.b=0 --value FFF600.b=$gm --value FFFE10.b=$z \
              --rand FFF64E.b=0-1 --rand FFFFF8.b=0-FF --seed $((1931 + i))
        i=$((i + 1))
    done
done
fuzzb "$(base VBlank_UpdateScreen)" VBlank_UpdateScreen-r --count 300 --rand FFF614.w=0-3 --rand FFFF30.b=0-FF \
      --rand FFFF32.b=0-FF --rand FFFE1D.b=0-1 --rand FFFE1F.b=0-1 --seed 1940
# Level loop. MoveSonicInDemo: demo mode (off, demo, ending), Start held, zone, special
# stage, credits page, demo position and timer. WaitForVBlank: VBlank already done (the
# wait itself: hybrid runs). PauseGame: game over (with and without pause), no pause and no
# Start (the pause loop waits: hybrid runs).
fuzzb "$(base MoveSonicInDemo)" MoveSonicInDemo-r --count 800 --rand FFFFF0.w=0-FFFF:7FFF --rand FFF604.b=0-FF \
      --rand FFFE10.b=0-5 --rand FFF600.b=8-10:4 --rand FFFFF4.w=1-8 --rand FFF790.w=0-3FE:2 --rand FFF792.b=0-2 \
      --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --rand d2=0-FFFFFFFF --seed 1950
fuzzb "$(base MoveSonicInDemo)" MoveSonicInDemo-t --sweep FFF792.b=0-FF --value FFFFF0.w=1 --seed 1951
fuzzb "$(base PauseGame)" WaitForVBlank-r --count 50 --value FFF62A.b=0 --rand d0=0-FFFFFFFF --seed 1952
fuzzb "$(base PauseGame)" PauseGame-r --count 300 --value FFFE12.b=0 --rand FFF63A.w=0-1 --rand FFF605.b=0-FF --seed 1953
fuzzb "$(base PauseGame)" PauseGame-r2 --count 300 --rand FFFE12.b=1-FF --value FFF63A.w=0 --rand FFF605.b=0-7F --seed 1954
# Level start. Decompressors: every compressed file of the ROM in its format (edge states);
# the PLC queue: every PLC list (AddPLC / NewPLC / QuickPLC), 0-16 slots taken, a queued
# entry for every Nemesis file (RunPLC), decompressions with 1-12 tiles left (ProcessPLC).
for r in "${DECOMP[@]}"; do edge "$r" "$(base "$r")" "$FZ" "$SYM"; done
for r in AddPLC NewPLC RunPLC; do edge "$r" "$(base "$r")" "$FZ" "$SYM"; done
for r in ProcessPLC_9Tiles ProcessPLC_3Tiles; do edge "$r" "$(base "$r")" "$FZ" "$SYM" "$ST/$r".*.nmds; done
for r in AddPLC NewPLC; do fuzzb "$(base "$r")" "$r-id" --sweep d0.w=0-1F --rand d1=0-FFFFFFFF --seed 1960; done
# No PLC list is empty; id $2B (outside the table) reads a negative size: the empty-list exit.
for r in AddPLC NewPLC; do fuzzb "$(base "$r")" "$r-empty" --count 4 --value d0.w=2B --rand d1=0-FFFFFFFF --seed 1963; done
fuzzb "$(base QuickPLC NewPLC)" QuickPLC-id --sweep d0.w=0-1F --rand d1=0-FFFFFFFF --seed 1961
fuzzb "$(base ClearPLC)" ClearPLC-r --count 50 --rand FFF680.l=0-FFFFFFFF --rand FFF6FC.l=0-FFFFFFFF --seed 1962
# Level data: every zone (and the ending, 6) and act; demo modes and credits pages (start
# positions), lampposts (Lamp_LoadInfo: random saved positions and bottom limit, bit 7);
# whole planes from random camera positions in every zone (MZ's and SBZ's background Y in
# the range their BG_ScrollBlockMap covers).
ZA=(--rand FFFE10.b=0-6 --rand FFFE11.b=0-3)
fuzzb "$(base LevelSizeLoad)" LevelSizeLoad-r --count 600 "${ZA[@]}" --rand FFFFF0.w=0-FFFF:7FFF --rand FFFFF4.w=1-8 \
      --rand FFFE30.b=0-FF:7F --rand FFFE31.b=0-FF --rand FFFE32.w=0-FFFF --rand FFFE34.w=0-FFFF --rand FFFE3E.w=0-FFFF \
      --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 1970
fuzzb "$(base LevelSizeLoad)" LevelSizeLoad-za --count 120 "${ZA[@]}" --value FFFE30.b=0 --value FFFFF0.w=0 --seed 1971
fuzzb "$(base LevelLayoutLoad)" LevelLayoutLoad-za --count 120 "${ZA[@]}" --seed 1972
fuzzb "$(base LevelDataLoad)" LevelDataLoad-za --count 120 "${ZA[@]}" --seed 1973
fuzzb "$(base ColIndexLoad)" ColIndexLoad-z --sweep FFFE10.b=0-6 --rand d0=0-FFFFFFFF --seed 1974
CAM=(--rand FFF700.w=0-1FFF --rand FFF704.w=0-7FF --rand FFF708.w=0-FFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF)
i=0
for z in 0:0-7FF 1:0-7FF 2:200-5FF 3:0-7FF 4:0-7FF 5:0-11F 6:0-7FF; do
    fuzzb "$(base LoadTilesFromStart)" "LoadTilesFromStart-z$i" --count 30 --value FFFE10.b=${z%%:*} --rand FFFE11.b=0-3 \
          "${CAM[@]}" --rand FFF70C.w=${z##*:} --seed $((1975 + i))
    i=$((i + 1))
done
# Palettes: every palette id; the fade steps on random palettes (edge_states.py fade: every
# start and size, LZ or not, colours one step from their target); the white fades (the
# special stage only) from the black fades' bases.
for r in PalLoad_Fade PalLoad PalLoad_Fade_Water PalLoad_Water; do
    fuzzb "$(base "$r" PalLoad_Fade)" "$r-id" --sweep d0.w=0-13 --rand d7=0-FFFFFFFF --seed 1991
done
edge FadeIn_FromBlack "$(base FadeIn_FromBlack)" "$FZ" 300 1992
edge FadeOut_ToBlack "$(base FadeOut_ToBlack)" "$FZ" 300 1993
edge WhiteIn_FromWhite "$(base FadeIn_FromBlack)" "$FZ" 300 1994
edge WhiteOut_ToWhite "$(base FadeOut_ToBlack)" "$FZ" 300 1995
# Title cards: every routine, positions on both sides of their targets and of the screen
# limits, the wait timer at 0-2, on / off screen; routine 0 in every zone and act, SBZ 3, FZ.
fuzzb "$(base TitleCard)" TitleCard-r --count 800 --rand "(a0+24).b=0-6:2" --rand "(a0+8).w=FE00-FFFF" \
      --rand "(a0+30).w=0-3FF" --rand "(a0+32).w=0-3FF" --rand "(a0+1E).w=0-2" --rand "(a0+1).b=0-FF" --seed 2000
fuzzb "$(base TitleCard)" TitleCard-x --sweep "(a0+8).w=1C0-240" --rand "(a0+24).b=2-6:2" --rand "(a0+30).w=1C0-240" \
      --rand "(a0+32).w=1C0-240" --rand "(a0+1E).w=0-1" --rand "(a0+1).b=0-FF" --seed 2001
fuzzb "$(base TitleCard)" TitleCard-z --count 100 --value "(a0+24).b=0" "${ZA[@]}" --seed 2002
fuzzb "$(base TitleCard)" TitleCard-sbz3 --count 4 --value "(a0+24).b=0" --value FFFE10.w=0103 --seed 2003
fuzzb "$(base TitleCard)" TitleCard-fz --count 4 --value "(a0+24).b=0" --value FFFE10.w=0502 --seed 2004
# Sega screen: the light scan at every (even: odd ones make the original read at odd
# addresses) position (and before its start), the fade-in at every
# step and delay; tile maps of every size from the captured sources.
fuzzb "$(base PalCycle_Sega)" PalCycle_Sega-scan --sweep FFF632.w=0-7E:2 --value FFF635.b=0 --rand d0=0-FFFFFFFF --seed 2010
fuzzb "$(base PalCycle_Sega)" PalCycle_Sega-neg --sweep FFF632.w=FFE0-FFFE:2 --value FFF635.b=0 --seed 2011
fuzzb "$(base PalCycle_Sega)" PalCycle_Sega-fade --sweep FFF632.w=0-30:2 --value FFF635.b=1 --rand FFF634.b=0-5 --seed 2012
fuzzb "$(base PalCycle_Sega)" PalCycle_Sega-fadeneg --sweep FFF632.w=FFF4-FFFE:2 --value FFF635.b=1 --rand FFF634.b=0-5 --seed 2014
fuzzb "$(base TilemapToVRAM)" TilemapToVRAM-r --count 200 --rand d1.w=0-27 --rand d2.w=0-1B --rand d3=0-FFFFFFFF --rand d4=0-FFFFFFFF --seed 2013
# Title screen objects: every routine, the delay and the rise across its stop, "PRESS
# START" / "TM" / the mask; the credits text on and off the title, with the hidden-credits
# cheat and every pad state. Level select: every line and sound, every pad byte, the repeat
# delay across 0 (the level select is only captured in the level-select zone runs: lz bases).
fuzzb "$(base TitleSonic)" TitleSonic-r --count 300 --rand "(a0+24).b=0-6:2" --rand "(a0+1F).b=0-FF" \
      --rand "(a0+A).w=80-140" --seed 2020
fuzzb "$(base TitleSonic)" TitleSonic-y --sweep "(a0+A).w=86-A6" --value "(a0+24).b=4" --seed 2021
fuzzb "$(base PSBTM)" PSBTM-r --count 100 --rand "(a0+24).b=0-4:2" --rand "(a0+1A).b=0-3" --seed 2022
fuzzb "$(base CreditsText)" CreditsText-r --count 300 --value "(a0+24).b=0" --rand FFF600.b=0-1C:4 \
      --rand FFFFE3.b=0-1 --rand FFF604.b=0-FF --rand FFFFF4.w=0-9 --seed 2023
fuzzb "$(base CreditsText)" CreditsText-cheat --count 20 --value "(a0+24).b=0" --value FFF600.b=4 \
      --value FFFFE3.b=1 --value FFF604.b=72 --seed 2024
fuzzb "$ST/LevSelControls.lz0000.nmds" LevSelControls-r --count 600 --rand FFF605.b=0-FF --rand FFF604.b=0-FF \
      --rand FFFF80.w=0-C --rand FFFF82.w=0-14 --rand FFFF84.w=0-4F --seed 2025
fuzzb "$ST/LevSelControls.lz0000.nmds" LevSelControls-edge --sweep FFFF82.w=0-14 --rand FFF605.b=0-F \
      --rand FFF604.b=0-F --value FFFF80.w=0 --rand FFFF84.w=0-4F --seed 2026
fuzzb "$ST/LevSelControls.lz0000.nmds" LevSelControls-wrapl --count 4 --value FFFF82.w=14 --value FFFF84.w=0 \
      --value FFF605.b=4 --rand FFF604.b=0-FF --value FFFF80.w=5 --seed 2029     # left from sound 0
fuzzb "$ST/LevSelControls.lz0000.nmds" LevSelControls-wrapr --count 4 --value FFFF82.w=14 --value FFFF84.w=4F \
      --value FFF605.b=8 --rand FFF604.b=0-FF --value FFFF80.w=5 --seed 2030     # right from the last sound
fuzzb "$ST/LevSelTextLoad.lz0000.nmds" LevSelTextLoad-r --sweep FFFF84.w=0-4F --value FFFF82.w=14 --seed 2027
fuzzb "$ST/LevSelTextLoad.lz0000.nmds" LevSelTextLoad-l --sweep FFFF82.w=0-14 --rand FFFF84.w=0-4F --seed 2028
# Destroyed badniks: the explosion's frames and timer (and object RAM full for the animal),
# the bomb explosion; the animal's routines (level ones; ending subtypes through Anml_Main),
# speeds, floor hits around the captured positions, the prison capsule (boss status, the
# frame-counter bit, the delay), offscreen; the points rising and stopping.
fuzzb "$(base ExplosionItem)" ExplosionItem-r --count 300 --rand "(a0+24).b=0-4:2" --rand "(a0+1E).b=0-8" \
      --rand "(a0+1A).b=0-4" --rand "(a0+3E).w=0-E:2" --seed 2040
edge ExplosionItem "$(base ExplosionItem)" "$FZ"
fuzzb "$(base ExplosionItem)" Explosion-r --count 100 --rand "(a0+24).b=0-2:2" --rand "(a0+1E).b=0-8" --rand "(a0+1A).b=0-4" --seed 2041
AN=(--rand "(a0+12).w=0-FFFF" --rand "(a0+C).w=0-FFFF" --rand "(a0+1).b=0-FF" --rand FFF7A7.b=0-1 --rand FFFE0F.b=0-FF
    --rand "(a0+30).b=0-9" --rand "(a0+32).w=0-FFFF" --rand "(a0+34).w=0-FFFF" --rand "(a0+36).w=0-2"
    --rand "(a0+1E).b=0-3" --rand "(a0+1A).b=0-3" --rand FFFE10.b=0-5)
fuzzb "$(base Animals)" Animals-r --count 1200 --rand "(a0+24).b=0-12:2" --value "(a0+28).b=0" "${AN[@]}" --seed 2042
fuzzb "$(base Animals)" Animals-end --count 200 --rand "(a0+24).b=4-6:2" --rand "(a0+28).b=A-14" --rand "(a0+8).w=0-FFFF" \
      --rand FFD008.w=0-FFFF --rand "(a0+1).b=0-FF" --rand "(a0+12).w=0-FFFF" --rand "(a0+34).w=0-FFFF" --seed 2043
edge Animals "$(base Animals)" "$FZ"
edge Animals-ground "$(base Animals)" "$FZ"                    # the ending's animals on the floor, near Sonic
fuzzb "$(base Animals)" Animals-endmain --count 100 --value "(a0+24).b=0" --rand "(a0+28).b=A-14" "${AN[@]}" --seed 2045
fuzzb "$(base Animals)" Animals-endrun --count 600 --rand "(a0+24).b=14-28:2" --rand "(a0+28).b=A-14" --rand "(a0+8).w=0-FFFF" \
      --rand "(a0+29).b=0-1" "${AN[@]}" --seed 2046
fuzzb "$(base Points)" Points-r --count 200 --rand "(a0+24).b=0-2:2" --rand "(a0+12).w=0-FFFF" --seed 2044
# GHZ's still objects: every scenery subtype, routine and camera distance (out of range);
# Sonic around the rock and the edge walls (edge_states.py around: positions, speeds, air,
# pushing, cosmetic walls, locked controls, dying, debug); the waterfall's 64-frame period.
fuzzb "$(base Scenery)" Scenery-r --count 200 --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3" \
      --rand "(a0+8).w=0-FFFF" --rand FFF700.w=0-FFFF --seed 2050
edge PurpleRock "$(base PurpleRock)" "$FZ" 400 2051
fuzzb "$(base PurpleRock)" PurpleRock-r --count 100 --rand "(a0+24).b=0-2:2" --rand "(a0+8).w=0-FFFF" --rand FFF700.w=0-FFFF --seed 2052
fuzzb "$(base WaterSound)" WaterSound-r --sweep FFFE0F.b=0-FF --rand "(a0+24).b=0-2:2" --rand "(a0+8).w=0-FFFF" --rand FFF700.w=0-FFFF --seed 2053
edge EdgeWalls "$(base EdgeWalls)" "$FZ" 600 2054
# Platforms: every type (moving, falling, rising on a switch) and routine, the nudge, the
# delays across 0, Sonic on it or not, the motion variables, the level bottom.
PL=(--rand "(a0+28).b=0-C" --rand "(a0+38).b=0-40:4" --rand "(a0+3A).w=0-3" --rand "(a0+22).b=0-8:8"
    --rand "(a0+26).b=0-FF" --rand FFFE6C.b=0-FF --rand FFFE78.b=0-FF --rand FFF7E0.l=0-1010101
    --rand "(a0+12).w=0-FFFF" --rand FFF72E.w=0-FFFF --rand "(a0+2C).w=0-FFFF" --rand "(a0+34).w=0-FFFF")
fuzzb "$(base BasicPlatform)" BasicPlatform-r --count 1200 --rand "(a0+24).b=0-8:2" "${PL[@]}" --seed 2056
fuzzb "$(base BasicPlatform)" BasicPlatform-slz --count 40 --value "(a0+24).b=0" --rand FFFE10.b=0-5 --rand "(a0+28).b=0-C" --seed 2058
fuzzb "$(base BasicPlatform)" BasicPlatform-switch --count 300 --rand "(a0+28).b=7-F7:10" --value "(a0+3A).w=0" --rand "(a0+24).b=2-4:2" \
      --rand FFF7E0.l=0-FFFFFFFF --rand FFF7E4.l=0-FFFFFFFF --rand FFF7E8.l=0-FFFFFFFF --rand FFF7EC.l=0-FFFFFFFF --seed 2059
fuzzb "$(base BasicPlatform)" BasicPlatform-rise --sweep "(a0+2C).w=1FE-206:2" --value "(a0+34).w=400" --value "(a0+28).b=8" \
      --value "(a0+24).b=2" --seed 2061   # the rising platform reaching 512 px up
edge CollapseLedge "$(base CollapseLedge)" "$FZ" 800 2057   # routines, delays, flag, Sonic on the slope
edge Lamppost "$(base Lamppost)" "$FZ" 800 2058   # touched or not, old / new numbers, twirl
fuzzb "$(base LevelSizeLoad)" Lamp_LoadInfo-r --count 300 --rand FFFE31.b=0-FF --rand FFFE32.w=0-FFFF --rand FFFE34.w=0-FFFF       --rand FFFE38.l=0-FFFFFFFF --rand FFFE3E.w=0-FFFF --rand FFFE40.l=0-FFFFFFFF --rand FFFE50.l=0-FFFFFFFF       --rand FFFE54.b=0-FF --rand FFFE10.b=0-5 --rand FFFE30.b=0-FF --seed 2059   # bit 7 of the lamp number too
fuzzb "$(base ShieldItem)" ShieldItem-r --count 400 --rand "(a0+24).b=0-4:2" --rand "(a0+1C).b=0-4" --rand FFFE2C.b=0-1       --rand FFFE2D.b=0-1 --rand FFF7A8.w=0-FC:4 --rand "(a0+30).b=0-18:4" --seed 2060   # shield, the four stars' trail
SG=(--rand FFD008.w=0-FFFF --rand "(a0+8).w=0-FFFF" --rand FFF72A.w=0-FFFF --rand FFFE08.w=0-1 --rand FFD022.b=0-FF
    --rand FFD000.b=0-1 --rand FFD5C0.b=0-1 --rand FFFE23.b=0-FF --rand FFFE24.b=0-FF --rand FFFE20.w=0-FFFF)
fuzzb "$(base Signpost)" Signpost-r --count 800 --rand "(a0+24).b=0-8:2" --rand "(a0+30).w=0-3" --rand "(a0+32).w=0-1" \
      --rand "(a0+34).b=0-FF" --rand "(a0+1C).b=0-3" "${SG[@]}" --seed 2072
fuzzb "$(base Signpost)" Signpost-near --count 300 --value "(a0+24).b=2" --rand "(a0+8).w=1000-1010" --rand FFD008.w=FF0-1030 --seed 2073
fuzzb "$(base Signpost)" Signpost-right --sweep FFD008.w=1124-112C --value "(a0+24).b=6" --value FFF72A.w=1000 --value FFFE08.w=0 \
      --value FFD000.b=1 --rand FFD022.b=0-2:2 --seed 2082   # past the right side (limit + 320 - 24)
fuzzb "$(base GotThroughAct)" GotThroughAct-r --count 600 --rand FFD5C0.b=0-1 --rand FFFE23.b=0-FF --rand FFFE24.b=0-FF \
      --rand FFFE20.w=0-FFFF --rand FFF72A.w=0-FFFF --seed 2074
fuzzb "$(base GotThroughAct)" GotThroughAct-time --sweep FFFE24.b=0-3B --value FFD5C0.b=0 --rand FFFE23.b=0-6 --seed 2075
GC=(--rand "(a0+8).w=0-FFFF" --rand "(a0+30).w=0-FFFF" --rand "(a0+32).w=0-FFFF" --rand "(a0+1A).b=0-6" --rand "(a0+1E).w=0-3"
    --rand FFD724.b=0-E:2 --rand FFF7D2.w=0-14:A --rand FFF7D4.w=0-14:A --rand FFFE0F.b=0-FF --rand FFF680.l=0-1)
fuzzb "$(base GotThroughCard)" GotThroughCard-r --count 1000 --rand "(a0+24).b=0-10:2" "${GC[@]}" \
      --rand FFFE10.w=0-501 --rand FFF72A.w=20F0-2100:2 --rand FFF7CD.b=0-1 --seed 2076
fuzzb "$(base GotThroughCard)" GotThroughCard-next --count 400 --value "(a0+24).b=A" --rand FFFE10.b=0-7 --rand FFFE11.b=0-3 \
      --rand FFF7CD.b=0-1 --seed 2077   # LevelOrder: every zone and act
fuzzb "$(base GotThroughCard)" GotThroughCard-sbz2 --count 200 --value FFFE10.w=501 --rand "(a0+24).b=2-10:2" "${GC[@]}" --seed 2078
fuzzb "$(base GotThroughCard)" GotThroughCard-there --count 60 --value "(a0+24).b=2" --value "(a0+8).w=120" --value "(a0+30).w=120" \
      --rand "(a0+1A).b=3-5" --rand FFD724.b=C-E:2 --seed 2079   # at the target: wait, or the SBZ2 cutscene
fuzzb "$(base GotThroughCard)" GotThroughCard-out --count 40 --value "(a0+24).b=E" --value "(a0+8).w=120" --value "(a0+32).w=120" \
      --rand "(a0+1A).b=3-5" --seed 2080   # SBZ2: the cards gone, the ring bonus starts the cutscene
fuzzb "$(base GotThroughCard)" GotThroughCard-done --count 20 --value "(a0+24).b=6" --value FFF7D2.w=0 --value FFF7D4.w=0 \
      --rand FFFE10.w=500-502 --seed 2081   # counted: SBZ2 waits for the cutscene
SW=(--rand FFD008.w=0-FFFF --rand FFD00C.w=0-FFFF --rand FFD022.b=0-FF --rand FFFE78.b=0-FF --rand "(a0+22).b=0-1"
    --rand "(a0+1A).b=0-1" --rand FFF700.w=0-FFFF)
fuzzb "$(base SwingingPlatform)" SwingingPlatform-r --count 600 --rand "(a0+24).b=2-C:2" "${SW[@]}" --seed 2083
fuzzb "$(base SwingingPlatform)" SwingingPlatform-new --count 400 --value "(a0+24).b=0" --rand "(a0+28).b=0-1F" --rand FFFE10.b=0-5 \
      "${SW[@]}" --seed 2084   # chains of 0-15 links, the giant ball, SLZ, SBZ
edge SwingingPlatform "$(base SwingingPlatform)" "$FZ" 800 2085   # Sonic around it, on it
fuzzb "$(base GiantRing)" GiantRing-r --count 600 --rand "(a0+24).b=0-6:2" --rand "(a0+1).b=0-FF" --rand FFFE57.b=4-6 \
      --rand FFFE20.w=30-34 --rand FFD008.w=0-FFFF --rand FFFEC3.b=0-3 --rand FFF700.w=0-FFFF --seed 2086
fuzzb "$(base RingFlash GiantRing)" RingFlash-r --count 600 --rand "(a0+24).b=0-4:2" --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=0-9" \
      --rand "(a0+3C).l=FFFFD800-FFFFEFC0:40" --rand FFF700.w=0-FFFF --rand FFFE2D.b=0-1 --seed 2087
edge HiddenBonus "$(base HiddenBonus)" "$FZ" 600 2088   # touched or not
edge SmashWall "$(base SmashWall)" "$FZ" 800 2089       # rolled into, too slow, from either side
fuzzb "$(base SmashObject SmashWall)" SmashObject-r --count 300 --rand d1=0-7 --rand d2=0-FF --rand "(a0+1A).b=0-1" --value a4=D904 --rand FFD800.b=0-1 --rand FFD840.b=0-1 --seed 2090
DL=(--rand FFF700.w=0-2A00 --rand FFF704.w=0-600 --rand FFF726.w=0-600:10 --rand FFF72E.w=0-600:2 --rand FFD022.b=0-2:2)
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-r --count 1500 --value FFFE10.b=0 --rand FFFE11.b=0-2 \
      --rand FFF742.b=0-4:2 "${DL[@]}" --seed 2093   # Green Hill's three acts, the boss arena
for act in 0 1 2; do
    fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-x$act --sweep FFF700.w=0-2A00:10 --value FFFE10.b=0 --value FFFE11.b=$act \
          --value FFF742.b=0 --rand FFF704.w=270-290 --seed $((2094 + act * 1000))   # every camera X step in each act
done
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-btm --count 600 --value FFFE10.b=0 --rand FFFE11.b=0-1 \
      --rand FFF72E.w=2F0-410 --rand FFF704.w=2E0-410 --rand FFD022.b=0-2:2 --seed 2095   # the bottom limit easing
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-zones --count 2000 --rand FFFE10.b=1-6 --rand FFFE11.b=0-2 \
      --rand FFF742.b=0-4:2 "${DL[@]}" --rand FFF7EF.b=0-1 --rand FFF7E0.l=0-1010101 --seed 2096   # the other zones (original code)
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-mz1 --count 300 --value FFFE10.w=200 --rand FFF742.b=0-A:2 "${DL[@]}" --seed 2097
# Marble Zone's events: every stage and camera threshold of act 1 (top limit around its
# targets), act 2's end, act 3's boss spawn.
MZL=(--rand FFF726.w=0-600:10 --rand FFF72E.w=0-600:2 --rand FFD022.b=0-2:2 --rand FFF72C.w=33C-504:2)
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-mz1r --count 1500 --value FFFE10.w=200 --rand FFF742.b=0-6:2 \
      --rand FFF700.w=600-1500 --rand FFF704.w=300-580 "${MZL[@]}" --seed 2306
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-mz1x --sweep FFF700.w=0-1500:8 --value FFFE10.w=200 --rand FFF742.b=0-6:2 \
      --rand FFF704.w=330-510 "${MZL[@]}" --seed 2307
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-mz1t --count 400 --value FFFE10.w=200 --value FFF742.b=6 \
      --rand FFF72C.w=33E-342 --rand FFF700.w=B70-B90 --rand FFF704.w=4F0-510 --seed 2308
for st in 0 2 4 6; do   # act 1: one pixel around each threshold, in every stage
    for x in 700 A90 B80 D00 E00 E70 1430; do
        fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-mz1s$st$x" --sweep "FFF700.w=$(printf %X $((0x$x - 2)))-$(printf %X $((0x$x + 2)))" \
              --value FFFE10.w=200 --value FFF742.b=$st --rand FFF704.w=330-510 --rand FFF72C.w=33E-502:2 --seed 2320
    done
    for y in 340 370 500; do
        fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-mz1y$st$y" --sweep "FFF704.w=$(printf %X $((0x$y - 2)))-$(printf %X $((0x$y + 2)))" \
              --value FFFE10.w=200 --value FFF742.b=$st --rand FFF700.w=600-1500 --seed 2321
    done
done
for st in 4 6; do   # REV01's $B80 checks below the middle
    fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-mz1b$st" --sweep FFF700.w=B7E-B82 --value FFFE10.w=200 --value FFF742.b=$st \
          --rand FFF704.w=500-520 --rand FFF72C.w=33E-502:2 --seed 2322
done
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-mz2 --sweep FFF700.w=1600-1800:4 --value FFFE10.w=201 "${MZL[@]}" --seed 2309
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-mz3 --count 600 --value FFFE10.w=202 --rand FFF742.b=0-2:2 \
      --rand FFF700.w=1550-1800 "${MZL[@]}" --seed 2310
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-sbz2 --count 300 --value FFFE10.w=501 --rand FFF742.b=0-6:2 "${DL[@]}" \
      --rand FFD00C.w=0-40 --seed 2098
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-fz --count 300 --value FFFE10.w=502 --rand FFF742.b=0-8:2 "${DL[@]}" \
      --rand FFD00C.w=0-40 --seed 2099   # SBZ 3's move to FZ: Sonic at the top
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-sbz3 --count 200 --value FFFE10.w=103 --rand FFF700.w=C00-E00 \
      --rand FFD00C.w=0-30 --seed 2100   # SBZ 3 (LZ act 4) into FZ
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-syz --count 400 --value FFFE10.b=4 --rand FFFE11.b=1-2 --rand FFF742.b=0-4:2 \
      --rand FFF700.w=2500-2D00 --rand FFD00C.w=4C0-4E0 --seed 2101   # SYZ 2's bottom, SYZ 3's boss arena
# One pixel around SYZ's thresholds: act 2's camera $25A0 and Sonic $4D0, act 3's $2AC0 / $2C00.
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-syz2x --sweep FFF700.w=259E-25A2 --value FFFE10.w=401 \
      --rand FFD00C.w=4CE-4D2 "${MZL[@]}" --seed 2444
fuzzb "$(base DynamicLevelEvents)" DynamicLevelEvents-syz2y --sweep FFD00C.w=4CE-4D2 --value FFFE10.w=401 \
      --rand FFF700.w=25A0-2700 --seed 2445
for st in 0 2 4; do
    fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-syz3s$st" --sweep FFF700.w=2ABE-2AC2 --value FFFE10.w=402 \
          --value FFF742.b=$st "${MZL[@]}" --seed 2446
    fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-syz3b$st" --sweep FFF700.w=2BFE-2C02 --value FFFE10.w=402 \
          --value FFF742.b=$st "${MZL[@]}" --seed 2447
done
for x in 1880 2000; do   # Scrap Brain: one pixel around every threshold, in every step
    fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-sbz1$x" --sweep "FFF700.w=$(printf %X $((0x$x - 2)))-$(printf %X $((0x$x + 2)))" \
          --value FFFE10.w=500 "${MZL[@]}" --seed 2560
done
for st in 0 2 4 6; do
    for x in 1800 1E00 1EB0 1F60 2050; do
        fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-sbz2$st$x" --sweep "FFF700.w=$(printf %X $((0x$x - 2)))-$(printf %X $((0x$x + 2)))" \
              --value FFFE10.w=501 --value FFF742.b=$st "${MZL[@]}" --seed 2561
    done
done
for st in 0 2 4 6 8; do
    for x in 2148 2300 2450; do
        fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-fz$st$x" --sweep "FFF700.w=$(printf %X $((0x$x - 2)))-$(printf %X $((0x$x + 2)))" \
              --value FFFE10.w=502 --value FFF742.b=$st "${MZL[@]}" --seed 2562
    done
done
for st in 0 2 4; do   # SLZ 3: one pixel around $1E70 (the bottom limit) and $2000 (the boss)
    fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-slz3s$st" --sweep FFF700.w=1E6E-1E72 --value FFFE10.w=302 \
          --value FFF742.b=$st "${MZL[@]}" --seed 2454
    fuzzb "$(base DynamicLevelEvents)" "DynamicLevelEvents-slz3b$st" --sweep FFF700.w=1FFE-2002 --value FFFE10.w=302 \
          --value FFF742.b=$st "${MZL[@]}" --seed 2455
done
fuzzb "$(base VDPSetupGame)" VDPSetupGame-r --count 50 --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --rand d7=0-FFFFFFFF \
      --rand FFF60C.w=0-FFFF --seed 2102
fuzzb "$(base JoypadInit)" JoypadInit-r --count 20 --rand d0=0-FFFFFFFF --seed 2103
SN=(--rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --rand d2=0-FFFFFFFF --rand d6=0-FFFFFFFF)
TRK=(--rand a5=FFFFF040-FFFFF3A0:30 --rand "(a5+0).b=0-FF" --rand "(a5+1).b=0-FF" --rand "(a5+12).b=0-2" --rand "(a5+13).b=0-2")
# The driver: sound IDs the game has (FixBugs = 0 takes $94-$9F and $D1-$DF as sounds too,
# with pointers past the tables), driver flags in their ranges.
SD=(--rand FFF001.b=1-2 --rand FFF004.b=0-2 --rand FFF006.b=0-1 --rand FFF024.b=0-1 --rand FFF025.b=0-1
    --rand FFF026.b=0-2 --rand FFF02A.b=0-1 --rand FFF02B.b=0-1 --rand FFF02C.b=0-1 --rand FFF000.b=0-7F)
fuzzb "$(base UpdateMusic)" UpdateMusic-music --count 400 --rand FFF009.b=81-93 "${SD[@]}" --seed 2130
fuzzb "$(base UpdateMusic)" UpdateMusic-sfx --count 600 --rand FFF009.b=A0-CF "${SD[@]}" --seed 2131
fuzzb "$(base UpdateMusic)" UpdateMusic-special --count 100 --value FFF009.b=D0 "${SD[@]}" --seed 2132
fuzzb "$(base UpdateMusic)" UpdateMusic-cmd --count 200 --rand FFF009.b=E0-E4 "${SD[@]}" --seed 2133
fuzzb "$(base UpdateMusic)" UpdateMusic-queue --count 400 --value FFF009.b=80 --rand FFF00A.b=81-93 --rand FFF00B.b=A0-CF \
      --rand FFF00C.b=A0-CF "${SD[@]}" --seed 2134
fuzzb "$(base UpdateMusic)" UpdateMusic-pause --count 60 --rand FFF003.b=0-2 --value FFF009.b=80 --seed 2135
fuzzb "$(base UpdateMusic)" UpdateMusic-unpause --count 30 --value FFF003.b=80 --value FFF009.b=80 --seed 2136
fuzzb "$(base UpdateMusic)" UpdateMusic-1up --count 200 --value FFF009.b=88 --rand FFF027.b=0-1 --seed 2137
fuzzb "$(base SendVoiceTL)" SendVoiceTL-r --count 300 --rand "(a5+9).b=0-7F" --rand "(a5+1F).b=0-FF" --rand "(a5+B).b=0-3" \
      --rand "(a5+0).b=80-84:4" --rand FFF00E.b=0-80:40 --seed 2144   # loud: TL overflows are skipped
fuzzb "$(base Sound_PlaySFX)" Sound_PlaySFX-r --count 300 --rand d7=A0-CF --rand FFF027.b=0-1 --rand FFF004.b=0-1 \
      --rand FFF024.b=0-1 --rand FFF02B.b=0-1 --rand FFF02C.b=0-80:80 --seed 2141
fuzzb "$(base Sound_PlaySFX)" Sound_PlaySFX-push --count 40 --value d7=A7 --rand FFF02C.b=0-80:80 --value FFF027.b=0 \
      --value FFF004.b=0 --value FFF024.b=0 --seed 2142
fuzzb "$(base Sound_PlaySpecial)" Sound_PlaySpecial-r --count 100 --value d7=D0 --rand FFF250.b=0-80:80 --rand FFF310.b=0-80:80 \
      --rand FFF027.b=0-1 --rand FFF004.b=0-1 --rand FFF024.b=0-1 --seed 2143   # SFX on FM 4 / PSG 3 already
for r in StopSFX StopSpecialSFX PauseMusic DoFadeOut DoFadeIn SpeedUpMusic SlowDownMusic FadeOutMusic TempoWait \
         StopAllSound InitMusicPlayback; do
    edge $r "$(base FMNoteOff)" "$FZ"                            # inside the driver (Z80 stopped): tracks playing
done
for r in FMSilenceAll FMNoteOn FMNoteOff SendFMNoteOff WriteFMIorIIMain WriteFMIorII WriteFMI WriteFMII SetPSGVolume PSGSendVolume VolEnvHold PSGNoteOff SendPSGNoteOff PSGSilenceAll; do
    fuzzb "$(base $r)" $r-r --count 300 "${SN[@]}" "${TRK[@]}" --rand "(a5+C).b=0-FF" --seed $((2110 + ${#r}))
done
LZS="$ST/PalCycle_LZ.lz0000.nmds"
fuzzb "$LZS" PalCycle_LZ-r --count 400 --rand FFF634.w=0-2 --rand FFF632.w=0-FFFF --rand FFFE04.w=0-FFFF \
      --rand FFF650.w=0-FFFF --rand FFF7C0.b=0-1 --rand FFFE11.b=0-3 --seed 2160
fuzzb "$ST/Deform_LZ.lz0000.nmds" Deform_LZ-neg --count 100 --rand FFF73A.w=FFF0-FFFF --rand FFF73C.w=FFF0-FFFF \
      --rand FFF708.l=0-FFFFFFFF --rand FFF70C.l=0-7FFFFFF --rand FFF646.w=0-800 --rand FFF704.w=0-800 --seed 2166
fuzzb "$ST/Deform_LZ.lz0000.nmds" Deform_LZ-r --count 400 --rand FFF73A.w=0-10 --rand FFF73C.w=0-10 \
      --rand FFF708.l=0-FFFFFFFF --rand FFF70C.l=0-7FFFFFF --rand FFF7D8.w=0-FFFF --rand FFF646.w=0-800 \
      --rand FFF704.w=0-800 --rand FFF700.w=0-2000 --rand FFF74C.w=0-FFFF --seed 2161
fuzzb "$ST/Deform_LZ.lz0000.nmds" BGScroll_XY-r --count 300 --rand d4=0-FFFFFFFF --rand d5=0-FFFFFFFF \
      --rand FFF708.l=0-FFFFFFFF --rand FFF70C.l=0-FFFFFFFF --rand FFF74C.w=0-FFFF --seed 2162
fuzzb "$ST/Deform_LZ.lz0000.nmds" BGScroll_YRelative-r --count 200 --rand d5=0-FFFFFFFF --rand FFF70C.l=0-FFFFFFFF \
      --rand FFF74D.b=0-FF --seed 2163
# The redraw flags: the block bytes as the game keeps them (0 or $10), so a move across
# a 16-pixel boundary sets them (left / up: bits 2 and 0 of v_bg1_scroll_flags).
# Marble Zone: the deformation (camera shifts either way, any camera position: divs.w
# overflows too), the background's Y around 456, BGScroll_X's first partial block.
MZD=(--rand FFF700.w=0-FFFF --rand FFF704.w=0-800 --rand FFF708.l=0-FFFFFFFF --rand FFF70C.l=0-7FFFFFF
     --rand FFF710.l=0-FFFFFFFF --rand FFF718.l=0-FFFFFFFF --rand FFF74C.l=0-FFFFFFFF)
fuzzb "$ST/Deform_MZ.mz0000.nmds" Deform_MZ-r --count 300 --rand FFF73A.w=0-10 "${MZD[@]}" --seed 2301
fuzzb "$ST/Deform_MZ.mz0000.nmds" Deform_MZ-rn --count 300 --rand FFF73A.w=FFF0-FFFF "${MZD[@]}" --seed 2302
fuzzb "$ST/Deform_MZ.mz0000.nmds" Deform_MZ-y --sweep FFF704.w=1B0-3D0:7 --seed 2303
fuzzb "$ST/BGScroll_X.mz0000.nmds" BGScroll_X-r --count 300 --rand d2=0-FFFFFFFF --rand FFF700.w=0-FFFF \
      --rand a2=FFFFA800-FFFFA840:2 --seed 2304
fuzzb "$ST/BGScroll_YAbsolute.mz0000.nmds" BGScroll_YAbsolute-r --count 300 --rand d0=0-FFFFFFFF --rand FFF70C.w=0-FFFF \
      --rand FFF74D.b=0-10:10 --seed 2305
# Spring Yard: the deformation (camera shifts either way, any camera position), the
# background's Y redraw flags (BGScroll_Y), the palette cycle's timer and step.
SYD=(--rand FFF700.w=0-FFFF --rand FFF704.w=0-800 --rand FFF708.l=0-FFFFFFFF --rand FFF70C.l=0-7FFFFFF --rand FFF74C.l=0-FFFFFFFF)
fuzzb "$ST/Deform_SYZ.syz0000.nmds" Deform_SYZ-r --count 300 --rand FFF73C.w=0-10 "${SYD[@]}" --seed 2440
fuzzb "$ST/Deform_SYZ.syz0000.nmds" Deform_SYZ-rn --count 300 --rand FFF73C.w=FFF0-FFFF "${SYD[@]}" --seed 2441
fuzzb "$ST/BGScroll_Y.syz0000.nmds" BGScroll_Y-r --count 300 --rand d5=0-FFFFFFFF --rand FFF70C.l=0-FFFFFFFF \
      --rand FFF74D.b=0-10:10 --seed 2442
fuzzb "$ST/PalCycle_SYZ.syz0000.nmds" PalCycle_SYZ-r --count 200 --rand FFF634.w=0-2 --rand FFF632.w=0-FFFF --seed 2443
# Star Light: the deformation (either camera shift, any camera position), the palette cycle.
fuzzb "$ST/Deform_SLZ.slz0000.nmds" Deform_SLZ-r --count 300 --rand FFF73C.w=0-10 "${SYD[@]}" --seed 2450
fuzzb "$ST/Deform_SLZ.slz0000.nmds" Deform_SLZ-rn --count 300 --rand FFF73C.w=FFF0-FFFF "${SYD[@]}" --seed 2451
fuzzb "$ST/PalCycle_SLZ.slz0000.nmds" PalCycle_SLZ-r --count 200 --rand FFF634.w=0-2 --rand FFF632.w=0-7 --seed 2452
fuzzb "$(base Sonic_ChkRoll)" Sonic_ChkRoll-r --count 300 --rand "(a0+22).b=0-FF" --rand "(a0+14).w=0-1" \
      --rand "(a0+C).w=0-7FF" --seed 2453   # already rolling or not; no speed (GHZ's tunnels)
# Scrap Brain: act 1's three layers and act 2's plane (either camera shift, any position; the
# block bytes just past a 16 px boundary), the palette scripts and conveyors, the smoke art.
SBD=(--rand FFF700.w=0-FFFF --rand FFF704.w=0-800 --rand FFF708.l=0-FFFFFFFF --rand FFF70C.l=0-7FFFFFF
     --rand FFF710.l=0-FFFFFFFF --rand FFF718.l=0-FFFFFFFF --rand FFF74C.l=0-FFFFFFFF --rand FFF750.w=0-FFFF)
for t in sbza sbzb; do
    fuzzb "$ST/Deform_SBZ.${t}0000.nmds" Deform_SBZ-r$t --count 300 --rand FFF73A.w=0-10 --rand FFF73C.w=0-10 "${SBD[@]}" --seed 2520
    fuzzb "$ST/Deform_SBZ.${t}0000.nmds" Deform_SBZ-rn$t --count 300 --rand FFF73A.w=FFF0-FFFF --rand FFF73C.w=FFF0-FFFF "${SBD[@]}" --seed 2530
    fuzzb "$ST/PalCycle_SBZ.${t}0000.nmds" PalCycle_SBZ-r$t --count 300 --rand FFF634.w=0-2 --rand FFF632.w=0-FFFF \
          --rand FFF7C0.b=0-1 --rand FFF650.l=0-FFFFFFFF --rand FFF654.l=0-FFFFFFFF --seed 2540
done
fuzzb "$ST/Deform_SBZ.sbza0000.nmds" Deform_SBZ-blk --count 200 --rand FFF73A.w=FFF0-FFFF --value FFF718.l=200000 \
      --value FFF710.l=200000 --value FFF708.l=200000 --rand FFF74C.b=0-10:10 --rand FFF74E.b=0-10:10 --rand FFF750.b=0-10:10 --seed 2535
fuzzb "$(base AnimateLevelGfx)" AnimateLevelGfx-sbz --count 600 --value FFF63A.w=0 --value FFFE10.b=5 --rand FFF7B0.b=0-8 \
      --rand FFF7B1.b=0-1 --rand FFF7B2.b=0-8 --rand FFF7B3.b=0-1 --rand FFF7B4.b=0-2 --rand FFF7B5.b=0-2 --seed 2563   # the smoke puffs
fuzzb "$ST/Deform_LZ.lz0000.nmds" BGScroll_XY-blk --count 300 --rand d4=FFF00000-FFFFFFFF --rand d5=FFF00000-FFFFFFFF \
      --rand FFF708.l=0-FFFFFFFF --rand FFF70C.l=0-FFFFFFFF --rand FFF74C.b=0-10:10 --rand FFF74D.b=0-10:10 --seed 2167
fuzzb "$ST/Deform_LZ.lz0000.nmds" BGScroll_YRelative-blk --count 300 --rand d5=0-FFFFFFFF --rand FFF70C.l=0-FFFFFFFF \
      --rand FFF74D.b=0-10:10 --seed 2168
fuzzb "$ST/HBlank.lz0000.nmds" HBlank-r --count 200 --rand FFF644.w=0-1 --rand FFF64F.b=0-1 --seed 2164
fuzzb "$ST/PalCycle_LZ.lz0000.nmds" ResumeMusic-r --count 200 --rand FFFE14.w=0-1E --rand FFFE10.w=100-103 \
      --rand FFFE2D.b=0-1 --rand FFF7AA.b=0-1 --seed 2165
edge LZWaterFeatures "$ST/LZWaterFeatures.lz0000.nmds" "$FZ"   # LZ's water, tunnels, slides in every act
fuzzb "$ST/LZWaterFeatures.lz0000.nmds" LZWaterFeatures-lz1end --count 40 --value FFFE10.w=100 --value FFF64D.b=0 \
      --rand FFF700.w=1370-1400 --value FFF648.w=3A8 --rand FFD00C.w=200-300 --value FFD024.b=2 --value FFF744.b=0 --seed 2151
LZB=(--value FFD024.b=2 --value FFF744.b=0 --value FFFE08.w=0 --value FFD022.b=2)
fuzzb "$ST/LZWaterFeatures.lz0000.nmds" LZWaterFeatures-lz3r4 --sweep FFF700.w=1DF0-1E10 --value FFFE10.w=102 \
      --value FFF64D.b=4 "${LZB[@]}" --seed 2152   # LZ 3's last water target ($1E00, FixBugs = 0)
fuzzb "$ST/LZWaterFeatures.lz0000.nmds" LZWaterFeatures-lz3r1 --sweep FFF700.w=1760-1780 --value FFFE10.w=102 \
      --value FFF64D.b=1 --value FFF64A.w=508 "${LZB[@]}" --seed 2153
fuzzb "$ST/LZWaterFeatures.lz0000.nmds" LZWaterFeatures-hline --sweep FFF648.w=1D0-1F0 --value FFF704.w=0 \
      --value FFFE60.b=0 --value FFFE10.w=101 --value FFD024.b=6 --seed 2154   # the HBlank line's 223 clamp
fuzzb "$(base AddPoints)" AddPoints-r --count 600 --rand d0=0-3E8 --rand FFFE26.l=F4200-F4240 --rand FFFFC0.l=F4200-F4240 \
      --rand FFFFF8.b=0-FF --seed 2091   # the cap and the extra life
fuzzb "$(base AddPoints)" AddPoints-big --count 300 --rand d0=0-FFFFFFFF --rand FFFE26.l=0-FFFFFFFF --rand FFFFC0.l=0-FFFFFFFF \
      --rand FFFFF8.b=0-FF --seed 2092
fuzzb "$(base AnimateLevelGfx)" AnimateLevelGfx-r --count 600 --rand FFF63A.w=0-1 --rand FFFE10.b=0-6 \
      --rand FFF7BE.w=0-C40:1C0 --rand FFF7B0.b=0-3 --rand FFF7B2.b=0-3 --rand FFF7B4.b=0-3 \
      --rand FFF7B1.b=0-2 --rand FFF7B3.b=0-2 --rand FFF7B5.b=0-2 \
      --rand FFF7B6.b=0-3 --rand FFF7B7.b=0-2 --rand FFF7B8.b=0-3 --rand FFF7B9.b=0-2 --rand FFF7BA.b=0-3 --rand FFF7BB.b=0-2 --seed 2070   # frames as the zones keep them
fuzzb "$(base AnimateLevelGfx)" AnimateLevelGfx-ghz --count 400 --value FFF63A.w=0 --value FFFE10.b=0 \
      --rand FFF7BE.w=0-C40:1C0 --rand FFF7B0.b=0-FF --rand FFF7B1.b=0-1 --rand FFF7B2.b=0-FF --rand FFF7B3.b=0-1 \
      --rand FFF7B4.b=0-FF --rand FFF7B5.b=0-1 --seed 2071   # timers about to run out
# Marble Zone's art: the lava frames, the magma (every oscillator value: all 16 shifts),
# the torches.
fuzzb "$(base AnimateLevelGfx)" AnimateLevelGfx-mz --count 800 --value FFF63A.w=0 --value FFFE10.b=2 --rand FFF7B0.b=0-2 \
      --rand FFF7B1.b=0-2 --rand FFF7B2.b=0-1 --rand FFF7B3.b=0-FF --rand FFF7B4.b=0-1 --rand FFF7B6.b=0-3 --rand FFFE68.b=0-FF --seed 2311
fuzzb "$(base AnimateLevelGfx)" AnimateLevelGfx-mzosc --sweep FFFE68.b=0-FF --value FFF63A.w=0 --value FFFE10.b=2 \
      --value FFF7B0.b=5 --value FFF7B2.b=0 --rand FFF7B1.b=0-2 --seed 2312
fuzzb "$(base EdgeWalls)" EdgeWalls-r --count 100 --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-11" --rand "(a0+8).w=0-FFFF" --rand FFF700.w=0-FFFF --seed 2055
fuzzb "$(base ClearScreen)" ClearScreen-r --count 20 --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 1996
fuzzb "$(base DrawChunks)" DrawChunks-r --count 60 "${CAM[@]}" --rand FFF70C.w=0-7FF --seed 1990
# The water and LZ objects: captured states (every LZ run) with Sonic around them, timers,
# flags, switches, the water line (edge_states.py lz_object).
# How many per object (300 unless set): enough to reach every path of the busier ones.
declare -A EDGEN=([DrownCount]=600 [MarbleBrick]=1200 [LavaWall]=1200 [Basaran]=600 [LavaBall]=1000 [GlassBlock]=1200
                  [GeyserMaker]=1200 [ChainStomp]=1200 [CollapseFloor]=1200 [LargeGrass]=800 [PushBlock]=1500
                  [Caterkiller]=1500 [SpinningLight]=1000 [Bumper]=1000 [BigSpikeBall]=1000 [Roller]=1000
                  [Yadrin]=1000 [ChkHitLeftRightWall]=1000 [Elevator]=1500 [CirclingPlatform]=1500
                  [Staircase]=1500 [Pylon]=1500 [Fan]=1500 [Seesaw]=1500 [Bomb]=1500)
for r in "${SBZOBJ2[@]}"; do EDGEN[$r]=1500; done
i=0
for r in "${LZOBJ[@]}" "${MZOBJ[@]}" "${SYZOBJ[@]}" "${SLZOBJ[@]}" "${SBZOBJ2[@]}"; do
    caps=("$ST/$r".*.nmds)
    [ -e "${caps[0]}" ] && edge "$r" "${caps[0]}" "$FZ" "${EDGEN[$r]:-300}" $((2170 + i)) "${caps[@]}"
    i=$((i + 1))
done
caps=("$ST"/GameOverCard.*.nmds)   # buttons, the timer, continues, time over, the halves around the middle
fuzzb "${caps[0]}" GameOverCard-r --count 600 --rand "(a0+24).b=0-4:2" --rand "(a0+1E).w=0-2" --rand "(a0+1A).b=0-1" \
      --rand "(a0+8).w=50-1F0:10" --rand FFF605.b=0-FF --rand FFFE1A.b=0-1 --rand FFFE18.b=0-1 --rand FFF680.l=0-1 --seed 2313
fuzzb "${caps[0]}" GameOverCard-x --sweep "(a0+8).w=100-140" --value "(a0+24).b=2" --seed 2314
caps=("$ST"/Prison.*.nmds)   # the setup, the body open, the end of the act, far away
edge Prison "${caps[0]}" "$FZ" 600 2196 "${caps[@]}"
caps=("$ST"/BossLabyrinth.*.nmds)   # every phase of the ship, the face, the flame
edge BossLabyrinth "${caps[0]}" "$FZ" 800 2197 "${caps[@]}"
for r in BossMarble BossFire; do   # every phase of the ship and its parts; the fire's stages
    caps=("$ST/$r".*.nmds)
    edge "$r" "${caps[0]}" "$FZ" 2500 $((2315 + ${#r})) "${caps[@]}"
done
caps=("$ST"/SonicSpecial.*.nmds)   # the pad, items, solid blocks, the exit, debug mode (edge_states.py special_stage)
edge SonicSpecial "${caps[0]}" "$FZ" 1500 11 $(printf '%s\n' "${caps[@]}" | awk 'NR % 30 == 20')
for r in BossFinal EggmanCylinder BossPlasma; do   # every step of the fight and the escape; every part
    caps=("$ST/$r".*.nmds)
    edge "$r" "${caps[0]}" "$FZ" 3000 $((2600 + ${#r})) "${caps[@]}"
done
for r in BossStarLight BossSpikeball; do   # every phase; the balls on, off and thrown from the seesaws
    caps=("$ST/$r".*.nmds)
    edge "$r" "${caps[0]}" "$FZ" 2500 $((2470 + ${#r})) "${caps[@]}"
done
for r in BossSpringYard BossBlock; do   # every phase and attack step; the blocks grabbed, breaking
    caps=("$ST/$r".*.nmds)
    edge "$r" "${caps[0]}" "$FZ" 2500 $((2420 + ${#r})) "${caps[@]}"
done
caps=("$ST"/BossMove.*.nmds)        # BossDefeated: the ship's states (never defeated in the captures)
fuzzb "${caps[0]}" BossMove-r --count 300 --rand "(a0+30).l=0-FFFFFFFF" --rand "(a0+38).l=0-FFFFFFFF" \
      --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --seed 2198
fuzzb "${caps[0]}" BossDefeated-r --count 300 --rand FFFE0F.b=0-FF --rand FFF636.l=0-FFFFFFFF \
      --rand "(a0+8).w=1D00-1F80" --rand "(a0+C).w=0-600" --seed 2199
fuzzb "${caps[0]}" BossDefeated-x --sweep FFFE0F.b=0-FF --rand FFF636.l=0-FFFFFFFF --seed 2200
# ScrapStomp: every action type at and around its limits (offsets in its steps), switches,
# flips, respawn entries; the setup with each subtype the levels use, in SBZ and in SBZ 3
# (LZ: the lift, loaded once, gone once moved); far away (deleted, the lift flag).
STB=$ST/ScrapStomp.sbzb0005.nmds; STL=$ST/ScrapStomp.sbzc0005.nmds
STO=(--rand "(a0+38).b=0-1" --rand "(a0+36).w=0-2" --rand "(a0+22).b=0-1" --rand "(a0+3E).b=0-F" --rand FFF7E0.l=0-1010101
     --rand FFF7E4.l=0-1010101 --rand FFF7E8.l=0-1010101 --rand FFF7EC.l=0-1010101 --rand "(a0+1).b=4-84:80" --rand "(a0+23).b=0-4")
fuzzb "$STB" ScrapStomp-stomp --count 600 --value "(a0+24).b=2" --rand "(a0+28).b=0-5" --rand "(a0+3A).w=0-80:8" \
      --rand "(a0+3C).w=38-80:8" "${STO[@]}" --seed 2180
fuzzb "$STB" ScrapStomp-slide --count 400 --value "(a0+24).b=2" --rand "(a0+28).b=1-2" --rand "(a0+3A).w=0-80:2" \
      --rand "(a0+3C).w=7E-80:2" "${STO[@]}" --seed 2181
fuzzb "$STB" ScrapStomp-up --count 100 --value "(a0+24).b=2" --rand "(a0+28).b=0-5" --value "(a0+38).b=1" \
      --value "(a0+36).w=0" --value "(a0+3A).w=40" --value "(a0+3C).w=40" --rand FFF7E0.l=0-1010101 --seed 2201   # stomped down, the delay out
fuzzb "$STL" ScrapStomp-lift --count 200 --value "(a0+24).b=2" --value "(a0+28).b=5" --rand "(a0+8).w=97E-982" "${STO[@]}" --seed 2182
i=0
for sub in 13-13 24-24 34-34 40-40 80-8F CB-CB; do
    for b in "$STB" "$STL"; do
        fuzzb "$b" "ScrapStomp-new$i" --count 60 --value "(a0+24).b=0" --rand "(a0+28).b=$sub" --rand "(a0+8).w=A7F-A81" \
              --rand "(a0+23).b=0-4" --rand FFFC02.l=0-81818181 --rand FFF7CB.b=0-1 --seed $((2183 + i))
        i=$((i + 1))
    done
done
fuzzb "$STL" ScrapStomp-far --count 100 --rand FFF700.w=0-FFFF --rand FFF7CB.b=0-1 --rand "(a0+23).b=0-4" --seed 2195
join "fuzzed and edge states" fuzz; join "edge states" edge
phase "fuzzed and edge states"
fail=0
COV="$WORK/s1/cov"; rm -rf "${COV:?}"; mkdir -p "$COV"
printf '%s\n' "${ROUTINES[@]}" > "$COV/routines.txt"
shopt -s nullglob
nocap=()
suite() {
    local r=$1 states=("$ST/$1".*.nmds "$FZ/$1".*.nmds "$FZ/$1"-*.nmds)
    printf '%s\n' "${states[@]}" > "$COV/$r.states"     # not as arguments: macOS takes 1 MB of them
    "$B/s1-suite" "$ROM" --sym "$SYM" --call "$r" --regs "${REGS[$r]}" ${EXTRA[$r]:-} --keep "$WORK/s1" \
        --coverage "$COV/$r.cov" --states "$COV/$r.states" > "$WORK/s1/suite-$r.log" 2>&1
}
# In parallel, the largest suites first (so a long one does not start last); reported in order.
for r in $(for r in "${ROUTINES[@]}"; do
               n=("$ST/$r".*.nmds "$FZ/$r".*.nmds "$FZ/$r"-*.nmds); echo "${#n[@]} $r"
           done | sort -rn | cut -d' ' -f2); do
    bg "suite-$r" suite "$r"
done
wait
for r in "${ROUTINES[@]}"; do
    captured=("$ST/$r".*.nmds)
    [ ${#captured[@]} -eq 0 ] && nocap+=("$r")
    tail -1 "$WORK/s1/suite-$r.log"
    if [ -e "$PAR/suite-$r.failed" ]; then fail=1; fi
    # ROM writes are ignored and traced (both sides must make them); show their totals.
    grep -E '^(oracle|C): [0-9]+ ignored ROM' "$WORK/s1/suite-$r.log" | sed 's/^/  /' || true
done
shopt -u nullglob
phase suites
# The states are large (failing ones are kept in $WORK/s1 by --keep) and the traces below need
# the room; KEEP_STATES=1 keeps them (mutate.sh needs them).
[ -n "${KEEP_STATES:-}" ] || rm -rf "${FZ:?}" "${ST:?}"
[ ${#nocap[@]} -gt 0 ] && echo "no captured game states (synthetic only): ${nocap[*]}"

# Which reachable instructions of each routine no suite state executes: paths the suites
# do not check (scripts/coverage_report.py). Not a failure; the full list is in coverage.txt.
python3 -I "$ROOT/sonic1/scripts/coverage_report.py" "$WORK/s1/s1disasm/sonic.lst" "$SYM" \
        "$COV/routines.txt" "$COV" --unreachable "$ROOT/sonic1/unreachable.txt" > "$WORK/s1/coverage.txt"
grep '^total:' "$WORK/s1/coverage.txt" | sed 's/^/coverage /'
awk '$8 > 0 && / uncovered$/ { printf "  %s: %d uncovered\n", $1, $8 }' "$WORK/s1/coverage.txt"

# Hybrid with the C vs hybrid without (s1-hybrid --no-c: no 68000 C, the Z80 program kept,
# so the DAC driver runs in both): same engine timing, so identical traces. Six runs:
# the title and demos (6000 frames), a real game in Green Hill (pad script, 9000 frames: up to the
# Newtrons, where the objects and the collision routines run all the time), and the mixed
# moves (rolling, ducking, standing still, walking left). Then LZ1 and SBZ2 (levsel). All ten in parallel (at most JOBS at once).
H="$WORK/s1/run"; mkdir -p "$H"
hybrid() {  # NAME TOOL FRAMES INPUT REGION [OPTION...]
    local inp=(); [ -n "$4" ] && inp=(--input "$4")
    "$2" "$ROM" --frames "$3" "${inp[@]}" --region "$5" "${@:6}" --sym "$SYM" --idle "$IDLE" --trace "$H/$1.trace" \
        --state-out "$H/$1.nmds" > "$H/$1.log"
}
compare_native() {  # RUN: the native run against the same run without C
    { "$T/nmd-tracediff" "$H/noc$1.trace" "$H/native$1.trace" &&
      "$T/nmd-statediff" --ignore-ram "$STACK" "$H/noc$1.nmds" "$H/native$1.nmds"; } > "$H/cmpnative$1.log"
}
compare() {  # RUN
    { "$T/nmd-tracediff" "$H/noc$1.trace" "$H/c$1.trace" &&
      "$T/nmd-statediff" --ignore-ram "$STACK" "$H/noc$1.nmds" "$H/c$1.nmds"; } > "$H/cmp$1.log"
}
# ...and in LZ1 (water) and SBZ2, reached through the level select cheat.
# The title run lasts 10000 frames: the four attract demos (the demo counter wraps) end and
# fade out (Level_FDLoop).
# The title screen's other paths: title-tour (cheat with C, level select, sound test, the
# special stage line), title-late (Start during the pre-demo delay); the overseas consoles
# (--region us / eu: "TM", the US cheat code, PAL). ghz-end: Green Hill 1 to the signpost,
# the results and act 2. fzl: the Final Zone from the level select. fz: from SBZ 3's state
# bound for the Final Zone, entered at MainGameLoop (--state / --pc, as SBZ 3's end goes
# there): the boss fight with mixed moves, Sonic's deaths, game over, the title and a demo.
# ss: the special stage from the level select: the stage to its goal, the results, GHZ.
# cont / contgo: the continue screen (from a state, as fz): the countdown to the Sega
# screen and the title; Start: Sonic runs off, MZ 2 again. end0 / end6: the ending (from a
# state) with no emeralds and with all six, the credits and their eight demos, TRY AGAIN /
# END, back to the Sega screen and the title. ghz3: Green Hill 3 from a lamppost before
# the boss (from a state, as fz): the boss with its wrecking ball, Sonic's deaths, game over.
runs=("" -ghz -mix -lz -sbzb -pause -tour -late -us -eu -tourus -end -lz2 -lz3 -sbzc -mz -mz2 -mz3 -syz -syz2 -syz3 -slz -slz2 -slz3 -sbza -sbzb5 -fz -fzl -ss -cont -contgo -end0 -end6 -ghz3 -debug)
frames=(10000 9000 8000 3000 3000 6000 3000 2500 6000 5000 3000 11000 5000 5000 5000 5000 5000 5000 5000 5000 5000 5000 5000 5000 5000 5000 5000 5000 4000 3000 3000 16000 16000 6000 4500)
regions=(jp jp jp jp jp jp jp jp us eu us jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp jp)
declare -A START=([x-fz]="--state $WORK/s1/fz-start.nmds --pc MainGameLoop"    # runs that start from a state
                  [x-cont]="--state $WORK/s1/cont-start.nmds --pc MainGameLoop"
                  [x-contgo]="--state $WORK/s1/cont-start.nmds --pc MainGameLoop"
                  [x-end0]="--state $WORK/s1/end0-start.nmds --pc MainGameLoop"
                  [x-end6]="--state $WORK/s1/end6-start.nmds --pc MainGameLoop"
                  [x-ghz3]="--state $WORK/s1/ghz3-start.nmds --pc MainGameLoop"
                  [x-debug]="--state $WORK/s1/debug-start.nmds --pc MainGameLoop")
python3 "$ROOT/sonic1/scripts/make_input.py" explore 5000 > "$WORK/s1/explore5k.txt"
for s in title-tour title-late title-tour:us; do
    python3 "$ROOT/sonic1/scripts/make_input.py" "$s" 3000 > "$WORK/s1/${s/:/-}.txt"
done
for z in lz:9 sbzb:16 lz2:10 lz3:11 sbzc:17 mz:3 mz2:4 mz3:5 syz:6 syz2:7 syz3:8 slz:12 slz2:13 slz3:14 sbza:15 sbzb5:16 fzl:18 ss:19; do   # the hybrid tools count completed frames
    python3 "$ROOT/sonic1/scripts/make_input.py" "levsel:${z##*:}:engine" 5000 > "$WORK/s1/levsel-${z%%:*}-engine.txt"
done
inputs=("" "$WORK/s1/ghz-run9k.txt" "$WORK/s1/ghz-mix.txt" "$WORK/s1/levsel-lz-engine.txt" "$WORK/s1/levsel-sbzb-engine.txt"
        "$WORK/s1/ghz-pause.txt" "$WORK/s1/title-tour.txt" "$WORK/s1/title-late.txt" "" ""
        "$WORK/s1/title-tour-us.txt" "$WORK/s1/ghz-end-engine.txt" "$WORK/s1/levsel-lz2-engine.txt"
        "$WORK/s1/levsel-lz3-engine.txt" "$WORK/s1/levsel-sbzc-engine.txt" "$WORK/s1/levsel-mz-engine.txt"
        "$WORK/s1/levsel-mz2-engine.txt" "$WORK/s1/levsel-mz3-engine.txt" "$WORK/s1/levsel-syz-engine.txt"
        "$WORK/s1/levsel-syz2-engine.txt" "$WORK/s1/levsel-syz3-engine.txt" "$WORK/s1/levsel-slz-engine.txt"
        "$WORK/s1/levsel-slz2-engine.txt" "$WORK/s1/levsel-slz3-engine.txt" "$WORK/s1/levsel-sbza-engine.txt"
        "$WORK/s1/levsel-sbzb5-engine.txt" "$WORK/s1/explore5k.txt" "$WORK/s1/levsel-fzl-engine.txt" "$WORK/s1/levsel-ss-engine.txt" "$WORK/s1/cont-still.txt" "$WORK/s1/cont-go.txt" "" "" "$WORK/s1/explore6k.txt" "$WORK/s1/debug.txt")
for k in "${!runs[@]}"; do
    st=(${START[x${runs[$k]}]:-})
    bg "hybrid-noc${runs[$k]}" hybrid "noc${runs[$k]}" "$B/s1-hybrid" "${frames[$k]}" "${inputs[$k]}" "${regions[$k]}" --no-c "${st[@]}"
    bg "hybrid-c${runs[$k]}"   hybrid "c${runs[$k]}"   "$B/s1-hybrid"  "${frames[$k]}" "${inputs[$k]}" "${regions[$k]}" "${st[@]}"
done
# Runs once more on the engine alone (--native: no oracle; every routine they reach must
# have C), compared with the original: Green Hill 1 to act 2, LZ 2, LZ 3, MZ, SYZ, SLZ 1-3, SBZ 1-3, FZ (two ways), the special stage, the continue screen (both ways), the ending and credits (both endings), GHZ 3's boss; LZ 1; the sound test (title-tour, jp and us); the title and its four demos ("").
NATIVE=("" -lz -tour -tourus -end -lz2 -lz3 -sbzc -mz -mz2 -mz3 -syz -syz2 -syz3 -slz -slz2 -slz3 -sbza -sbzb5 -fz -fzl -ss -cont -contgo -end0 -end6 -ghz3 -debug)
for k in "${!runs[@]}"; do
    for n in "${NATIVE[@]}"; do
        st=(${START[x${runs[$k]}]:-})
        [ "${runs[$k]}" = "$n" ] && bg "hybrid-native$n" hybrid "native$n" "$B/s1-hybrid" "${frames[$k]}" "${inputs[$k]}" "${regions[$k]}" --native "${st[@]}"
    done
done
join "hybrid runs" hybrid
for k in "${!runs[@]}"; do bg "compare${runs[$k]}" compare "${runs[$k]}"; done
for n in "${NATIVE[@]}"; do bg "compare-native$n" compare_native "$n"; done
wait
for k in "${!runs[@]}"; do
    cat "$H/noc${runs[$k]}.log" "$H/c${runs[$k]}.log" "$H/cmp${runs[$k]}.log"
    if [ -e "$PAR/compare${runs[$k]}.failed" ]; then fail=1; fi
done
for n in "${NATIVE[@]}"; do
    cat "$H/native$n.log" "$H/cmpnative$n.log"
    if [ -e "$PAR/compare-native$n.failed" ] || [ -e "$PAR/hybrid-native$n.failed" ]; then fail=1; fi
done
# CheckSumError: the ROM with its header checksum off by one. The red screen, for ever: the
# original's bra.s * (with interrupts masked) is these runs' idle loop.
python3 - "$ROM" "$WORK/s1/badsum.bin" <<'PY'
import sys
r = bytearray(open(sys.argv[1], 'rb').read())
r[0x18F] ^= 1
open(sys.argv[2], 'wb').write(r)
PY
for m in "noc --no-c" "c" "native --native"; do
    set -- $m
    "$B/s1-hybrid" "$WORK/s1/badsum.bin" --frames 120 --sym "$SYM" --idle 3D4:3D6 ${2:-} \
        --trace "$H/sum$1.trace" --state-out "$H/sum$1.nmds" > "$H/sum$1.log" 2>&1 || { cat "$H/sum$1.log"; fail=1; }
done
for m in c native; do
    { "$T/nmd-tracediff" "$H/sumnoc.trace" "$H/sum$m.trace" &&
      "$T/nmd-statediff" --ignore-ram "$STACK" "$H/sumnoc.nmds" "$H/sum$m.nmds"; } > "$H/cmpsum$m.log" || fail=1
    echo "checksum error ($m): $(tr '\n' ' ' < "$H/cmpsum$m.log")"
done
rm -f "$H"/*.trace   # large
# Savestates (nmd_savestate_*, s1_resume): saved at frame 3000 in GHZ 1 (ghz-end:engine
# without its START pulses from frame 400: they would pause the level), the next 2000
# frames played on; a second run loads the slot before its first frame and plays the same
# 2000 pad lines: the same pictures, frame by frame, and the same end state, natively and
# hybrid. The YM2612's DAC register may differ: the Z80 program restarts at a load.
SS="$WORK/s1/savestate"; mkdir -p "$SS"
python3 -I -c "
import sys
l=[x for x in open(sys.argv[1]) if x.strip() and not x.startswith('#')]
o=['%x\\n' % (int(x.split()[0], 16) & (0x7F if i >= 400 else 0xFF)) for i, x in enumerate(l)]
open(sys.argv[2], 'w').writelines(o); open(sys.argv[3], 'w').writelines(o[3000:])" \
    "$WORK/s1/ghz-end-engine.txt" "$SS/in.txt" "$SS/in-after.txt"
for m in native hybrid; do
    opt=; [ $m = native ] && opt=--native
    "$B/s1-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" $opt --frames 5000 --input "$SS/in.txt" \
        --savestate-out 3000:"$SS/$m.nmsv" --frame-hashes "$SS/$m-run.txt" --state-out "$SS/$m-run.nmds" > /dev/null &&
    "$B/s1-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" $opt --frames 2000 --input "$SS/in-after.txt" \
        --savestate-in 0:"$SS/$m.nmsv" --frame-hashes "$SS/$m-load.txt" --state-out "$SS/$m-load.nmds" > /dev/null || fail=1
    tail -n +3001 "$SS/$m-run.txt" | cut -d' ' -f2 > "$SS/a.txt"; cut -d' ' -f2 "$SS/$m-load.txt" > "$SS/b.txt"
    d=$("$T/nmd-statediff" --ignore-ram "$STACK" "$SS/$m-run.nmds" "$SS/$m-load.nmds" || true)
    if cmp -s "$SS/a.txt" "$SS/b.txt" && [ "$(wc -l < "$SS/b.txt")" = 2000 ] &&
       { [ "$d" = "states match" ] || [ "$(grep -v '^  YMREG  00002A:' <<< "$d")" = "states differ (1)" ]; }; then
        echo "savestate ($m): 2000 frames after a load identical"
    else echo "savestate ($m): FAILED"; fail=1; fi
done
phase "hybrid comparisons"

# The DAC driver (z80prog.c) alone, from scripts, against the original program interpreted:
# the drums, the timpani's pitches, the "SEGA" voice; the same writes at the same cycles.
python3 -I "$ROOT/sonic1/scripts/dac.py" "$B/s1-dac" "$T/nmd-tracediff" "$ROM" "$WORK/s1/dac" \
    --listing "$WORK/s1/s1disasm/sonic.lst" --jobs "$JOBS" || fail=1
phase "DAC driver"

# Sound against the reference emulators (nativemd's refemu cores, fetched and built on first
# use): the sound test ROM segment by segment, then the title music of a native run. Later
# stretches are not comparable: the hardware's lag frames (outside the contract) move the
# demos to other times.
"$ROOT/test-roms/sound.sh" > "$WORK/s1/sound-rom.log" 2>&1 || fail=1
tail -1 "$WORK/s1/sound-rom.log"
case "$(uname -s)" in Darwin) EXT=dylib ;; *) EXT=so ;; esac     # the reference cores
SND="$WORK/refemu/sound"
"$B/s1-hybrid" "$ROM" --frames 1000 --sym "$SYM" --idle "$IDLE" --native --wav "$SND/s1-title.wav" > /dev/null
for core in gpgx:genesis_plus_gx blastem:blastem; do
    REFEMU_WAV="$SND/s1-title.${core%%:*}.wav" "$WORK/refemu/refemu" \
        "$WORK/refemu/${core%%:*}/${core#*:}_libretro.$EXT" "$ROM" 1100 /dev/null - > /dev/null 2>&1 || fail=1
    echo -n "title music vs ${core%%:*}: "
    python3 -I "$ROOT/nativemd/tools/refemu/sndcmp.py" compare "$SND/s1-title.wav" \
        "$SND/s1-title.${core%%:*}.wav" 6 8 0.82 || fail=1
done
# The title and the four demos on the oracle (the original 68000 code with its own timing,
# lag frames included; s1-oracle: with Sonic 1's Z80 programs, so the DAC plays), whole
# (46 s), against both cores: they stay aligned all along. The cores agree at ~0.95.
"$B/s1-oracle" "$ROM" --frames 2700 --wav "$SND/s1-demos.wav" 2> /dev/null || fail=1
for core in gpgx:genesis_plus_gx blastem:blastem; do
    REFEMU_WAV="$SND/s1-demos.${core%%:*}.wav" "$WORK/refemu/refemu" \
        "$WORK/refemu/${core%%:*}/${core#*:}_libretro.$EXT" "$ROM" 3000 /dev/null - > /dev/null 2>&1 || fail=1
    echo -n "title and demos (oracle) vs ${core%%:*}: "
    python3 -I "$ROOT/nativemd/tools/refemu/sndcmp.py" compare "$SND/s1-demos.wav" \
        "$SND/s1-demos.${core%%:*}.wav" 2 46 0.88 || fail=1
done
phase "sound"
[ $fail = 0 ] && echo "sonic1: all checks pass" || { echo "sonic1: FAILURES" >&2; exit 1; }
