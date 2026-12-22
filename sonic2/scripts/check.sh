#!/usr/bin/env bash
# Verify the Sonic 2 C (the same method as sonic1/scripts/check.sh): capture real states on
# the oracle, derive fuzzed and edge states, run every routine's suite with coverage, then
# compare hybrid runs with the C and with the original programs, the 68000's and the Z80's
# (traces, with the times of the writes to the sound chips, and end states).
# Needs scripts/build_rom.sh (run if the ROM is missing). FRAMES (default 9000: SEGA, the
# title and the two-player demo): the length of the attract-loop runs. JOBS (default nproc):
# how many independent runs (captures, fuzzing, suites, hybrid compares) go at once.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
FRAMES="${FRAMES:-9000}"
ROM="$WORK/s2/s2built.bin"
SYM="$WORK/s2/s2x.sym"       # s2.sym and the labels this build of the disassembly leaves unnamed
IDLE=3388:338E              # WaitForVint's loop
LINE=16A7A:16A80            # BuildSprites_P2: the two-player HINT wait (a line wait)
STACK=FFFD00-FFFDFF         # below the initial SSP (FFFE00): stack RAM that differs by design
Z80OWN="--ignore-ram A00000-A012FD --ignore-ram A01B40-A01B7F"   # operands the driver patches, its stack
B="$WORK/build-s2"
[ -f "$ROM" ] || "$ROOT/sonic2/scripts/build_rom.sh"
{ cat "$WORK/s2/s2.sym"; echo "00D9FC SetHorizScrollFlagsBG3"; } > "$SYM"
cmake -S "$ROOT/sonic2" -B "$B" -G Ninja > /dev/null
cmake --build "$B" > "$WORK/s2/build.log" || { tail -30 "$WORK/s2/build.log"; exit 1; }
T="$B/nativemd"
ST="$WORK/s2/states"; FZ="$WORK/s2/fuzz"; COV="$WORK/s2/cov"; H="$WORK/s2/runs"
TMPF="$WORK/s2/tmpf"         # states fuzzed in more than one step
rm -rf "${ST:?}" "${FZ:?}" "${COV:?}" "${H:?}" "${TMPF:?}"; mkdir -p "$ST" "$FZ" "$COV" "$H" "$TMPF"
# Independent runs go in the background, at most JOBS at once. A failing job leaves
# NAME.failed in $PAR; join waits for all of them and stops if any failed.
JOBS="${JOBS:-$(nproc)}"
PAR="$WORK/s2/par"; rm -rf "${PAR:?}"; mkdir -p "$PAR"
bg() {  # NAME CMD...
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || true; done
    local name=$1; shift
    { ( "$@" ) || touch "$PAR/$name.failed"; } &
}
join() {  # WHAT
    wait
    local f=("$PAR"/*.failed)
    [ -e "${f[0]}" ] || return 0
    echo "$1 failed: $(basename -s .failed "${f[@]}" | tr '\n' ' ')" >&2; exit 1
}
nf=0
# Each call writes its own files, always as deltas (~100 bytes each, not ~140 KB) of a state that stays.
statefuzz() { nf=$((nf + 1)); bg "fuzz$nf" "$T/nmd-statefuzz" "$@" --delta; }
T0=$SECONDS
phase() { echo "time $1: $((SECONDS - T0)) s"; T0=$SECONDS; }
fail=0
first() { [ -e "$1" ] && echo "$1"; }      # the first file of a glob (no ls | head: pipefail's SIGPIPE)

# Routines with a suite (a wait such as WaitForVint has none: the hybrid runs check it).
# EntryPoint and MainGameLoop never return: hybrid runs only (and the checksum error's).
# OBJC: objects with C, every register compared, original code called where there is no C.
OBJC=(Obj9D Obj81 Obj4A Obj13 Obj84 Obj33 Obj64 Obj22 ObjA3 Obj19 ObjD8 Obj2E Obj44 Obj07 Obj9F ObjBD Obj2B
      Obj28 Obj83 Obj1E Obj2C Obj24 Obj40 Obj7B Obj32 SmashableObject_LoadPoints Obj91 Obj1D Obj8D Obj8F Obj90
      LoadSubObject LoadSubObject_Part2 LoadSubObject_Part3 Obj_GetOrientationToPlayer Obj_CapSpeed Obj_MoveStop
      Obj_AlignChildXY loc_36776 Obj_DeleteBehindScreen InheritParentXYFlip LoadChildObject
      Obj_CreateProjectiles AnimateSprite_Checked Obj_DeleteOffScreen Obj23 Obj16 Obj9E ObjA4 Obj98 Obj99 Obj9A
      Obj9B Obj9C loc_37ABE ObjD4 ObjA7 ObjA8 ObjA9 ObjAA ObjAB ObjA5 ObjA6 Obj2A Obj74 Obj5C Obj05 Obj88 Obj67
      Obj5E Obj49 Obj47 Obj04 Obj63 Obj7F Obj72 Obj7C Obj92 Obj93 Obj27 Obj29 Obj38 Obj35 Obj7E Obj1C Obj71
      ObjB3 ObjB4 ObjB5 ObjB6 ObjB7 ObjBE ObjB8 ObjB9 ObjBA ObjBB ObjBC ObjBF ObjC3 ObjC0 ObjC1 ObjC2 ObjC6
      Obj8B Obj8C Obj8A Obj94 Obj97 Obj95 ObjAC ObjAD Obj1B Obj26 ObjB0 ObjB1 Scale_2x SegaScr_VInt Obj0E ObjC9
      Obj0F loc_1344C loc_1348A TitleScreen_SetFinalState Obj09 Obj10 loc_33D02 Obj60 Obj61 Obj61_TestCollision
      Obj5B SSRainbowPaletteColors Obj5A Obj5A_CreateRingsToGoText Obj5A_CreateRingReqMessage Obj5A_PrintPhrase
      SSClearObjs Obj5F Obj87 SSAllocateObject SSAllocateObjectAfterCurrent SSStartNewAct SSSetGeometryOffsets
      SSInitPalAndData Obj25 ObjDC CollectRing CollectRing_Sonic CollectRing_1P CollectRing_Tails AddPoints
      AddPoints2 Obj7D Obj34_MoveTowardsTargetPosition Obj39 Obj3A Obj6F Obj0D Load_EndOfAct ObjA1 ObjA2 ObjAE
      Obj0B Obj0C Obj12 Obj3B Obj31 Obj17 Obj14 Obj15 Obj20 Obj2F Obj30 Obj43 Obj45 Obj46 Obj66 Obj3D Obj48
      Obj68 Obj6D Obj69 Obj6A Obj6B Obj6E Obj70 Obj6C Obj73 Obj75 Obj76 Obj77 Obj78 Obj79 Obj79_LoadData Obj7A
      Obj80 Obj82 Obj85 ObjD2 ObjD3 ObjD5 ObjD9 ObjDA ObjDB Obj50 Obj58 Boss_HandleHits Boss_Defeat
      Boss_MoveObject AnimateBoss Boss_LoadExplosion ObjC8 Obj3E Obj52 Obj89 Obj56 Obj57 Obj51 Obj53 Obj54 Obj55
      Obj5D ObjC5 ObjC7 ObjCA ObjCB ObjCC ObjCD ObjCE ObjCF EndingSequence_LoadCharacterArt
      EndingSequence_LoadFlickyArt Pal_FadeFromBlack.UpdateAllColours Pal_FadeToBlack.UpdateAllColours
      Pal_FadeFromWhite.UpdateAllColours Pal_FadeToWhite.UpdateAllColours Pal_FadeToWhite.UpdateColour
      PalLoad_ForFade PalLoad_Now PalLoad_Water_Now PalLoad_Water_ForFade QueueDMATransfer ProcessDMAQueue
      UpdateWaterSurface WaterEffects MoveSonicInDemo PauseGame LoadCollisionIndexes OscillateNumInit
      OscillateNumDo ChangeRingFrame SetLevelEndType CheckLoadSignpostArt LevelSizeLoad DrawInitialBG
      loadZoneBlockMaps loadLevelLayout LoadAnimatedBlocks PatchHTZTiles DrawLevelTitleCard LoadTitleCardSS
      LoadTitleCard0 LoadTitleCard HudUpdate Hud_Base ContScrCounter BuildSprites_2P ChkDrawSprite_2P
      DrawSprite_2P DrawSprite_2P_Loop Adjust2PArtPointer Adjust2PArtPointer2 BuildRings BuildRings_P1
      BuildRings_P2 SpecialCNZBumpers Check_CNZ_bumpers ObjectsManager_2P_Init ObjectsManager_2P_Main
      ChkLoadObj_2P SlotMachine LoadTailsTailsDynPLC ObjB2_Animate_Pilot PlayLevelMusic LoadPLC_AnimalExplosion
      EndgameLogoFlash ShowCreditsScreen loc_B272 PalCycle_SS SSLoadCurrentPerspective SSObjectsManager
      SSTrack_Draw SSTrackSetOrientation SS_ScrollBG ssInitTableBuffers ssLdComprsdData SSPlaneB_Background
      SSDecompressPlayerArt Obj59 Setup2PResults_Act Setup2PResults_Zone Setup2PResults_Game
      Setup2PResults_SpecialAct Setup2PResults_SpecialZone Obj21 LevelSelect2P_Controls Update2PLevSelSelection
      Chk2PZoneCompletion ClearOld2PLevSelSelection MenuScreenTextToRAM OptionScreen_Controls
      OptionScreen_DrawSelected OptionScreen_DrawUnselected LevSelControls LevelSelect_MarkFields
      LevelSelect_DrawSoundNumber LevelSelect_DrawIcon CheckCheats ContinueScreen_LoadLetters SoundDriverLoad
      Dynamic_Normal Touch_ChkHurt2 Pal_FadeFromBlack.UpdateColour loc_3B7BC ConvertCollisionArray
      DebugMode loc_212C4 sub_8476)
ROUTINES=(RandomNumber V_Int H_Int JoypadInit ReadJoypads VDPSetupGame ClearScreen PlayMusic PlaySound
          PlaySound2 PlaySoundLocal PlaneMapToVRAM_H40 PlaneMapToVRAM_H80_SpecialStage PlaneMapToVRAM_H80_Sega
          TailsNameCheat Level_SetPlayerMode InitPlayers RunObjects BuildSprites DrawSprite ChkDrawSprite
          DeformBgLayer ScrollHoriz SetHorizScrollFlags ScrollVerti SetVertiScrollFlags RunDynamicLevelEvents
          SwScrl_Title SwScrl_EHZ SwScrl_Minimal SwScrl_WZ SwScrl_MTZ SwScrl_SCZ
          SwScrl_WFZ SwScrl_HTZ SwScrl_HPZ SwScrl_OOZ SwScrl_MCZ SwScrl_CNZ SwScrl_CPZ SwScrl_DEZ SwScrl_ARZ
          SetHorizVertiScrollFlagsBG SetHorizScrollFlagsBG SetVertiScrollFlagsBG SetVertiScrollFlagsBG2
          SetHorizScrollFlagsBG_ARZ SetHorizScrollFlagsBG2 SetHorizScrollFlagsBG3
          ObjectsManager ObjectsManager_Init ObjectsManager_Main ChkLoadObj AllocateObject AllocateObjectAfterCurrent
          AllocateObject_2P RingsManager RingsManager_Init RingsManager_Main RingsManager_Setup Touch_Rings
          CalcSine CalcAngle NemDec NemDecToRAM KosDec EniDec
          LoadPLC LoadPLC2 ClearPLC RunPLC_RAM ProcessDPLC ProcessDPLC2 RunPLC_ROM
          ObjectMoveAndFall ObjectMove DeleteObject DeleteObject2 DisplaySprite DisplaySprite2 DisplaySprite3
          AnimateSprite
          Find_Tile FindFloor FindFloor2 Ring_FindFloor FindWall FindWall2
          CalcRoomInFront CalcRoomOverHead Sonic_CheckFloor CheckFloorDist_Part2 ChkFloorEdge ChkFloorEdge_Part2 ChkFloorEdge2 ObjCheckFloorDist FireCheckFloorDist RingCheckFloorDist CheckRightCeilingDist CheckRightWallDist CheckRightWallDist_Part2 ObjCheckRightWallDist Sonic_CheckCeiling CheckCeilingDist_Part2 ObjCheckCeilingDist CheckLeftCeilingDist CheckLeftWallDist CheckLeftWallDist_Part2 ObjCheckLeftWallDist
          AnglePos Sonic_Angle Sonic_WalkVertR Sonic_WalkCeiling Sonic_WalkVertL
          Sonic_ChgJumpDir Obj01_Jump_ResetScr Sonic_JumpPeakDecelerate Sonic_LevelBound Sonic_JumpHeight Sonic_UpVelCap Sonic_SlopeResist Sonic_RollRepel Sonic_SlopeRepel Sonic_JumpAngle
          Obj01_UpdateSpeedOnGround Obj01_Traction Obj01_CheckWallsOnGround Sonic_MoveLeft Sonic_MoveRight Sonic_RollSpeed Sonic_RollLeft Sonic_RollRight
          Sonic_DoLevelCollision Sonic_ResetOnFloor Sonic_Move Sonic_Roll
          Obj01_MdNormal_Checks Obj01_MdNormal Obj01_MdAir Obj01_MdRoll Obj01_MdJump
          Obj01 Obj01_Init Obj01_Control Sonic_Display Sonic_RecordPos Sonic_Water
          Obj02 Obj02_Init Obj02_Control Tails_Display TailsCPU_Control Tails_RecordPos Tails_Water
          Tails_ChgJumpDir Obj02_Jump_ResetScr Tails_JumpPeakDecelerate Tails_LevelBound Tails_JumpHeight Tails_UpVelCap Tails_SlopeResist Tails_RollRepel Tails_SlopeRepel Tails_JumpAngle Obj02_UpdateSpeedOnGround Obj02_Traction Obj02_CheckWallsOnGround Tails_MoveLeft Tails_MoveRight Tails_RollSpeed Tails_RollLeft Tails_RollRight Tails_DoLevelCollision Tails_ResetOnFloor Tails_ResetOnFloor_Part2 Tails_Move Tails_Roll Obj02_MdNormal Obj02_MdAir Obj02_MdRoll Obj02_MdJump
          Sonic_Animate LoadSonicDynPLC LoadSonicDynPLC_Part2 Tails_Animate Tails_Animate_Part2 LoadTailsDynPLC LoadTailsDynPLC_Part2
          Obj01_Hurt Sonic_HurtStop Obj01_Dead CheckGameOver Obj01_Gone Obj01_Respawning Obj02_Hurt Tails_HurtStop Obj02_Dead Obj02_CheckGameOver Obj02_Gone Obj02_Respawning
          Sonic_CheckGoSuper Sonic_Super
          TouchResponse Touch_ChkHurt HurtCharacter KillCharacter Sonic_ResetOnFloor_Part2
          MarkObjGone MarkObjGone2 MarkObjGone3 MarkObjGone_P1 MarkObjGone_P2
          SolidObject_Monitor SolidObject SolidObject_Always SolidObject_Always_SingleCharacter SlopedSolid SlopedSolid_SingleCharacter SolidObject45 SolidObject_cont MvSonicOnPtfm PlatformObject PlatformObject_SingleCharacter SlopedPlatform SlopedPlatform_SingleCharacter PlatformObject2 PlatformObjectD5 PlatformObject11_cont RideObject_SetRide DropOnFloor
          LoadTilesAsYouMove DrawBlockRow_CustomWidth DrawBlockRow.AbsoluteXAbsoluteYCustomWidth CalculateVRAMAddressOfBlockForPlayer1 CalculateVRAMAddressOfBlockForPlayer2
          PalCycle_Load PalCycle_SuperSonic AniArt_Load
          BuildHUD BuildHUD_P1 BuildHUD_P2 DrawSprite_Loop Obj08 Obj11 Obj34
          Obj65 Obj86 ObjB2 Obj06 Obj41 Obj18 Obj4B Obj0A ResumeMusic
          ObjAF Obj36 Obj3C BreakObjectToPieces Obj1A Obj1F Obj42 Obj37 Obj03 Obj2D Obj3F ObjD6 ObjD7 ObjA0 "${OBJC[@]}")
DRAW=(LoadTilesAsYouMove DrawBlockRow_CustomWidth DrawBlockRow.AbsoluteXAbsoluteYCustomWidth CalculateVRAMAddressOfBlockForPlayer1 CalculateVRAMAddressOfBlockForPlayer2)
SOLID=(SolidObject_Monitor SolidObject SolidObject_Always SolidObject_Always_SingleCharacter SlopedSolid SlopedSolid_SingleCharacter SolidObject45 SolidObject_cont MvSonicOnPtfm PlatformObject PlatformObject_SingleCharacter SlopedPlatform SlopedPlatform_SingleCharacter PlatformObject2 PlatformObjectD5 PlatformObject11_cont RideObject_SetRide)
GONE=(MarkObjGone MarkObjGone2 MarkObjGone3 MarkObjGone_P1 MarkObjGone_P2)
TOUCH=(TouchResponse Touch_ChkHurt HurtCharacter KillCharacter Sonic_ResetOnFloor_Part2)
HURT=(Obj01_Hurt Sonic_HurtStop Obj01_Dead CheckGameOver Obj01_Gone Obj01_Respawning Obj02_Hurt Tails_HurtStop Obj02_Dead Obj02_CheckGameOver Obj02_Gone Obj02_Respawning)
ANIM=(Sonic_Animate LoadSonicDynPLC LoadSonicDynPLC_Part2 Tails_Animate Tails_Animate_Part2 LoadTailsDynPLC LoadTailsDynPLC_Part2)
TMOVE=(Tails_ChgJumpDir Obj02_Jump_ResetScr Tails_JumpPeakDecelerate Tails_LevelBound Tails_JumpHeight Tails_UpVelCap Tails_SlopeResist Tails_RollRepel Tails_SlopeRepel Tails_JumpAngle Obj02_UpdateSpeedOnGround Obj02_Traction Obj02_CheckWallsOnGround Tails_MoveLeft Tails_MoveRight Tails_RollSpeed Tails_RollLeft Tails_RollRight Tails_DoLevelCollision Tails_ResetOnFloor Tails_ResetOnFloor_Part2 Tails_Move Tails_Roll Obj02_MdNormal Obj02_MdAir Obj02_MdRoll Obj02_MdJump)
OBJ01=(Obj01 Obj01_Init Obj01_Control Sonic_Display Sonic_RecordPos Sonic_Water
       Obj02 Obj02_Init Obj02_Control Tails_Display TailsCPU_Control Tails_RecordPos Tails_Water)
MOVE=(Sonic_ChgJumpDir Obj01_Jump_ResetScr Sonic_JumpPeakDecelerate Sonic_LevelBound Sonic_JumpHeight Sonic_UpVelCap Sonic_SlopeResist Sonic_RollRepel Sonic_SlopeRepel Sonic_JumpAngle
      Obj01_UpdateSpeedOnGround Obj01_Traction Obj01_CheckWallsOnGround Sonic_MoveLeft Sonic_MoveRight Sonic_RollSpeed Sonic_RollLeft Sonic_RollRight
      Sonic_DoLevelCollision Sonic_ResetOnFloor Sonic_Move Sonic_Roll
      Obj01_MdNormal_Checks Obj01_MdNormal Obj01_MdAir Obj01_MdRoll Obj01_MdJump)
COLL=(Find_Tile FindFloor FindFloor2 Ring_FindFloor FindWall FindWall2)
PROBES=(CalcRoomInFront CalcRoomOverHead Sonic_CheckFloor CheckFloorDist_Part2 ChkFloorEdge ChkFloorEdge_Part2 ChkFloorEdge2 ObjCheckFloorDist FireCheckFloorDist RingCheckFloorDist CheckRightCeilingDist CheckRightWallDist CheckRightWallDist_Part2 ObjCheckRightWallDist Sonic_CheckCeiling CheckCeilingDist_Part2 ObjCheckCeilingDist CheckLeftCeilingDist CheckLeftWallDist CheckLeftWallDist_Part2 ObjCheckLeftWallDist
          AnglePos Sonic_Angle Sonic_WalkVertR Sonic_WalkCeiling Sonic_WalkVertL)
# SegaScreen, TitleScreen and Level wait for frames: hybrid runs only.
ALL=d0,d1,d2,d3,d4,d5,d6,d7,a0,a1,a2,a3,a4,a5,a6
declare -A REGS=([RandomNumber]=d0,d1,ccr [V_Int]=$ALL [H_Int]=$ALL [JoypadInit]=$ALL,ccr
                 [ReadJoypads]=$ALL,ccr [VDPSetupGame]=$ALL,ccr [ClearScreen]=$ALL,ccr)
for r in PlayMusic PlaySound PlaySound2 PlaySoundLocal PlaneMapToVRAM_H40 PlaneMapToVRAM_H80_SpecialStage \
         PlaneMapToVRAM_H80_Sega TailsNameCheat Level_SetPlayerMode InitPlayers RunObjects BuildSprites DrawSprite ChkDrawSprite \
         DeformBgLayer ScrollHoriz SetHorizScrollFlags ScrollVerti SetVertiScrollFlags RunDynamicLevelEvents \
         SwScrl_Title SwScrl_EHZ SwScrl_Minimal SwScrl_WZ SwScrl_MTZ SwScrl_SCZ \
         SwScrl_WFZ SwScrl_HTZ SwScrl_HPZ SwScrl_OOZ SwScrl_MCZ SwScrl_CNZ SwScrl_CPZ SwScrl_DEZ SwScrl_ARZ \
         SetHorizVertiScrollFlagsBG SetHorizScrollFlagsBG SetVertiScrollFlagsBG SetVertiScrollFlagsBG2 SetHorizScrollFlagsBG_ARZ SetHorizScrollFlagsBG2 SetHorizScrollFlagsBG3 \
         ObjectsManager ObjectsManager_Init ObjectsManager_Main ChkLoadObj AllocateObject AllocateObjectAfterCurrent AllocateObject_2P RingsManager RingsManager_Init RingsManager_Main RingsManager_Setup Touch_Rings \
         NemDec NemDecToRAM KosDec EniDec \
         LoadPLC LoadPLC2 ClearPLC RunPLC_RAM ProcessDPLC ProcessDPLC2 RunPLC_ROM; do REGS[$r]=$ALL,ccr; done
REGS[CalcSine]=d0,d1,ccr; REGS[CalcAngle]=d0,d1,d2,d3,d4,ccr
REGS[ObjectMoveAndFall]=d0,d2,d3,ccr; REGS[ObjectMove]=d0,d2,d3,ccr
REGS[DeleteObject]=d0,d1,a1,ccr; REGS[DeleteObject2]=d0,d1,a1,ccr
REGS[DisplaySprite]=d0,a1,ccr; REGS[DisplaySprite2]=d0,a2,ccr; REGS[DisplaySprite3]=d0,a1,ccr
REGS[AnimateSprite]=d0,d1,a1,ccr
for r in "${COLL[@]}" "${PROBES[@]}"; do REGS[$r]=d0,d1,d2,d3,d4,d5,d6,a1,a2,a3,a4,ccr; done
for r in "${MOVE[@]}"; do REGS[$r]=$ALL,ccr; done
for r in "${OBJ01[@]}"; do REGS[$r]=$ALL,ccr; done
for r in "${TMOVE[@]}"; do REGS[$r]=$ALL,ccr; done
for r in "${ANIM[@]}"; do REGS[$r]=$ALL,ccr; done
for r in "${HURT[@]}" Sonic_CheckGoSuper Sonic_Super "${TOUCH[@]}" "${GONE[@]}" "${SOLID[@]}" DropOnFloor "${DRAW[@]}" PalCycle_Load PalCycle_SuperSonic AniArt_Load BuildHUD BuildHUD_P1 BuildHUD_P2 DrawSprite_Loop Obj08 Obj11 Obj34 Obj65 Obj86 ObjB2 Obj06 Obj41 Obj18 Obj4B Obj0A ResumeMusic ObjAF Obj36 Obj3C BreakObjectToPieces Obj1A Obj1F Obj42 Obj37 Obj03 Obj2D Obj3F ObjD6 ObjD7 ObjA0 "${OBJC[@]}"; do REGS[$r]=$ALL,ccr; done
# No original code to fall back on (s2-suite without --hybrid): whatever a routine calls must
# have C. Long runs allowed; the interrupt handlers with their exception frame and RTE.
declare -A EXTRA=([V_Int]="--irq --max-cycles 40000000" [H_Int]="--irq --max-cycles 40000000"
                  [RunPLC_ROM]="--max-cycles 100000000")   # a whole PLC list at once

# Pad scripts: a game from the title (START on its menu, then right with jumps), and the
# same moves alone for runs that start in a level.
python3 -I - "$WORK/s2/game.txt" "$WORK/s2/moves.txt" "$WORK/s2/start.txt" "$WORK/s2" <<'PY'
import sys
o = []
for f in range(5000):
    v = 0
    if 800 <= f < 804: v = 0x80                 # START on the title's menu: 1 player
    elif f >= 1100:
        t = f - 1100; v = 0x08                  # right, a jump every 90 frames, back now and then
        if t % 90 < 10: v |= 0x20
        if t % 700 >= 660: v = 0x04
    o.append('%X' % v)
open(sys.argv[1], 'w').write('\n'.join(o) + '\n')
open(sys.argv[2], 'w').write('\n'.join(o[1100:]) + '\n')
# START tapped every 40 frames: during the SEGA logo, after it (to the title), on the title.
open(sys.argv[3], 'w').write('\n'.join('80' if f % 40 < 2 else '0' for f in range(1000)) + '\n')
def script(path, presses, n):          # presses: {frame: buttons}, each held 2 frames
    o = ['0'] * n
    for f, v in presses.items(): o[f] = o[f + 1] = '%X' % v
    open(path, 'w').write('\n'.join(o) + '\n')
w = sys.argv[4]
script(w + '/title2p.txt', {780: 0x02, 800: 0x80}, 1300)              # down: two players
script(w + '/options.txt', {760: 0x02, 780: 0x02, 800: 0x80}, 1300)   # down twice: options
script(w + '/cheat.txt', {590: 0x04, 600: 0x01, 610: 0x02, 620: 0x02, 630: 0x02, 640: 0x01, 800: 0x80}, 1300)
# START, B, START; right; START, B held (slow motion), C twice, A (the title with the cheat), START...
script(w + '/pause.txt', {500: 0x80, 530: 0x10, 560: 0x80} | {f: 0x08 for f in range(600, 620, 2)} | {620: 0x80}
       | {f: 0x10 for f in range(640, 680, 2)} | {700: 0x20, 705: 0x20, 720: 0x40, 740: 0x80, 780: 0x80, 800: 0x80}, 1000)
script(w + '/lvlsel.txt', {f: 0x40 for f in range(0, 440, 2)} | {440: 0xC0, 442: 0xC0}, 900)  # A held, START
PY
# Level starts for every zone (teleport.py) from a state in Emerald Hill 1.
"$B/s2-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" --frames 1500 --no-c \
    --input "$WORK/s2/game.txt" --state-out "$WORK/s2/base.nmds" > /dev/null
ZONES="00:ehz 0D:cpz 0F:arz 0C:cnz 07:htz 0B:mcz 0A:ooz 04:mtz 10:scz 06:wfz 0E:dez 08:hpz"
for z in $ZONES; do
    python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$WORK/s2/start-${z#*:}.nmds" 0C "${z%%:*}" 0
done
python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$WORK/s2/start-ss.nmds" 10 00 0   # special stage
# The title with the level select cheat entered (Level_select_flag, FFFFD0).
python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$WORK/s2/start-title.nmds" 04 00 0
python3 -I - "$WORK/s2/start-title.nmds" <<'PY'
import sys
d = bytearray(open(sys.argv[1], 'rb').read()); d[76 + 0xFFD0] = 1; open(sys.argv[1], 'wb').write(d)
PY

# Real states on the oracle: the attract loop (title, the two-player, CPZ and ARZ demos),
# then every zone's first act (1500 frames each); renamed ROUTINE.<zone>NNNN.
capture() {  # NAME FRAMES [OPTIONS...]   (the oracle takes 64 --capture a run: batches of 60)
    local name=$1 frames=$2 d="$ST/$1" k; shift 2
    mkdir -p "$d"
    for ((k = 0; k < ${#ROUTINES[@]}; k += 60)); do
        "$T/nmd-oracle" "$ROM" --frames "$frames" --sym "$SYM" --idle "$IDLE" "$@" \
            $(for r in "${ROUTINES[@]:k:60}"; do echo --capture "$r"; done) --capture-dir "$d" \
            --capture-every 3 --capture-max 100 > "$WORK/s2/capture-$name.log" 2>&1 ||
            { tail -5 "$WORK/s2/capture-$name.log"; exit 1; }
    done
    for f in "$d"/*.nmds; do                            # a label's name may have a dot
        [ -e "$f" ] || continue
        b=$(basename "$f" .nmds); mv "$f" "$ST/${b%.*}.$name${b##*.}.nmds"
    done
    rmdir "$d"
}
bg capture-attract capture attract 9000
for z in $ZONES; do
    bg "capture-${z#*:}" capture "${z#*:}" 1500 --state "$WORK/s2/start-${z#*:}.nmds" --pc MainGameLoop --input "$WORK/s2/moves.txt"
done
# the special stage, past its first check of the rings (SSClearObjs)
bg capture-ss capture ss 2500 --state "$WORK/s2/start-ss.nmds" --pc MainGameLoop
# The special stage won: a ROM whose stages ask for no rings (their requirements 0, nothing else
# changed), so that the emerald comes and stays with nobody playing; the last stage too, and
# with two players (without that ROM). Obj59's last state is left out: it drops RunObjects'
# return address, which a state of its own does not have (RunObjects' states run it).
python3 -I - "$ROM" "$WORK/s2/norings.bin" "$WORK/s2" <<'PY'
import sys
rom = bytearray(open(sys.argv[1], 'rb').read())
req = rom[0x7756:0x778E]                            # SpecialStage_RingReq_Team, _Alone
assert req[:4] == b'\x28\x50\x8c\x78' and req[-4:] == b'\x64\x96\xbe\xbe', 'not the ring requirements'
rom[0x7756:0x778E] = bytes(0x38)
open(sys.argv[2], 'wb').write(rom)
d = open(sys.argv[3] + '/start-ss.nmds', 'rb').read()
def start(name, at):
    b = bytearray(d)
    for a, v in at.items(): b[76 + a] = v
    open(sys.argv[3] + '/start-' + name + '.nmds', 'wb').write(b)
start('sslast', {0xFE16: 6})                        # Current_Special_Stage
start('sstwo', {0xFFD9: 1, 0xFF8B: 1})              # Two_player_mode and its copy
PY
capture_emerald() {
    local d="$ST/ssemerald" f
    mkdir -p "$d"
    "$T/nmd-oracle" "$WORK/s2/norings.bin" --frames 4500 --sym "$SYM" --idle "$IDLE" --state "$WORK/s2/start-ss.nmds" \
        --pc MainGameLoop --capture Obj59 --capture RunObjects --capture SSTrack_Draw --capture-dir "$d" \
        --capture-every 7 --capture-max 400 > "$WORK/s2/capture-ssemerald.log" 2>&1 ||
        { tail -5 "$WORK/s2/capture-ssemerald.log"; exit 1; }
    python3 -I - "$d"/Obj59.*.nmds <<'PY'
import os, sys
for f in sys.argv[1:]:
    d = open(f, 'rb').read()
    o = 76 + int.from_bytes(d[42:44], 'big')        # a0
    if d[o + 0x24] == 8 and d[o + 0x2A:o + 0x2C] == b'\0\0': os.remove(f)
PY
    for f in "$d"/*.nmds; do b=$(basename "$f"); mv "$f" "$ST/${b%%.*}.ssemerald${b#*.}"; done
    rmdir "$d"
}
bg capture-ssemerald capture_emerald
# Debug mode (its cheat on, B to go in and out): items moved, picked and placed. In Emerald
# Hill 700 frames: with this pad the original, going on, crashes (an address error: a sprite
# with no mappings yet, its slot taken by a new object), and so does the C.
python3 -I - "$WORK/s2" <<'PY'
import sys
W = sys.argv[1]
for z in ('ehz', 'scz'):
    d = bytearray(open(W + '/start-%s.nmds' % z, 'rb').read())
    d[76 + 0xFFD2] = d[76 + 0xFFFA] = 1                 # Debug_options_flag, Debug_mode_flag
    open(W + '/start-debug%s.nmds' % z, 'wb').write(d)
p = ['0'] * 450 + ['10'] * 2 + ['0'] * 10 + ['1'] * 20 + ['2'] * 30 + ['8'] * 25 + ['4'] * 10
p += ['40'] * 2 + ['0'] * 4 + ['20'] * 2 + ['0'] * 4 + (['40'] * 2 + ['0'] * 3) * 6 + ['20'] * 2 + ['0'] * 3
p += ['40'] * 2 + ['60'] * 2 + ['40'] * 2 + ['0'] * 3 + ['9'] * 20 + ['20'] * 2 + ['0'] * 5 + ['6'] * 30
p += ['10'] * 2 + ['0'] * 60 + ['8'] * 30 + ['10'] * 2 + ['0'] * 5 + ['40', '0'] * 20 + ['20', '0'] * 3
p += ['5'] * 60 + ['10'] * 2 + ['0'] * 200
open(W + '/debugpad.txt', 'w').write('\n'.join(p) + '\n')
PY
capture_debug() {  # ZONE FRAMES
    local d="$ST/debug$1" f b
    mkdir -p "$d"
    "$T/nmd-oracle" "$ROM" --frames "$2" --sym "$SYM" --idle "$IDLE" --state "$WORK/s2/start-debug$1.nmds" \
        --pc MainGameLoop --input "$WORK/s2/debugpad.txt" --capture DebugMode --capture-dir "$d" \
        --capture-every 7 --capture-max 100 > "$WORK/s2/capture-debug$1.log" 2>&1 ||
        { tail -5 "$WORK/s2/capture-debug$1.log"; exit 1; }
    for f in "$d"/*.nmds; do b=$(basename "$f" .nmds); mv "$f" "$ST/${b%.*}.debug$1${b##*.}.nmds"; done
    rmdir "$d"
}
bg capture-debugehz capture_debug ehz 700
bg capture-debugscz capture_debug scz 1060
# The menus, the continue screen and the two players' results (menu_states.py: starts and pad
# scripts, a line of runs.txt each; the hybrids run the same below), and the sound driver's
# loading at the reset.
MENU="$WORK/s2/menus"; mkdir -p "$MENU"
python3 -I "$ROOT/sonic2/scripts/menu_states.py" "$WORK/s2/start-ehz.nmds" "$MENU"
MENU_OBJ="Setup2PResults_Act Setup2PResults_Zone Setup2PResults_Game Setup2PResults_SpecialAct
Setup2PResults_SpecialZone Obj21 LevelSelect2P_Controls Update2PLevSelSelection Chk2PZoneCompletion
ClearOld2PLevSelSelection MenuScreenTextToRAM OptionScreen_Controls OptionScreen_DrawSelected
OptionScreen_DrawUnselected LevSelControls LevelSelect_MarkFields LevelSelect_DrawSoundNumber
LevelSelect_DrawIcon CheckCheats ContinueScreen_LoadLetters SoundDriverLoad"
capture_menu() {  # NAME FRAMES [STATE PAD]
    local d="$ST/menu$1" log="$WORK/s2/capture-menu-$1.log" from=() f r
    [ -z "${3:-}" ] || from=(--state "$MENU/$3.nmds" --pc MainGameLoop --input "$MENU/$4.txt")
    mkdir -p "$d"
    "$T/nmd-oracle" "$ROM" --frames "$2" --sym "$SYM" --idle "$IDLE" "${from[@]}" \
        $(for r in $MENU_OBJ; do echo --capture "$r"; done) --capture-dir "$d" --capture-every 5 --capture-max 40 \
        > "$log" 2>&1 || { tail -5 "$log"; exit 1; }
    for f in "$d"/*.nmds; do
        [ -e "$f" ] || continue
        b=$(basename "$f"); mv "$f" "$ST/${b%%.*}.menu$1${b#*.}"
    done
    rmdir "$d"
}
bg capture-menu-reset capture_menu reset 60
while read -r n f s p; do bg "capture-menu-$n" capture_menu "$n" "$f" "$s" "$p" < /dev/null; done < "$MENU/runs.txt"
# Mecha Sonic's fight (ObjAF; DEZ's 1500 frames stop before the arena): DEZ walked into the
# arena (the camera locked) and back from under the landing, then the leader invincible with
# 99 lives and 50 rings (the boss hit by touch until defeated), resumed in WaitForVint's loop;
# every 23rd call to ObjAF (the body and its three children), up to 1500.
python3 -I - "$WORK/s2" <<'PY'
import sys
w = sys.argv[1]
open(w + '/dezboss.txt', 'w').write('\n'.join(['8'] * 306 + ['0'] * 30 + ['4'] * 45 + ['0'] * 100) + '\n')
open(w + '/idle.txt', 'w').write('\n'.join(['0'] * 12000) + '\n')
PY
"$T/nmd-oracle" "$ROM" --frames 450 --sym "$SYM" --idle "$IDLE" --state "$WORK/s2/start-dez.nmds" --pc MainGameLoop \
    --input "$WORK/s2/dezboss.txt" --state-out "$WORK/s2/dezboss.nmds" > "$WORK/s2/capture-dezboss.log" 2>&1 ||
    { tail -5 "$WORK/s2/capture-dezboss.log"; exit 1; }
python3 -I - "$WORK/s2/dezboss.nmds" <<'PY'
import sys
R = 76                                                     # RAM in an NMDS file
d = bytearray(open(sys.argv[1], 'rb').read())
assert d[R + 0xB440] == 0xAF and d[R + 0xEE00:R + 0xEE02] == b'\x02\x24', 'not in the arena'
d[R + 0xFE12] = 99                                         # Life_count
d[R + 0xFE20:R + 0xFE22] = b'\x00\x32'                     # Ring_count
d[R + 0xB02B] |= 2                                         # status_secondary: invincible
d[R + 0xB032:R + 0xB034] = b'\xff\xff'                     # invincibility_time
open(sys.argv[1], 'wb').write(d)
PY
mkdir -p "$ST/dezboss"
dezboss() {
"$T/nmd-oracle" "$ROM" --frames 12000 --sym "$SYM" --idle "$IDLE" --state "$WORK/s2/dezboss.nmds" --pc 3388 \
    --input "$WORK/s2/idle.txt" --capture ObjAF --capture-dir "$ST/dezboss" --capture-every 23 --capture-max 1500 \
    >> "$WORK/s2/capture-dezboss.log" 2>&1 || { tail -5 "$WORK/s2/capture-dezboss.log"; exit 1; }
for f in "$ST"/dezboss/*.nmds; do b=$(basename "$f"); mv "$f" "$ST/${b%%.*}.dezboss${b#*.}"; done
rmdir "$ST/dezboss"
}
bg capture-dezboss dezboss
# The other bosses: a level start from a star post just before each (bossstart.py), 380 frames
# until the boss comes, then the leader armed as for Mecha Sonic, going left and as long right,
# jumping: the boss's parts and what follows it (the explosions, the capsule, the results;
# after Death Egg's robot, the start of the ending). The hybrids run the same fights below.
# zone:its input:frames:every which call to the boss:its objects
BOSSES="ehz:40:9000:61:Obj56 cpz:25:9000:211:Obj5D arz:25:9000:61:Obj89 cnz:40:9000:61:Obj51
        htz:25:9000:61:Obj52 mcz:40:9000:61:Obj57 ooz:25:9000:23:Obj55 mtz:40:9000:41:Obj53,Obj54
        wfz:80:14000:151:ObjC5,ObjB2 dez:run:9000:53:ObjC7"
mkdir -p "$WORK/s2/boss"
for h in 25 40 80; do python3 -I "$ROOT/sonic2/scripts/bossstart.py" input "$WORK/s2/boss/fight$h.txt" 14000 $h; done
python3 -I "$ROOT/sonic2/scripts/bossstart.py" input "$WORK/s2/boss/fightrun.txt" 9000 40 400     # after Eggman first
boss() {  # ZONE INPUT FRAMES EVERY OBJ,...
    local s="$WORK/s2/boss/$1" log="$WORK/s2/capture-boss-$1.log" d="$ST/b$1" r
    mkdir -p "$d"
    python3 -I "$ROOT/sonic2/scripts/bossstart.py" start "$WORK/s2/base.nmds" "$s-start.nmds" "$1"
    "$T/nmd-oracle" "$ROM" --frames 380 --sym "$SYM" --idle "$IDLE" --state "$s-start.nmds" --pc MainGameLoop \
        --input "$WORK/s2/idle.txt" --state-out "$s.nmds" > "$log" 2>&1 || { tail -5 "$log"; exit 1; }
    python3 -I "$ROOT/sonic2/scripts/bossstart.py" arm "$s.nmds" "$1"
    "$T/nmd-oracle" "$ROM" --frames "$3" --sym "$SYM" --idle "$IDLE" --state "$s.nmds" --pc 3388 \
        --input "$WORK/s2/boss/fight$2.txt" $(for r in ${5//,/ } $BOSS_SHARED; do echo --capture "$r"; done) \
        --capture-dir "$d" --capture-every "$4" --capture-max 1000 >> "$log" 2>&1 || { tail -5 "$log"; exit 1; }
    for f in "$d"/*.nmds; do b=$(basename "$f"); mv "$f" "$ST/${b%%.*}.b$1${b#*.}"; done
    rmdir "$d"
}
BOSS_SHARED="Obj58 Boss_HandleHits Boss_MoveObject AnimateBoss Boss_LoadExplosion Obj3E Obj0D Obj3A"
for b in $BOSSES; do bg "capture-boss-${b%%:*}" boss ${b//:/ }; done
# The game's three endings (0 emeralds; 7; Tails, on a PAL console), from its start; the first
# and the last to the credits' end and the logo, where START goes back to the SEGA screen.
ENDINGS="sonic:0:0:16000 super:7:0:8000 tails:0:2:14000"
python3 -I - "$WORK/s2/endpad.txt" <<'PY'
import sys
open(sys.argv[1], 'w').write('\n'.join('80' if f % 50 < 2 else '0' for f in range(16000)) + '\n')
PY
ENDING_OBJ="ObjCA ObjCB ObjCC ObjCD ObjCE ObjCF EndingSequence_LoadCharacterArt EndingSequence_LoadFlickyArt
EndgameLogoFlash ShowCreditsScreen loc_B272"
ending() {  # NAME EMERALDS PLAYER_MODE FRAMES
    python3 -I "$ROOT/sonic2/scripts/bossstart.py" ending "$WORK/s2/base.nmds" "$WORK/s2/boss/end$1.nmds" "$2" "$3"
    if [ "$1" = tails ]; then python3 -I - "$WORK/s2/boss/end$1.nmds" <<'PY'
import sys
d = bytearray(open(sys.argv[1], 'rb').read()); d[76 + 0xFFF8] |= 0x40; open(sys.argv[1], 'wb').write(d)
PY
    fi
    local d="$ST/end$1" log="$WORK/s2/capture-end-$1.log" r
    mkdir -p "$d"
    "$T/nmd-oracle" "$ROM" --frames "$4" --sym "$SYM" --idle "$IDLE" --state "$WORK/s2/boss/end$1.nmds" \
        --pc MainGameLoop --input "$WORK/s2/idle.txt" $(for r in $ENDING_OBJ; do echo --capture "$r"; done) \
        --capture-dir "$d" --capture-every 13 --capture-max 400 > "$log" 2>&1 || { tail -5 "$log"; exit 1; }
    for f in "$d"/*.nmds; do b=$(basename "$f"); mv "$f" "$ST/${b%%.*}.end$1${b#*.}"; done
    rmdir "$d"
}
for b in $ENDINGS; do bg "capture-end-${b%%:*}" ending ${b//:/ }; done
join captures
phase captures
for r in "${ROUTINES[@]}"; do n=("$ST/$r".*.nmds); [ -e "${n[0]}" ] || n=(); echo "captured: $r ${#n[@]} (real states)"; done

# Fuzzed and edge states.
statefuzz "$(first "$ST"/RandomNumber.*.nmds)" --out "$FZ" --name RandomNumber --delta --count 500 \
    --rand FFF636.l=0-FFFFFFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 11 > /dev/null
for v in 0 1 FFFFFFFF 2A6D365A 80000000 0000FFFF FFFF0000; do   # seed 0 resets; carries
    statefuzz "$(first "$ST"/RandomNumber.*.nmds)" --out "$FZ" --name "RandomNumber-edge$v" --delta --count 1 \
        --value "FFF636.l=$v" > /dev/null
done

# V_Int: every Vint routine (0 = a lag frame) from the captured screens, the water (all of the
# screen or not), the HINT line ($5C: the updates now or after the HINT), PAL, the demo
# timer, the teleport flash (two players), pause, the sound queue (pause / unpause IDs);
# sweeps: the HINT line, the teleport timer, the lag frame's game mode.
VF=(--rand FFF64E.b=0-1 --rand FFF625.b=0-FF --rand FFFFF8.b=0-FF --rand FFF614.w=0-3
    --rand FFF730.b=0-1 --rand FFF622.b=0-20 --rand FFF63A.w=0-1 --rand FFFFE0.b=0-FF --rand FFFFE1.b=0-FF
    --rand FFFFE4.b=FC-FF)
# Outside the special stage, every routine but its own ($0A: its DPLCs and DMA queue on a
# level's RAM make the original fault, as never in the game; it is fuzzed from its states below).
i=0
for b in $(ls "$ST"/V_Int.*.nmds | grep -v '/V_Int\.ss' | awk 'NR % 40 == 1'); do
    statefuzz "$b" --out "$FZ" --name "V_Int-r$i" --count 20 --rand FFF62A.b=0-8:2 "${VF[@]}" --seed $((100 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "V_Int-q$i" --count 20 --rand FFF62A.b=C-1A:2 "${VF[@]}" --seed $((300 + i)) > /dev/null
    i=$((i + 1))
done
VB="$(first "$ST"/V_Int.ehz*.nmds)"
statefuzz "$VB" --out "$FZ" --name V_Int-hint --sweep FFF625.b=0-FF --value FFF62A.b=8 --seed 140 > /dev/null
statefuzz "$VB" --out "$FZ" --name V_Int-tele --sweep FFF622.b=0-FF --value FFF62A.b=8 --value FFF63A.w=0 --seed 141 > /dev/null
for gm in 00 04 08 0C 88 8C 10; do
    statefuzz "$VB" --out "$FZ" --name "V_Int-lag$gm" --count 4 --value FFF62A.b=0 --value FFF600.b=$gm \
        --rand FFF730.b=0-1 --rand FFF64E.b=0-1 --rand FFFFF8.b=0-FF --seed 142 > /dev/null
done
# sndDriverInput: the Z80 driver ready ($80 in zVar.QueueToPlay) or not, both music slots
# (the pause / unpause IDs $FE / $FF), the sound slots and the driver's queue taken or free.
statefuzz "$VB" --out "$FZ" --name V_Int-snd --count 300 --rand FFF62A.b=2-8:2 --rand z1B88.b=7F-80 \
    --rand FFFFE0.b=0-FF --rand FFFFE1.b=0-3 --rand FFFFE2.b=0-3 --rand FFFFE3.b=0-3 --rand FFFFE4.b=F0-FF \
    --rand z1B89.b=0-1 --rand z1B8A.b=0-1 --rand z1B8B.b=0-1 --rand z1B8C.b=0-1 --seed 143 > /dev/null
statefuzz "$VB" --out "$FZ" --name V_Int-music --sweep FFFFE0.b=0-FF --value FFF62A.b=8 --value z1B88.b=80 --seed 144 > /dev/null
# The special stage's Vint routine: the track's drawing index, orientation, plane A page,
# speed factors (SSAnim_Base_Duration's index) and timers (sweep: the duration timer, $80
# and $81 where bgt's overflow matters).
SB="$(first "$ST"/V_Int.ss*.nmds || true)"
if [ -n "$SB" ]; then
    statefuzz "$SB" --out "$FZ" --name V_Int-ss --count 300 --value FFF62A.b=0A --rand FFDB0D.b=0-7 \
        --rand FFDB0C.b=0-1 --rand FFDB0E.b=0-1 --rand FFDB0F.b=0-1 --rand FFDB16.w=0-E:2 --rand FFDB12.w=0-E:2 \
        --rand FFDB1F.b=0-FF --rand FFDB21.b=0-FF --seed 150 > /dev/null
    statefuzz "$SB" --out "$FZ" --name V_Int-ssdur --sweep FFDB1F.b=0-FF --value FFF62A.b=0A --seed 151 > /dev/null
    statefuzz "$SB" --out "$FZ" --name V_Int-sspause --count 20 --value FFF62A.b=10 --value FFF600.b=10 \
        --rand FFDB11.b=0-1 --seed 152 > /dev/null
fi
# H_Int: the flag, the updates left for it, register 1, and two players' mode (its lower
# half waits for the HBlank bit, which reads 1 inside an HINT handler: contract).
for b in $(ls "$ST"/H_Int.attract*.nmds | awk 'NR % 10 == 1'); do   # the two-player demo's lines
    statefuzz "$b" --out "$FZ" --name "H_Int-on$(basename "$b" .nmds | tr -dc 0-9)" --count 1 --value FFF644.w=1 --seed 199 > /dev/null
done
for b in $(ls "$ST"/H_Int.*.nmds | awk 'NR % 40 == 1'); do
    statefuzz "$b" --out "$FZ" --name "H_Int-r$i" --count 40 --rand FFF644.w=0-1 \
        --rand FFF64F.b=0-1 --rand FFF60C.w=0-FFFF --rand FFFFD8.w=0-1 --seed $((200 + i)) > /dev/null
    i=$((i + 1))
done
# Boot: registers (VDPSetupGame keeps d1 around its DMA fill), two players' extra plane
# (ClearScreen), the last frame's buttons (ReadJoypads: held and pressed).
statefuzz "$(first "$ST"/VDPSetupGame.*.nmds)" --out "$FZ" --name VDPSetupGame-r --count 30 \
    --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --rand d7=0-FFFFFFFF --rand a2=0-FFFFFFFF --seed 400 > /dev/null
statefuzz "$(first "$ST"/JoypadInit.*.nmds)" --out "$FZ" --name JoypadInit-r --count 20 \
    --rand d0=0-FFFFFFFF --seed 401 > /dev/null
i=0
for b in $(ls "$ST"/ClearScreen.*.nmds | awk 'NR % 5 == 1'); do
    statefuzz "$b" --out "$FZ" --name "ClearScreen-r$i" --count 10 --rand FFFFD8.w=0-1 \
        --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --rand a1=0-FFFFFFFF --seed $((410 + i)) > /dev/null
    i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ReadJoypads.*.nmds | awk 'NR % 40 == 1'); do
    statefuzz "$b" --out "$FZ" --name "ReadJoypads-r$i" --count 20 --rand FFF604.w=0-FFFF \
        --rand FFF606.w=0-FFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed $((450 + i)) > /dev/null
    i=$((i + 1))
done

# TailsNameCheat: every step of the code, any press (one of its directions or not).
i=0
for b in $(ls "$ST"/TailsNameCheat.*.nmds | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "TailsNameCheat-r$i" --count 30 --rand FFFFD4.w=0-6 \
        --rand FFF605.b=0-FF --rand FFFFF8.b=0-FF --rand d0=0-FFFFFFFF --seed $((520 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "TailsNameCheat-s$i" --count 1 --sweep FFFFD4.w=0-4 \
        --value FFF605.b=1 > /dev/null
    i=$((i + 1))
done

# The sound queue and the plane maps, from any state: IDs (music slot taken or not; an object
# on screen or not), maps from RAM or ROM to any VRAM address (a VRAM write command, every
# line's too: from $4000xxxx to $6000xxxx) and size.
SB0="$(first "$ST"/ReadJoypads.attract*.nmds)"
for r in PlayMusic PlaySound PlaySound2 PlaySoundLocal; do
    statefuzz "$SB0" --out "$FZ" --name "$r-r" --count 40 --rand d0=0-FFFFFFFF --rand FFFFE0.l=0-FFFFFFFF \
        --rand FFFFE4.b=0-FF --rand a0=FFB000-FFD000 --rand "(a0+1).b=0-FF" --seed 500 > /dev/null
done
for r in PlaneMapToVRAM_H40 PlaneMapToVRAM_H80_SpecialStage PlaneMapToVRAM_H80_Sega; do
    for src in rom:0-F0000 ram:FFFF0000-FFFFB000; do      # maps from ROM or from RAM (Chunk_Table on)
        statefuzz "$SB0" --out "$FZ" --name "$r-${src%%:*}" --count 20 --rand d0=40000000-60000000 \
            --rand d0.w=0-3 --rand d1=0-3F --rand d2=0-1F --rand "a1=${src#*:}:2" --rand d3=0-FFFFFFFF --rand d4=0-FFFFFFFF --seed 510 > /dev/null
    done
done

# Level_SetPlayerMode and InitPlayers: any game mode (the pre-level demo $88 or not), one or
# two players, any player option or mode (0-2, and 3: Tails' branch), any zone, any position.
i=0
for b in $(ls "$ST"/InitPlayers.*.nmds | awk 'NR % 3 == 1'); do
    statefuzz "$b" --out "$FZ" --name "InitPlayers-r$i" --count 20 --rand FFFF70.w=0-3 \
        --rand FFFE10.b=0-11 --rand FFB008.w=0-FFFF --rand FFB00C.w=0-FFFF --rand d0=0-FFFFFFFF --seed $((600 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "InitPlayers-z$i" --count 1 --sweep FFFE10.b=0-10 --value FFFF70.w=0 > /dev/null
    i=$((i + 1))
done
for b in $(ls "$ST"/Level_SetPlayerMode.*.nmds | awk 'NR % 3 == 1'); do
    statefuzz "$b" --out "$FZ" --name "Level_SetPlayerMode-r$i" --count 20 --rand FFF600.b=0-FF \
        --rand FFFFD8.w=0-1 --rand FFFF72.w=0-FFFF --seed $((640 + i)) > /dev/null
    for gm in 08 0C 88 8C; do
        statefuzz "$b" --out "$FZ" --name "Level_SetPlayerMode-g$gm-$i" --count 2 --value FFF600.b=$gm \
            --rand FFFFD8.w=0-1 --rand FFFF72.w=0-2 --seed $((660 + i)) > /dev/null
    done
    i=$((i + 1))
done

# RunObjects: the teleport flag, any game mode (a level, its demo or not), one or two players,
# the main character's routine (6 and up: dead, the level's objects paused and displayed),
# and every object's on-screen bit (the paused ones displayed or not). Not from the special
# stage's states: its first object is not Obj01 (a routine poked there faults the original).
i=0
for b in $(ls "$ST"/RunObjects.*.nmds | grep -v '/RunObjects\.ss' | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "RunObjects-r$i" --count 10 --rand FFF623.b=0-1 \
        --rand FFFFD8.w=0-1 --rand FFB024.b=0-A:2 --seed $((700 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "RunObjects-d$i" --count 4 --value FFF623.b=0 --value FFFFD8.w=0 \
        --rand FFB024.b=6-A:2 --seed $((740 + i)) > /dev/null
    i=$((i + 1))
done
for gm in 04 08 0C 10; do
    statefuzz "$(first "$ST"/RunObjects.ehz*.nmds)" --out "$FZ" --name "RunObjects-g$gm" --count 2 \
        --value FFF600.b=$gm --value FFF623.b=0 --rand FFFFD8.w=0-1 --seed 780 > /dev/null
done

# BuildSprites: the HUD and rings or not (Level_started_flag), any camera (objects off screen
# on any side, the approximate y check's wrap), one player (BuildSprites_2P has
# its own suite). DrawSprite and ChkDrawSprite: any flip, piece count, position (x 0 in the table: 1),
# art tile and sprite count (the table full at $50).
i=0
for b in $(ls "$ST"/BuildSprites.*.nmds | grep -v '/BuildSprites\.ss' | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "BuildSprites-r$i" --count 10 --rand FFF711.b=0-1 \
        --rand FFEEF0.w=0-FFFF --rand FFEEF4.w=0-FFFF --rand FFEE00.w=0-FFFF --rand FFEE04.w=0-FFFF --seed $((800 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "BuildSprites-n$i" --count 2 --rand FFF711.b=0-1 --seed $((840 + i)) > /dev/null
    i=$((i + 1))
done
for r in DrawSprite ChkDrawSprite; do
    i=0
    for b in $(ls "$ST/$r".*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 20 --rand d4=0-FF --rand d5=0-5F \
            --rand d1.w=0-7 --rand d2=0-FFFFFFFF --rand d3=0-FFFFFFFF --rand a3=0-FFFF --seed $((880 + i)) > /dev/null
        statefuzz "$b" --out "$FZ" --name "$r-x$i" --count 60 --rand d4=0-3 --rand d5=0-4F \
            --rand d3.w=0-1FF --seed $((920 + i)) > /dev/null
        i=$((i + 1))
    done
done

# Edge states for BuildSprites, made from captured ones: the table full (80 copies of the main
# character in the dynamic objects, two display lists of 40), and every multi-sprite object
# shown (render_flags bit 6) with bit 4 set (its exact y check), on screen at heights above,
# across and below it, half of them with a main sprite.
python3 -I - "$FZ" $(ls "$ST"/BuildSprites.*.nmds | grep -v '/BuildSprites\.ss') <<'PY2'
import sys, os
R = 76
def ram(a): return R + (a & 0xFFFF)
out = sys.argv[1]
for n, path in enumerate(sys.argv[2:]):
    d = bytearray(open(path, 'rb').read())
    full = bytearray(d)
    if n % 40: full = None
    sonic = d[ram(0xFFB000):ram(0xFFB040)]
    for lst in range(2 if full else 0):
        base = 0xFFAC00 + 0x80 * (3 + lst)
        full[ram(base):ram(base) + 2] = (80).to_bytes(2, 'big')
        for k in range(40):
            o = 0xFFB400 + 0x40 * (40 * lst + k)
            full[ram(o):ram(o) + 0x40] = sonic
            x = (int.from_bytes(sonic[8:10], 'big') + 4 * k - 80) & 0xFFFF
            full[ram(o) + 8:ram(o) + 10] = x.to_bytes(2, 'big')
            full[ram(base) + 2 + 2 * k:ram(base) + 4 + 2 * k] = (o & 0xFFFF).to_bytes(2, 'big')
    if full: open(os.path.join(out, 'BuildSprites-full.%05d.nmds' % n), 'wb').write(full)
    shown = set()                                  # the objects in the display lists
    for lst in range(8):
        base = 0xFFAC00 + 0x80 * lst
        cnt = int.from_bytes(d[ram(base):ram(base) + 2], 'big') // 2
        for k in range(min(cnt, 63)):
            shown.add(0xFF0000 | int.from_bytes(d[ram(base) + 2 + 2 * k:ram(base) + 4 + 2 * k], 'big'))
    rd = lambda a: int.from_bytes(d[ram(a):ram(a) + 2], 'big')
    cx, cy = rd(0xFFEE00), rd(0xFFEE04)
    for o in sorted(shown):
        if not (d[ram(o)] and d[ram(o) + 1] & 0x40): continue
        for v, dy in enumerate((-300, -60, -8, 0, 100, 230, 260, 400)):   # above, edges, on, below
            m = bytearray(d)
            m[ram(o) + 1] |= 0x10
            if v % 2 and not m[ram(o) + 0xB]: m[ram(o) + 0xB] = 1   # a main sprite (mainspr_mapframe)
            m[ram(o) + 8:ram(o) + 10] = ((cx + 160) & 0xFFFF).to_bytes(2, 'big')
            m[ram(o) + 0xC:ram(o) + 0xE] = ((cy + dy) & 0xFFFF).to_bytes(2, 'big')
            open(os.path.join(out, 'BuildSprites-multi%d.%05d.nmds' % (v, n)), 'wb').write(m)
        break
PY2
# The camera: DeformBgLayer with its locks (Deform, Scroll_lock and P2's), debug mode (Sky
# Chase's camera), one or two players, Tails alone; ScrollHoriz with the spin dash delay, the
# teleport flag, any player and camera x and bounds; ScrollVerti in the air or not, rolling,
# any speed, the wrapping level (Camera_Min_Y_pos -$100), the bias (d3: $60 or not), the
# max y changing (Camera_Max_Y_Pos_Changing); the flag setters with any position and flags.
i=0
for b in $(ls "$ST"/DeformBgLayer.*.nmds | grep -v '/DeformBgLayer\.ss' | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "DeformBgLayer-r$i" --count 10 --rand FFEEDC.b=0-1 --rand FFEEBE.b=0-1 \
        --rand FFEEBF.b=0-1 --rand FFFE08.w=0-1 --rand FFFFD8.w=0-1 --rand FFFF70.w=0-2 --seed $((1000 + i)) > /dev/null
    i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ScrollHoriz.*.nmds | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "ScrollHoriz-r$i" --count 20 --rand FFF623.b=0-1 \
        --rand "(a5+0).w=0-FFFF" --rand "(a5+2).w=0-FC:4" --rand "(a0+8).w=0-FFFF" --rand "(a1+0).w=0-FFFF" \
        --rand "(a2+0).w=0-FFFF" --rand "(a2+2).w=0-FFFF" --seed $((1100 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "ScrollHoriz-n$i" --count 20 --value FFF623.b=0 --value "(a5+0).w=0" \
        --rand "(a0+8).w=0-400" --rand "(a1+0).w=0-400" --seed $((1140 + i)) > /dev/null
    i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ScrollVerti.*.nmds | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "ScrollVerti-r$i" --count 20 --rand "(a0+C).w=0-FFFF" \
        --rand "(a0+22).b=0-7" --rand "(a0+14).w=0-FFFF" --rand "(a1+0).w=0-FFFF" --rand FFEECC.w=FEFF-FF01 \
        --rand FFEEDE.b=0-1 --rand d3.w=5F-61 --rand "(a2+4).w=0-FFFF" --rand "(a2+6).w=0-FFFF" --seed $((1200 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "ScrollVerti-n$i" --count 30 --rand "(a0+C).w=0-300" \
        --rand "(a0+22).b=0-7" --rand "(a0+14).w=F000-FFFF" --rand "(a1+0).w=0-300" --rand FFEEDE.b=0-1 \
        --rand d3.w=5F-61 --seed $((1240 + i)) > /dev/null
    i=$((i + 1))
done
for r in SetHorizScrollFlags SetVertiScrollFlags; do
    i=0
    for b in $(ls "$ST/$r".*.nmds | awk 'NR % 20 == 1'); do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 20 --rand "(a1+0).w=0-FFFF" --rand "(a2+0).b=0-FF" \
            --rand "(a3+0).b=0-FF" --rand d4=0-FFFFFFFF --seed $((1300 + i)) > /dev/null
        i=$((i + 1))
    done
done

# The background scroll: the title (camera x, the ripple's index and frame count), Emerald
# Hill with one or two players (camera x near $8000 too: the ground's DIVS overflows), the
# minimal scroll (also Wood and Metropolis: the same code; no zone captures Minimal or Wood,
# so Metropolis' states stand in), Sky Chase with the Tornado's speeds and debug mode.
SC=(--rand FFEE00.w=0-FFFF --rand FFEE0C.w=0-FFFF --rand FFA800.w=0-FFFF --rand FFFE0F.b=0-FF)
i=0
for b in $(ls "$ST"/SwScrl_Title.*.nmds | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name "SwScrl_Title-r$i" --count 20 "${SC[@]}" --seed $((1500 + i)) > /dev/null
    i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SwScrl_EHZ.*.nmds | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name "SwScrl_EHZ-r$i" --count 20 "${SC[@]}" --rand FFFFD8.w=0-1 \
        --rand FFEE20.w=0-FFFF --rand FFEE24.w=0-FFFF --rand FFF616.l=0-FFFFFFFF --seed $((1600 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "SwScrl_EHZ-o$i" --count 20 --rand FFEE00.w=7000-9000 \
        --rand FFEE20.w=7000-9000 --rand FFFFD8.w=0-1 --seed $((1650 + i)) > /dev/null
    i=$((i + 1))
done
for f in "$ST"/SwScrl_MTZ.*.nmds; do
    b=$(basename "$f"); cp "$f" "$ST/SwScrl_Minimal.${b#*.}"; cp "$f" "$ST/SwScrl_WZ.${b#*.}"
done
for r in SwScrl_Minimal SwScrl_WZ SwScrl_MTZ; do
    i=0
    for b in $(ls "$ST/$r".*.nmds | awk 'NR % 10 == 1'); do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 20 --rand FFEEB0.w=0-FFFF --rand FFEEB2.w=0-FFFF \
            --rand FFEE00.w=0-FFFF --rand FFEE08.l=0-FFFFFFFF --rand FFEE0C.l=0-FFFFFFFF --seed $((1700 + i)) > /dev/null
        i=$((i + 1))
    done
done
i=0
for b in $(ls "$ST"/SwScrl_SCZ.*.nmds | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name "SwScrl_SCZ-r$i" --count 20 --rand FFFE08.w=0-1 --rand FFF736.w=0-FFFF \
        --rand FFF738.w=0-FFFF --rand FFEE00.w=0-FFFF --rand FFEE04.w=0-FFFF --rand FFEE40.b=0-FF --rand FFEE41.b=0-FF \
        --rand FFEEB0.w=0-FFFF --seed $((1800 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name "SwScrl_SCZ-n$i" --count 20 --value FFFE08.w=0 --rand FFF736.w=0-10 \
        --rand FFF738.w=FFF0-FFFF --seed $((1850 + i)) > /dev/null
    i=$((i + 1))
done

# The other zones' background scroll: any camera (both players'), BG position and offsets,
# one or two players, the act, the ripple's index and frame counts, Hill Top's earthquake and
# any zone's screen shake (Death Egg's timer about to end). Casino Night's camera y stays in
# the level (y / 64 past its band table makes the original's line count run away: it
# decrements it unchecked per rippling band).
ZF1=(--rand FFEE00.w=0-FFFF --rand FFEE08.l=0-FFFFFFFF --rand FFEE0C.l=0-FFFFFFFF --rand FFEE10.l=0-FFFFFFFF
     --rand FFEEB0.w=0-FFFF --rand FFEEB2.w=0-FFFF --rand FFEEB4.w=0-FFFF --rand FFEEB6.w=0-FFFF --rand FFEEB8.w=0-FFFF
     --rand FFEE20.w=0-FFFF --rand FFEE28.l=0-FFFFFFFF --rand FFF672.l=0-FFFFFFFF)
ZF2=(--rand FFFFD8.w=0-1 --rand FFFE11.b=0-1 --rand FFFE0F.b=0-FF --rand FFFE04.w=0-FFFF --rand FFA800.w=0-FFFF
     --rand FFA822.w=0-FFFF --rand FFEEBC.b=0-1 --rand FFEEBD.b=0-1 --rand FFF660.w=0-2 --rand FFF616.l=0-FFFFFFFF)
j=0
for r in SwScrl_WFZ SwScrl_HTZ SwScrl_HPZ SwScrl_OOZ SwScrl_MCZ SwScrl_CNZ SwScrl_CPZ SwScrl_DEZ SwScrl_ARZ; do
    y=0-FFFF; [ $r = SwScrl_CNZ ] && y=0-7FF
    i=0
    for b in $(ls "$ST/$r".*.nmds | awk 'NR % 10 == 1'); do
        statefuzz "$b" --out "$FZ" --name "$r-a$i" --count 20 "${ZF1[@]}" --rand FFEE04.w=$y \
            --rand FFEE24.w=$y --seed $((2100 + 50 * j + i)) > /dev/null
        statefuzz "$b" --out "$FZ" --name "$r-b$i" --count 20 "${ZF2[@]}" --rand FFEE04.w=$y \
            --rand FFEE24.w=$y --rand FFEE00.w=0-FFFF --rand FFEE0C.w=0-7FF --seed $((2600 + 50 * j + i)) > /dev/null
        i=$((i + 1))
    done
    j=$((j + 1))
done

# The objects manager: any camera x (going forward or back, by any number of chunks), the
# last chunk, the state (Init again: the layout reloaded; two players: the original's 2P
# manager), the respawn table's counters and bits; and with every dynamic slot taken (no
# object loads: the pointers stop there). Allocation from any slot, two players' blocks.
python3 -I - "$ST" "$FZ" <<'PY3'
import glob, os, sys
st, out = sys.argv[1], sys.argv[2]
ram = lambda a: 76 + (a & 0xFFFF)
for r in ('ObjectsManager', 'ObjectsManager_Main', 'ChkLoadObj', 'AllocateObject'):
    for n, f in enumerate(sorted(glob.glob(os.path.join(st, r + '.*.nmds')))[::25]):
        d = bytearray(open(f, 'rb').read())
        for i in range(0x70): d[ram(0xB400 + 0x40 * i)] = d[ram(0xB400 + 0x40 * i)] or 1
        open(os.path.join(out, '%s-full.%05d.nmds' % (r, n)), 'wb').write(d)
PY3
OM=(--rand FFEE00.w=0-3FFF --rand FFF76E.w=0-3F80:80 --rand FFFC00.l=0-FFFFFFFF --rand FFFC04.l=0-FFFFFFFF
    --rand FFFC08.l=0-FFFFFFFF --rand FFFC40.l=0-FFFFFFFF)
for r in ObjectsManager ObjectsManager_Main; do
    i=0
    for b in $(ls "$ST/$r".*.nmds | grep -v "/$r\.ss" | awk 'NR % 20 == 1'); do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 20 "${OM[@]}" --seed $((2900 + i)) > /dev/null
        statefuzz "$b" --out "$FZ" --name "$r-s$i" --count 10 --rand FFF76C.b=0-2:2 --rand FFFFD8.w=0-1 \
            --rand FFEE00.w=0-3FFF --seed $((2950 + i)) > /dev/null
        i=$((i + 1))
    done
done
i=0
for b in $(ls "$ST"/ObjectsManager_Init.*.nmds | awk 'NR % 2 == 1'); do
    statefuzz "$b" --out "$FZ" --name "ObjectsManager_Init-r$i" --count 20 --rand FFEE00.w=0-3FFF \
        --rand FFFFD8.w=0-1 --rand FFFE11.b=0-1 --seed $((3000 + i)) > /dev/null
    i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ChkLoadObj.*.nmds | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "ChkLoadObj-r$i" --count 20 --rand d2.b=0-FF --rand FFFFD8.w=0-1 \
        --rand FFFC02.l=0-FFFFFFFF --rand FFFC06.l=0-FFFFFFFF --rand FFFC0A.l=0-FFFFFFFF --rand FFFC40.l=0-FFFFFFFF \
        --seed $((3050 + i)) > /dev/null
    i=$((i + 1))
done
for r in AllocateObject AllocateObjectAfterCurrent AllocateObject_2P; do
    base=("$ST/$r".*.nmds); [ -e "${base[0]}" ] || base=("$ST"/AllocateObject.*.nmds)
    i=0
    for b in $(printf '%s\n' "${base[@]}" | awk 'NR % 20 == 1'); do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 20 --rand FFFFD8.w=0-1 \
            --rand a0=FFFFB000-FFFFD040:40 --rand a3=FFFFBE00-FFFFCD00:300 --seed $((3100 + i)) > /dev/null
        i=$((i + 1))
    done
done
python3 -I - "$ST" "$FZ" <<'PY3'
import glob, os, sys
st, out = sys.argv[1], sys.argv[2]
ram = lambda a: 76 + (a & 0xFFFF)
for r in ('AllocateObjectAfterCurrent', 'AllocateObject_2P'):
    fs = sorted(glob.glob(os.path.join(st, r + '.*.nmds'))) or sorted(glob.glob(os.path.join(st, 'AllocateObject.*.nmds')))
    for n, f in enumerate(fs[::25]):
        d = bytearray(open(f, 'rb').read())
        for a in range(0xB000, 0xD000, 0x40): d[ram(a)] = d[ram(a)] or 1
        open(os.path.join(out, '%s-full.%05d.nmds' % (r, n)), 'wb').write(d)
PY3

# The rings: any camera (both players'), one or two players, the window's pointers anywhere in
# the table, sparkles at any frame; the layout of any zone and act (Setup, Init); the players
# on a ring of their window (each side and corner, ducking, the hit's invulnerability at
# $59-$5B, any y radius).
for r in RingsManager RingsManager_Main; do
    i=0
    for b in $(ls "$ST/$r".*.nmds | grep -v "/$r\.ss" | awk 'NR % 20 == 1'); do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 20 --rand FFEE00.w=0-3FFF --rand FFEE20.w=0-3FFF \
            --rand FFFFD8.w=0-1 --rand FFF712.w=E800-ED00:6 --rand FFF714.w=E800-ED00:6 --rand FFF716.w=E800-ED00:6 \
            --rand FFF718.w=E800-ED00:6 --seed $((3200 + i)) > /dev/null
        i=$((i + 1))
    done
done
for r in RingsManager_Init RingsManager_Setup; do
    i=0
    for b in "$ST/$r".*.nmds; do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 10 --rand FFFE10.b=0-10 --rand FFFE11.b=0-1 \
            --rand FFEE00.w=0-3FFF --seed $((3300 + i)) > /dev/null
        i=$((i + 1))
    done
done
python3 -I - "$ST" "$FZ" <<'PY3'
import glob, os, random, sys
st, out = sys.argv[1], sys.argv[2]
ram = lambda a: 76 + (a & 0xFFFF)
rd = lambda d, a: int.from_bytes(d[ram(a):ram(a) + 2], 'big')
rng = random.Random(33)
n = 0
for f in sorted(glob.glob(os.path.join(st, 'Touch_Rings.*.nmds')))[::4]:
    d = bytes(open(f, 'rb').read())
    a0 = int.from_bytes(d[8 + 32:8 + 36], 'big')      # a0: the player
    p2 = (a0 & 0xFFFF) != 0xB000
    s, e = rd(d, 0xF716 if p2 else 0xF712), rd(d, 0xF718 if p2 else 0xF714)
    if s >= e: continue
    for k in range(12):
        m = bytearray(d)
        ring = s + 6 * rng.randrange((e - s) // 6)
        m[ram(ring):ram(ring) + 2] = b'\0\0'
        x, y = rd(m, ring + 2), rd(m, ring + 4)
        dx, dy = rng.choice((-14, -13, -6, 0, 8, 9, 10)), rng.choice((-30, -20, -10, 0, 10, 20, 21, 22))
        m[ram(a0 + 8):ram(a0 + 10)] = ((x + dx) & 0xFFFF).to_bytes(2, 'big')
        m[ram(a0 + 0xC):ram(a0 + 0xE)] = ((y + dy) & 0xFFFF).to_bytes(2, 'big')
        m[ram(a0 + 0x16)] = rng.choice((0x0E, 0x13, 0x10, 3))
        m[ram(a0 + 0x1A)] = rng.choice((0x4D, 0x4D, 0, 0x10))
        m[ram(a0 + 0x30):ram(a0 + 0x32)] = rng.choice((0, 0, 0x59, 0x5A, 0x5B)).to_bytes(2, 'big')
        open(os.path.join(out, 'Touch_Rings-on%d.%05d.nmds' % (k, n)), 'wb').write(m)
    n += 1
PY3

# The background layers' redraw flags: any position, delta (d4 / d5), flag and redraw bytes,
# the bit (d6); 16-pixel crossings both ways (small deltas around a block's edge); Aquatic
# Ruin's target far ahead, behind or on the BG. A routine without real states (no zone
# calls it in the captures) borrows SetHorizVertiScrollFlagsBG's.
BGF=(--rand FFEE08.l=0-FFFFFFFF --rand FFEE0C.l=0-FFFFFFFF --rand FFEE10.l=0-FFFFFFFF --rand FFEE18.l=0-FFFFFFFF
     --rand FFEE42.l=0-FFFFFFFF --rand FFEE46.b=0-FF --rand FFEE52.l=0-FFFFFFFF --rand FFEE56.b=0-FF
     --rand d6.b=0-6 --rand d0=0-FFFFFFFF --rand d3=0-FFFFFFFF --rand FFF672.l=0-FFFFFFFF)
for r in SetHorizVertiScrollFlagsBG SetHorizScrollFlagsBG SetVertiScrollFlagsBG SetVertiScrollFlagsBG2 \
         SetHorizScrollFlagsBG_ARZ SetHorizScrollFlagsBG2 SetHorizScrollFlagsBG3; do
    base=("$ST/$r".*.nmds); [ -e "${base[0]}" ] || base=("$ST"/SetHorizVertiScrollFlagsBG.*.nmds "$ST"/SwScrl_EHZ.*.nmds)
    i=0
    for b in $(printf '%s\n' "${base[@]}" | awk 'NR % 10 == 1' | head -20); do
        statefuzz "$b" --out "$FZ" --name "$r-r$i" --count 20 "${BGF[@]}" --rand d4=0-FFFFFFFF \
            --rand d5=0-FFFFFFFF --seed $((1900 + i)) > /dev/null
        statefuzz "$b" --out "$FZ" --name "$r-e$i" --count 30 --rand FFEE08.w=0-40 --rand FFEE0C.w=0-40 \
            --rand FFEE10.w=0-40 --rand FFEE18.w=0-40 --rand FFEE42.b=0-FF:10 --rand FFEE43.b=0-FF:10 \
            --rand FFEE44.b=0-FF:10 --rand FFEE46.b=0-FF:10 --rand d4=FFF00000-FFFFFFFF --rand d5=0-FFFFF \
            --rand d6.b=0-6 --rand FFF672.w=0-80 --seed $((1950 + i)) > /dev/null
        statefuzz "$b" --out "$FZ" --name "$r-f$i" --count 20 --rand FFEE08.w=0-40 --rand FFEE0C.w=0-40 \
            --rand FFEE10.w=0-40 --rand FFEE18.w=0-40 --rand d4=0-FFFFF --rand d5=FFF00000-FFFFFFFF \
            --rand d0=0-40FFFF --rand d3=0-40FFFF --rand d6.b=0-6 --seed $((2000 + i)) > /dev/null
        i=$((i + 1))
    done
done

# RunDynamicLevelEvents: the bottom edge moving to its target (up, down, in the air or not),
# and the events with C at every step (Dynamic_Resize_Routine) with the camera around each
# threshold: Emerald Hill 2 (one or two players), Metropolis 3 (zone 5 on Metropolis' states);
# the boss's delay about to end (Boss_spawn_delay $59), the boss beaten or not; and with every
# object slot taken (AllocateObject finds none: no boss).
i=0
for b in $(ls "$ST"/RunDynamicLevelEvents.*.nmds | grep -v '/RunDynamicLevelEvents\.ss' | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-y$i" --count 10 --rand FFEEC6.w=0-800 \
        --rand FFEECE.w=0-800 --rand FFEE04.w=0-800 --rand FFB022.b=0-3 --seed $((1400 + i)) > /dev/null
    i=$((i + 1))
done
EV=(--rand FFEEDF.b=0-8:2 --rand FFFFD8.w=0-1 --rand FFF73A.b=58-5A --rand FFF7A7.b=0-1)
for b in $(ls "$ST"/RunDynamicLevelEvents.ehz*.nmds | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-ehz$i" --count 20 --value FFFE11.b=1 "${EV[@]/0-8:2/0-6:2}" \
        --rand FFEE00.w=2770-2900 --rand FFEE04.w=380-390 --seed $((1440 + i)) > /dev/null
    i=$((i + 1))
done
for b in $(ls "$ST"/RunDynamicLevelEvents.mtz*.nmds | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-mtz$i" --count 20 --value FFFE10.b=5 "${EV[@]}" \
        --rand FFEE00.w=2520-2A90 --rand FFEE04.w=3F8-408 --seed $((1480 + i)) > /dev/null
    for t in 2530 2980 2A80; do                          # exactly at each threshold, each step
        statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-mtz$t-$i" --count 1 --value FFFE10.b=5 \
            --sweep FFEEDF.b=0-4:2 --value FFEE00.w=$t > /dev/null
    done
    i=$((i + 1))
done
# The other zones with C, from their own states: zone:act:steps:x thresholds:y range.
for z in ooz:0A:1:6:2668,2880:1D0-1E0 mcz:0B:1:6:2080,20F0:5C0-5D0 cnz:0C:1:6:27C0,2890,2A00:4D8-4E8 \
         cpz:0D:1:6:2680,2A20:440-450 arz:0F:1:6:2810,2A40:3F0-400 dez:0E:0:8:140,300,680:0-100 \
         scz:10:0:8:1180,1400:4F8-508; do
    IFS=: read -r name zone act steps xs yr <<< "$z"
    for b in $(ls "$ST/RunDynamicLevelEvents.$name"*.nmds | awk 'NR % 20 == 1'); do
        statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$i" --count 30 --value FFFE10.b=$zone \
            --value FFFE11.b=$act --rand FFEEDF.b=0-$steps:2 --rand FFFFD8.w=0-1 --rand FFF73A.b=58-5A --rand FFF7A7.b=0-1 \
            --rand FFEEBD.b=0-1 --rand FFFE04.w=0-40 --rand FFEE04.w=$yr --rand FFEE00.w=0-3000 --seed $((1500 + i)) > /dev/null
        for t in ${xs//,/ }; do
            for dx in 0 -1; do
                x=$(printf '%X' $((0x$t + dx)))
                statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$x-$i" --count 1 --value FFFE10.b=$zone \
                    --value FFFE11.b=$act --sweep FFEEDF.b=0-$steps:2 --value FFEE00.w=$x --value FFFFD8.w=0 > /dev/null
            done
        done
        i=$((i + 1))
    done
done
# Hill Top's earthquakes and Wing Fortress' ship: the background's position, offsets and
# diffs (ScrollBG's limits both ways), the earthquake's flags, height (at either end), delay
# and direction, the frame timer (the 4-frame steps, the rumble every 64); WFZ's second table
# and the ship's speed. Every x threshold of both acts, at every step.
for z in htz:0:4:1800,1978,1E00,1F00:3F0-410 htz:1:10:14C0,15F0,1678,1A00,1AC0,1B00,2B00,2C50,2EDF,30E0:370-480 \
         wfz:0:6:2880,2BC0:3F0-590; do
    IFS=: read -r name act steps xs yr <<< "$z"
    QK=(--rand FFEEBC.b=0-1 --rand FFEEBD.b=0-1 --rand FFEEE8.b=0-1 --rand FFEEE6.w=0-1 --rand FFFE04.w=0-80
        --rand FFEE08.w=0-3000 --rand FFEE0C.w=0-800 --rand FFEEE2.w=F980-FFFF --rand FFEEE4.w=0-310
        --rand FFF660.w=0-4:2 --rand FFF662.w=0-850)    # nmd-statefuzz: 16 --rand at most per call
    for b in $(ls "$ST/RunDynamicLevelEvents.$name"*.nmds | awk 'NR % 10 == 1'); do
        statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$act-$i" --count 40 --value FFFE11.b=$act \
            --rand FFEEDF.b=0-$steps:2 "${QK[@]}" --rand FFEE04.w=$yr \
            --rand FFEE00.w=1300-3100 --seed $((1600 + i)) > /dev/null
        statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$act-e$i" --count 20 --value FFFE11.b=$act \
            --rand FFEEDF.b=0-$steps:2 --rand FFEEE4.w=DE-E2 --rand FFEEE8.b=0-1 --rand FFFE04.w=0-80 --rand FFEEE6.w=0-1 \
            --rand FFEEE2.w=7FE-802 --rand FFF662.w=83C-844 --rand FFEE00.w=1300-3100 --rand FFEE04.w=$yr \
            --rand FFF73A.b=58-5A --rand FFF7A7.b=0-1 --rand FFEECC.w=420-440 --rand FFEEC6.w=420-440 --seed $((1650 + i)) > /dev/null
        # The background caught up (ScrollBG's steps both 0: d0 = $200 from Camera_BG_X_pos +
        # offset, d1 = 0); the earthquake at either end of its height with a rumble's frame
        # (Timer_frames 0, $40, $80); after Hill Top 2's boss (its top and bottom edges move).
        statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$act-c$i" --count 20 --value FFFE11.b=$act \
            --rand FFEEDF.b=0-$steps:2 --value FFEEBC.b=1 --value FFEE08.w=200 --value FFEEE2.w=0 --value FFEE0C.w=0 \
            --value FFEEE4.w=0 --rand FFEE00.w=1300-3100 --seed $((1700 + i)) > /dev/null
        for h in 0 1 E0 2C0 300; do
            statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$act-h$h-$i" --count 10 --value FFFE11.b=$act \
                --rand FFEEDF.b=0-$steps:2 --value FFEEE4.w=$h --rand FFEEE8.b=0-1 --rand FFFE04.w=0-80:40 --rand FFEEE6.w=0-1 \
                --rand FFEE00.w=1300-1B00 --seed $((1720 + i)) > /dev/null
        done
        if [ "$name$act" = htz1 ]; then                 # Hill Top 2's steps only (act 1 has three)
            statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$act-end$i" --count 20 --value FFFE11.b=$act \
                --value FFEEDF.b=10 --value FFF7A7.b=1 --rand FFEE00.w=30D0-30F0 --rand FFEECC.w=420-440 \
                --rand FFEEC6.w=420-440 --seed $((1740 + i)) > /dev/null
            for h in 0 2C0 300; do                      # the pause at either end, its last frame
                statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$act-p$h-$i" --count 6 \
                    --value FFFE11.b=$act --rand FFEEDF.b=2-6:4 --value FFEEE4.w=$h --value FFEEE6.w=0 \
                    --rand FFEEE8.b=0-1 --rand FFEE00.w=1680-19F0 --seed $((1760 + i)) > /dev/null
            done
        fi
        for t in ${xs//,/ }; do
            for dx in 0 -1; do
                x=$(printf '%X' $((0x$t + dx)))
                statefuzz "$b" --out "$FZ" --name "RunDynamicLevelEvents-$name$act$x-$i" --count 1 \
                    --value FFFE11.b=$act --sweep FFEEDF.b=0-$steps:2 --value FFEE00.w=$x > /dev/null
            done
        done
        i=$((i + 1))
    done
done
python3 -I - "$FZ" $(ls "$ST"/RunDynamicLevelEvents.ehz*.nmds | awk 'NR % 20 == 1') <<'PY2'
import sys, os
R = 76
for n, path in enumerate(sys.argv[2:]):
    for zone, act, step in ((0, 1, 4), (5, 0, 6), (0x0A, 1, 4), (0x0B, 1, 4), (0x0C, 1, 4), (0x0D, 1, 4),
                            (0x0E, 0, 0), (0x0F, 1, 2), (0x07, 1, 0x0E)):    # the steps that allocate the boss
        d = bytearray(open(path, 'rb').read())
        for o in range(0xB400, 0xD000, 0x40): d[R + o] = d[R + o] or 0x26   # every dynamic slot taken
        d[R + 0xFE10], d[R + 0xFE11], d[R + 0xEEDF], d[R + 0xF73A] = zone, act, step, 0x59
        d[R + 0xEE00:R + 0xEE02] = (0x2A40 if zone == 0x0F else 0x140).to_bytes(2, 'big')   # ARZ's / DEZ's x
        open(os.path.join(sys.argv[1], 'RunDynamicLevelEvents-full%X.%05d.nmds' % (zone, n)), 'wb').write(d)
PY2

# Maths (common/math.c): every angle, random vectors and the edges (zeros, signs, extremes).
MB="$(first "$ST"/CalcSine.*.nmds)"; MB="${MB:-$SB0}"
statefuzz "$MB" --out "$FZ" --name CalcSine-r --delta --sweep d0.b=0-FF --rand d0=0-FFFFFFFF \
    --rand d1=0-FFFFFFFF --seed 7 > /dev/null
MB="$(first "$ST"/CalcAngle.*.nmds)"; MB="${MB:-$SB0}"
statefuzz "$MB" --out "$FZ" --name CalcAngle-r --delta --count 2000 --rand d1.w=0-FFFF --rand d2.w=0-FFFF \
    --rand d0=0-FFFFFFFF --rand d3=0-FFFFFFFF --rand d4=0-FFFFFFFF --seed 13 > /dev/null
i=0
for xy in "0 0" "0 1" "1 0" "0 FFFF" "FFFF 0" "1 1" "FFFF FFFF" "8000 0" "0 8000" "8000 8000" \
          "7FFF 7FFF" "7FFF 8000" "8000 7FFF" "100 100" "FF00 100"; do
    set -- $xy
    statefuzz "$MB" --out "$FZ" --name "CalcAngle-edge$i" --delta --count 1 --value "d1.w=$1" \
        --value "d2.w=$2" --rand d0=0-FFFFFFFF --seed $((20 + i)) > /dev/null
    i=$((i + 1))
done

# The decompressors (common/decomp.c): every compressed file of the ROM, its format from the
# disassembly's BINCLUDE extension (.nem, .kos, .eni), from a captured state of each routine.
python3 -I - "$WORK/s2/s2disasm/s2.asm" "$SYM" "$ROM" > "$WORK/s2/packed.txt" <<'PY'
import re, sys
addr = {}
for line in open(sys.argv[2]):
    a, name = line.split(); addr[name] = int(a, 16)
rom = open(sys.argv[3], 'rb').read()
seen = set()
for line in open(sys.argv[1], errors='replace'):
    m = re.match(r'^(\w+):\s*BINCLUDE\s*"[^"]*\.(nem|kos|eni)"', line)
    if not m or m.group(1) not in addr or addr[m.group(1)] in seen: continue
    a = addr[m.group(1)]; seen.add(a)
    size = (int.from_bytes(rom[a:a + 2], 'big') & 0x7FFF) * 32 if m.group(2) == 'nem' else 0
    print('%06X %s %d' % (a, m.group(2), size))
PY
for r in NemDec NemDecToRAM KosDec EniDec; do
    b="$(first "$ST/$r".*.nmds)"; b="${b:-$(first "$ST"/NemDec.*.nmds)}"
    python3 -I "$ROOT/sonic1/scripts/edge_states.py" "$r" "$b" "$FZ" "$SYM" --files="$WORK/s2/packed.txt" > /dev/null
done
# The PLC queue (common/plc.c): every PLC list (LoadPLC / LoadPLC2 / RunPLC_ROM), 0-16 slots
# taken, a queued entry for every Nemesis file (RunPLC_RAM), decompressions with 1-12 tiles
# left (ProcessDPLC / ProcessDPLC2). No list is empty; id $45 (outside the table; $43 and $44 hit odd
# addresses) reads a negative size: the empty-list exit.
plcb() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/NemDec.*.nmds)}"; }
for r in LoadPLC LoadPLC2 RunPLC_RAM; do
    python3 -I "$ROOT/sonic1/scripts/edge_states.py" "$r" "$(plcb "$r")" "$FZ" "$SYM" --files="$WORK/s2/packed.txt" > /dev/null
done
for r in ProcessDPLC ProcessDPLC2; do
    python3 -I "$ROOT/sonic1/scripts/edge_states.py" "$r" "$(plcb "$r")" "$FZ" "$SYM" "$ST/$r".*.nmds > /dev/null
done
for r in LoadPLC LoadPLC2 RunPLC_ROM; do
    statefuzz "$(plcb "$r")" --out "$FZ" --name "$r-id" --delta --sweep d0.w=0-42 --rand d1=0-FFFFFFFF --seed 1960 > /dev/null
done
for r in LoadPLC LoadPLC2; do
    statefuzz "$(plcb "$r")" --out "$FZ" --name "$r-empty" --delta --count 4 --value d0.w=45 --rand d1=0-FFFFFFFF --seed 1963 > /dev/null
done
statefuzz "$(plcb ClearPLC)" --out "$FZ" --name ClearPLC-r --delta --count 50 --rand FFF680.l=0-FFFFFFFF \
    --rand FFF6FC.l=0-FFFFFFFF --seed 1962 > /dev/null
# Object helpers (common/obj.c; AllocateObject, DisplaySprite3: objects.c): random objects in
# any slot (Sonic 1's fields), random display-list counts, every slot as a start; edge
# states: occupancy patterns (one and two players), every layer at its list limits.
SLOTS=FFFFB000-FFFFCFC0:40
OB=(--rand "(a0+8).l=0-FFFFFFFF" --rand "(a0+C).l=0-FFFFFFFF" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF")
QUEUES=(); for l in 0 1 2 3 4 5 6 7; do QUEUES+=(--rand "FF$(printf %04X $((0xAC00 + l * 0x80))).w=0-7C:2"); done
ofz() { local b; b="$(plcb "$2")"; statefuzz "$b" --out "$FZ" --name "$1-r" --delta "${@:3}" > /dev/null; }
ofz ObjectMoveAndFall ObjectMoveAndFall --count 1000 --rand a0=$SLOTS "${OB[@]}" --rand d0=0-FFFFFFFF --seed 31
ofz ObjectMove ObjectMove --count 1000 --rand a0=$SLOTS "${OB[@]}" --seed 32
ofz DisplaySprite DisplaySprite --count 1000 --rand a0=$SLOTS --rand "(a0+18).w=0-FFFF" "${QUEUES[@]}" --rand d0=0-FFFFFFFF --seed 33
ofz DisplaySprite2 DisplaySprite --count 1000 --rand a1=$SLOTS --rand "(a1+18).w=0-FFFF" "${QUEUES[@]}" \
    --rand d0=0-FFFFFFFF --rand a2=0-FFFFFFFF --seed 34
ofz DisplaySprite3 DisplaySprite --count 1000 --rand a0=$SLOTS --rand d0.w=0-380:80 "${QUEUES[@]}" --seed 39
ofz DeleteObject DeleteObject --count 200 --rand a0=$SLOTS --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 35
ofz DeleteObject2 DeleteObject --count 200 --rand a1=$SLOTS --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --seed 36
ofz AllocateObject AllocateObject --count 100 --rand d0=0-FFFFFFFF --rand a1=0-FFFFFFFF --rand FFFFD8.w=0-1 --seed 37
ofz AllocateObjectAfterCurrent AllocateObject --sweep a0=FFFFB000-FFFFD000:40 --rand d0=0-FFFFFFFF --seed 38
# AnimateSprite: synthetic scripts for every command (edge), real scripts with random
# frame timers, frame numbers and status bits.
for b in "$ST"/AnimateSprite.*.nmds; do
    i=$(basename "$b" .nmds); i=${i#AnimateSprite.}
    case $i in *0|*5) statefuzz "$b" --out "$FZ" --name "AnimateSprite-r$i" --delta --count 20 \
        --rand "(a0+1E).b=0-FF" --rand "(a0+1B).b=0-1F" --rand "(a0+22).b=0-FF" --seed 40 > /dev/null;; esac
done
for r in AllocateObject AllocateObjectAfterCurrent DisplaySprite DisplaySprite2 DisplaySprite3 AnimateSprite; do
    case $r in Alloc*) b="$(plcb AllocateObject)";; Anim*) b="$(plcb AnimateSprite)";; *) b="$(plcb DisplaySprite)";; esac
    python3 -I "$ROOT/sonic1/scripts/edge_states.py" "$r" "$b" "$FZ" > /dev/null
done

# BuildSprites (sprites.c): the one-player path. Two-player states leave it at once for
# BuildSprites_2P (its own suite; as captured, its line wait would never end): out of this one.
# Edge states: the 80-sprite limit, the X = 0 guard in every flip path, multi-sprite objects.
python3 -I - "$ST"/BuildSprites.*.nmds <<'PY'
import os, sys
for f in sys.argv[1:]:
    d = open(f, 'rb').read()
    if d[:4] == b'NMDS' and (d[76 + 0xFFD8] or d[76 + 0xFFD9]): os.remove(f)
PY
# The base: the last EHZ state with the level started and the player on screen last frame.
BS="$(python3 -I - "$ST"/BuildSprites.ehz*.nmds <<'PY'
import sys
ok = [f for f in sys.argv[1:] if (lambda d: d[:4] == b'NMDS' and d[76 + 0xB001] & 0x80 and d[76 + 0xF711])(open(f, 'rb').read())]
print(ok[-1] if ok else sys.argv[-1])
PY
)"
python3 -I "$ROOT/sonic2/scripts/sprite_edges.py" "$BS" "$FZ" > /dev/null

# Level collision (common/collide.c; Find_Tile: collision.c): random geometry around the
# probed point (layout, chunks, block flips / solidity / ids, collision index, primary or
# secondary) and random probe inputs (sonic2/scripts/collision_edges.py), from a level state.
i=0
for r in "${COLL[@]}"; do
    python3 -I "$ROOT/sonic2/scripts/collision_edges.py" "$r" "$(plcb FindFloor)" "$FZ" 2000 $((600 + i)) > /dev/null
    i=$((i + 1))
done
# Terrain probes (probes.c): the same geometry around an object (the player slot, a1 the
# next one): position, radii, speeds, solidity bits (primary / secondary), angle d0.
for r in "${PROBES[@]}"; do
    python3 -I "$ROOT/sonic2/scripts/collision_edges.py" "$r" "$(plcb FindFloor)" "$FZ" 1000 $((700 + i)) > /dev/null
    i=$((i + 1))
done
# Sonic's movement subroutines (sonic.c): from captured states (or a level state with a0 =
# Sonic), random speeds, angles, flips, locks, status bits, buttons, camera bounds and bias,
# speed settings, a boss or none; edge sweeps: every angle, the bias around $60.
SON=(--rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand "(a0+14).w=0-FFFF" --rand "(a0+22).b=0-FF"
     --rand "(a0+26).b=0-FF" --rand "(a0+27).b=0-FF" --rand "(a0+29).b=0-1" --rand "(a0+2C).b=0-3"
     --rand "(a0+2D).b=0-FF" --rand "(a0+2E).w=0-3" --rand "(a0+38).b=0-1" --rand "(a0+39).b=0-1"
     --rand "(a0+3C).b=0-1" --rand FFF602.b=0-FF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF)
# (statefuzz takes 16 --rand: the level and camera ones separately)
LVL=(--rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand "(a0+22).b=0-FF" --rand "(a0+3C).b=0-1"
     --rand FFF602.b=0-FF --rand FFEED8.w=5C-64 --rand FFF760.w=0-1000 --rand FFF762.w=0-40 --rand FFF7AA.b=0-1
     --rand FFEEC8.w=0-4000 --rand FFEECA.w=0-4000 --rand FFEECE.w=0-800 --rand "(a0+8).l=0-FFFFFFFF"
     --rand "(a0+C).w=0-900" --rand d5=0-FFFFFFFF --rand d6=0-FFFFFFFF)
GND=(--rand "(a0+14).w=0-FFFF" --rand "(a0+26).b=0-FF" --rand "(a0+22).b=0-FF" --rand "(a0+28).b=0-1F"
     --rand "(a0+2B).b=0-FF" --rand "(a0+2E).w=0-1" --rand "(a0+39).b=0-1" --rand FFF602.b=0-FF
     --rand FFFE19.b=0-1 --rand FFEED8.w=5C-64 --rand d4=0-FFFFFFFF --rand d5=0-FFFFFFFF
     --rand d6=0-FFFFFFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF)
sonb() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/AnglePos.*.nmds)}"; }
i=0
for r in "${MOVE[@]}"; do
    statefuzz "$(sonb "$r")" --out "$FZ" --name "$r-r" --delta --count 1000 "${SON[@]}" --seed $((800 + i)) > /dev/null
    statefuzz "$(sonb "$r")" --out "$FZ" --name "$r-l" --delta --count 500 "${LVL[@]}" --seed $((900 + i)) > /dev/null
    statefuzz "$(sonb "$r")" --out "$FZ" --name "$r-g" --delta --count 500 "${GND[@]}" --seed $((1000 + i)) > /dev/null
    statefuzz "$(sonb "$r")" --out "$FZ" --name "$r-angle" --delta --sweep "(a0+26).b=0-FF" \
        --rand "(a0+14).w=0-FFFF" --rand "(a0+27).b=0-FF" --seed $((850 + i)) > /dev/null
    i=$((i + 1))
done
# The walls ahead on the ground and rolling to a stop: random geometry around Sonic
# (collision_edges.py: angle, ground speed, rolling, pinball mode).
for r in Obj01_CheckWallsOnGround Obj01_Traction Sonic_RollSpeed Sonic_DoLevelCollision Sonic_Move; do
    python3 -I "$ROOT/sonic2/scripts/collision_edges.py" "$r" "$(plcb FindFloor)" "$FZ" 1000 $((1100 + i)) > /dev/null
    i=$((i + 1))
done
# Sonic_JumpHeight at the peak (y_vel high byte 0) into Sonic_CheckGoSuper: Super Sonic or not,
# 6 or 7 emeralds, rings around 50.
statefuzz "$(sonb Sonic_JumpHeight)" --out "$FZ" --name Sonic_JumpHeight-super --delta --count 300 \
    --rand "(a0+12).w=0-FF" --rand "(a0+3C).b=0-1" --rand FFFE19.b=0-1 --rand FFFFB1.b=6-7 \
    --rand FFFE20.w=30-40 --rand FFF602.b=0-FF --seed 950 > /dev/null
# Sonic_ResetOnFloor: Sonic or Tails (Tails_ResetOnFloor_Part2), rolling, pinball, the anim.
statefuzz "$(sonb Sonic_ResetOnFloor)" --out "$FZ" --name Sonic_ResetOnFloor-id --delta --count 300 \
    --rand "(a0+0).b=1-2" --rand "(a0+22).b=0-FF" --rand "(a0+39).b=0-1" --rand "(a0+1C).b=12-16" --seed 952 > /dev/null
# Sonic_Roll: down alone (or with others), sliding or not, already rolling or not.
statefuzz "$(sonb Sonic_Roll)" --out "$FZ" --name Sonic_Roll-down --delta --count 300 \
    --rand "(a0+14).w=0-FFFF" --rand "(a0+22).b=0-FF" --rand "(a0+2B).b=0-FF" --rand FFF602.b=0-F --seed 953 > /dev/null
# The modes: ducking, charging and releasing the spindash, jumping (A / B / C pressed), the
# wait animations (blink, get up), pinball mode, Super Sonic, underwater.
for r in Obj01_MdNormal_Checks Obj01_MdNormal Obj01_MdRoll; do
    statefuzz "$(sonb $r)" --out "$FZ" --name $r-spin --delta --count 600 \
        --rand "(a0+1C).b=5-B" --rand "(a0+1B).b=0-FF" --rand "(a0+39).b=0-1" --rand "(a0+3A).w=0-900" \
        --rand FFF602.b=0-FF --rand FFF603.b=0-FF --rand FFFE19.b=0-1 --rand "(a0+22).b=0-FF" \
        --rand "(a0+28).b=0-1F" --rand "(a0+26).b=0-FF" --rand FFEED8.w=5E-62 --seed $((960 + i)) > /dev/null
    i=$((i + 1))
done
# Sonic's object (obj01.c): the routine and debug placement (Obj01); Init from a checkpoint or
# not (Control's states with the routine 0); the frame: debug mode and B, locked controls,
# obj_control, vertical wrapping, the power-ups running out (a boss, drowning, Super Sonic),
# the wind tunnel; the water line around Sonic, in or out, hurt or not; the record's index.
o1b() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/Obj01_Control.*.nmds)}"; }
PWR=(--rand "(a0+2B).b=0-7" --rand "(a0+30).w=0-10" --rand "(a0+32).w=0-2" --rand "(a0+34).w=0-2"
     --rand FFF7AA.b=0-1 --rand "(a0+28).b=A-E" --rand FFFE19.b=0-1 --rand "(a0+22).b=0-FF")
WAT=(--rand FFF730.b=0-1 --rand "(a0+C).w=200-240" --rand FFF646.w=200-240 --rand "(a0+22).b=0-FF"
     --rand "(a0+24).b=2-4:2" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand FFFE19.b=0-1)
statefuzz "$(o1b Obj01)" --out "$FZ" --name Obj01-r --delta --count 300 \
    --rand "(a0+24).b=0-A:2" --rand FFFE08.w=0-1 --rand FFFE30.b=0-1 --seed 1300 > /dev/null
statefuzz "$(o1b Obj01_Control)" --out "$FZ" --name Obj01_Init-r --delta --count 300 \
    --value "(a0+24).b=0" --rand FFFE30.b=0-1 --rand "(a0+C).w=0-7FF" --rand "(a0+22).b=0-FF" \
    --rand FFFFFA.w=0-1 --rand FFF605.b=0-FF --seed 1301 > /dev/null
for r in Obj01_Control Sonic_Display Sonic_Water; do
    statefuzz "$(o1b $r)" --out "$FZ" --name $r-p --delta --count 600 "${PWR[@]}" \
        --rand FFFFFA.w=0-1 --rand FFF605.b=0-FF --rand FFF7CC.b=0-1 --rand "(a0+2A).b=0-FF" \
        --rand FFEECC.w=FF00-FF01 --rand FFF7C7.b=0-1 --rand "(a0+1C).b=0-1" --rand FFF604.w=0-FFFF \
        --seed $((1310 + i)) > /dev/null
    statefuzz "$(o1b $r)" --out "$FZ" --name $r-w --delta --count 600 "${WAT[@]}" --seed $((1320 + i)) > /dev/null
    i=$((i + 1))
done
# Tails (Obj02): alone or with Sonic (a0 at MainCharacter or not), player 2's pad, the two
# players' mode; the CPU's states with their counters, Sonic's record (index), Sonic dead or not,
# on screen or not, standing on an object (interact), the frame counter for the jumps.
statefuzz "$(o1b Obj02)" --out "$FZ" --name Obj02-r --delta --count 300 \
    --rand "(a0+24).b=0-A:2" --rand FFFF70.w=0-2 --rand FFFE30.b=0-1 --seed 1340 > /dev/null
statefuzz "$(o1b Obj02_Control)" --out "$FZ" --name Obj02_Init-r --delta --count 300 \
    --value "(a0+24).b=0" --rand FFFF70.w=0-2 --rand FFFE30.b=0-1 --rand FFB002.w=0-FFFF \
    --rand FFB03E.w=0-FFFF --seed 1341 > /dev/null
for r in Obj02_Control Tails_Display Tails_Water; do
    statefuzz "$(o1b $r)" --out "$FZ" --name $r-p --delta --count 600 "${PWR[@]}" \
        --rand FFF7CF.b=0-1 --rand FFF7CC.b=0-1 --rand "(a0+2A).b=0-FF" --rand FFFFD8.w=0-1 \
        --rand FFEECC.w=FF00-FF01 --rand FFF7C7.b=0-1 --rand "(a0+1C).b=0-1" --rand FFF606.w=0-FFFF \
        --seed $((1350 + i)) > /dev/null
    statefuzz "$(o1b $r)" --out "$FZ" --name $r-w --delta --count 600 "${WAT[@]}" --seed $((1360 + i)) > /dev/null
    i=$((i + 1))
done
statefuzz "$(o1b Obj02_Control)" --out "$FZ" --name Obj02_Control-a0 --delta --count 200 \
    --rand a0=FFFFB000-FFFFB040:40 --rand FFF7CC.b=0-1 --rand FFF604.w=0-FFFF --rand FFF602.w=0-FFFF --seed 1370 > /dev/null
for k in 0 1 2; do
    statefuzz "$(o1b TailsCPU_Control)" --out "$FZ" --name TailsCPU_Control-s$k --delta --count 800 \
        --rand FFF708.w=0-8:2 --rand FFF702.w=0-2 --rand FFF704.w=12A-12C --rand "(a0+1).b=0-FF" \
        --rand "(a0+22).b=0-FF" --rand "(a0+2A).b=0-FF" --rand "(a0+2E).w=0-1" --rand "(a0+14).w=0-1" \
        --rand "(a0+39).b=0-1" --rand FFFE04.w=0-FFFF --rand FFF70F.b=0-1 --rand FFB024.b=2-8:2 \
        --rand FFEED2.w=0-FC:4 --rand "(a0+1C).b=7-9" --rand FFF606.b=0-FF --rand FFB022.b=0-FF --seed $((1380 + k)) > /dev/null
done
statefuzz "$(o1b TailsCPU_Control)" --out "$FZ" --name TailsCPU_Control-fly --delta --count 800 \
    --value FFF708.w=4 --rand "(a0+8).w=0-3000" --rand "(a0+C).w=0-800" --rand FFF730.b=0-1 \
    --rand FFF646.w=0-800 --rand FFB010.w=0-FFFF --rand "(a0+1).b=0-FF" --rand FFEED2.w=0-FC:4 \
    --rand FFB01C.b=8-A --rand "(a0+39).b=0-1" --rand FFB002.b=0-FF --rand FFF704.w=12A-12C --seed 1384 > /dev/null
statefuzz "$(o1b TailsCPU_Control)" --out "$FZ" --name TailsCPU_Control-obj --delta --count 400 \
    --value FFF708.w=6 --rand "(a0+22).b=0-FF" --rand "(a0+3D).b=0-7F" --rand FFF70E.b=0-FF \
    --rand "(a0+1).b=0-FF" --rand FFF704.w=12A-12C --rand "(a0+8).w=0-3000" --rand FFFE04.w=0-FFFF --seed 1385 > /dev/null
statefuzz "$(o1b Tails_RecordPos)" --out "$FZ" --name Tails_RecordPos-r --delta --count 300 \
    --rand FFEED6.w=0-FC:4 --rand "(a0+8).w=0-FFFF" --rand "(a0+C).w=0-FFFF" --seed 1386 > /dev/null
# Tails' movement (sonic.c run for Tails): Sonic's sets with Tails' variables (Ctrl_2's
# logical buttons, Tails' speeds, the camera bias of player 2, Tails' bounds), his walls.
tlb() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/Obj02_Control.*.nmds)}"; }
TSON=(--rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand "(a0+14).w=0-FFFF" --rand "(a0+22).b=0-FF"
      --rand "(a0+26).b=0-FF" --rand "(a0+27).b=0-FF" --rand "(a0+29).b=0-1" --rand "(a0+2C).b=0-3"
      --rand "(a0+2D).b=0-FF" --rand "(a0+2E).w=0-3" --rand "(a0+38).b=0-1" --rand "(a0+39).b=0-1"
      --rand "(a0+3C).b=0-1" --rand FFF66A.b=0-FF --rand FFF66B.b=0-FF --rand d1=0-FFFFFFFF)
TLVL=(--rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand "(a0+22).b=0-FF" --rand "(a0+3C).b=0-1"
      --rand FFF66A.b=0-FF --rand FFEEDA.w=5C-64 --rand FFFEC0.w=0-1000 --rand FFFEC2.w=0-40 --rand FFFEC4.w=0-100
      --rand FFEEF8.w=0-4000 --rand FFEEFA.w=0-4000 --rand FFEEFE.w=0-800 --rand "(a0+8).l=0-FFFFFFFF"
      --rand "(a0+C).w=0-900" --rand FFF7AA.b=0-1 --rand "(a0+1C).b=5-B")
TGND=(--rand "(a0+14).w=0-FFFF" --rand "(a0+26).b=0-FF" --rand "(a0+22).b=0-FF" --rand "(a0+28).b=0-1F"
      --rand "(a0+2B).b=0-FF" --rand "(a0+2E).w=0-1" --rand "(a0+39).b=0-1" --rand FFF66A.b=0-FF
      --rand FFF66B.b=0-FF --rand FFEEDA.w=5C-64 --rand "(a0+3A).w=0-900" --rand "(a0+1C).b=5-B"
      --rand "(a0+36).b=0-4" --rand "(a0+37).b=0-4" --rand FFF66E.w=70-80 --rand "(a0+1B).b=0-FF")
for r in "${TMOVE[@]}"; do
    statefuzz "$(tlb "$r")" --out "$FZ" --name "$r-r" --delta --count 800 "${TSON[@]}" --seed $((1400 + i)) > /dev/null
    statefuzz "$(tlb "$r")" --out "$FZ" --name "$r-l" --delta --count 400 "${TLVL[@]}" --seed $((1500 + i)) > /dev/null
    statefuzz "$(tlb "$r")" --out "$FZ" --name "$r-g" --delta --count 400 "${TGND[@]}" --seed $((1600 + i)) > /dev/null
    i=$((i + 1))
done
for r in Obj02_CheckWallsOnGround Obj02_Traction Tails_RollSpeed Tails_DoLevelCollision Tails_Move; do
    python3 -I "$ROOT/sonic2/scripts/collision_edges.py" "$r" "$(plcb FindFloor)" "$FZ" 800 $((1700 + i)) > /dev/null
    i=$((i + 1))
done
# Tails' edges: x_vel = -1 at the peak; the speeds (d4-d6) with ground speeds near them;
# standing still, looking up / ducking past $78 frames with the bias at its ends.
statefuzz "$(tlb Tails_JumpPeakDecelerate)" --out "$FZ" --name Tails_JumpPeakDecelerate-m1 --delta \
    --count 5 --value "(a0+10).w=FFFF" --rand "(a0+12).w=FC00-FFFF" --seed 1751 > /dev/null
for r in Obj02_UpdateSpeedOnGround Tails_MoveLeft Tails_MoveRight; do
    for g in 0-FFFF FF00-FFFF 0-100; do
        statefuzz "$(tlb $r)" --out "$FZ" --name $r-speeds$g --delta --count 200 \
            --rand d4=0-FFFF --rand d5=0-FFFF --rand d6=0-1000 --rand "(a0+14).w=$g" \
            --rand FFF66A.b=0-F --rand "(a0+26).b=0-FF" --rand "(a0+22).b=0-FF" --seed $((1760 + i)) > /dev/null
        i=$((i + 1))
    done
done
for g in 6-A C6-CA; do
    statefuzz "$(tlb Tails_Move)" --out "$FZ" --name Tails_Move-look$g --delta --count 300 \
        --value "(a0+14).w=0" --value "(a0+26).b=0" --value "(a0+2E).w=0" --value "(a0+2B).b=0" \
        --rand "(a0+22).b=0-7" --rand FFF66A.b=0-3 --rand FFF66E.w=76-7A --rand FFEEDA.w=$g \
        --rand "(a0+36).b=0-4" --rand "(a0+37).b=0-4" --seed $((1770 + i)) > /dev/null
    i=$((i + 1))
done
# The players' animations (anim.c): every script, its frame and delay, the facing; walk / run
# / Super Sonic's by ground speed (doubled when status2 bit 7) around the thresholds, the
# angle, pushing; the tumble's flip; Obj05's tails (Tails_Animate_Part2) against Tails' speed.
# The DPLCs: every frame, loaded already or not.
anb() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/Obj01_Control.*.nmds)}"; }
for p in "Sonic_Animate 21 1B" "Tails_Animate 20 1C" "Tails_Animate_Part2 A 1D"; do
    read -r n m q <<< "$p"
    statefuzz "$(anb $n)" --out "$FZ" --name $n-a --delta --count 800 \
        --rand "(a0+1C).b=0-$m" --rand "(a0+1D).b=0-$m" --rand "(a0+1B).b=0-F" --rand "(a0+1E).b=0-3" \
        --rand "(a0+22).b=0-FF" --rand "(a0+14).w=0-FFFF" --rand "(a0+26).b=0-FF" --rand "(a0+2B).b=0-FF" \
        --rand FFFE19.b=0-1 --rand FFFE05.b=0-FF --rand "(a0+1).b=0-FF" --value "(a0+27).b=0" \
        --rand FFB050.w=0-FFFF --rand FFB052.w=0-FFFF --seed $((1800 + 0x$q)) > /dev/null
    for g in 0-1000 F000-FFFF; do
        statefuzz "$(anb $n)" --out "$FZ" --name $n-w$g --delta --count 400 \
            --rand "(a0+1C).b=0-1" --rand "(a0+1D).b=0-1" --rand "(a0+1B).b=0-F" --rand "(a0+1E).b=0-1" \
            --rand "(a0+22).b=0-FF" --rand "(a0+14).w=$g" --rand "(a0+26).b=0-FF" --rand "(a0+2B).b=0-FF" \
            --rand FFFE19.b=0-1 --rand FFFE05.b=0-FF --value "(a0+27).b=0" --seed $((1810 + i)) > /dev/null
        i=$((i + 1))
    done
    statefuzz "$(anb $n)" --out "$FZ" --name $n-t --delta --count 300 \
        --rand "(a0+1C).b=0-1" --rand "(a0+1D).b=0-1" --rand "(a0+1E).b=0-1" --rand "(a0+22).b=0-FF" \
        --rand "(a0+27).b=0-FF" --rand "(a0+29).b=0-1" --rand "(a0+1).b=0-FF" --seed $((1820 + i)) > /dev/null
    i=$((i + 1))
done
# The script commands ($FE back n frames, $FD change animation) at every frame of every script,
# with the delay run out; Tails_Animate_Part2 with Tails' table and with Obj05's (a2 at Tails),
# and the tails' frame with Tails standing still (CalcAngle of 0, 0).
for p in "Sonic_Animate 21 -" "Tails_Animate 20 -" "Tails_Animate_Part2 20 1D038" "Tails_Animate_Part2 A 1D2C0"; do
    read -r n m q <<< "$p"; a=(); [ "$q" = - ] || a=(--value "a1=$q" --value a2=FFFFB040)
    for ((k = 0; k <= 0x$m; k++)); do
        x=$(printf %X $k); c=40; [ $k -lt 4 ] && c=300
        statefuzz "$(anb $n)" --out "$FZ" --name $n-c$q-$x --delta --count $c "${a[@]}" \
            --value "(a0+1C).b=$x" --value "(a0+1D).b=$x" --value "(a0+1E).b=0" --value "(a0+27).b=0" \
            --rand "(a0+1B).b=0-1F" --rand "(a0+22).b=0-FF" --rand "(a0+14).w=0-FFFF" --rand "(a0+2B).b=0-FF" \
            --rand "(a0+26).b=0-FF" --rand FFFE19.b=0-1 --rand FFFE05.b=0-FF --seed $((1900 + i)) > /dev/null
        i=$((i + 1))
    done
done
statefuzz "$(anb Tails_Animate_Part2)" --out "$FZ" --name Tails_Animate_Part2-z --delta --count 20 \
    --value a1=1D2C0 --value a2=FFFFB040 --value "(a0+1C).b=3" --value "(a0+1D).b=3" --value "(a0+1E).b=0" \
    --value FFB050.w=0 --value FFB052.w=0 --rand "(a0+1B).b=0-7" --rand "(a0+22).b=0-FF" --seed 1990 > /dev/null
for p in "LoadSonicDynPLC D5 FFF766" "LoadSonicDynPLC_Part2 D5 FFF766" "LoadTailsDynPLC 8A FFF7DE" "LoadTailsDynPLC_Part2 8A FFF7DE"; do
    read -r n m q <<< "$p"
    statefuzz "$(anb $n)" --out "$FZ" --name $n-f --delta --count 400 \
        --rand "(a0+1A).b=0-$m" --rand d0=0-$m --rand $q.b=0-$m --seed $((1830 + i)) > /dev/null
    statefuzz "$(anb $n)" --out "$FZ" --name $n-s --delta --count 100 \
        --rand "(a0+1A).b=0-3" --rand d0=0-3 --rand $q.b=0-3 --seed $((1840 + i)) > /dev/null
    i=$((i + 1))
done
# Hurt, dead, gone, respawning: debug mode and B; recovering at once (routine_secondary
# negative); in the air or landing, under water, the wrapping level, below the bottom (killed);
# falling past it dead: lives left or not, time over (each player's), two players or not,
# Tails alone (CheckGameOver) or the CPU (despawning); the restart countdown; the camera.
hb() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/$2.*.nmds)}"; }
for p in "Obj01_Hurt Obj01_Control EECE" "Sonic_HurtStop Obj01_Control EECE" "Obj02_Hurt Obj02_Control EEFE" "Tails_HurtStop Obj02_Control EEFE"; do
    read -r n f q <<< "$p"
    statefuzz "$(hb $n $f)" --out "$FZ" --name $n-h --delta --count 600 \
        --rand FFFFFA.w=0-1 --rand FFF605.b=0-FF --rand "(a0+25).b=0-FF" --rand "(a0+22).b=0-FF" \
        --rand FFEECC.w=FF00-FF01 --rand "(a0+12).w=0-FFFF" --rand "(a0+10).w=0-FFFF" --rand "(a0+C).w=0-900" \
        --rand FF$q.w=0-800 --rand "(a0+1C).b=0-1F" --rand "(a0+24).b=2-4:2" --seed $((2000 + i)) > /dev/null
    i=$((i + 1))
done
for p in "Obj01_Dead Obj01_Control" "CheckGameOver Obj01_Control" "Obj02_Dead Obj02_Control" "Obj02_CheckGameOver Obj02_Control"; do
    read -r n f <<< "$p"
    statefuzz "$(hb $n $f)" --out "$FZ" --name $n-d --delta --count 800 \
        --rand FFFFFA.w=0-1 --rand FFF605.b=0-FF --rand "(a0+C).w=0-900" --rand FFEECE.w=0-800 \
        --rand FFEEFE.w=0-800 --rand FFFE12.b=0-2 --rand FFFEC6.b=0-2 --rand FFFE1A.b=0-1 \
        --rand FFFECC.b=0-1 --rand FFFFD8.w=0-1 --rand FFFF70.w=0-2 --rand "(a0+12).w=0-FFFF" \
        --rand "(a0+1C).b=0-1F" --seed $((2010 + i)) > /dev/null
    i=$((i + 1))
done
for p in "Obj01_Gone Obj01_Control" "Obj02_Gone Obj02_Control"; do
    read -r n f <<< "$p"
    statefuzz "$(hb $n $f)" --out "$FZ" --name $n-g --delta --count 100 \
        --rand "(a0+3A).w=0-3" --rand FFFE02.w=0-1 --seed $((2020 + i)) > /dev/null
    i=$((i + 1))
done
for p in "Obj01_Respawning Obj01_Control" "Obj02_Respawning Obj02_Control"; do
    read -r n f <<< "$p"
    statefuzz "$(hb $n $f)" --out "$FZ" --name $n-r --delta --count 200 \
        --rand FFEEB0.w=0-1 --rand FFEEB2.w=0-1 --rand FFEEB8.w=0-1 --rand FFEEBA.w=0-1 \
        --rand "(a0+1C).b=0-1F" --value "(a0+24).b=A" --seed $((2030 + i)) > /dev/null
    i=$((i + 1))
done
# Super Sonic: already or not, the emeralds and rings (50 and around), the act ended or not,
# a second gone or not, the rings that redraw the counter (1, 10, 100) and none left, under water.
statefuzz "$(o1b Sonic_CheckGoSuper)" --out "$FZ" --name Sonic_CheckGoSuper-s --delta --count 400 \
    --rand FFFE19.b=0-1 --rand FFFFB1.b=6-7 --rand FFFE20.w=30-34 --rand "(a0+2B).b=0-FF" --seed 2040 > /dev/null
for g in 0-2 9-B 63-65 0-200; do
    statefuzz "$(o1b Sonic_Super)" --out "$FZ" --name Sonic_Super-r$g --delta --count 300 \
        --rand FFFE19.b=0-1 --rand FFFE1E.b=0-1 --rand FFF670.w=0-1 --rand FFFE20.w=$g \
        --rand FFFE1D.b=0-FF --rand "(a0+22).b=0-FF" --seed $((2041 + i)) > /dev/null
    i=$((i + 1))
done
# The touch response: the player put at (1000, 400) and the first dynamic object around him
# with any collision type (sizes, items, hurting, special), its counters and flags; the
# player's state (invincible, flashing, rolling / spindashing, ducking frame, speed), Sonic or
# Tails, two players, the badnik chain. Bosses: each boss' id and collision routine with an
# object of size $F (its parts, flips, frames). Hurt / killed: rings or not, shield, under
# water, which side, spikes, debug placement.
tob() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/Obj01_Control.*.nmds)}"; }
TPL=(--value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB408.w=FD0-1030 --rand FFB40C.w=3C0-440)
for k in 0 1 2 3; do
    statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-o$k --delta --count 800 "${TPL[@]}" \
        --rand FFB420.b=0-FF --rand FFB421.b=0-3 --rand FFB401.b=0-FF --rand FFB432.b=0-2 --rand FFB422.b=0-FF \
        --rand "(a0+2B).b=0-FF" --rand "(a0+1C).b=0-B" --rand "(a0+30).w=59-5B" --rand "(a0+12).w=0-FFFF" \
        --rand "(a0+1A).b=4C-4E" --rand FFFFD8.w=0-1 --rand FFFE20.w=0-1 --seed $((2100 + k)) > /dev/null
done
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-t --delta --count 600 "${TPL[@]}" \
    --rand a0=FFFFB000-FFFFB040:40 --rand FFB420.b=0-FF --rand FFB421.b=0-3 --rand FFB401.b=0-FF \
    --rand FFF7D0.w=0-22 --rand "(a0+2B).b=0-3" --rand "(a0+1C).b=1-2" --rand "(a0+30).w=0-1" \
    --rand FFB030.w=59-5B --rand FFFFD8.w=0-1 --rand FFB425.b=0-1 --rand FFB422.b=0-1 --seed 2110 > /dev/null
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-h --delta --count 600 "${TPL[@]}" \
    --rand FFB420.b=80-BF --rand a0=FFFFB000-FFFFB040:40 --rand FFFE20.w=0-1 --rand FFFED0.w=0-1 \
    --rand FFFFD8.w=0-1 --rand "(a0+2B).b=0-1" --rand "(a0+22).b=0-FF" --rand FFB400.b=35-37 \
    --value "(a0+30).w=0" --seed 2115 > /dev/null
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-k --delta --count 200 "${TPL[@]}" \
    --rand FFB420.b=1-3F --value FFB421.b=0 --value FFB401.b=0 --value "(a0+1C).b=2" \
    --rand FFF7D0.w=1C-24 --rand "(a0+12).w=0-FFFF" --seed 2116 > /dev/null
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-w --delta --count 100 "${TPL[@]}" \
    --value FFB420.b=E1 --rand FFB421.b=0-3 --seed 2114 > /dev/null
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-s --delta --count 800 "${TPL[@]}" \
    --rand FFB420.b=C0-FF --rand FFB421.b=0-3 --rand FFB422.b=0-1 --rand a0=FFFFB000-FFFFB040:40 \
    --rand "(a0+2B).b=0-3" --rand "(a0+1C).b=1-2" --rand "(a0+30).w=0-1" --rand "(a0+16).b=10-14" --seed 2111 > /dev/null
for k in 0 1 2; do
    statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-b$k --delta --count 900 "${TPL[@]}" \
        --rand FFF7AA.b=1-9 --rand FFF73F.b=0-2 --rand FFB420.b=0-FF --rand FFB415.b=0-B --rand FFB40B.b=2-4 \
        --rand FFB401.b=0-FF --rand "(a0+30).w=77-79" --rand "(a0+2B).b=0-3" --rand d7=0-FFFFFFFF \
        --rand "(a0+1C).b=1-2" --rand FFB432.b=0-2 --rand "(a0+1A).b=4C-4E" --seed $((2120 + k)) > /dev/null
done
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-bf --delta --count 900 \
    --value "(a0+8).w=1000" --value "(a0+C).w=400" \
    --rand FFF7AA.b=1-9 --rand FFF73F.b=0-2 --value FFB420.b=F --rand FFB415.b=0-B --rand FFB40B.b=2-4 \
    --rand FFB401.b=0-1 --rand "(a0+30).w=0-1" --rand "(a0+2B).b=0-3" --rand d7=0-FFFFFFFF \
    --rand FFB408.w=F00-1100 --rand FFB40C.w=380-480 --seed 2123 > /dev/null
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-m --delta --count 600 "${TPL[@]}" \
    --value FFB420.b=46 --rand a0=FFFFB000-FFFFB040:40 --rand FFFFD8.w=0-1 --rand "(a0+1C).b=1-2" \
    --rand "(a0+12).w=0-FFFF" --rand FFB425.b=0-1 --seed 2112 > /dev/null
statefuzz "$(tob TouchResponse)" --out "$FZ" --name TouchResponse-y --delta --count 600 "${TPL[@]}" \
    --value FFB420.b=CC --rand FFB422.b=0-1 --rand "(a0+16).b=10-14" --rand "(a0+2B).b=0-3" \
    --rand "(a0+1C).b=1-2" --rand "(a0+30).w=0-1" --rand FFB421.b=0-1 --seed 2113 > /dev/null
for r in Touch_ChkHurt HurtCharacter KillCharacter; do
    statefuzz "$(tob $r)" --out "$FZ" --name $r-h --delta --count 600 \
        --value a2=FFFFB400 --value a1=FFFFB400 --rand a0=FFFFB000-FFFFB040:40 --rand FFB400.b=35-37 \
        --rand FFFE20.w=0-1 --rand FFFED0.w=0-1 --rand FFFFD8.w=0-1 --rand "(a0+2B).b=0-3" \
        --rand "(a0+22).b=0-FF" --rand "(a0+30).w=0-1" --rand FFB408.w=0-2000 --rand FFFE08.w=0-1 \
        --rand "(a0+0).b=1-2" --seed $((2130 + i)) > /dev/null
    i=$((i + 1))
done
statefuzz "$(tob Sonic_ResetOnFloor_Part2)" --out "$FZ" --name Sonic_ResetOnFloor_Part2-id --delta --count 300 \
    --rand "(a0+0).b=1-2" --rand "(a0+22).b=0-FF" --rand "(a0+39).b=0-1" --rand "(a0+1C).b=12-16" --seed 2140 > /dev/null
# MarkObjGone and its variants: one or two players, the object's x against each camera's
# coarse x (near the $280 / $300 limits and anywhere), d0 for MarkObjGone2, the respawn index
# (none or an entry, which loses its bit 7).
gob() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/MarkObjGone.*.nmds)}"; }
for r in "${GONE[@]}"; do
    b="$(gob $r)"
    statefuzz "$b" --out "$FZ" --name $r-g --delta --count 400 \
        --rand FFFFD8.w=0-1 --rand "(a0+8).w=0-FFFF" --rand FFF7DA.w=0-FFFF --rand FFF7DC.w=0-FFFF \
        --rand d0=0-FFFF --rand "(a0+23).b=0-3" --seed $((2150 + i)) > /dev/null
    i=$((i + 1))
    statefuzz "$b" --out "$FZ" --name $r-e --delta --count 300 \
        --rand FFFFD8.w=0-1 --rand "(a0+8).w=500-900" --value FFF7DA.w=480 --value FFF7DC.w=380 \
        --rand d0=500-900 --rand "(a0+23).b=0-FF" --seed $((2150 + i)) > /dev/null
    i=$((i + 1))
done
# Solid objects and platforms: an object at (1000, 400) (B400; a2 a diagonal spring's slope),
# the players around its box with any status (in the air, on an object, pushing), the
# object's standing / pushing bits, the half sizes and the previous x, the speeds (falling or
# rising, toward it or away), its flip and on-screen bits and Tails'; Sonic or Tails as the
# single character. Then the players' states (no collision, dead, debug, rolling, the launcher
# spring, the object stood on before, the player mode), and the squash (still, on the ground).
SPL=(--value a0=FFFFB400 --value "(a0+8).w=1000" --value "(a0+C).w=400" --value a2=18FAA --value "(a0+19).b=10")
for r in "${SOLID[@]}"; do
    b="$(o1b $r)"
    for a in B000 B040; do
        statefuzz "$b" --out "$FZ" --name $r-p$a --delta --count 400 "${SPL[@]}" --value a1=FFFF$a \
            --value FFB02A.b=0 --value FFB024.b=2 --value FFFE08.w=0 \
            --rand FFB008.w=FD0-1030 --rand FFB00C.w=3D0-430 --rand FFB048.w=FD0-1030 --rand FFB04C.w=3D0-430 \
            --rand d1=8-1B --rand d2=8-20 --rand d3=8-20 --rand d4=FF8-1008 --rand FFB022.b=0-FF \
            --rand FFB062.b=0-FF --rand "(a0+22).b=0-FF" --rand FFB012.w=0-FFFF --rand FFB010.w=0-FFFF \
            --rand FFB041.b=0-FF --rand "(a0+1).b=0-FF" --rand d6=3-4 --seed $((2160 + i)) > /dev/null
        i=$((i + 1))
    done
    statefuzz "$b" --out "$FZ" --name $r-x --delta --count 400 "${SPL[@]}" --value a1=FFFFB000 \
        --rand FFB02A.b=7F-80 --rand FFB024.b=4-6:2 --rand FFFE08.w=0-1 --rand FFB01C.b=1-2 \
        --rand "(a0+0).b=84-85" --rand FFFF70.w=1-2 --rand FFB03D.b=0-7F --rand FFB022.b=0-FF \
        --rand "(a0+22).b=0-FF" --rand FFB008.w=FF0-1010 --rand FFB00C.w=3E0-420 --rand d1=8-1B \
        --rand d3=8-20 --rand FFB012.w=0-FFFF --rand FFB016.b=0-20 --rand FFFFD8.w=0-1 --seed $((2160 + i)) > /dev/null
    i=$((i + 1))
    statefuzz "$b" --out "$FZ" --name $r-k --delta --count 300 "${SPL[@]}" --value a1=FFFFB000 \
        --value FFB02A.b=0 --value FFB024.b=2 --value FFFE08.w=0 --value FFB012.w=0 --value d6=3 \
        --rand FFB022.b=0-FD:4 --rand "(a0+22).b=0-7:4" --rand FFB008.w=FE0-1020 --rand FFB00C.w=410-440 \
        --rand d1=8-1B --rand d2=8-20 --rand d3=8-20 --rand FFB041.b=0-FF --rand "(a0+1).b=0-FF" \
        --rand FFB062.b=0-FF --seed $((2160 + i)) > /dev/null
    i=$((i + 1))
done
# The launcher spring's deeper landing ($10-$13 below the top) and Tails rolling into a monitor
# in two players.
for r in SolidObject SolidObject_cont SolidObject_Always SlopedSolid_SingleCharacter SolidObject45; do
    statefuzz "$(o1b $r)" --out "$FZ" --name $r-l --delta --count 200 "${SPL[@]}" --value a1=FFFFB000 \
        --value FFB02A.b=0 --value FFB024.b=2 --value FFFE08.w=0 --value FFB016.b=13 --value d1=30 \
        --value d2=10 --value d3=10 --value d6=3 --rand "(a0+0).b=84-85" --rand FFB008.w=FF0-1010 \
        --rand FFB00C.w=3E0-400 --rand FFB012.w=0-400 --rand FFB022.b=0-FD:4 --rand "(a0+22).b=0-7:4" \
        --rand "(a0+1).b=80-81" --seed $((2240 + i)) > /dev/null
    i=$((i + 1))
done
statefuzz "$(o1b SolidObject_Monitor)" --out "$FZ" --name SolidObject_Monitor-r --delta --count 100 \
    --value a0=FFFFB400 --value FFFFD8.w=1 --rand FFB05C.b=1-2 --rand "(a0+22).b=0-F:8" --seed 2250 > /dev/null
# DropOnFloor: standing or not, the players anywhere around the captured ground.
b="$(o1b DropOnFloor)"
statefuzz "$b" --out "$FZ" --name DropOnFloor-f --delta --count 400 --value a0=FFFFB400 \
    --rand "(a0+22).b=0-FF" --rand FFB022.b=0-FF --rand FFB062.b=0-FF --rand FFB00C.w=0-7FF \
    --rand FFB04C.w=0-7FF --rand FFB026.b=0-FF --rand FFB066.b=0-FF --seed 2230 > /dev/null
# Level drawing: every scroll flag (FG, P2's FG, BG1-3), one or two players (double
# resolution), CPZ's camera sections or not, the cameras anywhere in the layout, the full
# redraw. The strips and VDP addresses alone: positions, widths, the VDP command. (Not past
# what the game can reach: BG Y below $300 in CPZ, as the row's section is read at Y + $E0 and
# $3F0 is past CPZ_CameraSections; a plane address below $1000, as the row's second line adds
# $80 to the command.)
statefuzz "$(o1b LoadTilesAsYouMove)" --out "$FZ" --name LoadTilesAsYouMove-f --delta --count 800 \
    --rand FFEEA0.b=0-FF --rand FFEEA2.b=0-FF --rand FFEEA4.b=0-FF --rand FFEEA6.b=0-FF --rand FFEEA8.b=0-FF \
    --rand FFFFD8.w=0-1 --rand FFFE10.b=C-E --rand FFEE60.w=0-3FFF --rand FFEE64.w=0-7FF \
    --rand FFEE68.w=0-3FFF --rand FFEE6C.w=0-7FF --rand FFEE0C.w=0-2FF --rand FFEE70.w=0-3FFF \
    --rand FFEE78.w=0-3FFF --rand FFEE80.w=0-3FFF --rand FFEE84.w=0-7FF --value FFF72C.b=0 --seed 2260 > /dev/null
statefuzz "$(o1b LoadTilesAsYouMove)" --out "$FZ" --name LoadTilesAsYouMove-r --delta --count 100 \
    --value FFF72C.b=1 --rand FFFFD8.w=0-1 --rand FFEE60.w=0-3FFF --rand FFEE64.w=0-7FF \
    --rand FFEEA0.b=0-FF --rand FFEEA8.b=0-FF --seed 2261 > /dev/null
for r in DrawBlockRow_CustomWidth DrawBlockRow.AbsoluteXAbsoluteYCustomWidth; do
    statefuzz "$(o1b $r)" --out "$FZ" --name $r-w --delta --count 300 --value a5=C00004 \
        --value a6=C00000 --value a3=FFFFEE60 --value a4=FFFF8000 --value a2=FFFFEEA0 --rand d0=30000-30FFF \
        --rand d2=4000-6000:2000 --rand d4=0-7FF --rand d5=0-3FFF --rand d6=0-3F --rand FFFFD8.w=0-1 \
        --rand FFEE60.w=0-3FFF --rand FFEE64.w=0-7FF --seed $((2262 + i)) > /dev/null
    i=$((i + 1))
done
# (CalculateVRAMAddressOfBlockForPlayer1.AbsoluteXAbsoluteY_DoubleResolution has C too, but
# its name is past the tools' 64 characters: LoadTilesAsYouMove's two-player states cover it.)
for r in CalculateVRAMAddressOfBlockForPlayer1 CalculateVRAMAddressOfBlockForPlayer2; do
    statefuzz "$(o1b $r)" --out "$FZ" --name $r-v --delta --count 200 --value a3=FFFFEE60 \
        --rand d4=0-FFFF --rand d5=0-FFFF --rand d0=0-FFFFFFFF --rand FFEE60.w=0-FFFF --rand FFEE64.w=0-FFFF \
        --rand FFFFD8.w=0-1 --seed $((2262 + i)) > /dev/null
    i=$((i + 1))
done
# Palette cycles: every zone, each timer expiring or not, the frames anywhere in (and at the
# ends of) their tables, MCZ's / CNZ's boss, WFZ's fire or belt; Super Sonic fading in, out
# (from any frame back to the first) and looping, in CPZ, ARZ and elsewhere.
for s in 0 1; do
    statefuzz "$(o1b PalCycle_Load)" --out "$FZ" --name PalCycle_Load-z$s --delta --count 600 \
        --rand FFFE10.b=0-10 --rand FFF634.w=0-1 --rand FFF666.w=0-1 --rand FFF668.w=0-1 \
        --rand FFF632.w=0-36:2 --rand FFF652.w=0-44:2 --rand FFF654.w=0-18:2 --rand FFF650.w=0-24:2 \
        --rand FFF656.w=0-E:2 --rand FFF7AA.b=0-1 --rand FFF72E.b=0-1 --rand FFF65F.b=0-2 \
        --rand FFF65E.b=0-1 --rand FFF65C.w=0-78:8 --seed $((2270 + s)) > /dev/null
done
statefuzz "$(o1b PalCycle_Load)" --out "$FZ" --name PalCycle_Load-wz --delta --count 20 \
    --value FFFE10.b=2 --value FFF634.w=0 --rand FFF632.w=0-6:2 --seed 2275 > /dev/null   # WZ's frame wrap
for v in 1 2 FF; do
    statefuzz "$(o1b PalCycle_SuperSonic)" --out "$FZ" --name PalCycle_SuperSonic-$v --delta --count 200 \
        --value FFF65F.b=$v --rand FFFE10.b=C-10 --rand FFF65E.b=0-1 --rand FFF65C.w=0-78:8 \
        --seed $((2272 + i)) > /dev/null
    i=$((i + 1))
done
# Animated art: every zone, one or two players, a boss or not; the first six scripts'
# counters expiring or not, their frames inside the script or past its end; HTZ's mountains
# (the parallax step changed or not) and clouds (odd and even sources) by the camera and the
# layer offsets.
ANC=(--rand FFF7F0.b=0-1 --rand FFF7F2.b=0-1 --rand FFF7F4.b=0-1 --rand FFF7F6.b=0-1 --rand FFF7F8.b=0-1
     --rand FFF7FA.b=0-1)
statefuzz "$(o1b AniArt_Load)" --out "$FZ" --name AniArt_Load-z --delta --count 800 "${ANC[@]}" \
    --rand FFFE10.b=0-10 --rand FFFFD8.w=0-1 --rand FFF7AA.b=0-1 --rand FFF7F1.b=0-9 --rand FFF7F3.b=0-9 \
    --rand FFF7F5.b=0-9 --rand FFF7F7.b=0-9 --rand FFF7F9.b=0-9 --rand FFF7FB.b=0-9 --seed 2280 > /dev/null
statefuzz "$(o1b AniArt_Load)" --out "$FZ" --name AniArt_Load-f --delta --count 300 "${ANC[@]}" \
    --rand FFFE10.b=0-10 --rand FFFFD8.w=0-1 --rand FFF7F3.b=0-FF --rand FFF7F5.b=0-FF --rand FFF7F7.b=0-FF \
    --rand FFF7F9.b=0-FF --rand FFF7FB.b=0-FF --rand FFF7FD.b=0-FF --seed 2281 > /dev/null
statefuzz "$(o1b AniArt_Load)" --out "$FZ" --name AniArt_Load-htz --delta --count 400 "${ANC[@]}" \
    --value FFFE10.b=7 --value FFFFD8.w=0 --rand FFEE00.w=0-FFFF --rand FFF7F1.b=0-2F \
    --rand FFA800.w=0-FFFF --rand FFA802.w=0-FFFF --rand FFA804.w=0-FFFF --rand FFA81E.w=0-FFFF \
    --seed 2282 > /dev/null
# The HUD: rings or none, the frame counter's blink bit, nine minutes or not; each two-player
# half's time, rings (leading zeros: few rings too), the loser's countdown by both halves'
# HUD timer flags. DrawSprite_Loop: piece counts, positions and art tiles.
hb() { local b; b="$(first "$ST/$1".*.nmds)"; echo "${b:-$(first "$ST"/BuildHUD.*.nmds)}"; }
statefuzz "$(hb BuildHUD)" --out "$FZ" --name BuildHUD-b --delta --count 300 --rand FFFE20.w=0-2 \
    --rand FFFE05.b=0-FF --rand FFFE23.b=8-9 --rand d5=0-40 --seed 2290 > /dev/null
for r in BuildHUD_P1 BuildHUD_P2; do
    statefuzz "$(hb $r)" --out "$FZ" --name $r-h --delta --count 300 --rand FFFE20.w=0-3E7 \
        --rand FFFED0.w=0-3E7 --rand FFFE05.b=0-FF --rand FFFE23.b=8-9 --rand FFFED3.b=8-9 \
        --rand FFFE24.b=0-3B --rand FFFED4.b=0-3B --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 \
        --rand FFFEF8.b=0-3B --rand d5=0-30 --seed $((2291 + i)) > /dev/null
    statefuzz "$(hb $r)" --out "$FZ" --name $r-z --delta --count 200 --rand FFFE20.w=0-78 \
        --rand FFFED0.w=0-78 --rand FFFE05.b=0-FF --rand FFFE23.b=0-9 --rand FFFED3.b=0-9 \
        --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 --seed $((2293 + i)) > /dev/null
    statefuzz "$(hb $r)" --out "$FZ" --name $r-n --delta --count 20 --value FFFE20.w=0 \
        --value FFFED0.w=0 --value FFFE23.b=9 --value FFFED3.b=9 --rand FFFE05.b=0-7 \
        --seed $((2297 + i)) > /dev/null   # no rings and nine minutes: both blink
    i=$((i + 1))
done
statefuzz "$(hb DrawSprite_Loop)" --out "$FZ" --name DrawSprite_Loop-p --delta --count 300 \
    --rand d1=0-7 --rand d2=0-FFFF --rand d3=0-FFFF --rand a3=0-FFFF --rand d5=0-40 --seed 2296 > /dev/null
# Obj08: Sonic's or Tails' dust (Tails alone: Sonic's art), every routine and display mode,
# the parent Sonic or Tails: air left, routine, spin dash flag, the skid animation, its
# priority bit; the splash's first frame or not; the mapping frame against the previous one
# (the animation from its first frame: a frame index past a script reads anything).
db() { local b; b="$(first "$ST"/Obj08.*.nmds)"; echo "${b:-$(first "$ST"/Obj01_Control.*.nmds)}"; }
statefuzz "$(db)" --out "$FZ" --name Obj08-m --delta --count 600 \
    --rand a0=FFFFD100-FFFFD140:40 --rand "(a0+24).b=2-6:4" --rand "(a0+1C).b=0-3" --rand "(a0+1D).b=0-1" \
    --value "(a0+1B).b=0" --rand "(a0+3E).w=B000-B040:40" --rand FFB028.b=A-E --rand FFB068.b=A-E \
    --rand FFB024.b=2-6:2 --rand FFB064.b=2-6:2 --rand FFB039.b=0-1 --rand FFB079.b=0-1 \
    --rand FFB002.w=0-FFFF --rand FFB042.w=0-FFFF --rand "(a0+30).b=0-14" --rand "(a0+34).b=0-1" \
    --seed 2300 > /dev/null
statefuzz "$(db)" --out "$FZ" --name Obj08-d --delta --count 200 \
    --rand a0=FFFFD100-FFFFD140:40 --value "(a0+24).b=2" --value "(a0+1C).b=2" --rand "(a0+1D).b=0-2" \
    --value "(a0+1B).b=0" --rand "(a0+3E).w=B000-B040:40" --value FFB028.b=E --value FFB068.b=E \
    --value FFB024.b=2 --value FFB064.b=2 --value FFB039.b=1 --value FFB079.b=1 --rand FFB002.w=0-FFFF \
    --rand FFB042.w=0-FFFF --rand "(a0+34).b=0-1" --rand "(a0+30).b=0-14" --seed 2302 > /dev/null   # spin dash
statefuzz "$(db)" --out "$FZ" --name Obj08-s --delta --count 400 \
    --rand a0=FFFFD100-FFFFD140:40 --rand "(a0+24).b=0-6:2" --rand "(a0+34).b=0-1" --rand FFFF70.w=0-2 \
    --rand FFB01C.b=C-D --rand FFB05C.b=C-D --rand "(a0+32).b=0-1" --rand "(a0+3E).w=B000-B040:40" \
    --rand "(a0+1A).b=0-14" --rand "(a0+30).b=0-14" --rand FFB002.w=0-FFFF --rand FFB042.w=0-FFFF \
    --value "(a0+1C).b=0" --seed 2301 > /dev/null
# Obj11 (the bridge): from the first captures (parents and their logs: a log only displays,
# so fuzzing one is harmless): EHZ's or HPZ's routine, who stands on it (bits 3 / 4 and the
# other status bits), the sag angle, the logs stood on (inside the first child's eight), the
# players in the air or on an object, moving or still (HPZ's frames by the frame count),
# two players, the camera (the unload with its children). Init: either zone, 8 to 16 logs
# (even: an odd count over 8 reads a word at an odd address in the original).
for b in $(ls "$ST"/Obj11.*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do   # spread: on the bridge too
    statefuzz "$b" --out "$FZ" --name Obj11-a$i --delta --count 60 --rand "(a0+24).b=2-6:2" \
        --rand "(a0+22).b=0-1F" --rand "(a0+3E).b=0-40:4" --rand "(a0+3F).b=0-7" --rand "(a0+3B).b=0-7" \
        --rand FFB022.b=0-B --rand FFB062.b=0-B --rand FFB010.w=0-1 --rand FFB050.w=0-1 \
        --rand FFFE0F.b=0-FF --rand FFFFD8.w=0-1 --rand FFF7DA.w=0-FF80:80 --seed $((2310 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj11-i$i --delta --count 15 --value "(a0+24).b=0" \
        --rand FFFE10.b=0-8:8 --rand "(a0+28).b=8-10:2" --seed $((2330 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj11-l$i --delta --count 3 --value "(a0+1).b=44" \
        --seed $((2350 + i)) > /dev/null   # a log: displayed only
    statefuzz "$b" --out "$FZ" --name Obj11-p$i --delta --count 30 --rand "(a0+24).b=2-6:4" \
        --value "(a0+8).w=1000" --value FFF7DA.w=1000 --rand FFB008.w=F80-1080 --rand FFB048.w=F80-1080 \
        --value "(a0+22).b=18" --value FFB022.b=8 --value FFB062.b=8 --rand "(a0+3F).b=0-7" \
        --rand "(a0+3B).b=0-7" --rand FFB010.w=0-1 --rand FFB050.w=0-1 --rand FFFE0F.b=0-FF \
        --rand "(a0+3E).b=0-40:4" --seed $((2370 + i)) > /dev/null   # both players on it
    i=$((i + 1))
done
# Obj34 (the title card), from captures spread over its life: any part's routine, one or two
# players, the location counter (up to the parts' limits, or negative), the countdown, the
# x at, before or after the target / source (and past $200), any zone and act; the yellow
# part's last step (location $28).
for b in $(ls "$ST"/Obj34.*.nmds 2>/dev/null | awk 'NR % 8 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj34-a$i --delta --count 60 --rand "(a0+24).b=2-16:2" \
        --rand FFFFD8.w=0-1 --rand "(a0+34).w=0-2A" --rand "(a0+1E).b=0-2" --rand "(a0+8).w=FC-104:4" \
        --rand "(a0+30).w=FC-104:4" --rand "(a0+32).w=FC-104:4" --rand FFFE10.b=0-10 --rand FFFE11.b=0-1 \
        --seed $((2380 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj34-b$i --delta --count 30 --rand "(a0+24).b=2-16:2" \
        --rand FFFFD8.w=0-1 --rand "(a0+34).w=FFF0-FFFF" --rand "(a0+1E).w=0-1" --rand "(a0+8).w=1E0-220:10" \
        --rand "(a0+30).w=0-300:100" --rand "(a0+32).w=0-300:100" --rand FFFE10.b=0-10 --seed $((2400 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj34-e$i --delta --count 2 --value "(a0+24).b=10" \
        --value "(a0+34).w=28" --rand FFFFD8.w=0-1 --seed $((2420 + i)) > /dev/null
    i=$((i + 1))
done
# Obj65 (MTZ's platforms), from captures: the main routine with any behaviour (0-7), standing
# bits, the timer, the offset and its maximum, the button, the respawn index, MTZ 1 or 3, the
# camera (the unload) and the players (the proximity); the moving platform at its turns; the
# moving-out and back at their ends; a player near the proximity platform; Init with any
# properties entry and behaviour (the low nibble 0-7: 8-F index past the table in the
# original) or a negative subtype (the cog child).
for b in $(ls "$ST"/Obj65.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj65-a$i --delta --count 60 --rand "(a0+24).b=2-6:4" \
        --rand "(a0+28).b=0-7" --rand "(a0+22).b=0-1F" --rand "(a0+38).b=0-1" --rand "(a0+36).w=1-3" \
        --rand "(a0+3A).w=0-90:10" --rand "(a0+3C).w=0-80:40" --rand "(a0+3E).b=0-3" --rand FFF7E0.b=0-1 \
        --rand FFF7E1.b=0-1 --rand "(a0+23).b=0-2:2" --rand FFFE10.b=4-5 --rand FFF7DA.w=0-3000:80 \
        --rand FFB008.w=0-3000 --rand FFB048.w=0-3000 --seed $((2440 + i)) > /dev/null
    for x in 1CBE:5:0 293E:5:0 1BBE:4:0 1882:4:1 1CBE:4:0 1BBE:5:0; do IFS=: read -r xx zz mm <<< "$x"
        statefuzz "$b" --out "$FZ" --name Obj65-m$xx$zz$i --delta --count 2 --value "(a0+24).b=2" \
            --value "(a0+28).b=5" --value "(a0+38).b=$mm" --value "(a0+8).w=$xx" --value FFFE10.b=$zz \
            --seed $((2460 + i)) > /dev/null
    done
    statefuzz "$b" --out "$FZ" --name Obj65-o$i --delta --count 10 --value "(a0+24).b=2" \
        --rand "(a0+28).b=1-6:5" --value "(a0+38).b=1" --value "(a0+3A).w=40" --value "(a0+3C).w=40" \
        --rand "(a0+23).b=0-2:2" --rand "(a0+22).b=0-1" --seed $((2520 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj65-p$i --delta --count 30 --value "(a0+24).b=2" \
        --value "(a0+28).b=3" --value "(a0+34).w=1000" --value "(a0+C).w=1000" --value FFF7DA.w=1000 \
        --rand "(a0+22).b=0-1" --rand FFB008.w=F50-10A0 --rand FFB00C.w=FE0-1050 --rand FFB048.w=F50-10A0 \
        --rand FFB04C.w=FE0-1050 --rand "(a0+3A).w=0-80:10" --rand "(a0+3C).w=40-80:40" --seed $((2540 + i)) > /dev/null
    for h in 0 1 2 3; do
        statefuzz "$b" --out "$FZ" --name Obj65-i$h$i --delta --count 8 --value "(a0+24).b=0" \
            --rand "(a0+28).b=${h}0-${h}7" --rand "(a0+22).b=0-1" --rand "(a0+23).b=0-2:2" \
            --seed $((2480 + i * 4 + h)) > /dev/null
    done
    statefuzz "$b" --out "$FZ" --name Obj65-n$i --delta --count 30 --value "(a0+24).b=0" \
        --rand "(a0+28).b=80-BF" --rand "(a0+22).b=0-1" --rand "(a0+23).b=0-2:2" --seed $((2500 + i)) > /dev/null
    i=$((i + 1))
done
# Obj86 (CNZ's flippers), from captures: either type, the standing bits and the push bits, the
# frame, the players' flags, the launch flag, both controllers, debug mode, the players around
# the flipper; the launch of players standing on it anywhere along it; Init with either type.
for b in $(ls "$ST"/Obj86.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj86-a$i --delta --count 60 --rand "(a0+24).b=2-4:2" \
        --rand "(a0+22).b=0-7F" --rand "(a0+1A).b=0-2" --rand "(a0+36).b=0-1" --rand "(a0+37).b=0-1" \
        --rand "(a0+38).b=0-1" --rand FFF602.w=0-FFFF --rand FFF606.w=0-FFFF --rand FFFE08.w=0-1 \
        --value "(a0+8).w=1000" --rand FFB008.w=F80-1080 --rand FFB048.w=F80-1080 --rand FFB022.b=0-FF \
        --rand FFB062.b=0-FF --rand "(a0+1C).b=0-4" --seed $((2600 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj86-l$i --delta --count 20 --value "(a0+24).b=2" \
        --rand "(a0+22).b=18-19" --rand "(a0+1A).b=0-2" --value "(a0+36).b=1" --value "(a0+37).b=1" \
        --value "(a0+38).b=1" --value FFFE08.w=0 --value "(a0+8).w=1000" --rand FFB008.w=FDA-1026 \
        --rand FFB048.w=FDA-1026 --value FFB022.b=8 --value FFB062.b=8 --seed $((2640 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj86-i$i --delta --count 6 --value "(a0+24).b=0" \
        --rand "(a0+28).b=0-1" --seed $((2620 + i)) > /dev/null
    i=$((i + 1))
done
# ObjB2 (the Tornado), from SCZ's and WFZ's captures: Sky Chase's plane (the standing bits, its
# flags and counters, its speed, the controller, the leader's status, speed and x, the camera
# by the zone's end, debug mode, the player mode, the pilot's frame), WFZ's start (each step,
# the timers, the frame counter), WFZ's end (each step around its thresholds, the child at
# B080), the grabber and the helper routines (a parent at B080) with their own steps, Init with
# each subtype (each routine).
for b in $(ls "$ST"/ObjB2.*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
    statefuzz "$b" --out "$FZ" --name ObjB2-s$i --delta --count 60 --value "(a0+24).b=2" \
        --rand "(a0+22).b=0-FF" --rand "(a0+2E).w=0-FFFF" --rand "(a0+30).w=0-FFFF" --rand "(a0+12).w=0-FFFF" \
        --rand FFF604.w=0-FFFF --rand FFB022.b=0-FF --value "(a0+8).w=1400" --rand FFB008.w=13D0-1580 \
        --rand FFEE00.w=13A0-1440 --rand FFFE08.w=0-1 --rand FFFF70.w=0-2 --rand "(a0+36).w=0-1801" \
        --rand "(a0+38).w=0-FFFF" --rand FFEE04.w=0-100 --rand FFB014.w=0-FFFF --seed $((2700 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjB2-w$i --delta --count 30 --value "(a0+24).b=4" \
        --rand "(a0+25).b=0-6:2" --rand "(a0+32).w=0-2" --rand "(a0+2A).w=0-1" --rand FFFE0F.b=0-FF \
        --rand FFFF70.w=0-2 --rand "(a0+37).b=0-1" --value "(a0+8).w=1400" --rand FFB008.w=13D0-1430 \
        --seed $((2720 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjB2-e$i --delta --count 60 --value "(a0+24).b=6" \
        --rand "(a0+25).b=0-10:2" --rand FFB00C.w=5EB-5ED --rand "(a0+2E).w=3E-40" --rand FFB008.w=2E2F-2E31 \
        --rand FFEEE2.w=37F-381 --rand "(a0+2A).w=0-A00" --rand "(a0+34).w=0-10:2" --rand FFFE19.b=0-1 \
        --rand "(a0+22).b=0-8:8" --value "(a0+3A).w=B080" --rand FFFF70.w=0-2 --rand "(a0+37).b=0-1" \
        --seed $((2740 + i)) > /dev/null
    for t in 2F:30 436:438 446:448 45F:461 9BF:9C0; do
        statefuzz "$b" --out "$FZ" --name ObjB2-t${t%:*}$i --delta --count 4 --value "(a0+24).b=6" \
            --rand "(a0+25).b=6-10:2" --rand "(a0+2A).w=${t%:*}-${t#*:}" --value "(a0+3A).w=B080" \
            --value "(a0+34).w=0" --rand FFFE19.b=0-1 --seed $((2760 + i)) > /dev/null
    done
    for rs in 8:0-4 A:0-0 C:0-0 E:0-2; do
        statefuzz "$b" --out "$FZ" --name ObjB2-g${rs%:*}$i --delta --count 6 \
            --value "(a0+24).b=${rs%:*}" --rand "(a0+25).b=${rs#*:}:2" --rand "(a0+21).b=0-1" \
            --value "(a0+2C).w=B080" --rand FFFF70.w=0-2 --rand "(a0+22).b=0-FF" --seed $((2780 + i)) > /dev/null
    done
    statefuzz "$b" --out "$FZ" --name ObjB2-i$i --delta --count 10 --value "(a0+24).b=0" \
        --rand "(a0+28).b=4E-5C:2" --rand FFFF70.w=0-2 --seed $((2800 + i)) > /dev/null
    i=$((i + 1))
done
# Obj06 (the corkscrew / cylinder), from EHZ's and MTZ's captures: either kind, the standing
# bits, each player around it (x, y, status, speeds, obj_control, routine, y_radius), the
# cylinder's angles, two-player mode, the camera; getting on the corkscrew while standing on
# the ground (moving right); getting on the cylinder with no inertia; Init with any subtype.
for b in $(ls "$ST"/Obj06.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj06-a$i --delta --count 80 --rand "(a0+24).b=2-4:2" \
        --rand "(a0+22).b=0-1F" --value "(a0+8).w=1000" --value "(a0+C).w=1000" --rand FFB008.w=F20-10E0 \
        --rand FFB00C.w=FF0-1050 --rand FFB022.b=0-F --rand FFB010.w=0-FFFF --rand FFB014.w=0-FFFF \
        --rand FFB02A.b=0-1 --rand FFB024.b=2-8:2 --rand FFB016.b=E-13 --rand FFF7B2.b=0-FF \
        --rand FFFFD8.w=0-1 --rand FFF7DA.w=E00-1300:80 --rand FFB048.w=F20-10E0 --seed $((2900 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj06-b$i --delta --count 40 --rand "(a0+24).b=2-4:2" \
        --rand "(a0+22).b=0-1F" --value "(a0+8).w=1000" --value "(a0+C).w=1000" --rand FFB048.w=F20-10E0 \
        --rand FFB04C.w=FF0-1050 --rand FFB062.b=0-F --rand FFB050.w=0-FFFF --rand FFB054.w=0-FFFF \
        --rand FFB06A.b=0-1 --rand FFB064.b=2-8:2 --rand FFB056.b=E-13 --rand FFF7B3.b=0-FF --seed $((2920 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj06-s$i --delta --count 10 --value "(a0+24).b=2" \
        --value "(a0+22).b=0" --value "(a0+8).w=1000" --value "(a0+C).w=1000" --rand FFB008.w=F38-F52 \
        --rand FFB00C.w=1010-1040 --value FFB022.b=8 --rand FFB010.w=0-7FFF --seed $((2960 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj06-z$i --delta --count 20 --value "(a0+24).b=4" \
        --rand "(a0+22).b=0-8:8" --value "(a0+8).w=1000" --value "(a0+C).w=1000" --rand FFB008.w=F40-10C0 \
        --rand FFB00C.w=1020-1038 --rand FFB022.b=0-8:8 --value FFB014.w=0 --rand FFB010.w=0-1 \
        --value FFB024.b=2 --value FFB016.b=13 --seed $((2980 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj06-i$i --delta --count 6 --value "(a0+24).b=0" \
        --rand "(a0+28).b=0-FF" --seed $((2940 + i)) > /dev/null
    i=$((i + 1))
done
# Obj41 (the springs), from captures: each direction with any subtype (flip, turns, layer, red
# or yellow), the standing / push bits and the flip, each player around it (x, y, status,
# inertia), the animation, either strength; each player under the down / diagonally-down
# springs moving up (the bottom hit, d4 = -2); each player beside the horizontal spring (the
# push, the run into its front); Init with each direction.
for b in $(ls "$ST"/Obj41.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj41-a$i --delta --count 100 --rand "(a0+24).b=2-A:2" \
        --rand "(a0+28).b=0-FF" --rand "(a0+22).b=0-7F" --value "(a0+8).w=1000" --value "(a0+C).w=1000" \
        --rand FFB008.w=FD0-1030 --rand FFB00C.w=FD0-1030 --rand FFB022.b=0-FF --rand FFB014.w=0-FFFF \
        --rand "(a0+1C).b=0-5" --rand FFB048.w=FD0-1030 --rand FFB04C.w=FD0-1030 --rand FFB062.b=0-FF \
        --rand FFB054.w=0-FFFF --rand "(a0+30).w=F000-F600:600" --seed $((3000 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj41-dB0$i --delta --count 30 --rand "(a0+24).b=6-A:4" \
        --rand "(a0+28).b=0-FF" --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=1000" \
        --rand FFB008.w=FF0-1010 --rand FFB00C.w=1010-1028 --rand FFB022.b=2-3 --rand FFB012.w=FB00-FFFF \
        --seed $((3040 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj41-dB4$i --delta --count 30 --rand "(a0+24).b=6-A:4" \
        --rand "(a0+28).b=0-FF" --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=1000" \
        --rand FFB048.w=FF0-1010 --rand FFB04C.w=1010-1028 --rand FFB062.b=2-3 --rand FFB052.w=FB00-FFFF \
        --value FFB040.b=2 --value FFB064.b=2 --value FFB06A.b=0 --value FFB008.w=2000 --seed $((3040 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj41-hB0$i --delta --count 20 --value "(a0+24).b=4" \
        --rand "(a0+28).b=0-FF" --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=1000" \
        --rand FFB008.w=FD8-1028 --rand FFB00C.w=FE8-1018 --rand FFB022.b=0-1 --rand FFB014.w=0-FFFF \
        --rand "(a0+1C).b=0-3" --seed $((3060 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj41-hB4$i --delta --count 20 --value "(a0+24).b=4" \
        --rand "(a0+28).b=0-FF" --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=1000" \
        --value FFB040.b=2 --value FFB064.b=2 --rand FFB048.w=1018-1028 --rand FFB04C.w=FF0-1010 \
        --value FFB062.b=0 --rand FFB054.w=0-7FFF --value "(a0+1C).b=0" --value FFB008.w=2000 --seed $((3060 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj41-i$i --delta --count 10 --value "(a0+24).b=0" \
        --rand "(a0+28).b=0-4F" --seed $((3020 + i)) > /dev/null
    i=$((i + 1))
done
# Obj18 (EHZ / ARZ platforms), from captures: each routine, each behaviour (the low nibble 0-D:
# E-F index past the table in the original), the standing bits and the sag, the timers, the
# button, two-player mode, the camera, the fall's speed and the camera's bottom, the base and
# original heights, the oscillators; the rise's end; the fall dropping its players; the button
# trigger with each button; Init with each width / frame entry and behaviour, ARZ or not.
for b in $(ls "$ST"/Obj18.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj18-a$i --delta --count 80 --rand "(a0+24).b=2-8:2" \
        --rand "(a0+28).b=0-D" --rand "(a0+22).b=0-1F" --rand "(a0+38).b=0-40:4" --rand "(a0+3A).w=0-2" \
        --rand FFF7E0.b=0-1 --rand FFFFD8.w=0-1 --rand FFF7DA.w=0-3000:80 --rand "(a0+12).w=0-FFFF" \
        --rand FFEECE.w=0-800 --rand "(a0+2C).w=0-A00" --rand "(a0+34).w=0-A00" --rand FFFE6C.b=0-FF \
        --rand "(a0+26).b=0-FF" --seed $((3100 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj18-r$i --delta --count 10 --value "(a0+24).b=2" \
        --value "(a0+28).b=8" --value "(a0+34).w=400" --rand "(a0+2C).w=200-204" --seed $((3120 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj18-f$i --delta --count 10 --value "(a0+24).b=2" \
        --value "(a0+28).b=4" --value "(a0+3A).w=1" --rand "(a0+22).b=0-18:8" --value FFB022.b=8 \
        --value FFB062.b=8 --seed $((3140 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj18-b$i --delta --count 10 --value "(a0+24).b=2" \
        --rand "(a0+28).b=7-F7:10" --value "(a0+3A).w=0" --rand FFF7E0.b=0-1 --rand FFF7E1.b=0-1 \
        --rand FFF7E2.b=0-1 --seed $((3180 + i)) > /dev/null
    for h in 0 1 2 3 4 5 6 7 8 9 A B C D E F; do
        statefuzz "$b" --out "$FZ" --name Obj18-i$h$i --delta --count 1 --value "(a0+24).b=0" \
            --rand "(a0+28).b=${h}0-${h}D" --rand FFFE10.b=0-F:F --seed $((3160 + i * 16)) > /dev/null
    done
    i=$((i + 1))
done
# Obj4B (Buzzer), from captures: roaming or shooting, the facing, the shot flag, the turn delay
# and the move timer (turning, pausing, flying), the shot timer, the player checked by the frame
# counter, the players around it; flying with the delay negative; the shot (timer $14-$15,
# either facing: the projectile, or the add when none is free); the projectile; Init.
for b in $(ls "$ST"/Obj4B.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj4B-a$i --delta --count 60 --value "(a0+24).b=2" \
        --rand "(a0+25).b=0-2:2" --rand "(a0+1).b=4-5" --rand "(a0+32).b=0-1" --rand "(a0+30).w=0-11" \
        --rand "(a0+2E).w=0-2" --rand "(a0+34).w=0-16" --rand FFFE0F.b=0-1 --value "(a0+8).w=1000" \
        --rand FFB008.w=FC8-1038 --rand FFB048.w=FC8-1038 --seed $((3200 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj4B-n$i --delta --count 10 --value "(a0+24).b=2" \
        --value "(a0+25).b=0" --rand "(a0+30).w=FFF0-FFFF" --rand "(a0+2E).w=0-2" --value "(a0+32).b=FF" \
        --seed $((3240 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj4B-c$i --delta --count 20 --value "(a0+24).b=2" \
        --rand "(a0+25).b=0-2:2" --rand "(a0+1).b=4-5" --rand "(a0+34).w=14-15" --seed $((3220 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj4B-p$i --delta --count 3 --value "(a0+24).b=6" \
        --seed $((3260 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj4B-i$i --delta --count 4 --value "(a0+24).b=0" \
        --rand "(a0+1).b=4-5" --seed $((3280 + i)) > /dev/null
    i=$((i + 1))
done
# Obj0A (bubbles and the drowning countdown), from HPZ's captures (the parent at B000 or B040,
# its low byte the second-player flag): the countdown with the player's routine, status
# (underwater), air, the timers, the drowning timer, the bubble flags, delay and count, the
# frame counter, the music flags; underwater with the air at the warnings; the bubbles and
# numbers (each routine: the animation, the water level against the y, the wobble, the number
# timer, on screen or not, the countdown art's frame); the second player's number art; Init.
for b in $(ls "$ST"/Obj0A.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj0A-c$i --delta --count 80 --value "(a0+24).b=A" \
        --value "(a0+3C).w=FFFF" --rand "(a0+3E).w=B000-B040:40" --rand FFB024.b=2-6:2 --rand FFB022.b=0-7F \
        --rand FFB028.b=0-1E --rand "(a0+38).w=0-1" --rand "(a0+2C).w=0-2" --rand "(a0+36).w=0-FFFF" \
        --rand "(a0+3A).w=0-1" --rand "(a0+32).b=0-1" --rand "(a0+34).b=0-2" --rand FFFE04.w=0-3 \
        --rand FFB02B.b=0-2 --rand FFFE19.b=0-1 --rand FFF7AA.b=0-1 --seed $((3300 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj0A-w$i --delta --count 30 --value "(a0+24).b=A" \
        --value "(a0+3C).w=FFFF" --rand "(a0+3E).w=B000-B040:40" --value FFB024.b=2 --value FFB022.b=40 \
        --rand FFB028.b=0-1A --value "(a0+38).w=0" --value "(a0+2C).w=0" --rand "(a0+32).b=0-1" \
        --rand FFB068.b=0-1A --rand FFB062.b=40-41 --seed $((3320 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj0A-b$i --delta --count 60 --rand "(a0+24).b=2-E:2" \
        --value "(a0+3C).w=FFFF" --rand "(a0+3E).w=B000-B040:40" --rand "(a0+1C).b=0-D" --rand FFF646.w=0-800 \
        --rand "(a0+C).w=0-800" --rand FFF7C7.b=0-1 --rand "(a0+38).w=0-2" --rand "(a0+1).b=0-FF" \
        --rand "(a0+1A).b=0-F" --rand "(a0+2E).b=8-D" --rand FFB028.b=0-1E --rand "(a0+26).b=0-FF" \
        --seed $((3340 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj0A-n$i --delta --count 10 --value "(a0+24).b=C" \
        --value "(a0+3C).w=FFFF" --value "(a0+3E).w=B040" --rand FFB068.b=0-C --value "(a0+38).w=5" \
        --rand "(a0+1A).b=8-D" --value "(a0+2E).b=0" --seed $((3370 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj0A-i$i --delta --count 10 --value "(a0+24).b=0" \
        --rand "(a0+28).b=0-FF" --value "(a0+3C).w=FFFF" --rand "(a0+3E).w=B000-B040:40" --rand FFB022.b=0-7F \
        --seed $((3360 + i)) > /dev/null
    # ResumeMusic (from the same bases: it reads only a1 and RAM): either player, the air, the
    # speed shoes, Super Sonic, the boss flag, the level music.
    statefuzz "$b" --out "$FZ" --name ResumeMusic-a$i --delta --count 30 \
        --rand a1=FFFFB000-FFFFB040:40 --rand FFB028.b=0-1E --rand FFB068.b=0-1E --rand FFB02B.b=0-3 \
        --rand FFFE19.b=0-1 --rand FFF7AA.b=0-1 --rand FFFF90.w=0-FF --seed $((3380 + i)) > /dev/null
    i=$((i + 1))
done
# ObjAF (Mecha Sonic), from its captures (classified by a0 and the routine): from the body
# pausing or attacking: the hits (the flash's start, end and counting, the hit points down to
# the defeat, the palette entry lit or not), the explosions (the timer's end: the camera and the
# music back), every attack state with its timer, the attack count, the dash direction, the
# animation, the shot flag, the speeds, the height against the floor and the facing; the
# dash's braking at the turn (timer $20, the facing flipped at the animation's frame); the
# pause with its timer and the attack cycle; the camera's arrival (routine 2); the children
# with the leader's routine, the body's status and hitbox (the button lit); each child's Init.
python3 -I - "$ST" > "$FZ/ObjAF-bases.txt" <<'PY'
import sys, glob
R = 76
for f in sorted(glob.glob(sys.argv[1] + '/ObjAF.*.nmds')):
    with open(f, 'rb') as fh: d = fh.read(R + 0x10000)
    a0 = int.from_bytes(d[8 + 32:8 + 36], 'big') & 0xFFFF
    print(f, '%04X' % a0, d[R + a0 + 0x24])
PY
L="$FZ/ObjAF-bases.txt"; i=0
for b in $(awk '$2 == "B440" && ($3 == 8 || $3 == 10)' "$L" | awk 'NR % 15 == 1 {print $1}'); do
    statefuzz "$b" --out "$FZ" --name ObjAF-h$i --delta --count 20 --value "(a0+20).b=0" \
        --rand "(a0+30).b=0-2" --rand "(a0+21).b=0-2" --rand FFFB22.w=0-1 --seed $((3500 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-e$i --delta --count 6 --value "(a0+24).b=C" \
        --rand "(a0+32).w=0-2" --seed $((3530 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-s$i --delta --count 60 --value "(a0+24).b=A" \
        --rand "(a0+25).b=0-2A:2" --rand "(a0+2A).b=0-41" --rand "(a0+2C).b=1-2" --rand "(a0+2D).b=0-FF:FF" \
        --rand "(a0+1C).b=0-5" --rand "(a0+1B).b=0-2" --rand "(a0+1E).b=0-3" --rand "(a0+2E).b=0-FF:FF" \
        --rand "(a0+12).w=0-FFFF" --rand "(a0+C).w=150-170" --rand "(a0+10).w=0-FFFF" --rand "(a0+1).b=0-1" \
        --seed $((3560 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-d$i --delta --count 20 --value "(a0+24).b=A" \
        --value "(a0+25).b=4" --rand "(a0+2A).b=1F-22" --value "(a0+1C).b=2" --rand "(a0+1B).b=1-2" \
        --rand "(a0+1E).b=0-4" --rand "(a0+10).w=0-FFFF" --seed $((3590 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-f$i --delta --count 10 --value "(a0+24).b=A" \
        --value "(a0+25).b=26" --value "(a0+2E).b=0" --rand "(a0+12).w=0-7FFF" --rand "(a0+2A).b=2-40" \
        --seed $((3710 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-t$i --delta --count 30 --value "(a0+24).b=A" \
        --rand "(a0+25).b=0-2A:2" --rand "(a0+2A).b=0-1" --rand "(a0+2C).b=1-2" --rand "(a0+1C).b=0-5" \
        --value "(a0+1B).b=0" --value "(a0+1E).b=1" --seed $((3800 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-a$i --delta --count 5 --value "(a0+24).b=A" \
        --value "(a0+25).b=8" --value "(a0+1C).b=3" --value "(a0+1D).b=3" --value "(a0+1E).b=0" --rand "(a0+1B).b=13-14" \
        --seed $((3830 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-b$i --delta --count 5 --value "(a0+24).b=A" \
        --value "(a0+25).b=E" --value "(a0+1C).b=5" --value "(a0+1D).b=5" --value "(a0+1E).b=0" --rand "(a0+1B).b=13-14" \
        --seed $((3860 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-p$i --delta --count 10 --value "(a0+24).b=8" \
        --rand "(a0+2A).b=0-33" --rand "(a0+2F).b=0-FF" --seed $((3620 + i)) > /dev/null
    i=$((i + 1))
done
for b in $(awk '$2 == "B440" && ($3 == 2 || $3 == 4)' "$L" | awk 'NR % 4 == 1 {print $1}'); do
    statefuzz "$b" --out "$FZ" --name ObjAF-c$i --delta --count 6 --value "(a0+24).b=2" \
        --rand FFEE00.w=220-228 --seed $((3650 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name ObjAF-m$i --delta --count 4 --value "(a0+24).b=4" \
        --rand "(a0+2A).w=0-1" --seed $((3740 + i)) > /dev/null
    i=$((i + 1))
done
for b in $(awk '$2 == "B440" && $3 == 6' "$L" | awk 'NR % 6 == 1 {print $1}'); do
    statefuzz "$b" --out "$FZ" --name ObjAF-l$i --delta --count 10 --rand "(a0+C).w=15C-168" \
        --rand FFFE0F.b=0-1F:1F --seed $((3770 + i)) > /dev/null
    i=$((i + 1))
done
for b in $(awk '$2 != "B440" && $3 >= 16' "$L" | awk 'NR % 60 == 1 {print $1}'); do
    statefuzz "$b" --out "$FZ" --name ObjAF-k$i --delta --count 20 --rand FFB024.b=2-4:2 \
        --rand FFB462.b=0-7 --rand FFB460.b=0-1A:1A --seed $((3680 + i)) > /dev/null
    i=$((i + 1))
done
for t in "B480 E" "B4C0 14" "B500 1A" "B500 1E"; do set -- $t
    for b in $(awk -v a="$1" '$2 == a && $3 >= 16' "$L" | awk 'NR % 100 == 1 {print $1}'); do
        statefuzz "$b" --out "$FZ" --name ObjAF-i$i --delta --count 1 --value "(a0+24).b=$2" \
            > /dev/null
        i=$((i + 1))
    done
done

# Obj36 (spikes), from captures: each orientation, the movement (still, vertical, horizontal;
# the offset out, in or between, the pause, the sound on screen or not), the size, the players
# around the points (standing, pushing, from below; speeds); the hurt checks (invincible,
# flashing, already hurt, each player); Init with every size / frame and movement, upright or
# upside down.
i=0
for b in $(ls "$ST"/Obj36.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj36-a$i --delta --count 60 --rand "(a0+24).b=2-6:2" \
        --rand "(a0+28).b=0-2" --rand "(a0+34).w=0-2000:800" --rand "(a0+36).w=0-1" --rand "(a0+38).w=0-2" \
        --rand "(a0+1).b=4-84:80" --rand "(a0+19).b=10-40:10" --rand "(a0+16).b=10-20:10" \
        --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+30).w=1000" --value "(a0+32).w=300" \
        --rand FFB008.w=FD0-1030 --rand FFB00C.w=2D0-330 --rand FFB048.w=FD0-1030 --rand FFB04C.w=2D0-330 \
        --rand FFB012.w=0-FFFF --rand FFB024.b=2-4:2 --seed $((3900 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj36-h$i --delta --count 30 --rand "(a0+24).b=2-6:2" \
        --value "(a0+28).b=0" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+30).w=1000" \
        --rand "(a0+19).b=10-20:10" --value "(a0+16).b=10" \
        --rand FFB008.w=FE8-1018 --rand FFB00C.w=2E0-320 --rand FFB048.w=FE8-1018 --rand FFB04C.w=2E0-320 \
        --rand FFB02B.b=0-2 --rand FFB030.w=0-1 --rand FFB024.b=2-4:2 --rand FFB06B.b=0-2 --rand FFB070.w=0-1 \
        --rand FFB012.w=0-FFFF --rand FFB052.w=0-FFFF --seed $((3950 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj36-i$i --delta --count 10 --value "(a0+24).b=0" \
        --rand "(a0+28).b=0-72" --rand "(a0+22).b=0-3" --seed $((4000 + i)) > /dev/null
    i=$((i + 1))
done

# Obj3C (the breakable wall; placed in no level of this game, so no captures) and
# BreakObjectToPieces (Obj2F's and Obj3D's too), on Obj36's captures with a slot made a wall:
# its frame, on screen or not, pushed or not, the leader around it (both sides, rolling or
# not, every speed; pushing at $400-$600 and $FA00-$FC00 on both sides), the pieces falling
# (on screen or not), Init with each frame; BreakObjectToPieces with each frame and table.
i=0
O3C=(--value "(a0+0).b=3C" --value "(a0+4).l=15ECC" --value "(a0+2).w=4590" --value "(a0+19).b=10"
     --value "(a0+18).b=4")
for b in $(ls "$ST"/Obj36.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
    statefuzz "$b" --out "$FZ" --name Obj3C-w$i --delta --count 40 "${O3C[@]}" --value "(a0+24).b=2" \
        --rand "(a0+1A).b=0-2" --rand "(a0+1).b=4-84:80" --rand "(a0+22).b=0-20:20" --value "(a0+8).w=1000" \
        --value "(a0+C).w=300" --rand FFB008.w=FD8-1028 --rand FFB00C.w=2F0-310 --rand FFB010.w=0-FFFF \
        --rand FFB01C.b=0-2 --value FFB024.b=2 --rand FFB022.b=0-26 --seed $((4100 + i)) > /dev/null
    for v in FA00-FC00 400-600; do
        statefuzz "$b" --out "$FZ" --name Obj3C-p$v-$i --delta --count 20 "${O3C[@]}" \
            --value "(a0+24).b=2" --rand "(a0+1A).b=0-2" --value "(a0+1).b=84" --value "(a0+22).b=20" \
            --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FEA-1016:2C --rand FFB00C.w=2F8-308 \
            --rand FFB010.w=$v --value FFB01C.b=2 --value FFB024.b=2 --value FFB022.b=24 \
            --seed $((4150 + i)) > /dev/null
    done
    statefuzz "$b" --out "$FZ" --name Obj3C-f$i --delta --count 10 "${O3C[@]}" --value "(a0+24).b=4" \
        --rand "(a0+1).b=4-84:80" --rand "(a0+12).w=0-FFFF" --rand "(a0+10).w=0-FFFF" --seed $((4200 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj3C-i$i --delta --count 3 --value "(a0+24).b=0" \
        --value "(a0+0).b=3C" --rand "(a0+28).b=0-2" --seed $((4250 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name BreakObjectToPieces-a$i --delta --count 10 "${O3C[@]}" \
        --rand "(a0+1A).b=0-2" --rand "(a0+1).b=4-84:80" --rand a4=15E8C-15EAC:20 --seed $((4300 + i)) > /dev/null
    i=$((i + 1))
done

# Obj1A and Obj1F (collapsing platforms; Obj1A, HPZ's and OOZ's, is not reached in the
# captures: from Obj1F's, a slot made Obj1A with each zone's mappings, width, slope and delays):
# the platform (collapsing or not, the countdown, stood on by either player), the fragments'
# creation (an earlier slot free: the pieces before the platform displayed at once), the
# fragments (waiting, the last delay with the players standing or not, falling, on screen or
# not), Init in every zone that matters.
i=0
PL=(--value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FC0-1040 --rand FFB00C.w=2D0-2F8
    --rand FFB012.w=0-FFFF --rand FFB022.b=0-FF --rand FFB048.w=FC0-1040 --rand FFB04C.w=2D0-2F8 --rand FFB062.b=0-FF)
V1=(--value "(a0+4).l=1101C" --value "(a0+19).b=30" --value "(a0+3C).l=10FEC" --value "(a0+34).l=10C0B")
V2=(--value "(a0+4).l=110C6" --value "(a0+19).b=40" --value "(a0+3C).l=10FDC" --value "(a0+34).l=10BF2")
V3=(--value "(a0+4).l=10C6C" --value "(a0+19).b=34" --value "(a0+16).b=38" --value "(a0+3C).l=10C3C" --value "(a0+34).l=10BF2")
for b in $(ls "$ST"/Obj1F.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj1F-m$i --delta --count 30 --value "(a0+24).b=2" \
     --rand "(a0+3A).b=0-1" --rand "(a0+38).b=0-2" --rand "(a0+22).b=0-18:8" "${PL[@]}" --seed $((4500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1F-f$i --delta --count 30 --value "(a0+24).b=4" \
     --rand "(a0+3A).b=0-1" --rand "(a0+38).b=0-2" --rand "(a0+1).b=4-84:80" "${PL[@]}" --seed $((4600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1F-d$i --delta --count 10 --value "(a0+24).b=4" \
     --value "(a0+3A).b=1" --value "(a0+38).b=1" --rand FFB022.b=0-8:8 --rand FFB062.b=0-8:8 --seed $((5100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1F-c$i --delta --count 4 --value "(a0+24).b=2" \
     --value "(a0+3A).b=1" --value "(a0+38).b=0" --value FFB400.b=0 --seed $((5200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1F-i$i --delta --count 8 --value "(a0+24).b=0" \
     --rand "(a0+28).b=0-1" --rand FFFE10.b=9-F --seed $((4700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1A-i$i --delta --count 8 --value "(a0+0).b=1A" --value "(a0+24).b=0" \
     --value "(a0+28).b=0" --rand FFFE10.b=7-A --seed $((4800 + i)) > /dev/null
  k=1; for v in V1 V2 V3; do eval "VV=(\"\${$v[@]}\")"
    statefuzz "$b" --out "$FZ" --name Obj1A-m$k-$i --delta --count 20 --value "(a0+0).b=1A" \
       --value "(a0+24).b=2" --value "(a0+1A).b=0" "${VV[@]}" --rand "(a0+3A).b=0-1" --rand "(a0+38).b=0-2" \
       --rand "(a0+22).b=0-18:8" "${PL[@]}" --seed $((4900 + 10 * k + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj1A-f$k-$i --delta --count 20 --value "(a0+0).b=1A" \
       --value "(a0+24).b=4" "${VV[@]}" --rand "(a0+3A).b=0-1" --rand "(a0+38).b=0-2" --rand "(a0+1).b=4-84:80" \
       "${PL[@]}" --seed $((5000 + 10 * k + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj1A-d$k-$i --delta --count 6 --value "(a0+0).b=1A" \
       --value "(a0+24).b=4" "${VV[@]}" --value "(a0+3A).b=1" --value "(a0+38).b=1" --rand FFB022.b=0-8:8 \
       --rand FFB062.b=0-8:8 --seed $((5300 + 10 * k + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj1A-c$k-$i --delta --count 2 --value "(a0+0).b=1A" \
       --value "(a0+24).b=2" "${VV[@]}" --value "(a0+1A).b=0" --value "(a0+3A).b=1" --value "(a0+38).b=0" \
       --value FFB400.b=0 --seed $((5350 + 10 * k + i)) > /dev/null
    k=$((k + 1)); done
  i=$((i + 1))
done

# Obj42 (MTZ steam spring), from captures: the piston in each state (waiting, rising with
# the puffs, waiting up, falling; the timer, the offset at its ends), every subtype (the
# launch: x speed kept or not, twirl one way or two, flipped, the layers), the players on and
# around it; the steam puffs (each frame, the timer); Init.

i=0
for b in $(ls "$ST"/Obj42.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj42-a$i --delta --count 40 --value "(a0+24).b=2" \
     --rand "(a0+25).b=0-6:2" --rand "(a0+32).w=0-1" --rand "(a0+36).w=8-10:8" --rand "(a0+28).b=0-FF" \
     --value "(a0+8).w=1000" --value "(a0+34).w=300" --value "(a0+C).w=310" --rand "(a0+22).b=0-18:8" \
     --rand FFB008.w=FE0-1020 --rand FFB00C.w=2D0-2F8 --rand FFB012.w=0-400 --rand FFB022.b=0-FF \
     --rand FFB048.w=FE0-1020 --rand FFB04C.w=2D0-2F8 --rand FFB052.w=0-400 --rand FFB062.b=0-FF \
     --seed $((5400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj42-s$i --delta --count 10 --value "(a0+24).b=4" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=0-6" --seed $((5450 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj42-i$i --delta --count 2 --value "(a0+24).b=0" \
     --seed $((5500 + i)) > /dev/null
  i=$((i + 1))
done

# Obj37 (scattered rings), from captures: Init from either player (the count 0-$40: capped at
# $20, the angle walk wrapping), the bounce (speeds, on screen or not, the floor check frame,
# two-player mode, the lifetime counter, the camera bottom), collected (any ring count and
# extra-life flags) and the sparkle, the deletion.

i=0
for b in $(ls "$ST"/Obj37.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj37-i$i --delta --count 12 --value "(a0+24).b=0" \
     --rand "(a0+3F).b=0-1" --rand FFFE20.w=0-40 --rand FFFED0.w=0-40 --seed $((5550 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj37-m$i --delta --count 20 --value "(a0+24).b=2" \
     --rand "(a0+12).w=0-FFFF" --rand "(a0+1).b=4-84:80" --rand FFFE0F.b=0-7 --rand FFFFD8.w=0-1 \
     --rand FFFEA6.b=0-1 --rand "(a0+C).w=0-800" --seed $((5600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj37-c$i --delta --count 6 --rand "(a0+24).b=4-8:2" \
     --rand FFFE20.w=0-FFFF --rand FFFE1B.b=0-FF --seed $((5650 + i)) > /dev/null
  i=$((i + 1))
done

# Obj03 (layer switcher), from captures: both orientations, every subtype (size, the layers
# each way, the priority each way, ground only), flipped or not, each player on either side
# and around the line (airborne or not), debug mode; Init with every subtype and the players
# on both sides.

i=0
for b in $(ls "$ST"/Obj03.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj03-a$i --delta --count 60 --rand "(a0+24).b=2-4:2" \
     --rand "(a0+28).b=0-FF" --rand "(a0+1).b=4-5" --rand "(a0+34).b=0-1" --rand "(a0+35).b=0-1" \
     --rand "(a0+32).w=20-100:20" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=F80-1080 --rand FFB00C.w=380-480 --rand FFB048.w=F80-1080 --rand FFB04C.w=380-480 \
     --rand FFB022.b=0-2 --rand FFB062.b=0-2 --rand FFB002.w=0-FFFF --rand FFFE08.w=0-1:1 \
     --seed $((5700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj03-i$i --delta --count 20 --value "(a0+24).b=0" \
     --rand "(a0+28).b=0-FF" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=FF0-1010 --rand FFB00C.w=3F0-410 --rand FFB048.w=FF0-1010 --rand FFB04C.w=3F0-410 \
     --seed $((5750 + i)) > /dev/null
  i=$((i + 1))
done

# Obj2D (one-way barrier), from captures: flipped or not, open or not, the rise at every step
# and its ends, the players in and around the area (under object control or not); Init in
# every zone, flipped or not, each frame.

i=0
for b in $(ls "$ST"/Obj2D.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj2D-a$i --delta --count 40 --value "(a0+24).b=2" \
     --rand "(a0+22).b=0-1" --rand "(a0+25).b=0-2:2" --rand "(a0+30).w=0-40:8" --value "(a0+8).w=1000" \
     --value "(a0+32).w=400" --value "(a0+38).w=E00" --value "(a0+3A).w=1018" \
     --rand FFB008.w=D00-1100 --rand FFB00C.w=3C0-440 --rand FFB048.w=D00-1100 --rand FFB04C.w=3C0-440 \
     --rand FFB02A.b=0-80:80 --rand FFB06A.b=0-80:80 --seed $((5800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2D-i$i --delta --count 16 --value "(a0+24).b=0" \
     --rand "(a0+22).b=0-1" --rand "(a0+28).b=0-3" --rand FFFE10.b=0-F --seed $((5850 + i)) > /dev/null
  i=$((i + 1))
done

# Obj3F (OOZ fan), from captures: horizontal and vertical, flipped or not, every subtype bit,
# the on / off cycle at its ends, spinning down at every speed, the frame at its wrap, the
# players in and around the push area (hurt or under object control or not, twirling or not);
# Init horizontal and vertical.

i=0
for b in $(ls "$ST"/Obj3F.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  for r in 2 4; do
    statefuzz "$b" --out "$FZ" --name Obj3F-r$r-$i --delta --count 40 --value "(a0+24).b=$r" \
       --value "(a0+8).w=720" --value "(a0+C).w=6F0" --rand "(a0+22).b=0-1" --rand "(a0+28).b=0-3" \
       --rand "(a0+30).w=0-2" --rand "(a0+32).b=0-1" --rand "(a0+34).w=3C0-420:2A" \
       --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=4-5" \
       --rand FFB008.w=620-820 --rand FFB00C.w=670-740 --rand FFB048.w=620-820 --rand FFB04C.w=670-740 \
       --rand FFB024.b=2-6:2 --rand FFB02A.b=0-1 --rand FFB027.b=0-1 --rand FFFE74.b=0-FF \
       --seed $((5900 + i * 2 + r)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj3F-i$i --delta --count 8 --value "(a0+24).b=0" \
     --rand "(a0+28).b=0-83" --seed $((5990 + i)) > /dev/null
  i=$((i + 1))
done

# ObjD6 (CNZ point cage), from captures: each player's cage in every state (waiting, holding,
# cooling down) with its timer around the 16-frame rings and its end, on screen or not, plain
# or slot machine (in use or not, stopped or not), the players on and around it (under object
# control or not), the prize (rings or bombs, the piece count at its limit, every other frame);
# Init plain and slot machine.

i=0
for b in $(ls "$ST"/ObjD6.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  for g in s r b n; do
    case $g in
      s) set -- --rand FFFF4C.w=0-1 --rand FFFF4E.b=8-18:10 ;;
      r) set -- --rand "(a0+2A).w=0-2" --rand FFFF52.w=1-3 --value FFFF4E.b=18 ;;
      b) set -- --rand "(a0+2A).w=0-2" --rand FFFF52.w=FFFD-FFFF --value FFFF4E.b=18 ;;
      n) set -- --value "(a0+2A).w=FFFF" --rand FFFF52.w=FFFE-FFFF --value FFFF4E.b=18 ;;
    esac
    statefuzz "$b" --out "$FZ" --name ObjD6-$g$i --delta --count 30 --value "(a0+24).b=2" \
       --value "(a0+8).w=4C0" --value "(a0+C).w=460" --rand "(a0+1).b=4-84:80" --rand "(a0+28).b=0-1" \
       --rand "(a0+30).w=0-4:2" --rand "(a0+32).w=0-21" --rand "(a0+34).w=0-4:2" --rand "(a0+36).w=0-21" \
       --rand "(a0+2C).w=0-10" --rand FFFE05.b=0-1 --rand FFFE0F.b=0-F:F \
       --rand FFB008.w=4A0-4E0 --rand FFB00C.w=420-450 --value FFB048.w=4C0 --rand FFB04C.w=420-450 \
       --rand FFB02A.b=0-81:81 --rand FFB06A.b=0-81:81 "$@" --seed $((6000 + i * 4 + ${#g})) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name ObjD6-i$i --delta --count 8 --value "(a0+24).b=0" \
     --rand "(a0+28).b=0-1" --seed $((6090 + i)) > /dev/null
  i=$((i + 1))
done

# ObjD7 (CNZ hexagonal bumper), from captures: each player touching it or not, on every side
# of it (every angle sector and its edges), still or moving, either way, at its ends and between,
# its range in view or not (in two-player mode or not, with a respawn entry or not); Init,
# flipped or not.

i=0
for b in $(ls "$ST"/ObjD7.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjD7-a$i --delta --count 40 --value "(a0+24).b=2" \
     --rand "(a0+8).w=449-507:5F" --value "(a0+C).w=548" --value "(a0+30).w=448" --value "(a0+32).w=508" \
     --rand "(a0+21).b=0-3" --rand "(a0+28).b=0-1" --rand "(a0+34).b=0-1" --rand "(a0+23).b=0-C:C" \
     --rand "(a0+1C).b=0-2" --rand FFFFD8.w=0-1 --rand FFF7DA.w=0-500:80 \
     --rand FFB008.w=470-540 --rand FFB00C.w=510-580 --rand FFB048.w=470-540 --rand FFB04C.w=510-580 \
     --rand FFB010.w=0-FFFF --seed $((6100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD7-i$i --delta --count 8 --value "(a0+24).b=0" \
     --rand "(a0+22).b=0-1" --rand "(a0+28).b=0-1" --seed $((6190 + i)) > /dev/null
  i=$((i + 1))
done

# ObjA0 (Shellcracker's claw), from captures: the parent alive or gone (its pointer at another
# object), every arm state at its count's end, flipped or not, every place in the arm; falling
# with its count at its end.

i=0
for b in $(ls "$ST"/ObjA0.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjA0-a$i --delta --count 20 --value "(a0+24).b=2" \
     --rand "(a0+25).b=0-6:2" --rand "(a0+2A).b=0-2" --rand "(a0+2B).b=0-2" --rand "(a0+2E).w=0-E:2" \
     --rand "(a0+1).b=4-5" --rand "(a0+2C).w=B000-B040:40" --seed $((6200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA0-c$i --delta --count 20 --value "(a0+24).b=2" \
     --rand "(a0+25).b=0-6:2" --rand "(a0+2A).b=0-2" --rand "(a0+2B).b=0-2" --rand "(a0+2E).w=0-E:2" \
     --rand "(a0+1).b=4-5" --seed $((6250 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA0-f$i --delta --count 8 --value "(a0+24).b=4" \
     --rand "(a0+2A).w=0-2" --seed $((6290 + i)) > /dev/null
  i=$((i + 1))
done

# Obj9D (Coconuts), from captures: idle with the player at, inside or out of $60 pixels and the
# attack / idle timers at their ends; climbing at its end, every table step (and past it); both
# throwing states at their ends, flipped or not; Init.
i=0
for b in $(ls "$ST"/Obj9D.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj9D-a$i --delta --count 30 --rand "(a0+24).b=2-6:2" \
     --rand "(a0+25).b=0-2:2" --rand "(a0+2A).b=0-2" --rand "(a0+2C).w=0-E:2" --rand "(a0+2E).b=0-1" \
     --rand "(a0+1).b=4-5" --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --rand FFB008.w=F80-1080 \
     --rand FFB048.w=F80-1080 --seed $((6300 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj9D-i$i --delta --count 1 --value "(a0+24).b=0" --seed $((6310 + i)) > /dev/null
  i=$((i + 1))
done

# Obj81 (MCZ's drawbridge), from captures: up with its button pressed or not, already moving or
# not, flipped each way, the angle at either flat end or between; down, at every angle's box;
# in range or not, one or two players; Init flipped each way; the logs' object (displayed only).
i=0
for b in $(ls "$ST"/Obj81.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj81-a$i --delta --count 60 --value "(a0+1).b=4" \
     --rand "(a0+24).b=2-4:2" --rand "(a0+26).b=0-C0:40" --rand "(a0+36).b=0-1" --rand "(a0+22).b=80-83" \
     --rand "(a0+28).b=0-1" --rand FFF7E0.b=0-1 --rand FFF7E1.b=0-1 --rand "(a0+34).w=100-FF00:FE00" \
     --rand FFF7DA.w=0-3000:80 --rand FFFFD8.w=0-1 --seed $((6320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj81-g$i --delta --count 20 --value "(a0+1).b=4" --value "(a0+24).b=2" \
     --rand "(a0+26).b=0-FF" --value "(a0+36).b=1" --rand "(a0+22).b=80-83" --seed $((6330 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj81-i$i --delta --count 6 --value "(a0+1).b=4" --value "(a0+24).b=0" \
     --rand "(a0+22).b=0-3" --seed $((6340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj81-l$i --delta --count 1 --value "(a0+1).b=44" --seed $((6350 + i)) > /dev/null
  i=$((i + 1))
done

# Obj4A (Octus), from captures: every state at its timer's end, the player at and around $80
# pixels either side, the y speed around its turn, the height around its start; Init with the
# floor near or not, the player either side; the bullet and the unused angry part at their
# timers' ends.
i=0
for b in $(ls "$ST"/Obj4A.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj4A-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+25).b=0-8:2" \
     --rand "(a0+2C).w=0-1" --value "(a0+8).w=1000" --rand FFB008.w=F70-1090 --rand "(a0+12).w=0-FFE0:FFE0" \
     --value "(a0+2A).w=400" --rand "(a0+C).w=3FE-402" --rand "(a0+1).b=4-5" --seed $((6360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj4A-i$i --delta --count 12 --value "(a0+24).b=0" \
     --rand "(a0+12).w=0-1800:800" --rand FFB008.w=0-3000 --seed $((6370 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj4A-b$i --delta --count 10 --rand "(a0+24).b=4-6:2" --rand "(a0+2C).w=0-2" \
     --rand "(a0+1C).b=0-4" --seed $((6380 + i)) > /dev/null
  i=$((i + 1))
done

# Obj13 (the unused waterfall of Hidden Palace), from captures: the water above, inside and
# below it, long (a second child) or not, in range or not; the children; Init short and long.
i=0
for b in $(ls "$ST"/Obj13.*.nmds 2>/dev/null | awk 'NR % 6 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj13-a$i --delta --count 60 --rand "(a0+24).b=2-4:2" --rand "(a0+28).b=0-20:10" \
     --rand FFF646.w=0-800 --rand "(a0+34).w=200-600" --rand "(a0+36).w=200-600" --value "(a0+38).l=FFFFD000" \
     --value "(a0+3C).l=FFFFD040" --rand FFF7DA.w=0-3000:80 --seed $((6390 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj13-n$i --delta --count 40 --value "(a0+24).b=2" --rand "(a0+28).b=0-20:10" \
     --value FFF646.w=700 --rand "(a0+34).w=200-600" --rand "(a0+36).w=200-600" --value "(a0+38).l=FFFFD000" \
     --value "(a0+3C).l=FFFFD040" --value "(a0+8).w=400" --value FFF7DA.w=300 --seed $((6400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj13-i$i --delta --count 10 --value "(a0+24).b=0" --rand "(a0+28).b=0-20:8" \
     --rand FFF646.w=0-800 --seed $((6410 + i)) > /dev/null
  i=$((i + 1))
done

# Obj84 (CNZ's pinball mode switch), from captures: vertical and horizontal, each player either
# side of it before and now, along it and past its ends, rolling or not, flipped or not, the
# debug placement, the CPU flying Tails; Init of every size.
i=0
for b in $(ls "$ST"/Obj84.*.nmds 2>/dev/null | awk 'NR % 3 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj84-a$i --delta --count 100 --rand "(a0+24).b=2-4:2" --rand "(a0+1).b=4-5" \
     --rand "(a0+34).b=0-1" --rand "(a0+35).b=0-1" --value "(a0+32).w=40" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=FA0-1060 --rand FFB00C.w=3A0-460 --rand FFB048.w=FA0-1060 \
     --rand FFB04C.w=3A0-460 --rand FFB022.b=0-4:4 --rand FFB062.b=0-4:4 --rand FFF708.w=2-6:2 \
     --seed $((6420 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj84-d$i --delta --count 2 --rand "(a0+24).b=2-4:2" --value FFFE08.w=1 \
     --seed $((6430 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj84-i$i --delta --count 24 --value "(a0+24).b=0" --rand "(a0+28).b=0-7" \
     --rand FFB008.w=0-3000 --rand FFB00C.w=0-800 --rand FFB048.w=0-3000 --rand FFB04C.w=0-800 \
     --seed $((6440 + i)) > /dev/null
  i=$((i + 1))
done

# Obj33 (OOZ's green platform), from captures: popping, bouncing (slow and fast), waiting with
# each player on it or not, near the middle or not, rising and at its top; the flame with the
# lid near and far; Init of both kinds.
i=0
for b in $(ls "$ST"/Obj33.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj33-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+25).b=0-8:2" \
     --rand "(a0+36).w=0-1" --value "(a0+30).w=400" --rand "(a0+C).w=3F0-402" --rand "(a0+32).l=0-20000" \
     --rand "(a0+22).b=0-18:8" --value "(a0+8).w=1000" --rand FFB008.w=FEE-1012 --rand FFB048.w=FEE-1012 \
     --value "(a0+19).b=18" --seed $((6450 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj33-t$i --delta --count 12 --value "(a0+24).b=2" --value "(a0+25).b=6" \
     --value "(a0+30).w=400" --value "(a0+C).w=383" --value "(a0+32).l=0" --rand "(a0+22).b=0-18:8" \
     --value "(a0+19).b=18" --seed $((6460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj33-f$i --delta --count 8 --value "(a0+24).b=4" --value "(a0+3C).l=FFFFB000" \
     --value FFB00C.w=400 --rand "(a0+C).w=412-416" --rand "(a0+1B).b=0-7" --seed $((6470 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj33-i$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+28).b=0-1" \
     --seed $((6480 + i)) > /dev/null
  i=$((i + 1))
done

# Obj64 (MTZ's twin stompers), from captures: still or moving, out or back, at either end with
# the pause ending or not, flipped or not, on screen or not, in range or not; Init of every size.
i=0
for b in $(ls "$ST"/Obj64.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj64-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+28).b=0-1" \
     --rand "(a0+38).b=0-1" --rand "(a0+3A).w=0-40:40" --rand "(a0+36).w=0-1" --value "(a0+3C).w=40" \
     --rand "(a0+22).b=0-1" --rand "(a0+1).b=4-84:80" --rand FFF7DA.w=0-3000:80 --seed $((6490 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj64-i$i --delta --count 12 --value "(a0+24).b=0" --rand "(a0+28).b=0-31:10" \
     --rand "(a0+22).b=0-1" --seed $((6500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj64-j$i --delta --count 8 --value "(a0+24).b=0" --rand "(a0+28).b=1-11:10" \
     --rand "(a0+1).b=0-80:80" --seed $((6510 + i)) > /dev/null
  i=$((i + 1))
done

# Obj22 (ARZ's arrow shooter), from captures: each player near or not in every animation;
# shooting (flipped or not, a free slot or none); the arrow from Init and flying, each way, in
# the open and in the walls.
i=0
for b in $(ls "$ST"/Obj22.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj22-a$i --delta --count 30 --value "(a0+24).b=2" --rand "(a0+1C).b=0-2" \
     --value "(a0+8).w=1000" --rand FFB008.w=FA0-1060 --rand FFB048.w=FA0-1060 --seed $((6520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj22-r$i --delta --count 40 --rand "(a0+24).b=0-8:2" --rand "(a0+22).b=0-1" \
     --rand "(a0+28).b=0-FF" --rand "(a0+8).w=0-2800" --rand "(a0+C).w=0-700" --rand "(a0+10).w=400-FC00:F800" \
     --seed $((6530 + i)) > /dev/null
  i=$((i + 1))
done

# ObjA3 (Flasher), from captures: waiting, flying at each stretch's end (and past the last),
# turning, its count overflowed, its time out; every flashing state at its end; Init.
i=0
for b in $(ls "$ST"/ObjA3.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjA3-a$i --delta --count 40 --rand "(a0+24).b=2-C:2" --rand "(a0+30).w=0-1" \
     --rand "(a0+2A).w=0-440" --rand "(a0+2C).w=0-10:2" --rand "(a0+10).w=0-FFFF" --rand "(a0+1B).b=0-1E" \
     --rand "(a0+1E).b=0-1" --value "(a0+1C).w=0" --seed $((6540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA3-f$i --delta --count 20 --value "(a0+24).b=4" --value "(a0+30).w=40" \
     --rand "(a0+2A).w=0-440" --rand "(a0+2C).w=0-E:2" --rand "(a0+10).w=0-FFFF" --seed $((6550 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA3-w$i --delta --count 4 --value "(a0+24).b=2" --rand "(a0+2A).w=0-1" \
     --seed $((6590 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA3-o$i --delta --count 2 --value "(a0+24).b=4" --value "(a0+30).w=40" \
     --value "(a0+2A).w=8000" --seed $((6560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA3-e$i --delta --rand "(a0+24).b=6-A:4" --sweep "(a0+1B).b=1D-20" \
     --value "(a0+1E).b=0" --value "(a0+1C).w=0" --seed $((6570 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA3-i$i --delta --count 1 --value "(a0+24).b=0" --seed $((6580 + i)) > /dev/null
  i=$((i + 1))
done

# Obj19 (the platforms of CPZ, OOZ and WFZ), from captures: every type, flipped or not, stood on
# or not, any oscillator bytes, the y speed and the height around the turn, in range or not;
# Init of every size and type in each zone.
i=0
for b in $(ls "$ST"/Obj19.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj19-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+28).b=0-F" \
     --rand "(a0+22).b=0-1F" --rand FFFE68.b=0-40 --rand FFFE6C.b=0-60 --rand FFFE7C.b=0-80 \
     --rand FFFE98.b=0-80 --rand FFFE9C.b=0-80 --value "(a0+32).w=460" --rand "(a0+C).w=3F8-408" \
     --rand "(a0+12).w=8-FFF8:FFF0" --rand FFF7DA.w=0-3000:80 --seed $((6590 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj19-i$i --delta --count 30 --value "(a0+24).b=0" --rand "(a0+28).b=0-3F" \
     --rand "(a0+22).b=0-1" --rand FFFE10.b=6-D --seed $((6600 + i)) > /dev/null
  for t in 3 7; do
    statefuzz "$b" --out "$FZ" --name Obj19-j$t$i --delta --count 2 --value "(a0+24).b=0" --value "(a0+28).b=$t" \
       --sweep "(a0+22).b=0-1" --seed $((6610 + i)) > /dev/null
  done
  i=$((i + 1))
done

# ObjD8 (CNZ's saucer bumpers), from captures: each player touching it or not, waiting or not,
# every way it lies (each frame, mid-hit too), flipped or not, the player either side at any
# speed (and at the diagonals' own), every colour (the last hit), its group's count; the last
# animation at its end; Init of every kind.
i=0
for b in $(ls "$ST"/ObjD8.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjD8-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+21).b=0-3" \
     --rand "(a0+30).b=0-1" --rand "(a0+31).b=0-1" --rand "(a0+1A).b=0-5" --rand "(a0+22).b=0-1" \
     --rand "(a0+2).w=3E6-43E6:2000" --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FF0-1010 \
     --rand FFB00C.w=3F0-410 --rand FFB010.w=0-FFFF --rand FFB012.w=0-FFFF --rand FFB050.w=0-FFFF \
     --rand FFB052.w=0-FFFF --rand FFE700.l=0-3030303 --seed $((6620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD8-d$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+21).b=1" \
     --value "(a0+30).w=0" --value "(a0+1A).b=1" --rand "(a0+22).b=0-1" --rand FFB010.w=0-FF80:80 \
     --rand FFB012.w=0-FF80:80 --rand "(a0+2).w=3E6-43E6:2000" --value "(a0+28).b=1" --rand FFE701.b=0-3 \
     --seed $((6630 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD8-e$i --delta --count 12 --value "(a0+24).b=4" --rand "(a0+1C).b=0-5" \
     --rand "(a0+1B).b=0-3" --rand "(a0+1E).b=0-1" --seed $((6640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD8-i$i --delta --count 8 --value "(a0+24).b=0" --rand "(a0+28).b=0-FF" \
     --seed $((6650 + i)) > /dev/null
  i=$((i + 1))
done

# Obj2E (a monitor's contents), from captures: every effect for each player, the rings around
# 100, 200 and 999 with the lives' flags, the shoes by player mode, the invincibility in a boss
# or drowning or super; the teleporter with each player dead or not, rolling or not, on an
# object or not, and an object of each kind it swaps; rising; the last frames; Init of every
# kind, one or two players.
i=0
for b in $(ls "$ST"/Obj2E.*.nmds 2>/dev/null | awk 'NR % 8 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj2E-a$i --delta --count 60 --value "(a0+24).b=2" --value "(a0+12).w=0" \
     --rand "(a0+1C).b=0-7" --rand "(a0+3E).w=B000-B040:40" --rand FFFE20.w=50-C8 --rand FFFED0.w=50-C8 \
     --rand FFFE1B.b=0-6:2 --rand FFFEC7.b=0-6:2 --rand FFFEF0.w=3D8-3E7 --rand FFFEF2.w=3D8-3E7 \
     --rand FFF7AA.b=0-1 --rand FFFE19.b=0-1 --rand FFB028.b=A-1E --rand FFB068.b=A-1E --rand FFFF70.w=0-2 \
     --seed $((6660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2E-r$i --delta --count 12 --value "(a0+24).b=2" --value "(a0+12).w=0" \
     --value "(a0+1C).b=4" --rand "(a0+3E).w=B000-B040:40" --rand FFFE20.w=3D8-3E7 --rand FFFED0.w=3D8-3E7 \
     --rand FFFE1B.b=0-6:2 --rand FFFEC7.b=0-6:2 --seed $((6670 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2E-t$i --delta --count 16 --value "(a0+24).b=2" --value "(a0+12).w=0" \
     --rand "(a0+1C).b=8-9" --rand "(a0+3E).w=B000-B040:40" --rand FFB024.b=2-8:2 --rand FFB064.b=2-8:2 \
     --rand FFB022.b=0-C:4 --rand FFB062.b=0-C:4 --rand FFB002.w=780-8780:8000 --rand FFB042.w=7A0-87A0:8000 \
     --value FFB500.b=84 --value FFB540.b=3 --value FFB580.b=D6 --value FFB5C0.b=85 --rand FFB03D.b=20-28 \
     --rand FFB07D.b=20-28 --seed $((6680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2E-s$i --delta --count 8 --value "(a0+24).b=2" --value "(a0+12).w=0" \
     --value "(a0+1C).b=8" --value FFB024.b=2 --value FFB064.b=2 --rand FFB022.b=0-F --rand FFB062.b=0-F \
     --rand FFB534.l=0-FFFFFFFF --rand FFB574.l=0-FFFFFFFF --rand FFB5B0.l=0-FFFFFFFF --rand FFB5F4.l=0-FFFFFFFF \
     --value FFB500.b=84 --value FFB540.b=3 --value FFB580.b=D6 --value FFB5C0.b=85 --seed $((6690 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2E-u$i --delta --count 4 --rand "(a0+24).b=2-4:2" --rand "(a0+12).w=FD00-FFFF" \
     --rand "(a0+1E).w=0-1" --seed $((6700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2E-i$i --delta --count 20 --value "(a0+24).b=0" --rand "(a0+1C).b=0-9" \
     --rand FFFFD8.w=0-1 --rand FFFE04.w=0-FFFF --rand FFFF74.w=0-1 --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 \
     --seed $((6710 + i)) > /dev/null
  i=$((i + 1))
done

# Obj44 (CNZ's round bumper), from captures: each player touching it or not, on any side, any
# frame count, its hits under and at ten, or not counted; Init.
i=0
for b in $(ls "$ST"/Obj44.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj44-a$i --delta --count 50 --value "(a0+24).b=2" --rand "(a0+21).b=0-3" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FE0-1020 --rand FFB00C.w=3E0-420 \
     --rand FFB048.w=FE0-1020 --rand FFB04C.w=3E0-420 --rand FFFE04.b=0-FF --rand "(a0+23).b=0-2" \
     --rand FFFC03.b=80-8A --rand FFFC04.b=88-8B --rand FFB022.b=0-FF --rand "(a0+1C).b=0-1" \
     --seed $((6720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj44-i$i --delta --count 2 --value "(a0+24).b=0" --rand "(a0+21).b=0-3" \
     --seed $((6730 + i)) > /dev/null
  i=$((i + 1))
done

# Obj07 (OOZ's oil), from captures: each player on it or not, its surface at either end or
# between, drowned, near the surface, the debug placement; Init.
i=0
for b in $(ls "$ST"/Obj07.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj07-a$i --delta --count 50 --value "(a0+24).b=2" --rand "(a0+22).b=80-98:8" \
     --rand "(a0+38).b=0-30:8" --rand "(a0+3A).b=0-30:8" --value "(a0+C).w=758" --rand FFB00C.w=700-760 \
     --rand FFB04C.w=700-760 --rand FFB008.w=0-3000 --rand FFB048.w=0-3000 --rand FFB012.w=0-FFFF \
     --rand FFB052.w=0-FFFF --seed $((6740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj07-d$i --delta --count 6 --value "(a0+24).b=2" --rand "(a0+22).b=80-98:8" \
     --value "(a0+38).b=0" --value "(a0+3A).b=0" --seed $((6750 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj07-i$i --delta --count 4 --rand "(a0+24).b=0-2:2" --rand FFFE08.w=0-1 \
     --seed $((6760 + i)) > /dev/null
  i=$((i + 1))
done

# Obj9F (Shellcracker), from captures: walking and waiting, a player either side of it, near in
# height or not, its time ending or not, turned, on screen or not; every attacking state at its
# end, the claw back or not; Init each way.
i=0
for b in $(ls "$ST"/Obj9F.*.nmds 2>/dev/null | awk 'NR % 6 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj9F-a$i --delta --count 60 --rand "(a0+24).b=2-6:2" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+2A).w=0-2" --rand "(a0+2C).b=0-1" --rand "(a0+1).b=4-5" --rand "(a0+22).b=0-1" \
     --rand FFB008.w=0-2800 --rand FFB00C.w=0-700 --rand FFB048.w=0-2800 --rand FFB04C.w=0-700 \
     --rand "(a0+10).w=40-FFC0:FF80" --seed $((6770 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj9F-w$i --delta --count 30 --rand "(a0+24).b=2-4:2" --rand "(a0+2A).w=0-2" \
     --rand "(a0+1).b=84-85" --rand "(a0+8).w=0-2800" --rand "(a0+C).w=0-700" --rand FFB008.w=0-2800 \
     --rand FFB00C.w=0-700 --rand FFB048.w=0-2800 --rand FFB04C.w=0-700 --seed $((6780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj9F-i$i --delta --count 2 --value "(a0+24).b=0" --rand "(a0+1).b=0-1" \
     --rand "(a0+22).b=0-1" --seed $((6790 + i)) > /dev/null
  i=$((i + 1))
done

# ObjBD (WFZ's belt platforms), from captures: the spawner at its count's end or not; every
# state of the platform, its time ending or not, up or down, stood on or not; both Inits.
i=0
for b in $(ls "$ST"/ObjBD.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjBD-a$i --delta --count 50 --rand "(a0+24).b=2-4:2" --rand "(a0+25).b=2-8:2" \
     --rand "(a0+2A).w=0-3" --rand "(a0+12).w=100-FF00:FE00" --rand "(a0+1C).b=0-1" --rand "(a0+1B).b=0-4" \
     --rand "(a0+1E).b=0-1" --rand "(a0+22).b=0-18:8" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=FC0-1040 --rand FFB00C.w=3D0-3F8 --rand FFB048.w=FC0-1040 --rand FFB04C.w=3D0-3F8 \
     --rand FFB012.w=0-FFFF --seed $((6800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjBD-i$i --delta --count 8 --rand "(a0+24).b=0-4:4" --value "(a0+25).b=0" \
     --rand "(a0+28).b=7E-80:2" --rand "(a0+1).b=0-1" --seed $((6810 + i)) > /dev/null
  i=$((i + 1))
done

# Obj2B (ARZ's rising pillar), from captures: each player near it or not, growing at every
# frame, stood on by either (broken at every frame), free slots or few; the pieces before and
# after their delay, on screen or not; Init, the debug placement.
i=0
for b in $(ls "$ST"/Obj2B.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj2B-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+34).w=0-1" --rand "(a0+1A).b=0-5" --rand "(a0+16).b=18-30:4" --rand "(a0+22).b=0-18:8" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FA0-1060 --rand FFB00C.w=3B0-3F0 \
     --rand FFB048.w=FA0-1060 --rand FFB04C.w=3B0-3F0 --rand FFB012.w=0-7FF --seed $((6820 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2B-p$i --delta --count 8 --value "(a0+24).b=4" --rand "(a0+3F).b=0-1" \
     --rand "(a0+1).b=4-84:80" --rand "(a0+12).w=0-FFFF" --seed $((6830 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2B-i$i --delta --count 4 --rand "(a0+24).b=0-2:2" --value "(a0+25).b=0" \
     --rand FFFE08.w=0-1 --seed $((6840 + i)) > /dev/null
  i=$((i + 1))
done

# Obj28 (the animals), from captures: every routine going up or down, at the floor or not, on
# screen or not, Sonic near, left or far right; out of a badnik as every animal, from a prison
# or not; Init in every zone and of every ending subtype.
i=0
for b in $(ls "$ST"/Obj28.*.nmds 2>/dev/null | awk 'NR % 15 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj28-a$i --delta --count 80 --rand "(a0+24).b=2-32:2" --rand "(a0+28).b=0-A:A" \
     --rand "(a0+12).w=100-FF00:FE00" --rand "(a0+1).b=4-84:80" --rand "(a0+30).b=0-B" --rand "(a0+38).b=0-1" \
     --rand FFFE0F.b=0-10:10 --rand "(a0+36).w=0-1" --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=0-1" \
     --rand "(a0+29).b=0-FF:FF" --rand FFB008.w=0-2C00 --rand "(a0+32).w=FD00-FF00:80" --rand "(a0+34).w=FC00-FE00:80" \
     --seed $((6850 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj28-f$i --delta --count 40 --rand "(a0+24).b=2-32:2" --rand "(a0+8).w=300-700:10" \
     --rand "(a0+C).w=0-700" --value "(a0+12).w=100" --value "(a0+1).b=84" --rand "(a0+28).b=0-B" \
     --rand FFB008.w=0-1000 --rand "(a0+29).b=0-FF:FF" --rand "(a0+30).b=0-B" --rand "(a0+38).b=0-1" \
     --rand FFFE0F.b=0-10:10 --rand "(a0+34).w=FC00-FE00:80" --seed $((6870 + i)) > /dev/null
  for y in 368-370:8 3C8-3D0:8; do                  # the floor in the attract loop's places
    statefuzz "$b" --out "$FZ" --name Obj28-g${y%%-*}$i --delta --count 50 --rand "(a0+24).b=2-32:2" \
       --rand "(a0+C).w=$y" --value "(a0+12).w=100" --value "(a0+1).b=84" --rand "(a0+28).b=0-B" \
       --rand FFB008.w=0-3000 --rand "(a0+29).b=0-FF:FF" --rand "(a0+30).b=0-B" --rand "(a0+38).b=0-1" \
       --rand FFFE0F.b=0-10:10 --rand "(a0+34).w=FC00-FE00:80" --seed $((6930 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj28-h${y%%-*}$i --delta --count 8 --rand "(a0+24).b=2-30:2E" \
       --rand "(a0+C).w=$y" --value "(a0+12).w=100" --value "(a0+1).b=84" --value "(a0+38).b=1" \
       --value FFFE0F.b=10 --rand "(a0+29).b=0-FF:FF" --value FFB008.w=0 --seed $((6950 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj28-i$i --delta --count 20 --value "(a0+24).b=0" --value "(a0+28).b=0" \
     --rand FFFE10.b=0-10 --rand "(a0+38).b=0-1" --rand FFF636.l=0-FFFFFFFF --rand "(a0+3E).w=0-A:2" \
     --seed $((6890 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj28-j$i --delta --value "(a0+24).b=0" --sweep "(a0+28).b=A-14" \
     --seed $((6910 + i)) > /dev/null
  i=$((i + 1))
done

# Obj83 (ARZ's three platforms), from captures: any angle and speed, in range or not, two
# players, stood on or not; the links' object; Init of any subtype and flip.
i=0
for b in $(ls "$ST"/Obj83.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj83-a$i --delta --count 20 --rand "(a0+26).w=0-FFFF" --rand "(a0+2E).w=0-FFFF" \
     --rand FFF7DA.w=0-3000:80 --rand FFFFD8.w=0-1 --rand "(a0+22).b=0-1B" --seed $((7000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj83-i$i --delta --count 8 --value "(a0+24).b=0" --value "(a0+1).b=0" \
     --rand "(a0+28).b=0-FF" --rand "(a0+22).b=0-3" --seed $((7010 + i)) > /dev/null
  i=$((i + 1))
done

# Obj1E (CPZ's spin tubes), from captures: each player in the box or not, at every height and
# side, rolling out or not, for each width and every subtype; at any point of every entry path
# (each way out) and of every main path, each way; leaving the box; Init.
i=0
for b in $(ls "$ST"/Obj1E.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj1E-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+2C).b=0-6:6" \
     --rand "(a0+36).b=0-6:6" --rand "(a0+28).b=0-3F" --rand "(a0+2A).w=A0-160:60" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=FF0-1120 --rand FFB00C.w=3F0-488 --rand FFB048.w=FF0-1120 \
     --rand FFB04C.w=3F0-488 --rand FFB01C.b=1E-23 --rand FFFE24.b=0-3B --seed $((7020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1E-b$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+2C).b=0" \
     --value "(a0+36).b=0" --rand "(a0+28).b=0-3F" --rand "(a0+2A).w=100-120:20" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=1000-10FF --rand FFB00C.w=400-47F --rand FFB048.w=1000-10FF \
     --rand FFB04C.w=400-47F --rand FFFE24.b=0-3B --seed $((7030 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1E-e$i --delta --count 60 --value "(a0+24).b=2" --value "(a0+2C).b=2" \
     --rand "(a0+2D).b=0-3" --rand "(a0+2E).b=0-1" --rand "(a0+30).w=4-8:4" --rand "(a0+32).l=2299A-229F0:4" \
     --value "(a0+36).b=2" --rand "(a0+37).b=0-4" --rand "(a0+38).b=0-1" --rand "(a0+3A).w=4-8:4" \
     --rand "(a0+3C).l=2299A-229F0:4" --rand "(a0+28).b=0-3F" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB010.w=0-FFFF --rand FFB012.w=0-FFFF --seed $((7040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1E-m$i --delta --count 60 --value "(a0+24).b=2" --value "(a0+2C).b=4" \
     --rand "(a0+2D).b=4-FC:F8" --rand "(a0+2E).b=0-1" --rand "(a0+30).w=4-8:4" --rand "(a0+32).l=22EB0-22EB4:4" \
     --value "(a0+36).b=4" --rand "(a0+37).b=4-FC:F8" --rand "(a0+38).b=0-1" --rand "(a0+3A).w=4-8:4" \
     --rand "(a0+3C).l=22EC2-22EDE:4" --rand FFB050.w=0-FFFF --rand FFB052.w=0-FFFF --seed $((7050 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1E-n$i --delta --count 4 --value "(a0+24).b=2" --value "(a0+2C).b=2" \
     --value "(a0+2D).b=FC" --value "(a0+2E).b=0" --value "(a0+30).w=8" --rand "(a0+32).l=229A6-229C6:4" \
     --seed $((7055 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1E-i$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+28).b=0-FF" \
     --seed $((7060 + i)) > /dev/null
  i=$((i + 1))
done

# Obj2C (ARZ's leaves), from captures: each player touching or not, slow or fast either way,
# facing either way, the count since the last leaves; the leaves at any angle, going round, on
# screen or not; Init of the three sizes.
i=0
for b in $(ls "$ST"/Obj2C.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj2C-a$i --delta --count 50 --value "(a0+24).b=2" --value "(a0+28).b=0" \
     --rand "(a0+21).b=0-3" --rand "(a0+2E).w=0-F" --rand FFFE04.w=0-F --rand FFB010.w=0-FFFF \
     --rand FFB012.w=0-FFFF --rand FFB050.w=0-FFFF --rand FFB052.w=0-FFFF --rand FFB022.b=0-1 \
     --rand FFB062.b=0-1 --rand FFF636.l=0-FFFFFFFF --seed $((7070 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2C-s$i --delta --count 20 --value "(a0+24).b=2" --rand "(a0+21).b=0-3" \
     --rand "(a0+2E).w=0-1" --rand FFFE04.w=0-F --rand FFB010.w=0-1FF --rand FFB012.w=0-1FF \
     --rand FFB050.w=0-1FF --rand FFB052.w=0-1FF --rand FFF7DA.w=0-2800:80 --seed $((7080 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2C-l$i --delta --count 30 --value "(a0+24).b=4" --rand "(a0+38).b=4-FC:F8" \
     --rand "(a0+26).b=0-FF" --rand FFFE0F.b=0-FF --rand "(a0+1E).b=0-1" --rand "(a0+1).b=4-84:80" \
     --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand "(a0+34).l=0-FFFFFFFF" --rand d7=0-3 \
     --seed $((7090 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2C-n$i --delta --count 6 --value "(a0+24).b=2" --value "(a0+28).b=0" \
     --rand "(a0+21).b=1-3:2" --value "(a0+2E).w=0" --rand FFFE04.w=7-F:8 --rand FFB050.w=0-100 \
     --rand FFB010.w=0-100 --rand FFB012.w=FE00-FFFF:FF --rand FFB052.w=F800-FBFF:FF --seed $((7105 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2C-q$i --delta --count 6 --value "(a0+24).b=2" --value "(a0+28).b=0" \
     --value "(a0+21).b=2" --value "(a0+2E).w=7" --value FFFE04.w=1 --rand FFB050.w=100-400:300 \
     --value FFB052.w=0 --seed $((7106 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2C-r$i --delta --count 12 --value "(a0+24).b=4" --value "(a0+38).b=4" \
     --rand FFFE0F.b=1C-FC:20 --rand d7=0-3 --seed $((7100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2C-i$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+28).b=0-2" \
     --rand "(a0+21).b=0-3" --seed $((7110 + i)) > /dev/null
  i=$((i + 1))
done

# Obj24 (ARZ's bubbles), from captures: growing, rising (under and at the surface), the large
# one with each player (Sonic or Tails, rolling or not, held or not) at, by or off it; the
# maker idle, starting and between groups, its last bubble, on screen or not, dry or not; Init
# of each kind.
i=0
for b in $(ls "$ST"/Obj24.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj24-a$i --delta --count 50 --rand "(a0+24).b=2-6:2" --rand "(a0+2E).b=0-1" \
     --rand "(a0+1C).b=0-5" --rand "(a0+1A).b=5-6" --rand "(a0+26).b=0-FF" --value "(a0+30).w=1000" \
     --rand FFF646.w=3FE-480 --value "(a0+C).w=400" --rand FFB008.w=FE8-1018 --rand FFB00C.w=3FC-414 \
     --rand FFB048.w=FE8-1018 --rand FFB04C.w=3FC-414 --rand "(a0+1).b=4-84:80" --rand FFB022.b=0-4:4 \
     --rand FFB062.b=0-4:4 --rand FFB02A.b=0-80:80 --seed $((7120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj24-b$i --delta --count 12 --value "(a0+24).b=4" --value "(a0+2E).b=1" \
     --value "(a0+30).w=1000" --value FFF646.w=300 --value "(a0+C).w=400" --rand FFB008.w=FF4-100C \
     --rand FFB00C.w=404-40C --rand FFB048.w=FF4-100C --rand FFB04C.w=404-40C --rand FFB022.b=0-4:4 \
     --rand FFB062.b=0-4:4 --value FFB02A.b=0 --value FFB06A.b=0 --seed $((7130 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj24-m$i --delta --count 60 --value "(a0+24).b=A" --rand "(a0+36).w=0-1" \
     --rand "(a0+38).w=0-1" --rand "(a0+32).b=0-1" --value "(a0+33).b=3" --rand "(a0+34).b=0-5" \
     --rand "(a0+3C).l=1FAF0-1FAFC:4" --rand "(a0+1).b=4-84:80" --value "(a0+C).w=400" --rand FFF646.w=300-500:100 \
     --rand FFF636.l=0-FFFFFFFF --rand FFF7DA.w=0-2800:80 --value "(a0+1C).b=6" --seed $((7140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj24-l$i --delta --count 30 --value "(a0+24).b=A" --rand "(a0+36).w=8001-C001:4000" \
     --value "(a0+38).w=0" --rand "(a0+34).b=0-1" --value "(a0+3C).l=1FAF0" --rand FFF636.l=0-FFFFFFFF \
     --value "(a0+1C).b=6" --seed $((7150 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj24-i$i --delta --count 8 --rand "(a0+24).b=0-8:8" --rand "(a0+28).b=0-2" \
     --rand FFF636.l=0-FFFFFFFF --seed $((7160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj24-j$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+28).b=80-83" \
     --seed $((7170 + i)) > /dev/null
  i=$((i + 1))
done

# Obj40 (the springboards), from captures: each player on it anywhere along it, slow or fast,
# pressed or not, bent or not, flipped or not, every subtype; Init.
i=0
for b in $(ls "$ST"/Obj40.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj40-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+1C).b=0-1" \
     --rand "(a0+1A).b=0-1" --rand "(a0+22).b=80-99" --rand "(a0+28).b=0-F" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=FD8-1028 --rand FFB00C.w=3C0-3F8 --rand FFB048.w=FD8-1028 \
     --rand FFB04C.w=3C0-3F8 --rand FFB010.w=0-FFFF --rand FFB050.w=0-FFFF --value FFB012.w=0 \
     --rand "(a0+1E).b=0-F" --rand "(a0+1B).b=0-1" --seed $((7180 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj40-t$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+1C).w=101" \
     --value "(a0+1E).b=5" --value "(a0+1A).b=0" --rand "(a0+22).b=98-99" --rand "(a0+28).b=0-F" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FE0-1020 --rand FFB048.w=FE0-1020 \
     --rand FFB00C.w=3C0-3F8 --rand FFB04C.w=3C0-3F8 --rand FFB010.w=0-FFFF --rand FFB050.w=0-FFFF \
     --seed $((7190 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj40-i$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+28).b=0-F" \
     --rand "(a0+22).b=0-1" --seed $((7200 + i)) > /dev/null
  i=$((i + 1))
done

# Obj7B (CPZ's pipe exit springs), from captures: each player on it or not, inside the pipe
# under it or not, closed or open, the CPU flying Tails, every subtype, facing either way, in
# range or not, two players; Init.
i=0
for b in $(ls "$ST"/Obj7B.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj7B-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+1C).w=0-303:101" \
     --rand "(a0+1A).b=0-1" --rand "(a0+22).b=0-18:8" --rand "(a0+28).b=0-FF" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=FEC-1014 --rand FFB00C.w=3E0-438 --rand FFB048.w=FEC-1014 \
     --rand FFB04C.w=3E0-438 --rand FFB022.b=0-1 --rand FFB062.b=0-1 --rand FFF708.w=2-6:2 --rand FFFFD8.w=0-1 \
     --seed $((7210 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7B-i$i --delta --count 6 --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-FF" \
     --rand FFF7DA.w=0-3000:80 --seed $((7220 + i)) > /dev/null
  i=$((i + 1))
done

# Obj32 (CPZ's block, HTZ's rock), from captures: stood on by either player or both, rolling
# or not, at any point of the chain; the pieces on screen or not; Init in both zones. The
# points alone.
i=0
for b in $(ls "$ST"/Obj32.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj32-a$i --delta --count 50 --value "(a0+24).b=2" \
     --value "(a0+4).l=23852" --value "(a0+3C).l=23680" --value "(a0+1A).b=0" --rand "(a0+22).b=0-18:8" \
     --rand FFB01C.b=1-3 --rand FFB05C.b=1-3 --rand FFF7D0.w=0-24:2 --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=FF0-1010 --rand FFB00C.w=3D0-3F0 --rand FFB048.w=FF0-1010 --rand FFB04C.w=3D0-3F0 \
     --seed $((7230 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj32-i$i --delta --count 6 --rand "(a0+24).b=0-4:4" --rand FFFE10.b=7-D:6 \
     --rand "(a0+1).b=4-84:80" --seed $((7240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SmashableObject_LoadPoints-a$i --delta --count 20 --rand FFF7D0.w=0-24:2 \
     --rand d0=0-FFFFFFFF --rand d2=0-FFFFFFFF --rand FFFE26.l=0-FFFFF --seed $((7250 + i)) > /dev/null
  i=$((i + 1))
done

# Obj91 (Chop Chop), from captures: swimming either way with each player around it, its bubble
# and its turn due or not; waiting to its end; charging; Init each way.
i=0
for b in $(ls "$ST"/Obj91.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj91-a$i --delta --count 60 --rand "(a0+24).b=2-6:2" --rand "(a0+2A).b=0-1" \
     --rand "(a0+2B).b=0-1" --rand "(a0+2C).b=0-2" --rand "(a0+1).b=4-5" --rand "(a0+10).w=40-FFC0:FF80" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=F40-10C0 --rand FFB00C.w=3D8-428 \
     --rand FFB048.w=F40-10C0 --rand FFB04C.w=3D8-428 --seed $((7260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj91-i$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+22).b=0-1" \
     --seed $((7270 + i)) > /dev/null
  i=$((i + 1))
done

# Obj1D (CPZ's blue balls), from captures: waiting, jumping in the arc and straight, at the top,
# falling, landing, at the splash's speed; Init of any number each way.
i=0
for b in $(ls "$ST"/Obj1D.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj1D-a$i --delta --count 60 --rand "(a0+24).b=2-8:2" --rand "(a0+32).w=0-1" \
     --rand "(a0+12).w=FFE8-FFE8" --rand "(a0+C).w=3F8-408" --value "(a0+30).w=400" --rand "(a0+36).w=B-FFF5:FFEA" \
     --rand "(a0+3A).w=60-FFA0:FF40" --seed $((7280 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1D-b$i --delta --count 40 --rand "(a0+24).b=4-8:4" --rand "(a0+12).w=0-480:18" \
     --rand "(a0+C).w=3F8-408" --value "(a0+30).w=400" --seed $((7290 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1D-i$i --delta --count 12 --value "(a0+24).b=0" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-1" --seed $((7300 + i)) > /dev/null
  i=$((i + 1))
done

# Obj8D, Obj8F, Obj90 (Grounder, its wall and its rocks), from captures: every state with a
# player on either side near or not, walking on the floor or over an edge, its timer ending;
# the wall waiting or broken; the pieces on screen or not; every Init (upside down too).
i=0
for b in $(ls "$ST"/Obj8D.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj8D-a$i --delta --count 50 --rand "(a0+24).b=2-A:2" --rand "(a0+2A).b=0-1" \
     --rand "(a0+10).w=100-FF00:FE00" --rand "(a0+1B).b=0-3" --rand "(a0+1E).b=0-1" --rand FFB008.w=0-2C00 \
     --rand FFB048.w=0-2C00 --rand "(a0+C).w=0-700" --seed $((7310 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj8D-n$i --delta --count 12 --rand "(a0+24).b=2-8:6" --value "(a0+8).w=1000" \
     --rand FFB008.w=F90-1070 --rand FFB048.w=F90-1070 --rand "(a0+10).w=100-FF00:FE00" --seed $((7320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj8D-w$i --delta --count 8 --value "(a0+24).b=8" --rand "(a0+10).w=100-FF00:FE00" \
     --seed $((7330 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj8D-i$i --delta --count 6 --value "(a0+24).b=0" --rand "(a0+0).b=8D-8E" \
     --rand "(a0+1).b=0-2:2" --rand "(a0+22).b=0-2:2" --value "(a0+28).b=2" --rand "(a0+2).w=2509-A509:8000" \
     --seed $((7340 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj8F.*.nmds "$ST"/Obj90.*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  o=$(basename "$b"); o=${o%%.*}
  statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 16 --rand "(a0+24).b=0-2:2" --rand "(a0+2E).w=0-6:2" \
     --rand "(a0+1).b=4-84:80" --value "(a0+2C).w=B400" --rand FFB42B.b=0-FF:FF --seed $((7350 + i)) > /dev/null
  i=$((i + 1))
done

# The badniks' shared routines (subobjects.c), from captures: every subtype of the index, each
# player at any place, any speed against any limit, any script and way to end one.
i=0
for b in $(ls "$ST"/LoadSubObject.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name LoadSubObject-a$i --delta --count 20 --rand "(a0+28).b=0-90:2" --rand FFFFD8.w=0-1 \
     --rand "(a0+1).b=0-FF" --seed $((7400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name LoadSubObject_Part2-a$i --delta --count 10 --rand d0=0-90:2 --seed $((7405 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj_GetOrientationToPlayer.*.nmds "$ST"/loc_36776.*.nmds "$ST"/Obj_AlignChildXY.*.nmds \
    "$ST"/InheritParentXYFlip.*.nmds "$ST"/Obj_DeleteBehindScreen.*.nmds "$ST"/Obj_DeleteOffScreen.*.nmds \
    2>/dev/null | awk 'NR % 60 == 1'); do
  o=$(basename "$b"); o=${o%%.*}
  statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 20 --rand "(a0+8).w=0-FFFF" --rand "(a0+C).w=0-FFFF" \
     --rand FFB008.w=0-FFFF --rand FFB048.w=0-FFFF --rand FFB00C.w=0-FFFF --rand FFF7DA.w=0-FFFF --rand FFFFD8.w=0-1 \
     --rand FFF736.l=0-FFFFFFFF --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF --rand "(a0+1).b=0-FF" \
     --rand "(a0+22).b=0-FF" --rand "(a1+1).b=0-FF" --seed $((7410 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj_DeleteBehindScreen.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj_CapSpeed-a$i --delta --count 30 --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" \
     --rand d0=0-7FFF --rand d1=0-7FFF --rand d2=0-FFFFFFFF --seed $((7440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj_MoveStop-a$i --delta --count 4 --rand d0=0-FFFFFFFF --seed $((7445 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LoadChildObject.*.nmds "$ST"/Obj_CreateProjectiles.*.nmds 2>/dev/null); do
  o=$(basename "$b"); o=${o%%.*}
  statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 6 --rand "(a0+8).w=0-FFFF" --rand d2=0-FF --rand d6=0-7 \
     --seed $((7450 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/AnimateSprite_Checked.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name AnimateSprite_Checked-a$i --delta --count 40 --rand "(a0+1C).w=0-303:101" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-6" --rand a1=390F0-3A100:2 --seed $((7460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name AnimateSprite_Checked-b$i --delta --count 40 --value a1=FFFFD800 \
     --value FFD800.l=40004 --rand FFD804.l=10000-3030303 --rand FFD806.b=FC-FF --rand "(a0+1C).b=0-1" \
     --rand "(a0+1D).b=0-1" --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-1" --seed $((7470 + i)) > /dev/null
  i=$((i + 1))
done

# Obj23 (ARZ's falling pillar), from captures: each mode with the players near or not, stood
# on or not, its shake ending, falling onto the floor or not; Init.
i=0
for b in $(ls "$ST"/Obj23.*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj23-a$i --delta --count 40 --value "(a0+24).b=2" --rand "(a0+25).b=0-6:2" \
     --rand "(a0+34).w=0-8" --rand FFB008.w=0-2C00 --rand FFB048.w=0-2C00 --rand "(a0+12).w=0-1000" \
     --rand FFFE08.w=0-1 --rand FFF7DA.w=0-2800:80 --seed $((7480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj23-n$i --delta --count 20 --value "(a0+24).b=2" --rand "(a0+25).b=2-6:4" \
     --value "(a0+8).w=1000" --rand FFB008.w=F70-1090 --rand FFB048.w=F70-1090 --rand "(a0+C).w=0-700" \
     --value FFFE08.w=0 --rand "(a0+12).w=0-1000" --seed $((7490 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj23-i$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+22).b=0-3" \
     --seed $((7500 + i)) > /dev/null
  i=$((i + 1))
done

# Obj16 (HTZ's lift), from captures: waiting stood on or not, facing either way, sliding (its
# sound due, its end), falling to the bottom with either player on it; Init of any length.
i=0
for b in $(ls "$ST"/Obj16.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj16-a$i --delta --count 40 --value "(a0+24).b=2" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+22).b=0-1F" --rand "(a0+34).w=1-3" --rand FFFE04.w=0-1F --rand "(a0+C).w=300-500" \
     --value FFEECE.w=300 --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-1000" --seed $((7510 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj16-s$i --delta --count 4 --value "(a0+24).b=2" --value "(a0+25).b=2" \
     --rand "(a0+34).w=1-9:8" --rand FFFE04.w=0-30:10 --seed $((7515 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj16-i$i --delta --count 4 --value "(a0+24).b=0" --rand "(a0+28).b=0-FF" \
     --seed $((7520 + i)) > /dev/null
  i=$((i + 1))
done

# Obj9E (Crawlton), from captures: waiting with a player near on either side or not, aiming,
# out and back to their ends; the body at any time of the head, its head gone; Init.
i=0
for b in $(ls "$ST"/Obj9E.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj9E-a$i --delta --count 40 --rand "(a0+3B).b=2-8:2" --rand "(a0+3A).b=0-2" \
     --rand "(a0+39).b=2-8:6" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=F70-1090 --rand FFB048.w=F70-1090 --rand FFB00C.w=370-490 \
     --rand FFB04C.w=370-490 --seed $((7530 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj9E-b$i --delta --count 30 --value "(a0+3B).b=A" --value "(a0+3E).w=D000" \
     --rand FFD000.b=9E-9E --rand FFD03B.b=4-6:2 --rand FFD03A.b=0-1C --rand FFD010.w=0-FFFF --rand FFD012.w=0-FFFF \
     --rand FFD001.b=4-5 --rand FFD008.w=0-3000 --rand "(a0+1).b=50-51" --seed $((7540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj9E-d$i --delta --count 2 --value "(a0+3B).b=A" --value "(a0+3E).w=D000" \
     --value FFD000.b=27 --seed $((7550 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj9E-i$i --delta --count 4 --value "(a0+3B).b=0" --value "(a0+24).b=0" \
     --value "(a0+28).b=22" --rand d1=0-FFFF --seed $((7560 + i)) > /dev/null
  i=$((i + 1))
done

# ObjA4 (Asteron), from captures: each player at any distance on any side, its time ending; Init.
i=0
for b in $(ls "$ST"/ObjA4.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjA4-a$i --delta --count 50 --rand "(a0+24).b=2-6:2" --rand "(a0+2A).b=0-1" \
     --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=F90-1070 --rand FFB048.w=F90-1070 --rand FFB00C.w=3B0-450 --rand FFB04C.w=3B0-450 \
     --seed $((7570 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA4-i$i --delta --count 2 --value "(a0+24).b=0" --seed $((7580 + i)) > /dev/null
  i=$((i + 1))
done

# Obj98 (the projectiles), from captures: each movement, on screen or not; Init of each kind.
i=0
for b in $(ls "$ST"/Obj98.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  for m in 37710 3771A 37728 37734 37742 37756 163AC; do
    statefuzz "$b" --out "$FZ" --name Obj98-a$i-$m --delta --count 4 --value "(a0+24).b=2" --value "(a0+2A).l=$m" \
       --rand "(a0+1).b=4-84:80" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --value "(a0+1C).w=0" \
       --rand "(a0+1E).b=0-1" --value "(a0+1B).b=0" --seed $((7590 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj98-i$i --delta --count 3 --value "(a0+24).b=0" --rand "(a0+28).b=0-60:2" \
     --seed $((7600 + i)) > /dev/null
  i=$((i + 1))
done

# Obj99, Obj9A (Nebula, Turtloid), from captures: a player ahead or behind, near or not, over
# the player or not, dropped or not; Turtloid's times ending; Init. Its rider and its jet (of
# the same parent or not).
i=0
for b in $(ls "$ST"/Obj99.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj99-a$i --delta --count 40 --rand "(a0+24).b=2-4:2" --rand "(a0+2A).b=0-1" \
     --rand FFB008.w=F70-10A0 --rand FFB048.w=F70-10A0 --value "(a0+8).w=1000" --rand FFF7DA.w=F00-1100:80 \
     --rand FFF736.l=0-FFFFFFFF --rand "(a0+12).w=0-FFFF" --seed $((7610 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj99-n$i --delta --count 8 --value "(a0+24).b=4" --value "(a0+2A).b=0" \
     --rand FFB008.w=FF8-1008 --rand FFB048.w=FF8-1008 --value "(a0+8).w=1000" --seed $((7620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj99-i$i --delta --count 2 --value "(a0+24).b=0" --value "(a0+28).b=12" \
     --seed $((7630 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj9A.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj9A-a$i --delta --count 40 --value "(a0+24).b=2" --rand "(a0+25).b=0-6:2" \
     --rand "(a0+2A).b=0-1" --rand FFB008.w=F70-1010 --rand FFB048.w=F70-1010 --value "(a0+8).w=1000" \
     --rand FFF7DA.w=F00-1100:80 --rand FFF736.l=0-FFFFFFFF --rand "(a0+22).b=0-18:8" --rand FFFFD8.w=0-1 \
     --seed $((7640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj9A-i$i --delta --count 2 --value "(a0+24).b=0" --value "(a0+28).b=16" \
     --seed $((7650 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj9B.*.nmds "$ST"/Obj9C.*.nmds "$ST"/loc_37ABE.*.nmds 2>/dev/null | awk 'NR % 20 == 1 || /37ABE/'); do
  o=$(basename "$b"); o=${o%%.*}
  statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 10 --rand "(a0+24).b=0-2:2" --rand "(a0+32).b=9A-9B" \
     --rand FFF7DA.w=0-3000:80 --seed $((7660 + i)) > /dev/null
  i=$((i + 1))
done

# ObjD4 (CNZ's big block), from captures: either side of its place, each way, stood on or not;
# Init of each kind and flip.
i=0
for b in $(ls "$ST"/ObjD4.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjD4-a$i --delta --count 30 --value "(a0+24).b=2" --rand "(a0+28).b=0-2:2" \
     --rand "(a0+30).w=FC0-1040" --value "(a0+8).w=1000" --rand "(a0+32).w=3C0-440" --value "(a0+C).w=400" \
     --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand FFB008.w=FC0-1040 --rand FFB00C.w=3C0-440 \
     --rand FFF7DA.w=E00-1200:80 --seed $((7690 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD4-i$i --delta --count 8 --value "(a0+24).b=0" --rand "(a0+28).b=0-2:2" \
     --rand "(a0+22).b=0-3" --seed $((7700 + i)) > /dev/null
  i=$((i + 1))
done

# ObjA7 to ObjAB (Grabber), from captures: each mode with a player under it or not, its times
# ending, holding either player shaking or not, exploding, out of range with or without one;
# the legs touched by each player or both, holding, its parent gone; the thread at each
# length; every Init.
i=0
for b in $(ls "$ST"/ObjA7.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjA7-a$i --delta --count 50 --value "(a0+24).b=2" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+2A).w=0-1" --rand "(a0+2C).b=0-22" --rand "(a0+30).b=0-1" --rand "(a0+32).w=B000-B040:40" \
     --value "(a0+34).w=F604" --rand "(a0+12).w=200-FE00:FC00" --value "(a0+8).w=1000" --value "(a0+C).w=300" \
     --rand FFB008.w=FA0-1060 --rand FFB048.w=FA0-1060 --rand FFB00C.w=280-400 --rand FFF7DA.w=E00-1000:80 \
     --rand "(a0+23).b=0-1" --seed $((7710 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA7-s$i --delta --count 50 --value "(a0+24).b=2" --rand "(a0+25).b=6-A:2" \
     --rand "(a0+2A).b=1-2" --rand "(a0+2B).b=1-2" --rand "(a0+2C).b=1-2" --value "(a0+30).b=1" --rand "(a0+31).b=0-1" \
     --rand "(a0+32).w=B000-B040:40" --rand "(a0+34).w=F604-F606:2" --rand "(a0+36).b=4-8:4" \
     --rand "(a0+37).b=1-2" --rand "(a0+38).b=3-4" --rand FFF604.w=0-F00:400 --rand FFF606.w=0-F:4 \
     --seed $((7720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA7-t$i --delta --count 8 --rand "(a0+24).b=0-2:2" --rand "(a0+1).b=4-5" \
     --rand "(a0+25).b=0-A:A" --value "(a0+2A).b=1" --value "(a0+2B).b=1" --value "(a0+32).w=0" \
     --seed $((7730 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjA8.*.nmds "$ST"/ObjA9.*.nmds "$ST"/ObjAA.*.nmds 2>/dev/null | awk 'NR % 15 == 1'); do
  o=$(basename "$b"); o=${o%%.*}
  last=2; [ $o = ObjA8 ] && last=6
  statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 40 --rand "(a0+24).b=0-$last:2" --value "(a0+2C).w=D000" \
     --rand FFD000.b=A6-A7 --rand FFD025.b=2-4:2 --rand "(a0+21).b=0-3" --rand FFD032.w=0-B000:B000 \
     --rand FFD00C.w=300-380 --rand "(a0+C).w=300-340" --rand FFD001.b=0-3 --rand FFD01A.b=0-1 \
     --seed $((7740 + i)) > /dev/null
  [ $o = ObjA8 ] && statefuzz "$b" --out "$FZ" --name $o-g$i --delta --count 16 --rand "(a0+24).b=2-4:2" \
     --value "(a0+2C).w=D000" --value FFD000.b=A7 --value FFD025.b=4 --rand "(a0+21).b=0-3" \
     --rand FFD032.w=B000-B040:40 --seed $((7760 + i)) > /dev/null
  [ $o = ObjAA ] && statefuzz "$b" --out "$FZ" --name ObjAB-a$i --delta --count 6 --rand "(a0+24).b=0-2:2" \
     --rand FFF7DA.w=0-3000:80 --seed $((7780 + i)) > /dev/null
  i=$((i + 1))
done

# ObjA5, ObjA6 (Spiny), from captures (A6 from A5's): resting or not, its turn due, a player near or not, its
# shot (either side of Sonic, either flip) and the end of it; Init.
i=0
for b in $(ls "$ST"/ObjA5.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do for o in ObjA5 ObjA6; do
  statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 50 --rand "(a0+24).b=2-4:2" --rand "(a0+2A).b=0-1" \
     --rand "(a0+2B).b=0-1" --value "(a0+8).w=1000" --rand FFB008.w=F80-1080 --rand FFB048.w=F80-1080 \
     --rand "(a0+1).b=4-5" --value "(a0+0).b=${o#Obj}" --seed $((7800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name $o-s$i --delta --count 8 --value "(a0+24).b=4" --rand "(a0+2B).b=15-16" \
     --value "(a0+8).w=1000" --rand FFB008.w=F80-1080 --rand "(a0+1).b=4-5" --value "(a0+0).b=${o#Obj}" --seed $((7820 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name $o-i$i --delta --count 2 --value "(a0+24).b=0" --seed $((7840 + i)) > /dev/null
  i=$((i + 1))
done; done

# Obj2A (MCZ's stomper), from captures: rising to its top, falling to its bottom, at any
# height, stood on or not, in range or not; Init.
i=0
for b in $(ls "$ST"/Obj2A.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj2A-a$i --delta --count 30 --value "(a0+24).b=2" --rand "(a0+25).b=0-2:2" \
     --rand "(a0+30).w=0-60" --value "(a0+8).w=1000" --value "(a0+32).w=400" --rand FFB008.w=FC0-1040 \
     --rand FFB00C.w=340-440 --rand FFB048.w=FC0-1040 --rand FFF7DA.w=C00-1100:80 --seed $((7850 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2A-e$i --delta --count 4 --value "(a0+24).b=2" --rand "(a0+25).b=0-2:2" \
     --rand "(a0+30).w=5F-5F" --seed $((7860 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj2A-i$i --delta --count 3 --value "(a0+24).b=0" --seed $((7870 + i)) > /dev/null
  i=$((i + 1))
done

# Obj74 (the invisible block), from captures: any size, the players around it, in range or
# not, two players; Init of any subtype.
i=0
for b in $(ls "$ST"/Obj74.*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj74-a$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=FA0-1060 --rand FFB00C.w=3A0-460 --rand FFB048.w=FA0-1060 \
     --rand FFB04C.w=3A0-460 --rand FFF7DA.w=C00-1100:80 --rand FFFFD8.w=0-1 --seed $((7880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj74-i$i --delta --count 8 --value "(a0+24).b=0" --rand "(a0+28).b=0-FF" \
     --seed $((7900 + i)) > /dev/null
  i=$((i + 1))
done

# Obj5C (Masher), from captures: at any height, rising or falling, at the water; Init.
i=0
for b in $(ls "$ST"/Obj5C.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj5C-a$i --delta --count 30 --value "(a0+24).b=2" --rand "(a0+C).w=300-410" \
     --value "(a0+30).w=400" --rand "(a0+12).w=0-FFFF" --rand "(a0+1C).b=0-2" --seed $((7920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5C-i$i --delta --count 2 --value "(a0+24).b=0" --seed $((7930 + i)) > /dev/null
  i=$((i + 1))
done

# Obj05, Obj88 (Tails' tails), from captures: every animation of Tails, pushing or not, any
# angle, his priority; in the special stage every frame, its art queued or not; Init.
i=0
for b in $(ls "$ST"/Obj05.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj05-a$i --delta --count 20 --rand "(a0+24).b=0-2:2" --rand FFB05C.b=0-20 \
     --rand FFB062.b=0-FF --rand FFB066.b=0-FF --rand FFB042.w=0-FFFF --rand "(a0+30).b=0-20" --rand "(a0+1C).b=0-A" \
     --seed $((7940 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj88.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj88-a$i --delta --count 40 --rand "(a0+1B).b=0-6" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1D).b=0-3" --rand FFF7DF.b=0-14 --rand FFB05C.b=0-3 --rand FFB063.b=0-3 --rand FFB058.b=0-7 \
     --seed $((7970 + i)) > /dev/null
  i=$((i + 1))
done

# Obj67 (MTZ's teleporters), from captures: each player in it or not, held or not, lifted to
# the end, at any point of any path each way, facing either way; Init.
i=0
for b in $(ls "$ST"/Obj67.*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj67-a$i --delta --count 40 --value "(a0+24).b=2" --rand "(a0+2C).b=0-2:2" \
     --rand "(a0+2D).b=7E-80:2" --rand "(a0+36).b=0-2:2" --rand "(a0+37).b=7A-7E:4" --rand "(a0+28).b=0-C" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FF4-1010 --rand FFB00C.w=3D8-428 \
     --rand FFB048.w=FF4-1010 --rand FFB04C.w=3D8-428 --rand "(a0+22).b=0-1" --rand FFB02A.b=0-1 \
     --rand FFFE08.w=0-1 --seed $((7980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj67-l$i --delta --count 28 --value "(a0+24).b=2" --value "(a0+2C).b=2" \
     --value "(a0+2D).b=7E" --value "(a0+36).b=2" --value "(a0+37).b=7E" --sweep "(a0+28).b=0-C" \
     --seed $((7990 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj67-b$i --delta --count 28 --value "(a0+24).b=2" --value "(a0+2C).b=2" \
     --value "(a0+2D).b=7E" --value "(a0+36).b=2" --value "(a0+37).b=7E" --sweep "(a0+28).b=F4-FF" \
     --seed $((8000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj67-m$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+2C).b=4" \
     --rand "(a0+2E).b=0-1" --rand "(a0+30).w=4-8:4" --value "(a0+32).l=2743C" --value "(a0+36).b=4" \
     --rand "(a0+38).b=0-1" --rand "(a0+3A).w=4-8:4" --value "(a0+3C).l=2748C" --rand "(a0+28).b=F0-FF" \
     --rand FFB010.w=0-FFFF --rand FFB012.w=0-FFFF --seed $((8010 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj67-n$i --delta --count 16 --value "(a0+24).b=2" --value "(a0+2C).b=4" \
     --value "(a0+2E).b=0" --rand "(a0+30).w=4-8:4" --rand "(a0+32).l=2740C-27414:4" --value "(a0+36).b=4" \
     --value "(a0+38).b=0" --rand "(a0+3A).w=4-8:4" --rand "(a0+3C).l=27478-27488:4" --rand "(a0+28).b=0-1F" \
     --seed $((8020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj67-i$i --delta --count 2 --value "(a0+24).b=0" --seed $((8030 + i)) > /dev/null
  i=$((i + 1))
done

# Obj5E (the special stage's names), from captures: Init for each mode of play and region.
i=0
for b in $(ls "$ST"/Obj5E.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj5E-a$i --delta --count 24 --rand "(a0+24).b=0-1" --rand FFFE00.b=0-1 \
     --rand FFFFF8.b=0-80:80 --rand FFFF70.w=0-2 --seed $((8040 + i)) > /dev/null
  i=$((i + 1))
done

# Obj49 (EHZ's waterfall), Obj47 (the button), from captures: each player near or not, in range
# or not; the button stood on or not, its trigger set or not, each bit, on screen or not; Init.
i=0
for b in $(ls "$ST"/Obj49.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj49-a$i --delta --count 30 --rand "(a0+24).b=0-2:2" --value "(a0+8).w=1000" \
     --rand FFB008.w=F80-1080 --rand FFB048.w=F80-1080 --rand "(a0+28).b=0-4:2" --rand FFF7DA.w=C00-1100:80 \
     --rand FFFFD8.w=0-1 --seed $((8050 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj47.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj47-a$i --delta --count 30 --rand "(a0+24).b=0-2:2" --rand "(a0+22).b=0-18:8" \
     --rand "(a0+28).b=0-4F:41" --rand FFF7E0.b=0-1 --rand FFF7E1.b=0-80:80 --rand "(a0+1).b=4-84:80" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FE0-1020 --rand FFB00C.w=3E0-400 \
     --rand FFB048.w=FE0-1020 --rand FFB04C.w=3E0-400 --seed $((8060 + i)) > /dev/null
  i=$((i + 1))
done

# Obj04 (the water's surface), from captures: each zone's, pausing, paused and going on, any
# frame; Init in both.
i=0
for b in $(ls "$ST"/Obj04.*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj04-a$i --delta --count 40 --rand "(a0+24).b=0-4:2" --rand "(a0+32).b=0-1" \
     --rand FFF605.b=0-80:80 --rand FFF63A.w=0-1 --rand "(a0+1B).b=0-3F" --rand "(a0+1E).b=0-1" --rand FFFE10.b=D-F \
     --rand "(a0+1A).b=0-5" --seed $((8100 + i)) > /dev/null
  i=$((i + 1))
done

# Obj63 (the special stage's shadows), from captures: each player, in the air or not, at any
# angle and height, any animation and flip.
i=0
for b in $(ls "$ST"/Obj63.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj63-a$i --delta --count 50 --rand "(a0+38).l=FFFFB000-FFFFB040:40" \
     --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 --rand FFB026.b=0-FF --rand FFB066.b=0-FF --rand FFB034.w=0-FFFF \
     --rand FFB074.w=0-FFFF --rand FFB05C.b=0-2 --rand FFB062.b=0-3 --rand "(a0+26).b=0-FF" \
     --seed $((8110 + i)) > /dev/null
  i=$((i + 1))
done

# Obj7F (MCZ's vine switch), from captures: each player hanging and jumping off (to a side or
# not), just off it, near it, held, hurt or in debug mode; Init.
i=0
for b in $(ls "$ST"/Obj7F.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj7F-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+30).w=0-101" \
     --rand "(a0+31).b=0-1" --rand "(a0+32).w=0-201:100" --rand "(a0+33).b=0-1" --rand FFF604.w=0-F70:10 \
     --rand FFF606.w=0-F70:10 --rand "(a0+28).b=0-F" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=FF0-1010 --rand FFB00C.w=424-43C --rand FFB048.w=FF0-1010 --rand FFB04C.w=424-43C \
     --seed $((8120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7F-n$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+30).w=0" \
     --value "(a0+32).w=0" --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FF4-100B \
     --rand FFB00C.w=428-437 --rand FFB048.w=FF4-100B --rand FFB04C.w=428-437 --rand FFB02A.b=0-80:80 \
     --rand FFB06A.b=0-80:80 --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 --rand FFFE08.w=0-1 \
     --seed $((8130 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7F-i$i --delta --count 2 --value "(a0+24).b=0" --seed $((8140 + i)) > /dev/null
  i=$((i + 1))
done

# Obj72 (the conveyor belts), from captures: each player over it or not, on the ground or not;
# Init of any width, height and way.
i=0
for b in $(ls "$ST"/Obj72.*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj72-a$i --delta --count 40 --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-1" --rand "(a0+38).b=0-F0:10" --rand "(a0+3C).w=30-70:40" --rand "(a0+36).w=2-FFFE:FFFC" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=F80-1080 --rand FFB00C.w=3B0-410 \
     --rand FFB048.w=F80-1080 --rand FFB04C.w=3B0-410 --rand FFB022.b=0-2:2 --rand FFB062.b=0-2:2 \
     --seed $((8150 + i)) > /dev/null
  i=$((i + 1))
done

# Obj7C (CPZ's pylon), from captures: the camera anywhere; Init.
i=0
for b in $(ls "$ST"/Obj7C.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj7C-a$i --delta --count 30 --rand "(a0+24).b=0-2:2" --rand FFEE00.w=0-3000 \
     --rand FFEE04.w=0-FFFF --seed $((8160 + i)) > /dev/null
  i=$((i + 1))
done

# Obj92 (Spiker), Obj93 (its drill: from Spiker's states, its parent another slot), from
# captures: going and waiting, a player near or not, on screen or not, thrown or not, throwing;
# every flip; Init.
i=0
for b in $(ls "$ST"/Obj92.*.nmds 2>/dev/null | awk 'NR % 8 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj92-a$i --delta --count 60 --rand "(a0+24).b=2-6:2" --rand "(a0+2A).b=0-1" \
     --rand "(a0+2B).b=0-1" --rand "(a0+2E).b=8-9" --rand "(a0+2F).b=2-4:2" --rand "(a0+1).b=4-84:80" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FD0-1030 --rand FFB048.w=FD0-1030 \
     --rand FFB00C.w=360-4A0 --rand FFB04C.w=360-4A0 --seed $((8170 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj92-i$i --delta --count 2 --value "(a0+24).b=0" --rand "(a0+22).b=0-1" \
     --seed $((8180 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj93-a$i --delta --count 16 --value "(a0+0).b=93" --rand "(a0+24).b=0-2:2" \
     --rand "(a0+1).b=4-84:80" --value "(a0+2C).w=D000" --rand FFD001.b=0-3 --rand "(a0+12).w=0-FFFF" \
     --seed $((8190 + i)) > /dev/null
  i=$((i + 1))
done

# Obj27, Obj29 (the explosion, the points), from captures: every routine, the frame's end and
# the last one; the points rising, stopped.
i=0
for b in $(ls "$ST"/Obj27.*.nmds "$ST"/Obj29.*.nmds 2>/dev/null | awk 'NR % 25 == 1'); do
  o=$(basename "$b"); o=${o%%.*}; last=4; [ $o = Obj29 ] && last=2
  statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 20 --rand "(a0+24).b=0-$last:2" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1A).b=0-4" --rand "(a0+12).w=0-FFFF" --seed $((8200 + i)) > /dev/null
  i=$((i + 1))
done

# Obj38, Obj35, Obj7E (the shield, the stars, Super Sonic's; the last two from the shield's
# states), from captures: with each player, invincible or not, shielded or not, in front or
# not; each layer of the stars at any frame and angle, for each mode of play; Super Sonic fast
# or slow, held or not, the stars flying or left behind, their last frame.
i=0
for b in $(ls "$ST"/Obj38.*.nmds 2>/dev/null | awk 'NR % 3 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj38-a$i --delta --count 30 --rand "(a0+24).b=0-2:2" --rand "(a0+3E).w=B000-B040:40" \
     --rand FFB02B.b=0-3 --rand FFB06B.b=0-3 --rand FFB002.w=0-FFFF --rand FFB042.w=0-FFFF --rand "(a0+1E).b=0-1" \
     --seed $((8230 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj35-a$i --delta --count 60 --value "(a0+0).b=35" --rand "(a0+A).b=0-4:2" \
     --rand "(a0+3E).w=B000-B040:40" --rand FFB02B.b=2-3 --rand FFB06B.b=0-3 --rand FFB022.b=0-1 \
     --value "(a0+30).l=1DB8F" --rand "(a0+34).b=0-3E:2" --value "(a0+35).b=B" --rand "(a0+36).b=1-3" \
     --rand "(a0+38).w=0-C" --rand FFFF70.w=0-2 --rand FFEED2.w=0-FC:4 --rand FFEED6.w=0-FC:4 \
     --seed $((8240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj35-b$i --delta --count 30 --value "(a0+0).b=35" --rand "(a0+A).b=2-4:2" \
     --value "(a0+3E).w=B000" --value FFB02B.b=2 --value "(a0+30).l=1DBBD" --value "(a0+35).b=D" \
     --rand "(a0+38).w=A-D" --rand "(a0+34).b=0-3E:2" --rand "(a0+36).b=1-3" --seed $((8250 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7E-a$i --delta --count 60 --value "(a0+0).b=7E" --rand "(a0+24).b=0-2:2" \
     --rand FFFE19.b=0-1 --rand "(a0+30).b=0-1" --rand "(a0+31).b=0-1" --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=4-5" \
     --rand FFB02A.b=0-1 --rand FFB014.w=0-FFFF --rand FFB002.w=0-FFFF --seed $((8260 + i)) > /dev/null
  i=$((i + 1))
done

# Obj1C, Obj71 (the scenery), from captures: Init of every kind; in range or not.
i=0
for b in $(ls "$ST"/Obj1C.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj1C-i$i --delta --count 21 --value "(a0+24).b=0" --sweep "(a0+28).b=0-14" \
     --seed $((8270 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj1C-a$i --delta --count 6 --value "(a0+24).b=2" --rand FFF7DA.w=0-3000:80 \
     --seed $((8280 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj71.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj71-a$i --delta --count 16 --value "(a0+24).b=0" --rand "(a0+28).b=0-32:10" \
     --seed $((8290 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj71-b$i --delta --count 16 --value "(a0+24).b=0" --rand "(a0+28).b=1-32:11" \
     --rand FFF7DA.w=0-3000:80 --seed $((8300 + i)) > /dev/null
  i=$((i + 1))
done

# ObjB3 (SCZ's clouds), from captures: Init of each kind; going behind the screen.
i=0
for b in $(ls "$ST"/ObjB3.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjB3-a$i --delta --count 16 --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=5E-62:2" \
     --rand FFF736.w=0-FFFF --rand "(a0+8).w=0-2000:20" --seed $((8310 + i)) > /dev/null
  i=$((i + 1))
done

# ObjB4 (WFZ's vertical propeller), ObjB5 (the horizontal one, from its states), from captures:
# Init flipped or not; the sound's frame; each player over ObjB5 or not, at any height, turning
# already or not, every animation; ObjB5's two kinds.
i=0
for b in $(ls "$ST"/ObjB4.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjB4-a$i --delta --count 16 --rand "(a0+24).b=0-2:2" --value "(a0+28).b=64" \
     --rand "(a0+1).b=0-3" --rand "(a0+22).b=0-3" --rand FFFE0F.b=0-C0:20 --rand "(a0+1E).b=0-1" \
     --seed $((8320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB5-a$i --delta --count 50 --value "(a0+0).b=B5" --value "(a0+24).b=2" \
     --value "(a0+25).b=0" --rand "(a0+1C).b=3-5" --value "(a0+1D).b=4" --rand "(a0+1B).b=0-3" --rand "(a0+1E).b=0-1" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FB0-1050 --rand FFB00C.w=390-420 \
     --rand FFB048.w=FB0-1050 --rand FFB04C.w=390-420 --rand FFB027.b=0-1 --rand FFB067.b=0-1 --rand FFFE74.b=0-10 \
     --seed $((8330 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB5-b$i --delta --count 20 --value "(a0+0).b=B5" --rand "(a0+24).b=0-4:4" \
     --value "(a0+25).b=0" --rand "(a0+28).b=66-68:2" --rand "(a0+1C).b=0-9" --value "(a0+1B).b=0" \
     --value "(a0+1E).b=0" --value "(a0+1D).b=A" --seed $((8340 + i)) > /dev/null
  i=$((i + 1))
done

# ObjB6 (WFZ's tilting platforms), ObjB7 (their laser) and ObjBE (the retracting platform),
# the last two from ObjB6's states: every kind and mode, the time's end and the clock's, each
# player on it or falling onto it, to each side; Init of every kind; ObjBE at every frame.
i=0
for b in $(ls "$ST"/ObjB6.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjB6-a$i --delta --count 60 --rand "(a0+24).b=2-8:2" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+28).b=0-F6:2" --rand "(a0+2A).w=0-1" --rand FFFE0F.b=0-F0:10 --rand "(a0+22).b=0-1B" \
     --rand "(a0+1C).b=0-4" --value "(a0+1D).b=5" --value "(a0+1B).b=0" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=FD0-1030 --rand FFB00C.w=3D8-408 --rand FFB022.b=0-A:2 --rand FFB062.b=0-12:2 \
     --seed $((8350 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB6-c$i --delta --count 30 --rand "(a0+24).b=2-8:2" --value "(a0+25).b=2" \
     --value "(a0+28).b=0" --value "(a0+2A).w=0" --value FFFE0F.b=5 --rand "(a0+22).b=0-1B" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=FD0-1030 --value FFB00C.w=3E9 --rand FFB022.b=0-8:8 --rand FFB062.b=0-10:10 \
     --seed $((8360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB6-d$i --delta --count 6 --rand "(a0+24).b=6-8:2" --value "(a0+25).b=6" \
     --seed $((8370 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB6-l$i --delta --count 4 --value "(a0+24).b=4" --value "(a0+25).b=4" \
     --rand "(a0+2A).b=0-3" --value "(a0+1C).b=3" --value "(a0+1D).b=3" --value "(a0+1B).b=0" --seed $((8590 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB6-i$i --delta --count 8 --value "(a0+24).b=0" --rand "(a0+28).b=0-F6:2" \
     --seed $((8380 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB7-a$i --delta --count 16 --value "(a0+0).b=B7" --value "(a0+28).b=72" \
     --rand "(a0+24).b=0-2:2" --rand "(a0+2A).b=1-2" --rand "(a0+2B).b=0-1" --seed $((8390 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjBE-a$i --delta --count 60 --value "(a0+0).b=BE" --rand "(a0+24).b=0-A:2" \
     --rand "(a0+28).b=0-F0:10" --rand FFFE0F.b=0-F0:10 --rand "(a0+2A).w=1-2" --rand "(a0+1A).b=0-4" \
     --rand "(a0+1C).b=0-1" --value "(a0+1D).b=2" --rand "(a0+1B).b=0-4" --rand "(a0+1E).b=0-1" --rand "(a0+22).b=0-1B" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FD0-1030 --rand FFB00C.w=3C0-400 \
     --seed $((8400 + i)) > /dev/null
  i=$((i + 1))
done

# ObjB8 (WFZ's turret), ObjBA, ObjBB, ObjBC, ObjBF (its small scenery), ObjC1 (the plating) and
# ObjC2 (the rivet), from ObjB6's states: seen or not, the players around, shooting; blinking,
# past its place; Sonic hanging from the plating at any height, letting go or not, its time's
# end; reaching it, hurt or not; the rivet stood on, rolling or not, to each side; each Init.
i=0
for b in $(ls "$ST"/ObjB6.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjB8-a$i --delta --count 50 --value "(a0+0).b=B8" --value "(a0+28).b=74" \
     --rand "(a0+24).b=0-4:2" --rand "(a0+1).b=4-84:80" --rand "(a0+2A).w=1-2" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFB008.w=F80-1080 --rand FFB00C.w=3F0-460 --rand FFB048.w=F80-1080 \
     --rand FFB04C.w=3F0-460 --seed $((8410 + i)) > /dev/null
  k=0
  for o in BA:78 BB:7A BF:84; do
    statefuzz "$b" --out "$FZ" --name Obj${o%:*}-a$i --delta --count 6 --value "(a0+0).b=${o%:*}" \
       --value "(a0+28).b=${o#*:}" --rand "(a0+24).b=0-2:2" --value "(a0+1C).b=0" --value "(a0+1D).b=0" \
       --rand "(a0+1B).b=0-2" --rand "(a0+1E).b=0-1" --seed $((8420 + 10 * k + i)) > /dev/null
    k=$((k + 1))
  done
  statefuzz "$b" --out "$FZ" --name ObjBC-a$i --delta --count 16 --value "(a0+0).b=BC" --value "(a0+28).b=7C" \
     --rand "(a0+24).b=0-2:2" --rand "(a0+2A).b=0-1" --rand "(a0+2C).w=0-3000" --rand FFEEE2.w=0-400 \
     --seed $((8450 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC1-a$i --delta --count 60 --value "(a0+0).b=C1" --rand "(a0+28).b=0-4" \
     --value "(a0+24).b=2" --rand "(a0+30).w=0-3" --rand "(a0+32).b=0-1" --rand "(a0+21).b=0-1" --value "(a0+8).w=1000" \
     --value "(a0+C).w=400" --rand FFF603.b=0-10:10 --rand FFF604.b=0-3 --rand FFB00C.w=3E7-419 --rand FFB008.w=FE0-1000 \
     --rand FFB024.b=2-4:2 --seed $((8460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC1-h$i --delta --count 6 --value "(a0+0).b=C1" --value "(a0+24).b=2" \
     --value "(a0+30).w=9" --value "(a0+32).b=1" --value "(a0+C).w=400" --value FFF603.b=0 --rand FFF604.b=1-2 \
     --rand FFB00C.w=3E8-418:30 --seed $((8465 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC1-b$i --delta --count 16 --value "(a0+0).b=C1" --rand "(a0+28).b=0-4" \
     --rand "(a0+24).b=0-4:4" --rand "(a0+3F).b=0-1" --value "(a0+32).b=0" --value "(a0+21).b=0" --rand "(a0+1).b=4-84:80" \
     --value "(a0+1C).b=0" --value "(a0+1D).b=0" --rand "(a0+1B).b=0-3" --rand "(a0+1E).b=0-1" \
     --seed $((8470 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC2-a$i --delta --count 40 --value "(a0+0).b=C2" --value "(a0+28).b=8A" \
     --value "(a0+24).b=2" --rand "(a0+22).b=0-8:8" --rand FFB01C.b=0-2:2 --rand FFB022.b=0-8:8 \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FE0-1020 --rand FFB00C.w=3D8-408 \
     --seed $((8480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC2-i$i --delta --count 2 --value "(a0+0).b=C2" --value "(a0+28).b=8A" \
     --value "(a0+24).b=0" --seed $((8490 + i)) > /dev/null
  i=$((i + 1))
done

# ObjB9 (the laser against the Tornado), ObjC3 (the Tornado's smoke), from captures: seen or
# not, behind the screen or not; Init; the smoke at any random place, its frames' end.
i=0
for b in $(ls "$ST"/ObjB9.*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjB9-a$i --delta --count 20 --rand "(a0+24).b=0-4:2" --value "(a0+28).b=76" \
     --rand "(a0+1).b=4-84:80" --rand FFEE00.w=0-4000 --rand "(a0+8).w=0-4000" --seed $((8500 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjC3.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjC3-a$i --delta --count 16 --rand "(a0+24).b=0-2:2" --value "(a0+28).b=90" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=0-4" --rand FFF636.l=0-FFFFFFFF --seed $((8510 + i)) > /dev/null
  i=$((i + 1))
done

# ObjC0 (WFZ's catapult), from captures: each way, stood on by each player, along the rail, at
# its end and past it, going back; Init of any length.
i=0
for b in $(ls "$ST"/ObjC0.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjC0-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+22).b=0-1B" --rand "(a0+10).w=0-FFFF" --rand "(a0+30).w=80-FF80:FF00" --rand "(a0+32).w=F00-1100" \
     --rand "(a0+34).w=FF0-1010:4" --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FE0-1020 \
     --rand FFB00C.w=3D0-400 --rand FFB022.b=0-8:8 --seed $((8520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC0-i$i --delta --count 8 --value "(a0+24).b=0" --value "(a0+25).b=0" \
     --rand "(a0+28).b=0-7F" --rand "(a0+22).b=0-1" --seed $((8530 + i)) > /dev/null
  i=$((i + 1))
done

# ObjC6 (DEZ's Eggman), from captures: every part and step, the time's end, a player near or
# not, seen or not, at the robot or before it; the wall opened or not.
i=0
for b in $(ls "$ST"/ObjC6.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjC6-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+25).b=0-8:2" \
     --rand "(a0+2A).w=0-1" --rand "(a0+1).b=4-84:80" --rand "(a0+8).w=700-880:8" --rand FFB008.w=700-880:8 \
     --rand FFB048.w=700-880:8 --value "(a0+1C).b=0" --value "(a0+1D).b=0" --value "(a0+1B).b=0" --rand "(a0+1E).b=0-1" \
     --seed $((8540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC6-w$i --delta --count 30 --value "(a0+24).b=4" --rand "(a0+25).b=0-4:2" \
     --value "(a0+2C).w=D000" --rand FFD022.b=0-4:4 --value "(a0+1C).b=0" --value "(a0+1D).b=0" --rand "(a0+1B).b=0-3" \
     --rand "(a0+1E).b=0-1" --value "(a0+8).w=3F8" --value "(a0+C).w=160" --rand FFB008.w=3D8-418 --rand FFB00C.w=120-1A0 \
     --rand FFB022.b=0-20:20 --seed $((8550 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC6-d$i --delta --count 12 --rand "(a0+24).b=0-6:6" --rand "(a0+28).b=A6-AA:2" \
     --rand "(a0+2A).w=0-1" --seed $((8560 + i)) > /dev/null
  i=$((i + 1))
done

# Obj8B (WFZ's palette switcher), from captures: each player at each side and height, flipped or
# not, every height of it, in debug mode; Init with the players at each side.
i=0
for b in $(ls "$ST"/Obj8B.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj8B-a$i --delta --count 50 --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3" \
     --rand "(a0+1).b=4-5" --rand "(a0+34).w=0-101" --rand "(a0+35).b=0-1" --rand "(a0+32).w=20-40:20" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FF0-1010 --rand FFB048.w=FF0-1010 \
     --rand FFB00C.w=3B0-450 --rand FFB04C.w=3B0-450 --seed $((8570 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj8B-d$i --delta --count 2 --value "(a0+24).b=2" --value FFFE08.w=1 \
     --seed $((8580 + i)) > /dev/null
  i=$((i + 1))
done

# Obj8C (ARZ's Whisp), Obj94 / 97 (HTZ's Rexon and its neck), Obj95 (HTZ's Sol), ObjAD (the
# cloud Clucker stands on), Obj8A (Sonic 1's credits text): from Balkiry's states. Every
# routine, the times' end, a player near or not, seen or not, on it or not; the neck's pieces
# with their head or without it, each swinging from any angle; Sol's fireballs with it or
# without it, thrown or turning; the credits text by the game's mode and buttons; each Init.
i=0
for b in $(ls "$ST"/ObjAC.*.nmds 2>/dev/null | awk 'NR % 25 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj8C-a$i --delta --count 60 --value "(a0+0).b=8C" --rand "(a0+24).b=0-8:2" \
     --value "(a0+28).b=0" --rand "(a0+2A).b=0-1" --rand "(a0+2B).b=0-1" --rand "(a0+1).b=4-84:80" --value "(a0+1C).b=0" \
     --value "(a0+1D).b=0" --value "(a0+1B).b=0" --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=F00-1100 \
     --rand FFB00C.w=300-500 --rand "(a0+10).w=0-FFFF" --rand "(a0+22).b=0-1" --seed $((8600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj94-a$i --delta --count 60 --value "(a0+0).b=94" --rand "(a0+24).b=0-6:2" \
     --value "(a0+28).b=E" --rand "(a0+2A).b=0-1" --rand "(a0+1).b=4-5" --value "(a0+8).w=1000" --value "(a0+C).w=400" \
     --rand FFB008.w=F40-10C0 --rand FFB00C.w=3D8-420 --rand FFB022.b=0-2:2 --rand FFB048.w=F40-10C0 \
     --rand "(a0+10).w=20-FFE0:FFC0" --seed $((8610 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj97-a$i --delta --count 90 --value "(a0+0).b=97" --rand "(a0+24).b=0-8:2" \
     --value "(a0+28).b=E" --rand "(a0+1).b=4-5" --rand "(a0+2A).b=0-1" --rand "(a0+2B).b=0-7F" --value "(a0+2C).w=D000" \
     --rand "(a0+2E).w=0-8:2" --rand "(a0+30).w=0-D040:D040" --value "(a0+32).w=D080" --rand FFD080.b=0-97:97 \
     --rand "(a0+38).b=1-FF:FE" --rand "(a0+39).b=0-3" --rand "(a0+C).w=0-FFF" --rand FFEECE.w=0-FFF --rand FFD02E.w=0-FFFF \
     --seed $((8620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj95-a$i --delta --count 90 --value "(a0+0).b=95" --rand "(a0+24).b=2-8:2" \
     --rand "(a0+22).b=0-1" --rand "(a0+1).b=4-84:80" --rand "(a0+26).b=3F-41" --value "(a0+3C).l=FFFFD000" \
     --rand FFD000.b=94-95 --rand FFD01A.b=1-2 --rand FFD022.b=0-1 --rand FFD036.b=1-FF:FE --rand FFD037.b=1-2 \
     --value "(a0+1C).w=0" --rand "(a0+1B).b=0-2" --value "(a0+8).w=1000" --rand FFB008.w=F40-10C0 \
     --rand FFFE08.w=0-1 --seed $((8630 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj95-t$i --delta --count 4 --value "(a0+0).b=95" --value "(a0+24).b=6" \
     --value "(a0+26).b=40" --value "(a0+3C).l=FFFFD000" --value FFD000.b=95 --value FFD01A.b=2 --rand FFD022.b=0-1 \
     --sweep FFD037.b=1-2 --value "(a0+1C).w=0" --value "(a0+1B).b=0" --seed $((8645 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj95-n$i --delta --count 30 --value "(a0+0).b=95" --rand "(a0+24).b=0-2:2" \
     --rand "(a0+28).b=0-2:2" --rand "(a0+22).b=0-1" --value "(a0+1C).w=0" --rand "(a0+1B).b=0-2" --value "(a0+37).b=0" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=F50-10B0 --rand FFB00C.w=3A0-460 \
     --seed $((8640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjAD-a$i --delta --count 16 --value "(a0+0).b=AD" --rand "(a0+24).b=0-2:2" \
     --value "(a0+28).b=42" --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FD8-1028 \
     --rand FFB00C.w=3D8-420 --seed $((8650 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj8A-a$i --delta --count 24 --value "(a0+0).b=8A" --rand "(a0+24).b=0-2:2" \
     --rand FFF600.b=4-C:8 --rand FFFFD3.b=0-1 --rand FFF604.b=70-72:2 --rand FFFFF4.w=0-A \
     --seed $((8660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjAC-a$i --delta --count 8 --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=40-42:2" \
     --rand "(a0+1).b=4-6:2" --rand "(a0+22).b=0-2:2" --rand "(a0+8).w=0-2000:20" --seed $((8670 + i)) > /dev/null
  i=$((i + 1))
done

# Obj1B (CPZ's booster), from captures: each way, each player over it or not, on the ground or
# not, slow or fast already; Init.
i=0
for b in $(ls "$ST"/Obj1B.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj1B-a$i --delta --count 100 --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-2:2" \
     --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand FFB008.w=FEE-1012 --rand FFB00C.w=3EE-412 \
     --rand FFB022.b=0-2 --rand FFB010.w=0-FFFF --rand FFB048.w=FEE-1012 --rand FFB04C.w=3EE-412 --rand FFB062.b=0-2 \
     --rand FFB050.w=0-FFFF --rand FFFE05.b=0-3 --seed $((8680 + i)) > /dev/null
  i=$((i + 1))
done

# Obj26 (the monitors), from captures: falling onto the floor or not; each player on it,
# walking off it, in the air, rolling, in a two-player game; broken by each; Init, broken
# already or not.
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 90 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj26-a$i --delta --count 50 --value "(a0+24).b=2" --rand "(a0+25).b=0-1" \
     --rand "(a0+22).b=0-18:8" --rand "(a0+12).w=0-3FF" --rand FFB022.b=0-A:2 --rand FFB062.b=0-A:2 --rand FFB01C.b=0-2:2 \
     --rand FFB05C.b=0-2:2 --rand FFFFD8.w=0-1 --rand FFB008.w=0-3000 --rand FFB048.w=0-3000 --seed $((8690 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj26-n$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+25).b=0" \
     --value "(a0+8).w=1000" --value "(a0+C).w=400" --rand "(a0+22).b=0-18:8" --rand FFB022.b=0-A:2 --rand FFB062.b=0-A:2 \
     --rand FFB01C.b=0-2:2 --rand FFB05C.b=0-2:2 --rand FFFFD8.w=0-1 --rand FFB008.w=FE0-1020 --rand FFB048.w=FE0-1020 \
     --rand FFB00C.w=3D8-420 --rand FFB04C.w=3D8-420 --seed $((8700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj26-b$i --delta --count 24 --rand "(a0+24).b=0-8:2" --rand "(a0+22).b=0-78:8" \
     --rand "(a0+28).b=0-9" --rand "(a0+23).b=1-2" --rand FFFC03.b=80-81 --rand FFFC04.b=80-81 --rand FFFFD8.w=0-1 \
     --seed $((8710 + i)) > /dev/null
  i=$((i + 1))
done

# ObjB0, ObjB1, Scale_2x and SegaScr_VInt (the SEGA screen), from captures: Init; running each
# way, the time's end; the wipe at every column, its last; pieces of every size; the VBlank's
# parts.
i=0
for b in $(ls "$ST"/ObjB0.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjB0-a$i --delta --count 50 --rand "(a0+24).b=2-A:2" --rand "(a0+2A).w=0-1" \
     --rand "(a0+2C).b=1-2" --rand "(a0+2D).b=0-F" --value "(a0+1C).b=0" --seed $((8720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB0-i$i --delta --count 1 --value "(a0+24).b=0" --seed $((8730 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB1-i$i --delta --count 2 --rand "(a0+24).b=0-2:2" --seed $((8740 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Scale_2x.*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name Scale_2x-a$i --delta --count 24 --rand d0.w=0-3 --rand d1.w=0-3 \
     --seed $((8750 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SegaScr_VInt.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name SegaScr_VInt-a$i --delta --count 3 --sweep FFF662.w=0-4:2 \
     --seed $((8760 + i)) > /dev/null
  i=$((i + 1))
done

# Obj0E, ObjC9 (and its steps), Obj0F and TitleScreen_SetFinalState (the title screen), from
# captures: every picture at every step, its time's end, its last place, Start pressed; every
# palette changer; any colors; the menu's buttons.
i=0
for b in $(ls "$ST"/Obj0E.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  k=0
  for o in 2:12 4:8 6:2 8:6 A:4 C:2 E:2 10:4; do
    [ $o = 2:12 ] && n=50 || n=16
    statefuzz "$b" --out "$FZ" --name Obj0E-$k$i --delta --count $n --value "(a0+24).b=${o%:*}" \
       --rand "(a0+25).b=0-${o#*:}:2" --rand "(a0+2A).w=0-3" --rand "(a0+2C).w=0-24:4" --rand "(a0+34).w=1CE-1CF" \
       --value "(a0+1B).b=0" --rand "(a0+1C).b=0-3" --value "(a0+1D).b=4" --rand "(a0+1E).b=0-1" --rand FFFFF8.b=0-C0:40 \
       --rand FFFE0F.b=7-8 --rand FFF605.b=0-80:80 --rand "(a0+2F).b=0-1" --seed $((8770 + 10 * k + i)) > /dev/null
    k=$((k + 1))
  done
  for o in 37 7F BF 11F 18F; do
    statefuzz "$b" --out "$FZ" --name Obj0E-t$o-$i --delta --count 10 --value "(a0+24).b=2" --sweep "(a0+25).b=0-12:2" \
       --rand "(a0+34).w=$(printf '%X' $((0x$o - 1)))-$o" --rand "(a0+2C).w=0-A:2" --rand FFFFF8.b=0-C0:40 \
       --rand FFF605.b=0-80:80 --rand "(a0+2F).b=0-1" --value "(a0+1B).b=0" --value "(a0+1C).w=0" \
       --value FFFE0F.b=8 --seed $((8850 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj0E-i$i --delta --count 8 --value "(a0+24).b=0" --value "(a0+25).b=0" \
     --sweep "(a0+28).b=2-10:2" --value "(a0+34).w=0" --seed $((8860 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjC9.*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjC9-i$i --delta --count 8 --value "(a0+24).b=0" --sweep "(a0+28).b=0-E:2" \
     --seed $((8870 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC9-a$i --delta --count 16 --value "(a0+24).b=2" --rand "(a0+30).b=0-1" \
     --rand "(a0+31).b=0-F" --rand "(a0+32).b=0-1" --rand "(a0+3A).l=1344C-1348A:3E" --rand "(a0+34).w=0-60:20" \
     --rand "(a0+36).w=0-F" --rand FFFB42.w=0-EEE --rand FFFB62.w=0-EEE --seed $((8880 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/loc_1344C.*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  for o in loc_1344C loc_1348A; do
    statefuzz "$b" --out "$FZ" --name $o-a$i --delta --count 40 --rand "(a0+0).w=0-FFFF" --rand FFFB80.w=0-EEE \
       --rand a1.l=FFFFFB80-FFFFFBFE:2 --seed $((8890 + i)) > /dev/null
  done
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj0F.*.nmds 2>/dev/null | awk 'NR % 50 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj0F-a$i --delta --count 24 --rand "(a0+24).b=0-2:2" --rand FFFF86.b=0-2 \
     --rand FFF605.b=0-3 --rand FFF607.b=0-3 --seed $((8900 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/TitleScreen_SetFinalState.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name TitleScreen_SetFinalState-a$i --delta --count 16 --rand "(a0+2F).b=0-1" \
     --rand "(a0+30).b=0-1" --rand FFF605.b=0-FF --rand FFF607.b=0-FF --seed $((8910 + i)) > /dev/null
  i=$((i + 1))
done

# The special stage's objects, from its captured states. Obj09 / Obj10 (the players): every
# routine, hurt or not, by both controllers' buttons, anywhere around the tube and over it, at
# both depths, alone or not; the shadow's angle. Obj60 / Obj61 / Obj5B (rings, bombs and lost
# rings): near and far, seen or behind a turn, touched or not, their shadows or none, every
# count of rings. Obj5A (the messages): every routine, counter and result. Obj5F / Obj87: the
# banner and the counters. The free objects' search at the table's end; every act's rings.
i=0
for b in $(ls "$ST"/Obj09.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj09-a$i --delta --count 60 --value "(a0+24).b=2" --value "(a0+25).b=0" \
     --rand FFF602.w=0-FFFF --rand "(a0+14).w=0-FFFF" --rand "(a0+26).b=0-FF" --rand "(a0+34).w=6E-80" --rand "(a0+37).b=0-2" \
     --rand "(a0+23).b=0-3" --rand "(a0+21).b=0-1" --rand FFF742.b=0-FF:FF --rand FFFE20.w=0-1 --rand FFFF70.w=0-1 \
     --rand FFFE00.b=0-1 --rand "(a0+1C).w=0-101:101" --rand "(a0+1E).b=0-1" --rand "(a0+33).b=0-2" \
     --rand "(a0+1B).b=0-7" --rand "(a0+3F).b=0-7" --seed $((8920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj09-m$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+25).b=0" \
     --rand FFF602.b=0-C:4 --rand "(a0+14).w=580-600:20" --rand "(a0+26).b=70-90" --rand "(a0+34).w=6E-80" --value "(a0+37).b=0" \
     --rand "(a0+23).b=0-3" --rand "(a0+22).b=0-40:40" --rand FFF742.b=0-FF:FF --seed $((8930 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj09-l$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+25).b=0" \
     --value FFF602.w=0 --rand "(a0+14).w=0-200" --rand "(a0+26).b=70-90" --rand "(a0+34).w=6E-80" --value "(a0+37).b=0" \
     --rand "(a0+23).b=0-3" --rand "(a0+22).b=0-40:40" --seed $((8940 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj09-h$i --delta --count 40 --rand "(a0+24).b=2-8:6" --value "(a0+25).b=2" \
     --rand "(a0+36).b=0-F8:8" --rand "(a0+26).b=0-FF" --rand "(a0+34).w=6E-80" --rand "(a0+23).b=0-1E" \
     --rand FFFE20.w=0-1 --rand FFF742.b=0-FF:FF --rand FFFF70.w=0-1 --rand "(a0+14).w=0-FFFF" --rand "(a0+1).b=4-7" \
     --rand "(a0+2A).w=0-80" --rand "(a0+2E).w=0-80" --seed $((8950 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj09-r$i --delta --count 8 --value "(a0+24).b=2" --value "(a0+25).b=2" \
     --value "(a0+36).b=0" --rand "(a0+26).b=0-FF" --rand "(a0+34).w=6E-80" --rand FFFE20.w=0-1 --seed $((8960 + i)) > /dev/null
  for q in 0-90 FF70-FFFF; do
    statefuzz "$b" --out "$FZ" --name Obj09-j$i$q --delta --count 50 --rand "(a0+24).b=4-8:4" --rand FFF602.w=0-FFFF \
       --rand "(a0+2A).w=$q" --rand "(a0+2E).w=0-90" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand "(a0+34).w=6E-80" \
       --rand "(a0+22).b=0-7" --rand FFF742.b=0-FF:FF --rand FFFF70.w=0-1 --rand "(a0+1C).b=0-3" --rand "(a0+23).b=0-2" \
       --rand "(a0+3F).b=0-7" --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-7" --seed $((8970 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj09-u$i$q --delta --count 40 --rand "(a0+24).b=4-8:4" --rand FFF602.w=0-FFFF \
       --rand "(a0+2A).w=$q" --rand "(a0+2E).w=FF70-FFFF" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" \
       --rand "(a0+34).w=6E-80" --rand "(a0+22).b=0-7" --rand "(a0+1C).b=0-3" --seed $((8980 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj09-z$i --delta --count 9 --value "(a0+24).b=4" --sweep "(a0+2A).l=0-0" \
     --rand "(a0+2E).l=0-1" --value "(a0+10).w=0" --value "(a0+12).w=0" --value FFF602.w=0 --seed $((8990 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj09-b$i --delta --count 6 --value "(a0+24).b=2" --value "(a0+25).b=0" \
     --value "(a0+23).b=0" --value "(a0+21).b=1" --rand FFFE20.w=0-1 --rand FFF742.b=0-FF:FF --seed $((8965 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj09-n$i --delta --count 3 --value "(a0+24).b=0" --rand FFF73E.w=0-FF \
     --rand FFF740.w=0-FF --seed $((8995 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj10.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj10-a$i --delta --count 60 --value "(a0+24).b=2" --rand "(a0+25).b=0-2:2" \
     --rand FFF602.w=0-FFFF --rand FFF66A.w=0-7F --rand "(a0+14).w=0-FFFF" --rand "(a0+26).b=0-FF" --rand "(a0+34).w=6E-80" \
     --rand "(a0+36).b=0-F8:8" --rand "(a0+23).b=0-3" --rand "(a0+21).b=0-1" --rand FFF742.b=0-FF:FF --rand FFFED0.w=0-1 \
     --rand FFFF70.w=0-2 --rand FFFE00.b=0-1 --rand FFF702.w=0-1 --rand FFDB80.w=0-FFFF --rand "(a0+1E).b=0-1" \
     --seed $((9000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj10-c$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+25).b=0" \
     --rand FFF602.w=0-FFFF --rand FFF66A.w=0-7F00:100 --rand "(a0+23).b=0-1" --value "(a0+21).b=1" --rand FFF742.b=0-FF:FF \
     --rand FFFED0.w=0-1 --value FFFF70.w=0 --rand FFFE00.b=0-1 --rand FFF702.w=0-1 --rand FFDB80.w=0-FFFF \
     --seed $((9010 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj10-j$i --delta --count 60 --rand "(a0+24).b=4-8:4" --rand FFF602.w=0-FFFF \
     --rand FFF66A.w=0-FFFF --rand "(a0+2A).w=0-90" --rand "(a0+2E).w=0-90" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" \
     --rand "(a0+34).w=6E-80" --rand "(a0+22).b=0-7" --rand FFF742.b=0-FF:FF --rand FFFF70.w=0-2 --rand "(a0+1C).b=0-3" \
     --rand "(a0+23).b=0-2" --rand "(a0+3F).b=0-7" --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-7" --seed $((9020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj10-r$i --delta --count 8 --value "(a0+24).b=2" --value "(a0+25).b=2" \
     --value "(a0+36).b=0" --rand "(a0+26).b=0-FF" --rand "(a0+34).w=6E-80" --rand FFFED0.w=0-1 --seed $((9030 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj10-b$i --delta --count 6 --value "(a0+24).b=2" --value "(a0+25).b=0" \
     --value "(a0+23).b=0" --value "(a0+21).b=1" --rand FFFED0.w=0-1 --rand FFF742.b=0-FF:FF --seed $((9035 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj10-n$i --delta --count 4 --value "(a0+24).b=0" --rand FFF73E.w=0-FF \
     --rand FFF740.w=0-FF --rand FFFF70.w=0-2 --seed $((9040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name loc_33D02-a$i --delta --count 60 --value a0.l=FFFFB140 --value a1.l=FFFFB000 --rand FFB02A.w=0-A0 \
     --rand FFB02E.w=0-FFFF --rand FFB034.w=6E-80 --rand d6.l=0-FFFFFFFF --seed $((9050 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name loc_33D02-b$i --delta --count 60 --value a0.l=FFFFB180 --value a1.l=FFFFB040 --rand FFB06A.w=FF60-FFFF \
     --rand FFB06E.w=0-FFFF --rand FFB074.w=6E-80 --rand d6.l=0-FFFFFFFF --seed $((9060 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj60.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  for o in 60 61; do
    statefuzz "$b" --out "$FZ" --name Obj$o-a$i --delta --count 60 --value "(a0+0).b=$o" --rand "(a0+24).b=0-2:2" \
       --rand "(a0+30).w=0-24" --rand "(a0+32).w=0-FFFF" --rand "(a0+1C).b=0-9" --rand "(a0+26).b=0-FF" --rand "(a0+22).b=0-80:80" \
       --rand FFDB0E.b=0-1 --rand FFDB0D.b=3-4 --value "(a0+34).w=FFFF" --rand "(a0+36).w=CF80-CF80" --rand "(a0+20).b=0-1" \
       --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-3" --seed $((9070 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj$o-b$i --delta --count 40 --value "(a0+0).b=$o" --value "(a0+24).b=6" \
       --rand "(a0+30).w=0-8" --rand "(a0+32).w=0-FFFF" --rand "(a0+26).b=0-FF" --rand "(a0+22).b=0-80:80" \
       --rand FFDB0E.b=0-1 --rand FFDB0D.b=3-4 --value "(a0+34).l=0" --rand "(a0+1E).b=0-1" --value "(a0+1B).b=0" \
       --value "(a0+1D).b=A" --seed $((9080 + i)) > /dev/null
    for s in 0 FFFFCF80; do                         # touched, of every count
      statefuzz "$b" --out "$FZ" --name Obj$o-t$i$s --delta --count 40 --value "(a0+0).b=$o" --value "(a0+24).b=2" \
         --rand "(a0+30).w=2-4" --value "(a0+1C).b=8" --value "(a0+22).b=0" --rand FFB03C.b=0-9 --rand FFB03D.b=8-9 \
         --rand FFB03E.b=8-9 --rand FFB07D.b=8-9 --rand FFB07E.b=8-9 --value "(a0+20).b=1" --rand "(a0+26).b=3C-44" \
         --value "(a0+34).l=$s" --rand FFB026.b=30-50 --rand FFB066.b=30-50 --rand FFB024.b=2-4:2 --rand FFB065.b=0-2:2 \
         --seed $((9090 + i)) > /dev/null
    done
    for q in 71FA 6B4A; do                          # behind a turn: the track's frames 14 and 1
      statefuzz "$b" --out "$FZ" --name Obj$o-v$i$q --delta --count 30 --value "(a0+0).b=$o" --value "(a0+24).b=2" \
         --value FFDB82.l=FFFF$q --rand "(a0+30).w=7-13" --rand "(a0+26).b=0-7F" --value "(a0+22).b=0" --rand FFDB0E.b=0-1 \
         --value "(a0+34).l=0" --seed $((9100 + i)) > /dev/null
    done
    statefuzz "$b" --out "$FZ" --name Obj$o-s$i --delta --count 30 --value "(a0+0).b=$o" --value "(a0+24).b=4" \
       --rand "(a0+2A).b=0-0" --rand "(a0+2B).b=0-2" --value "(a0+34).l=FFFFB400" --rand FFB401.b=4-84:80 --rand FFB41C.b=0-A \
       --seed $((9110 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj$o-g$i --delta --count 1 --value "(a0+0).b=$o" --value "(a0+24).b=4" \
       --value "(a0+2A).b=FF" --seed $((9120 + i)) > /dev/null
  done
  for p in FFFFB000 FFFFB040; do
    statefuzz "$b" --out "$FZ" --name Obj5B-a$i$p --delta --count 40 --value "(a0+0).b=5B" --value "(a0+24).b=0" \
       --value "(a0+38).l=$p" --rand FFB03C.b=0-1 --rand FFB03D.b=0-1 --rand FFB03E.b=0-9 --rand FFB07C.b=0-1 --rand FFB07D.b=0-1 \
       --rand FFB07E.b=0-9 --rand FFB026.b=0-FF --rand FFB066.b=0-FF --rand FFFE20.w=0-FF --rand FFFED0.w=0-FF \
       --value FFB000.b=9 --value FFB040.b=10 --seed $((9130 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj5B-b$i --delta --count 40 --value "(a0+0).b=5B" --value "(a0+24).b=2" \
     --rand "(a0+8).w=0-120" --rand "(a0+C).w=0-100" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --value "(a0+1).b=4" \
     --rand "(a0+1C).w=808-809" --rand "(a0+1E).b=0-1" --value "(a0+1B).b=0" --seed $((9140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5B-c$i --delta --count 6 --value "(a0+0).b=5B" --value "(a0+24).b=2" \
     --rand "(a0+8).w=FF00-FFFF" --rand "(a0+C).w=0-100" --value "(a0+10).w=FC00" --seed $((9150 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj61_TestCollision.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj61_TestCollision-a$i --delta --count 60 --rand "(a0+1C).b=7-8" --rand "(a0+20).b=0-1" \
     --rand d6.w=8-A --rand FFB034.w=6E-80 --rand FFB074.w=6E-80 --rand "(a0+26).b=0-FF" --rand FFB026.b=0-FF --rand FFB066.b=0-FF \
     --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 --rand FFB025.b=0-2:2 --rand FFB065.b=0-2:2 --seed $((9160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj61_TestCollision-b$i --delta --count 60 --value "(a0+1C).b=8" --value "(a0+20).b=1" \
     --rand d6.w=8-A --rand FFB034.w=6E-80 --rand FFB074.w=6E-80 --rand "(a0+26).b=0-4" --rand FFB026.b=F4-FF --rand FFB066.b=0-10 \
     --rand FFB000.b=0-9:9 --rand FFB040.b=0-10:10 --value FFB024.b=2 --value FFB064.b=2 --value FFB025.b=0 --value FFB065.b=0 \
     --seed $((9170 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj61_TestCollision-c$i --delta --count 40 --value "(a0+1C).b=8" --value "(a0+20).b=1" \
     --rand d6.w=8-A --rand FFB034.w=6E-80 --rand FFB074.w=6E-80 --rand "(a0+26).b=F6-FF" --rand FFB026.b=EC-FF --rand FFB066.b=0-10 \
     --value FFB024.b=2 --value FFB064.b=2 --value FFB025.b=0 --value FFB065.b=0 --seed $((9180 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj5A.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj5A-n$i --delta --count 16 --value "(a0+24).b=0" --rand FFDB95.b=0-1 --rand FFFE00.b=0-1 \
     --rand FFDB28.l=D1000-D2000:4 --seed $((9190 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-r$i --delta --count 40 --value "(a0+24).b=2" --rand FFDB0D.b=3-4 --rand "(a0+2A).b=0-6" \
     --rand "(a0+2C).w=0-9" --rand "(a0+30).w=0-70:E" --rand "(a0+1A).b=0-FF:FF" --rand "(a0+8).w=0-FF" --seed $((9200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-c$i --delta --count 40 --value "(a0+24).b=2" --value FFDB0D.b=4 --value "(a0+2C).w=9" \
     --rand "(a0+8).w=E8-E8" --rand FFFE00.b=0-1 --rand FFFE20.w=40-42 --rand FFFED0.w=40-42 --rand FFFE17.b=0-2 \
     --rand FFDB8C.w=80-84 --rand FFFF70.w=0-2 --rand FFDB93.b=0-33 --rand FFFFF8.b=0-80:80 --seed $((9210 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-f$i --delta --count 20 --value "(a0+24).b=4" --rand "(a0+2A).w=1-2" --rand "(a0+1A).b=10-15" \
     --rand "(a0+8).w=0-FF" --rand "(a0+C).w=0-DF" --seed $((9220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-h$i --delta --count 50 --value "(a0+24).b=6" --rand "(a0+2A).w=1-3" --rand "(a0+1A).b=14-15" \
     --rand "(a0+30).w=0-48:48" --rand "(a0+C).w=40-50" --rand "(a0+2E).b=0-FF:FF" --rand "(a0+2F).b=0-FF:FF" --rand FFFE00.b=0-1 \
     --rand FFFE16.w=0-703 --rand FFFF70.w=0-1 --seed $((9230 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-k$i --delta --count 40 --value "(a0+24).b=6" --value "(a0+2A).w=1" --value "(a0+1A).b=15" \
     --value "(a0+30).w=48" --value "(a0+2F).b=0" --rand FFFE00.b=0-1 --rand FFFE16.b=0-6 --rand FFFE17.b=1-3 --rand FFFF70.w=0-1 \
     --seed $((9240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-o$i --delta --count 30 --value "(a0+24).b=8" --value "(a0+14).w=8" --rand "(a0+26).b=0-FF" \
     --rand "(a0+8).w=0-108" --rand "(a0+C).w=0-DF" --seed $((9250 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-w$i --delta --count 8 --rand "(a0+24).b=A-C:2" --rand "(a0+2A).w=1-2" --seed $((9260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A-g$i --delta --count 60 --rand "(a0+24).b=E-14:2" --rand FFFE20.w=0-80 --rand FFFED0.w=0-80 \
     --rand FFDB8C.w=20-17F --rand FFFF70.w=0-2 --rand FFDBA0.b=0-1 --rand FFDBA2.w=9-C --rand FFDBA4.w=0-3 --rand FFDBA6.b=0-1 \
     --rand FFDBA7.b=0-0 --rand FFFE0F.b=0-F --seed $((9270 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj5F.*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj5F-a$i --delta --count 40 --rand "(a0+24).b=0-2:2" --rand "(a0+C).w=0-50" \
     --rand "(a0+12).w=0-400" --rand FFFE00.b=0-1 --seed $((9280 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5F-b$i --delta --count 40 --rand "(a0+24).b=4-A:2" --rand "(a0+2A).b=0-1" --rand "(a0+2B).b=0-1" \
     --rand "(a0+26).b=0-FF" --value "(a0+14).w=8" --rand "(a0+8).w=0-108" --rand "(a0+C).w=0-DF" --rand FFFE00.b=0-1 \
     --rand FFFE16.b=0-6 --rand FFFE17.b=0-2 --rand FFFF70.w=0-1 --seed $((9290 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSAllocateObjectAfterCurrent-a$i --delta --count 10 --rand a0.w=C000-CFC0:40 --seed $((9300 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSAllocateObjectAfterCurrent-b$i --delta --count 6 --rand a0.w=CEC0-CFC0:40 --rand FFCF00.b=0-5F:5F \
     --value FFCF40.b=5F --rand FFCF80.b=0-5F:5F --value FFCFC0.b=5F --seed $((9305 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSStartNewAct-a$i --delta --count 30 --rand FFFE16.b=0-6 --rand FFFE17.b=0-3 --rand FFFF70.w=0-1 \
     --rand d0.l=0-FFFFFFFF --seed $((9310 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A_PrintPhrase-a$i --delta --count 12 --rand d0.w=8-14:2 --value a0.l=FFFFB400 \
     --seed $((9315 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5A_CreateRingReqMessage-a$i --delta --count 16 --value a0.l=FFFFB400 --rand FFFE16.b=0-6 \
     --rand FFFE17.b=0-2 --rand FFFF70.w=0-1 --seed $((9320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSInitPalAndData-a$i --delta --count 24 --rand FFFE16.b=0-6 --rand FFFE00.b=0-1 \
     --seed $((9325 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSRainbowPaletteColors-a$i --delta --count 2 --rand d0.l=0-6:6 --seed $((9330 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj87.*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj87-a$i --delta --count 60 --rand "(a0+A).b=0-4:2" --rand FFFF70.w=0-2 --rand FFFE00.b=0-1 \
     --rand FFB03C.b=0-1 --rand FFB03D.b=0-9 --rand FFB03E.b=0-9 --rand FFB07C.b=0-1 --rand FFB07D.b=0-9 --rand FFB07E.b=0-9 \
     --seed $((9340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj87-b$i --delta --count 40 --rand "(a0+A).b=2-4:2" --rand FFFF70.w=0-2 --rand FFB03C.b=0-1 \
     --value FFB03D.b=0 --rand FFB03E.b=0-9 --rand FFB07C.b=0-1 --value FFB07D.b=0 --rand FFB07E.b=0-9 --seed $((9345 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj87-c$i --delta --count 30 --value "(a0+A).b=6" --rand FFDB93.b=0-33 --seed $((9350 + i)) > /dev/null
  i=$((i + 1))
done
for b in $(ls "$ST"/SSSetGeometryOffsets.*.nmds 2>/dev/null | awk 'NR % 50 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSSetGeometryOffsets-a$i --delta --count 60 --rand FFDB0D.b=3-4 --rand FFDB21.b=3-4 \
     --rand FFDB10.b=0-37 --rand FFDB0E.b=0-1 --seed $((9360 + i)) > /dev/null
  i=$((i + 1))
done

# Rings (Obj25, ObjDC, CollectRing), points (AddPoints, Obj7D), the results (Obj39, 3A, 6F), the
# signpost (Obj0D), Slicer (ObjA1 / A2), Clucker (ObjAE), the small platforms and blocks (Obj0B,
# 0C, 12, 3B, 31) and Green Hill's helix (Obj17), most of them from the monitors' states: every
# routine, counts at each limit, every player mode, the times' ends, a player near or not.
i=0
for b in $(ls "$ST"/CollectRing_1P.*.nmds "$ST"/AddPoints.*.nmds 2>/dev/null | awk 'NR % 24 == 1'); do
  for r in CollectRing CollectRing_Sonic CollectRing_1P CollectRing_Tails; do
    statefuzz "$b" --out "$FZ" --name $r-a$i --delta --count 30 --rand "(a0+3F).b=0-1" --rand FFFEF0.w=3E6-3E7 --rand FFFEF2.w=3E6-3E7 \
       --rand FFFE20.w=62-65 --rand FFFED0.w=62-65 --rand FFFE1B.b=0-7 --rand FFFEC7.b=0-7 --rand FFFFD8.w=0-1 \
       --seed $((9400 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name $r-b$i --delta --count 30 --rand "(a0+3F).b=0-1" --rand FFFE20.w=C6-C9 --rand FFFED0.w=C6-C9 \
       --rand FFFE1B.b=0-7 --rand FFFEC7.b=0-7 --rand FFFFD8.w=0-1 --seed $((9410 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name $r-c$i --delta --count 8 --rand "(a0+3F).b=0-1" --rand FFFE20.w=3E6-3E7 --rand FFFED0.w=3E6-3E7 \
       --rand FFFFD8.w=0-1 --seed $((9420 + i)) > /dev/null
  done
  for r in AddPoints AddPoints2; do
    statefuzz "$b" --out "$FZ" --name $r-a$i --delta --count 40 --rand d0.l=0-400 --rand FFFE26.l=0-F4240 --rand FFFED6.l=0-F4240 \
       --rand FFFFC0.l=0-F4240 --rand FFFFC4.l=0-F4240 --rand FFFFD8.w=0-1 --rand a3.l=FFFFB000-FFFFB040:40 \
       --seed $((9430 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name $r-b$i --delta --count 8 --rand d0.l=0-400 --rand FFFE26.l=F4000-F423F --rand FFFED6.l=F4000-F423F \
       --rand FFFFD8.w=0-1 --value a3.l=FFFFB040 --seed $((9435 + i)) > /dev/null
  done
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj34_MoveTowardsTargetPosition.*.nmds 2>/dev/null | awk 'NR % 200 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj34_MoveTowardsTargetPosition-a$i --delta --count 30 --rand "(a0+8).w=0-400:10" \
     --rand "(a0+30).w=0-400:10" --seed $((9440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj39-a$i --delta --count 40 --value "(a0+0).b=39" --rand "(a0+24).b=0-2:2" --rand "(a0+1A).b=0-1" \
     --rand FFF680.l=0-1 --rand "(a0+8).w=100-140:10" --seed $((9450 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj39-b$i --delta --count 60 --value "(a0+0).b=39" --value "(a0+24).b=4" --rand "(a0+1A).b=0-1" \
     --rand FFF605.b=0-10:10 --rand FFF607.b=0-20:20 --rand "(a0+1E).w=0-1" --rand FFFE1A.b=0-1 --rand FFFECC.b=0-1 \
     --rand FFFE18.b=0-1 --rand FFFFD8.w=0-1 --rand FFFF88.b=0-3 --rand "(a0+3F).b=0-1" --seed $((9460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj39-c$i --delta --count 30 --value "(a0+0).b=39" --value "(a0+24).b=4" --value "(a0+1A).b=0" \
     --value "(a0+1E).w=0" --value FFFE1A.b=0 --value FFFECC.b=0 --value FFFFD8.w=1 --rand FFFF88.b=0-3 --rand "(a0+3F).b=0-1" \
     --seed $((9465 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3A-a$i --delta --count 20 --value "(a0+0).b=3A" --value "(a0+24).b=0" --rand FFF680.l=0-1 \
     --rand FFB000.b=0-1 --rand FFB180.b=0-3A:3A --rand FFFF70.w=0-2 --rand FFFFF8.b=0-80:80 --rand FFFFD8.w=0-1 \
     --seed $((9470 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3A-b$i --delta --count 60 --value "(a0+0).b=3A" --rand "(a0+24).b=2-8:2" \
     --rand "(a0+8).w=100-120:10" --rand "(a0+30).w=100-120:10" --rand FFFF70.w=0-2 --rand FFFFF8.b=0-80:80 --rand FFFE10.b=0-10 \
     --rand FFFE11.b=0-2 --rand FFFF40.w=0-1 --seed $((9480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3A-c$i --delta --count 40 --value "(a0+0).b=3A" --rand "(a0+24).b=A-E:2" --rand "(a0+1E).w=1-2" \
     --rand FFF7D2.w=0-A:A --rand FFF7D4.w=0-A:A --rand FFFF92.w=0-A:A --rand FFFF8E.w=0-7D0:A --rand FFFE0F.b=0-7 \
     --seed $((9490 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3A-d$i --delta --count 8 --value "(a0+0).b=3A" --value "(a0+24).b=C" --value FFF7D2.w=0 \
     --value FFF7D4.w=0 --value FFFF92.w=0 --rand FFFF8E.w=3DE-3E8:A --rand FFFFD8.w=0-1 --seed $((9500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3A-e$i --delta --count 60 --value "(a0+0).b=3A" --rand "(a0+24).b=10-16:2" --rand "(a0+1E).w=0-1" \
     --rand FFFE10.b=0-10 --rand FFFE11.b=0-1 --rand FFFFD8.w=0-1 --rand "(a0+1B).b=0-1" --rand FFFE05.b=0-1F --rand FFFF40.w=0-1 \
     --seed $((9510 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6F-a$i --delta --count 16 --value "(a0+0).b=6F" --value "(a0+24).b=0" --rand FFF680.l=0-1 \
     --rand FFFFB0.b=0-1 --rand FFFFB1.b=6-7 --seed $((9520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6F-b$i --delta --count 90 --value "(a0+0).b=6F" --rand "(a0+24).b=2-18:2" --rand "(a0+8).w=100-120:20" \
     --rand "(a0+30).w=100-120:20" --rand FFFFB0.b=0-1 --rand FFFFB1.b=6-7 --rand FFFF70.w=0-2 --rand FFFFF8.b=0-80:80 \
     --rand FFFFB3.b=0-1 --rand FFFFB6.b=0-1 --rand FFB824.b=24-26:2 --rand FFF7D2.w=0-1 --rand FFF7D4.w=0-1 --rand FFFE0F.b=0-F \
     --seed $((9530 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6F-c$i --delta --count 90 --value "(a0+0).b=6F" --rand "(a0+24).b=1A-28:2" --rand FFF7D2.w=0-14:14 \
     --rand FFF7D4.w=0-1 --rand FFFF8E.w=0-A:A --rand FFFFB0.b=0-1 --rand FFFFB1.b=6-7 --rand FFFF70.w=0-2 --rand FFFF42.w=0-1 \
     --rand "(a0+1E).w=1-2" --rand FFFE0F.b=0-3 --seed $((9540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6F-t$i --delta --count 30 --value "(a0+0).b=6F" --rand "(a0+24).b=1E-28:A" --value FFF7D2.w=0 \
     --value FFF7D4.w=0 --value FFFF8E.w=0 --rand FFFFB0.b=0-1 --rand FFFFB1.b=6-7 --rand FFFF70.w=0-2 --rand FFFF42.w=0-1 \
     --seed $((9550 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6F-d$i --delta --count 60 --value "(a0+0).b=6F" --rand "(a0+24).b=2A-34:2" --rand "(a0+8).w=100-120:20" \
     --rand "(a0+30).w=100-120:20" --rand "(a0+32).w=100-120:20" --rand FFFE0F.b=0-F --seed $((9560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6F-e$i --delta --count 12 --value "(a0+0).b=6F" --value "(a0+24).b=32" --rand "(a0+8).w=1F0-240:10" \
     --rand "(a0+32).w=0-400:400" --seed $((9570 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 250 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj25-a$i --delta --count 40 --value "(a0+0).b=25" --rand "(a0+24).b=0-8:2" --value "(a0+1B).b=0" \
     --rand "(a0+1C).b=0-0" --rand "(a0+1E).b=0-1" --rand "(a0+3F).b=0-1" --rand FFFEA3.b=0-3 --rand "(a0+32).w=0-1FFF" \
     --rand FFFE20.w=62-65 --seed $((9580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjDC-a$i --delta --count 40 --value "(a0+0).b=DC" --rand "(a0+24).b=0-4:2" --value "(a0+1B).b=0" \
     --value "(a0+1C).b=0" --rand "(a0+1E).b=0-1" --rand "(a0+30).l=0-1FFFFFFF" --rand "(a0+34).l=0-7FFFFFF" --rand "(a0+38).w=0-1FFF" \
     --rand "(a0+3A).w=0-7FF" --rand "(a0+3C).w=1-2" --value "(a0+2A).l=FFFFCF80" --rand "(a0+3F).b=0-1" --seed $((9590 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7D-a$i --delta --count 50 --value "(a0+0).b=7D" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3" \
     --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FEE-1012 --rand FFB00C.w=2EE-312 --rand FFFE08.w=0-0 \
     --rand FFF7CD.b=0-1 --rand FFF7DA.w=C80-1000:80 --rand "(a0+30).w=0-1" --seed $((9600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7D-b$i --delta --count 12 --value "(a0+0).b=7D" --value "(a0+24).b=0" --rand "(a0+28).b=0-3" \
     --value "(a0+8).w=1000" --value "(a0+C).w=300" --value FFB008.w=1000 --value FFB00C.w=300 --rand FFFE08.w=0-1 --value FFF7CD.b=0 \
     --value FFF7DA.w=F80 --rand FFFE26.l=C000-C800 --seed $((9610 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0D-a$i --delta --count 24 --value "(a0+0).b=0D" --value "(a0+24).b=0" --rand FFFFD8.w=0-1 \
     --rand FFFE10.w=0-401 --rand FFFE11.b=0-1 --value "(a0+25).b=0" --value "(a0+1C).b=0" --value "(a0+1B).b=0" --rand FFFE1E.b=0-1 \
     --value "(a0+8).w=1000" --value FFF7DA.w=F80 --rand FFB008.w=FF0-1040 --value "(a0+1D).b=0" --seed $((9620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0D-b$i --delta --count 80 --value "(a0+0).b=0D" --value "(a0+24).b=2" --rand FFFFD8.w=0-1 \
     --value "(a0+25).b=0" --rand "(a0+36).b=0-4:4" --rand "(a0+1C).w=0-404:101" --rand "(a0+1B).b=0-0" --rand "(a0+1A).b=0-5" \
     --rand FFFFCA.b=0-5 --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 --value "(a0+8).w=1000" --value FFF7DA.w=F80 \
     --rand FFB008.w=FF0-1030 --rand FFB048.w=FF0-1030 --rand FFFEF8.b=B-D --seed $((9630 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0D-m$i --delta --count 12 --value "(a0+0).b=0D" --value "(a0+24).b=2" --rand FFFFD8.w=0-1 \
     --value "(a0+25).b=0" --value "(a0+36).b=0" --value "(a0+1C).w=0" --value "(a0+1B).b=0" --value FFFE1E.b=1 --rand FFFF70.w=0-2 \
     --value "(a0+8).w=1000" --value FFF7DA.w=F80 --rand FFB008.w=1000-101F --rand FFFEF8.b=B-D --seed $((9640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0D-c$i --delta --count 60 --value "(a0+0).b=0D" --value "(a0+24).b=2" --rand FFFFD8.w=0-1 \
     --rand "(a0+25).b=2-6:2" --rand "(a0+30).w=0-1" --rand "(a0+32).w=0-1" --rand "(a0+34).b=0-E:2" --rand "(a0+36).b=3-4" \
     --rand "(a0+1C).w=101-202:101" --value "(a0+1B).b=0" --value FFFE1E.b=0 --value FFFECA.b=0 --value "(a0+8).w=1000" \
     --value FFF7DA.w=F80 --rand FFFE1A.b=0-1 --rand FFFECC.b=0-1 --rand FFB022.b=0-2:2 --seed $((9650 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0D-e$i --delta --count 30 --value "(a0+0).b=0D" --value "(a0+24).b=2" --value FFFFD8.w=0 \
     --value "(a0+25).b=4" --rand "(a0+1C).w=303-404:101" --value "(a0+1B).b=0" --value FFFE1E.b=0 --value "(a0+8).w=1000" \
     --value FFF7DA.w=F80 --rand FFB000.b=0-1 --rand FFFE08.w=0-1 --rand FFB022.b=0-2:2 --rand FFFE23.w=0-93B --rand FFFE20.w=0-3E7 \
     --rand FFFF40.w=0-1 --rand FFFF70.w=0-2 --rand FFEECA.w=0-2000 --seed $((9660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0D-f$i --delta --count 6 --value "(a0+0).b=0D" --value "(a0+24).b=2" --value "(a0+25).b=6" \
     --rand "(a0+1C).w=303-404:101" --value "(a0+1B).b=0" --value FFFE1E.b=0 --value FFFECA.b=0 --value "(a0+8).w=1000" \
     --value FFF7DA.w=F80 --value FFFFD8.w=1 --value "(a0+30).w=0" --rand FFFE1A.b=0-0 --value FFFECC.b=0 --seed $((9670 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Load_EndOfAct-a$i --delta --count 30 --rand FFFE23.b=0-9 --rand FFFE24.b=0-3B --rand FFFE20.w=0-3E7 \
     --rand FFFF40.w=0-1 --rand FFFF70.w=0-2 --seed $((9680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA1-a$i --delta --count 60 --value "(a0+0).b=A1" --rand "(a0+24).b=0-8:2" --value "(a0+28).b=28" \
     --rand "(a0+2A).b=0-1" --rand "(a0+1).b=84-85" --rand "(a0+22).b=0-1" --rand "(a0+10).w=FFC0-FFC0" --value "(a0+1B).b=0" \
     --value "(a0+1C).w=0" --rand "(a0+1E).b=0-1" --rand "(a0+3E).b=C-D" --seed $((9690 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA1-b$i --delta --count 40 --value "(a0+0).b=A1" --value "(a0+24).b=2" --rand "(a0+1).b=84-85" \
     --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=F60-10A0 --rand FFB00C.w=2A0-360 --value "(a0+1B).b=0" \
     --value "(a0+1C).w=0" --rand "(a0+1E).b=0-1" --seed $((9700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjA2-a$i --delta --count 60 --value "(a0+0).b=A2" --rand "(a0+24).b=0-4:2" --value "(a0+28).b=2A" \
     --value "(a0+25).b=0" --rand "(a0+2A).w=0-3" --rand "(a0+1).b=4-84:80" --value "(a0+2C).w=CF80" --rand FFCF80.b=A0-A1 \
     --rand "(a0+10).w=FE00-FFFF" --rand "(a0+12).w=0-200" --value "(a0+1B).b=0" --value "(a0+1C).w=0" --rand "(a0+1E).b=0-1" \
     --rand FFB008.w=0-1FFF --rand FFB00C.w=0-7FF --seed $((9710 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjAE-a$i --delta --count 70 --value "(a0+0).b=AE" --rand "(a0+24).b=0-C:2" --value "(a0+28).b=48" \
     --rand "(a0+2A).b=0-1" --rand "(a0+1).b=4-5" --value "(a0+1C).w=0" --rand "(a0+1B).b=0-8" --value "(a0+1E).b=0" \
     --value "(a0+8).w=1000" --rand FFB008.w=F60-10A0 --seed $((9720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0B-a$i --delta --count 60 --value "(a0+0).b=B" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+30).w=0-1" --rand "(a0+36).b=0-F0:10" --rand FFFE0F.b=0-F0:10 --rand "(a0+1C).w=0-101:101" --rand "(a0+1B).b=0-4" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=0-1" --rand "(a0+22).b=0-18:8" --value "(a0+19).b=10" --rand FFB022.b=0-A:2 \
     --seed $((9730 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0B-b$i --delta --count 20 --value "(a0+0).b=B" --value "(a0+24).b=2" --value "(a0+36).b=20" \
     --value FFFE0F.b=0 --rand "(a0+1A).b=0-1" --rand "(a0+22).b=0-18:8" --value "(a0+19).b=10" --value "(a0+8).w=1000" \
     --value "(a0+C).w=300" --rand FFB008.w=FF0-1010 --rand FFB00C.w=2D8-2E8 --rand FFB012.w=0-200 --seed $((9740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0C-a$i --delta --count 60 --value "(a0+0).b=C" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+3A).w=0-7FF" --rand "(a0+3C).b=80-81" --rand "(a0+3D).b=0-1" --rand "(a0+3E).b=0-1" --rand "(a0+3F).b=0-F" \
     --value "(a0+19).b=10" --seed $((9750 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj0C-b$i --delta --count 30 --value "(a0+0).b=C" --value "(a0+24).b=2" --rand "(a0+3C).b=0-1" \
     --rand FFFE0E.w=0-400:400 --rand "(a0+3D).b=0-FF" --value "(a0+19).b=10" --rand "(a0+3A).w=0-7FF" --seed $((9760 + i)) > /dev/null
  for o in 12 3B 31; do
    statefuzz "$b" --out "$FZ" --name Obj$o-a$i --delta --count 30 --value "(a0+0).b=$o" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-2" \
       --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FD0-1030 --rand FFB00C.w=2D0-330 --rand FFF7DA.w=C80-1000:80 \
       --rand FFFE08.w=0-1 --rand FFFFD8.w=0-1 --seed $((9770 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj17-a$i --delta --count 20 --value "(a0+0).b=17" --rand "(a0+24).b=0-4:4" --rand "(a0+28).b=0-10" \
     --rand FFFEA1.b=0-7 --rand "(a0+3E).b=0-7" --value "(a0+8).w=1000" --rand FFF7DA.w=C80-1000:380 --seed $((9780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj17-b$i --delta --count 12 --value "(a0+0).b=17" --value "(a0+24).b=2" --rand "(a0+28).b=1-3" \
     --rand "(a0+29).b=40-7E" --rand "(a0+2A).b=40-7E" --rand FFFEA1.b=0-7 --value "(a0+8).w=1000" --rand FFF7DA.w=C80-1000:380 \
     --seed $((9790 + i)) > /dev/null
  i=$((i + 1))
done

# Hill Top's seesaw (Obj14), lava bubbles (20), breakable ground (2F) and rising ground (30), the
# platforms on chains (15) and Oil Ocean's sliding spikes (43), from the monitors' states: every
# routine and subtype, the players on them or not, rolling or not, at every place of the swing.
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 250 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj14-a$i --delta --count 50 --value "(a0+0).b=14" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-1" \
     --rand "(a0+22).b=0-19:8" --rand "(a0+1A).b=0-3" --rand "(a0+3A).b=0-2" --value "(a0+8).w=1000" --value "(a0+C).w=300" \
     --value "(a0+30).w=1000" --value "(a0+19).b=30" --rand FFB008.w=FD8-1028 --rand FFB048.w=FD8-1028 --rand FFB012.w=0-FFFF \
     --rand FFB052.w=0-FFFF --rand FFB00C.w=2C0-300 --seed $((9800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj14-s$i --delta --count 60 --value "(a0+0).b=14" --value "(a0+24).b=2" --rand "(a0+22).b=8-18:8" \
     --rand "(a0+1A).b=0-3" --rand "(a0+3A).b=0-2" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+30).w=1000" \
     --value "(a0+19).b=30" --rand FFB008.w=FF0-1010 --rand FFB048.w=FF0-1010 --seed $((9810 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj14-b$i --delta --count 60 --value "(a0+0).b=14" --rand "(a0+24).b=6-A:2" --rand "(a0+22).b=0-1" \
     --rand "(a0+3A).b=0-2" --value "(a0+3C).l=FFFFCF80" --rand FFCFBA.b=0-2 --rand FFCF9A.b=0-2 --rand FFCFA2.b=0-18:8 \
     --rand FFCFB8.w=900-B00:100 --value "(a0+30).w=1000" --rand "(a0+8).w=FD8-1028:50" --rand "(a0+C).w=2D0-320" --value "(a0+34).w=310" \
     --rand "(a0+12).w=0-FFFF" --rand "(a0+10).w=0-FFFF" --rand FFFE05.b=0-3 --seed $((9820 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj14-f$i --delta --count 60 --value "(a0+0).b=14" --value "(a0+24).b=A" --value "(a0+3C).l=FFFFCF80" \
     --rand FFCF9A.b=0-2 --rand FFCFA2.b=0-18:8 --value "(a0+30).w=1000" --rand "(a0+8).w=FD8-1028:50" --rand "(a0+C).w=2D0-320" \
     --value "(a0+34).w=310" --rand "(a0+12).w=0-800" --rand "(a0+10).w=FF00-FFFF" --seed $((9830 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj14-g$i --delta --count 16 --value "(a0+0).b=14" --value "(a0+24).b=A" --value "(a0+3C).l=FFFFCF80" \
     --rand FFCF9A.b=0-2 --value "(a0+30).w=1000" --value "(a0+8).w=1028" --rand "(a0+C).w=2D0-300" --value "(a0+34).w=310" \
     --rand "(a0+12).w=F800-FFFF" --seed $((9840 + i)) > /dev/null
  for s in 0 10 20 30 40 80; do                     # Obj15 by its subtype's digit
    statefuzz "$b" --out "$FZ" --name Obj15-i$i$s --delta --count 10 --value "(a0+0).b=15" --value "(a0+24).b=0" --value "(a0+1).b=4" \
       --rand "(a0+28).b=$(printf '%X-%X' $((0x$s + 1)) $((0x$s + 7)))" --rand FFFE10.b=B-F:4 --rand FFFE78.b=0-80 --rand "(a0+22).b=0-1" \
       --seed $((9850 + i)) > /dev/null
    [ $s = 80 ] && continue
    statefuzz "$b" --out "$FZ" --name Obj15-s$i$s --delta --count 24 --value "(a0+0).b=15" --rand "(a0+24).b=2-8:2" --value "(a0+1).b=4" \
       --value "(a0+28).b=$s" --rand FFFE78.b=3E-42 --rand "(a0+2E).b=3E-42" --rand "(a0+22).b=0-1" --value "(a0+30).l=FFFFCF80" \
       --rand FFCF8F.b=0-7 --value "(a0+38).w=300" --value "(a0+3A).w=1000" --rand FFF7DA.w=C80-1000:80 --value "(a0+19).b=20" \
       --value "(a0+16).b=10" --rand FFFFD8.w=0-1 --rand FFB008.w=FD8-1028 --seed $((9860 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj15-t$i --delta --count 60 --value "(a0+0).b=15" --value "(a0+24).b=2" --value "(a0+1).b=4" \
     --value "(a0+28).b=40" --rand "(a0+34).b=0-1" --rand "(a0+36).w=0-1" --rand "(a0+3D).b=0-1" --rand "(a0+3E).w=FE00-FE10:8" \
     --value "(a0+30).l=FFFFCF80" --value FFCF8F.b=5 --rand "(a0+26).w=0-FFFF" --value "(a0+38).w=300" --value "(a0+3A).w=1000" \
     --rand FFFE08.w=0-1 --rand FFB008.w=FD8-1028 --seed $((9870 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj15-u$i --delta --count 20 --value "(a0+0).b=15" --value "(a0+24).b=2" --value "(a0+1).b=4" \
     --value "(a0+28).b=40" --value "(a0+34).b=1" --value "(a0+36).w=0" --value "(a0+3D).b=1" --rand "(a0+3E).w=1F0-200:8" \
     --value "(a0+30).l=FFFFCF80" --value FFCF8F.b=5 --rand "(a0+26).w=0-FFFF" --value "(a0+38).w=300" --value "(a0+3A).w=1000" \
     --seed $((9880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj15-b$i --delta --count 40 --value "(a0+0).b=15" --value "(a0+24).b=6" --value "(a0+1).b=4" \
     --value "(a0+28).b=0" --rand FFFE78.b=0-1 --rand "(a0+22).b=0-19:8" --value "(a0+30).l=FFFFCF80" --value FFCF8F.b=5 \
     --value "(a0+38).w=300" --value "(a0+3A).w=1000" --value "(a0+19).b=20" --value "(a0+16).b=10" --rand FFFE10.b=B-F:4 \
     --rand FFB03D.b=7D-7E --rand FFB07D.b=7D-7E --rand FFB008.w=FF0-1010 --rand FFB00C.w=340-370 --seed $((9890 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj15-w$i --delta --count 60 --value "(a0+0).b=15" --rand "(a0+24).b=A-C:2" --value "(a0+1).b=4" \
     --rand "(a0+22).b=0-2:2" --rand "(a0+C).w=700-730" --rand "(a0+38).w=700-730" --value FFF648.w=718 --rand "(a0+10).w=0-200:100" \
     --rand "(a0+12).w=0-400" --value "(a0+19).b=20" --value "(a0+16).b=10" --rand FFFE74.b=0-FF --seed $((9900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj15-x$i --delta --count 20 --value "(a0+0).b=15" --value "(a0+24).b=C" --value "(a0+1).b=4" \
     --value "(a0+22).b=0" --value "(a0+10).w=100" --value "(a0+19).b=20" --value "(a0+16).b=10" --rand "(a0+8).w=0-1FFF" \
     --rand "(a0+38).w=0-7FF" --seed $((9910 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj15-c$i --delta --count 2 --value "(a0+0).b=15" --value "(a0+1).b=44" --seed $((9915 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj20-a$i --delta --count 60 --value "(a0+0).b=20" --rand "(a0+24).b=0-C:2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+1E).b=0-5" --rand "(a0+1C).w=0-202:101" --value "(a0+1B).b=0" --rand "(a0+32).w=0-1" --rand "(a0+36).b=0-3" \
     --rand "(a0+12).w=F800-FFFF" --rand "(a0+10).w=0-FFFF" --rand "(a0+1A).b=0-1" --seed $((9920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj20-b$i --delta --count 60 --value "(a0+0).b=20" --value "(a0+24).b=8" --value "(a0+1E).b=1" \
     --rand "(a0+12).w=0-800" --rand "(a0+C).w=0-7FF" --value "(a0+16).b=8" --value "(a0+17).b=8" --seed $((9930 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj20-c$i --delta --count 20 --value "(a0+0).b=20" --value "(a0+24).b=4" --value "(a0+1E).b=5" \
     --value "(a0+1C).w=101" --rand "(a0+1B).b=0-1" --rand "(a0+10).w=F800-FFFF" --seed $((9935 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj20-d$i --delta --count 20 --value "(a0+0).b=20" --value "(a0+24).b=A" --value "(a0+1E).b=1" \
     --value "(a0+1C).w=202" --value "(a0+1B).b=0" --value "(a0+32).w=0" --rand "(a0+36).b=1-3" --rand "(a0+10).w=0-FFFF" \
     --seed $((9940 + i)) > /dev/null
  for q in 8 10 18; do                              # Obj2F stood on by Sonic, by Tails, by both
    statefuzz "$b" --out "$FZ" --name Obj2F-a$i$q --delta --count 40 --value "(a0+0).b=2F" --value "(a0+24).b=2" --value "(a0+22).b=$q" \
       --rand "(a0+28).b=0-80:80" --rand "(a0+1A).b=0-8" --value "(a0+19).b=10" --value "(a0+16).b=20" --value "(a0+4).l=236FA" \
       --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB01C.b=1-2 --rand FFB05C.b=1-2 --rand FFB03E.b=C-E:2 --rand FFB07E.b=C-E:2 \
       --rand FFB008.w=FF8-1008 --rand FFB048.w=FF8-1008 --rand FFF7D0.w=0-20:2 --seed $((9950 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj2F-b$i --delta --count 24 --value "(a0+0).b=2F" --rand "(a0+24).b=0-4:4" --rand "(a0+28).b=0-8:2" \
     --rand "(a0+1).b=4-84:80" --rand "(a0+22).b=0-1" --seed $((9960 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj30-a$i --delta --count 60 --value "(a0+0).b=30" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-8:2" \
     --rand FFEE04.w=37F-380 --rand "(a0+22).b=0-18:8" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+32).w=300" \
     --value "(a0+30).w=1000" --rand FFEEE4.w=0-10 --rand FFEEBC.b=0-1 --rand FFB008.w=F20-10E0 --rand FFB00C.w=260-3A0 \
     --rand "(a0+23).b=0-1" --value "(a0+19).b=C0" --seed $((9970 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj43-a$i --delta --count 60 --value "(a0+0).b=43" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-6:6" \
     --value "(a0+3C).l=FFFFCF80" --value "(a0+8).w=1000" --rand "(a0+32).w=FFE-1001" --rand "(a0+34).w=FFF-1003" --rand "(a0+36).b=0-1" \
     --rand FFCF88.w=FD0-FD0 --rand FFF7DA.w=C80-1000:80 --rand "(a0+23).b=0-1" --seed $((9980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj43-b$i --delta --count 12 --value "(a0+0).b=43" --value "(a0+24).b=4" --value "(a0+3C).l=FFFFCF80" \
     --value "(a0+8).w=1000" --value "(a0+32).w=F00" --value "(a0+34).w=1100" --rand "(a0+36).b=0-1" --rand FFCFB6.b=0-1 \
     --rand FFCF88.w=FCE-FD2 --seed $((9990 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj14-i$i --delta --count 8 --value "(a0+0).b=14" --value "(a0+24).b=0" --rand "(a0+28).b=0-1" \
     --value "(a0+22).b=1" --value "(a0+1A).b=0" --seed $((10000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj14-m$i --delta --count 16 --value "(a0+0).b=14" --value "(a0+24).b=A" --value "(a0+3C).l=FFFFCF80" \
     --value "(a0+30).w=1000" --value "(a0+8).w=1028" --rand FFB008.w=F00-1100 --rand FFFE05.b=0-3 --value "(a0+C).w=280" \
     --value "(a0+34).w=310" --value "(a0+12).w=100" --seed $((10010 + i)) > /dev/null
  for f in 0 1; do                                  # stood on where the swing is level
    statefuzz "$b" --out "$FZ" --name Obj15-k$i$f --delta --count 24 --value "(a0+0).b=15" --value "(a0+2E).b=40" --value "(a0+24).b=6" --value "(a0+1).b=4" \
       --value "(a0+28).b=0" --value FFFE78.b=0 --rand "(a0+22).b=$((8 + f))-1$((8 + f)):8" --value "(a0+30).l=FFFFCF80" --value FFCF8F.b=5 \
       --value "(a0+38).w=300" --value "(a0+3A).w=1000" --value "(a0+19).b=20" --value "(a0+16).b=10" --rand FFFE10.b=B-F:4 \
       --rand FFB03D.b=7D-7E --rand FFB07D.b=7D-7E --rand "FFB008.w=$([ $f = 0 ] && echo 1040-1068 || echo F98-FC0)" \
       --rand "FFB048.w=$([ $f = 0 ] && echo 1040-1068 || echo F98-FC0)" --value FFB022.b=8 --value FFB062.b=8 \
       --seed $((10020 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj30-t$i --delta --count 40 --value "(a0+0).b=30" --value "(a0+24).b=2" --rand "(a0+28).b=4-6:2" \
     --rand "(a0+22).b=8-18:8" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+32).w=300" --value FFEEE4.w=0 \
     --rand FFB008.w=F40-10C0 --rand FFB048.w=F40-10C0 --rand FFB00C.w=270-290 --rand FFB04C.w=270-290 --value FFB022.b=8 \
     --value FFB062.b=8 --value "(a0+19).b=C0" --seed $((10030 + i)) > /dev/null
  for q in "FFB022.b=8 --value FFB062.b=2 --sweep FFB03D.b" "FFB062.b=8 --value FFB022.b=2 --sweep FFB07D.b"; do
    statefuzz "$b" --out "$FZ" --name Obj15-n$i${q:4:1} --delta --value "(a0+0).b=15" --value "(a0+2E).b=40" --value "(a0+24).b=6" \
       --value "(a0+1).b=4" --value "(a0+28).b=0" --value FFFE78.b=0 --value "(a0+22).b=18" --value "(a0+30).l=FFFFCF80" \
       --value FFCF8F.b=5 --value "(a0+38).w=300" --value "(a0+3A).w=1000" --rand "(a0+19).b=20-20" --rand "(a0+16).b=10-10" \
       --value FFB008.w=1058 --value FFB048.w=1058 --value $q=10-2F --seed $((10040 + i)) > /dev/null
  done
  i=$((i + 1))
done

# Oil Ocean's pushed springs (Obj45), ball (46), launchers (3D, 48), Metropolis' yellow walls (66),
# spikes (68, 6D) and nuts (69), from the monitors' states: every routine and subtype, the players
# on them, at their sides, in them.
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 250 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj45-a$i --delta --count 30 --value "(a0+0).b=45" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-1F" \
     --rand "(a0+22).b=0-18:8" --rand "(a0+32).b=0-9" --seed $((10100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj45-v$i --delta --count 60 --value "(a0+0).b=45" --value "(a0+24).b=2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=8-18:8" --rand "(a0+32).b=8-9" --rand "(a0+30).w=F000-F600:600" --rand FFB022.b=0-F --rand FFB062.b=0-F \
     --seed $((10110 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj45-h$i --delta --count 160 --value "(a0+0).b=45" --value "(a0+24).b=4" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-1" --value "(a0+C).w=300" --value "(a0+34).w=1000" --rand "(a0+8).w=FEE-1012:4" \
     --rand FFB008.w=FD8-1030 --rand FFB048.w=FD8-1030 --value FFB00C.w=300 --value FFB04C.w=300 --rand FFB022.b=0-1 --rand FFB062.b=0-1 \
     --rand FFB010.w=FF00-FFFF --rand FFB014.w=FF80-FFFF --rand FFB054.w=0-1 --rand FFB050.w=0-100 --seed $((10120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj45-l$i --delta --count 80 --value "(a0+0).b=45" --value "(a0+24).b=4" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=20-61:20" --value "(a0+C).w=300" --value "(a0+34).w=1000" --rand "(a0+8).w=FEE-1012" --rand "(a0+1A).b=A-1C" \
     --value FFB008.w=1100 --value FFB048.w=1100 --rand FFB022.b=0-F --rand FFB062.b=0-F --seed $((10130 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj45-m$i --delta --count 80 --value "(a0+0).b=45" --value "(a0+24).b=4" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=21-61:20" --value "(a0+C).w=300" --value "(a0+34).w=1000" --rand "(a0+8).w=FEE-1012" --rand "(a0+1A).b=A-1C" \
     --value FFB008.w=1100 --value FFB048.w=1100 --rand FFB022.b=0-F --rand FFB062.b=0-F --seed $((10140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj46-a$i --delta --count 80 --value "(a0+0).b=46" --rand "(a0+24).b=0-6:2" --rand "(a0+28).b=0-F0:10" \
     --rand "(a0+23).b=0-1" --rand FFFC03.b=0-1 --rand FFF607.b=0-40:40 --rand FFF7E0.b=0-1 --rand FFF7E1.b=0-1 --rand "(a0+22).b=0-3" \
     --rand "(a0+30).b=0-1" --rand "(a0+1A).b=0-4" --rand "(a0+1E).b=0-1" --rand "(a0+1F).b=1-3" --rand "(a0+14).w=E000-FFFF" \
     --rand "(a0+12).w=FC00-FFFF" --seed $((10150 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj46-r$i --delta --count 80 --value "(a0+0).b=46" --value "(a0+24).b=4" --rand "(a0+22).b=0-3" \
     --rand "(a0+23).b=0-1" --rand "(a0+1A).b=0-1" --rand "(a0+1E).b=0-1" --rand "(a0+1F).b=1-3" --rand "(a0+14).w=0-A00" \
     --rand "(a0+12).w=0-800" --rand "(a0+C).w=0-7FF" --rand "(a0+10).w=FF00-FFFF" --value "(a0+16).b=F" --value "(a0+17).b=F" \
     --seed $((10160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj46-q$i --delta --count 20 --value "(a0+0).b=46" --value "(a0+24).b=4" --rand "(a0+22).b=0-1" \
     --rand "(a0+C).w=FFFC-FFFF" --rand "(a0+1A).b=0-1" --value "(a0+16).b=F" --seed $((10165 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj66-a$i --delta --count 160 --value "(a0+0).b=66" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FE8-1018 --rand FFB048.w=FE8-1018 \
     --rand FFB00C.w=2C0-340 --rand FFB04C.w=2C0-340 --rand FFB022.b=2-7 --rand FFB062.b=2-7 --rand FFB024.b=2-4:2 \
     --rand FFF7DA.w=C80-1000:80 --value "(a0+16).b=40" --seed $((10170 + i)) > /dev/null
  for q in 8 10 18; do                              # Obj3D stood on by Sonic, by Tails, by both
    statefuzz "$b" --out "$FZ" --name Obj3D-a$i$q --delta --count 30 --value "(a0+0).b=3D" --value "(a0+24).b=2" --value "(a0+22).b=$q" \
       --rand "(a0+28).b=0-1" --value "(a0+4).l=250BA" --rand "(a0+1A).b=0-2:2" --value "(a0+8).w=1000" --value "(a0+C).w=300" \
       --rand FFB01C.b=1-2 --rand FFB05C.b=1-2 --rand FFB012.w=0-FFFF --rand FFB052.w=0-FFFF --rand FFB008.w=FF8-1008 --rand FFB048.w=FF8-1008 \
       --value FFB022.b=8 --value FFB062.b=8 --seed $((10180 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj3D-b$i --delta --count 24 --value "(a0+0).b=3D" --rand "(a0+24).b=0-4:4" --rand "(a0+28).b=0-1" \
     --rand "(a0+1).b=4-84:80" --seed $((10190 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3D-l$i --delta --count 80 --value "(a0+0).b=3D" --value "(a0+24).b=6" --rand "(a0+28).b=0-1" \
     --rand "(a0+2C).b=0-2:2" --rand "(a0+36).b=0-2:2" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FEE-1012 \
     --rand FFB048.w=FEE-1012 --rand FFB00C.w=2EE-312 --rand FFB04C.w=2EE-312 --rand FFB001.b=4-84:80 --rand FFB041.b=4-84:80 \
     --rand FFF708.w=0-4:4 --rand FFB010.w=0-FFFF --rand FFB012.w=0-FFFF --seed $((10200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj48-a$i --delta --count 60 --value "(a0+0).b=48" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3" \
     --rand "(a0+22).b=0-1" --value "(a0+2C).b=0" --value "(a0+36).b=0" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FEE-1012 \
     --rand FFB048.w=FEE-1012 --rand FFB00C.w=2EE-312 --rand FFB04C.w=2EE-312 --rand FFF708.w=0-4:4 --rand FFB022.b=0-8:8 --rand FFB062.b=0-8:8 \
     --rand FFB03D.b=10-2F --rand FFB07D.b=10-2F --seed $((10210 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj48-c$i --delta --count 12 --value "(a0+0).b=48" --value "(a0+24).b=2" --value "(a0+2C).b=0" \
     --value "(a0+36).b=0" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value FFB008.w=1000 --value FFB00C.w=300 --rand FFB024.b=2-8:2 \
     --rand FFFE08.w=0-1 --seed $((10215 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj48-b$i --delta --count 160 --value "(a0+0).b=48" --value "(a0+24).b=2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-1" --rand "(a0+2C).b=0-6:2" --rand "(a0+36).b=0-6:2" --rand "(a0+1A).b=0-7" --rand "(a0+3E).b=0-1" \
     --rand "(a0+1E).w=0-1" --rand "(a0+3C).w=0-1" --rand FFB001.b=4-84:80 --rand FFB041.b=4-84:80 --rand FFB010.w=0-FFFF \
     --rand FFB012.w=0-FFFF --seed $((10220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj68-a$i --delta --count 60 --value "(a0+0).b=68" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-3" \
     --rand "(a0+38).w=0-1" --rand "(a0+36).w=0-1" --rand "(a0+34).w=0-2000:800" --rand "(a0+25).b=0-3" --rand FFFE04.w=0-FFC0:40 \
     --rand "(a0+1).b=4-84:80" --value "(a0+30).w=1000" --value "(a0+32).w=300" --rand FFF7DA.w=C80-1000:80 --seed $((10230 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj68-b$i --delta --count 60 --value "(a0+0).b=68" --value "(a0+24).b=4" --rand "(a0+38).w=0-1" \
     --rand "(a0+36).w=0-1" --rand "(a0+34).w=0-2000" --rand "(a0+25).b=0-3" --rand FFFE05.b=0-FF --seed $((10240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6D-a$i --delta --count 80 --value "(a0+0).b=6D" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3" \
     --rand "(a0+38).w=0-1" --rand "(a0+36).w=0-1" --rand "(a0+3A).w=0-1" --rand "(a0+34).w=0-2000:400" --rand FFFE05.b=0-83 \
     --value "(a0+30).w=1000" --value "(a0+32).w=300" --rand FFF7DA.w=C80-1000:80 --seed $((10250 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6D-b$i --delta --count 40 --value "(a0+0).b=6D" --value "(a0+24).b=2" --value "(a0+38).w=0" \
     --rand "(a0+36).w=0-1" --value "(a0+3A).w=0" --rand "(a0+34).w=0-2000:400" --seed $((10260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj69-a$i --delta --count 160 --value "(a0+0).b=69" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-18:8" --rand "(a0+38).b=0-4:2" --rand "(a0+39).b=0-1" --rand "(a0+3C).b=0-4:2" --rand "(a0+3D).b=0-1" \
     --value "(a0+8).w=1000" --rand FFB008.w=FF0-1010 --rand FFB048.w=FF0-1010 --rand "(a0+34).w=FE00-FFFF" --value "(a0+32).w=300" \
     --rand "(a0+36).w=0-60:8" --rand "(a0+C).w=2F0-310" --value "(a0+16).b=B" --seed $((10270 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj69-b$i --delta --count 40 --value "(a0+0).b=69" --rand "(a0+24).b=4-6:2" --rand "(a0+C).w=0-7FF" \
     --rand "(a0+12).w=0-1000" --value "(a0+16).b=B" --value "(a0+19).b=20" --seed $((10280 + i)) > /dev/null
  for f in 0 1; do                                  # just at its side
    statefuzz "$b" --out "$FZ" --name Obj45-e$i$f --delta --count 20 --value "(a0+0).b=45" --value "(a0+24).b=4" --value "(a0+28).b=10" \
       --value "(a0+22).b=$f" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+34).w=1000" --value FFB00C.w=300 \
       --rand "FFB008.w=$([ $f = 0 ] && echo 101E-1020 || echo FE0-FE2)" --value FFB022.b=$((1 - f)) --rand FFB014.w=FFFE-FFFF --seed $((10290 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj45-f$i$f --delta --count 20 --value "(a0+0).b=45" --value "(a0+24).b=4" --value "(a0+28).b=10" \
       --value "(a0+22).b=$f" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+34).w=1000" --value FFB00C.w=300 \
       --rand "FFB008.w=$([ $f = 0 ] && echo 101E-1020 || echo FE0-FE2)" --value FFB022.b=$((1 - f)) --rand FFB014.w=0-1 --seed $((10300 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj6D-c$i --delta --count 20 --value "(a0+0).b=6D" --value "(a0+24).b=2" --value "(a0+38).w=1" \
     --rand "(a0+36).w=0-1" --value "(a0+3A).w=0" --rand "(a0+34).w=0-2000:400" --rand "(a0+28).b=0-1" --rand FFFE05.b=0-1 \
     --seed $((10310 + i)) > /dev/null
  i=$((i + 1))
done

# Metropolis', Chemical Plant's and Mystic Cave's platforms (Obj6A, 6B, 6C, 6E, 70, 7A), stairs
# (78), drawbridges (77), spikes and maces (73, 75, 76), vines and hooks (80), from the
# monitors' states; the star posts (79) from theirs and the monitors'.
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 250 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj6A-a$i --delta --count 60 --value "(a0+0).b=6A" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-18:6" \
     --rand FFFE10.b=B-D:2 --rand "(a0+22).b=0-1" --value "(a0+2C).l=27CF4" --rand "(a0+36).w=0-100:100" --rand "(a0+34).w=1-2" \
     --rand "(a0+38).b=0-12:6" --rand "(a0+1).b=4-84:80" --rand FFF7DA.w=0-1000:80 --rand "(a0+32).w=0-1FFF" --seed $((10400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6A-b$i --delta --count 60 --value "(a0+0).b=6A" --value "(a0+24).b=2" --value "(a0+2C).l=27CDC" \
     --value "(a0+36).w=0" --rand "(a0+3C).b=0-18:8" --rand "(a0+22).b=0-18:8" --rand "(a0+1).b=4-84:80" --value "(a0+16).b=C" \
     --value "(a0+19).b=20" --seed $((10410 + i)) > /dev/null
  for q in 0 1; do
    statefuzz "$b" --out "$FZ" --name Obj6B-a$i$q --delta --count 30 --value "(a0+0).b=6B" --value "(a0+24).b=0" --rand "(a0+28).b=${q}0-${q}B" \
       --rand FFFE10.b=5-D:8 --rand "(a0+22).b=0-1" --rand FFFE8A.w=FFFF-FFFF --rand FFFE8E.w=0-0 --rand FFFE92.w=8000-8001 \
       --rand FFFE68.b=0-40 --rand FFFE7C.b=0-80 --seed $((10420 + i + 5 * q)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj6B-b$i --delta --count 160 --value "(a0+0).b=6B" --value "(a0+24).b=2" --rand "(a0+28).b=0-B" \
     --rand "(a0+22).b=0-19:8" --rand "(a0+2E).b=0-3" --rand FFFE8A.w=0-1 --rand FFFE8E.w=0-1 --rand FFFE92.w=0-1 --rand FFFE96.w=0-1 \
     --rand FFFE68.w=0-3FFF --rand FFFE7C.w=0-7FFF --rand FFFE88.b=0-20 --rand FFFE8C.b=0-60 --rand FFFE90.b=0-A0 --rand FFFE94.b=0-E0 \
     --value "(a0+30).w=300" --value "(a0+34).w=1000" --rand "(a0+12).w=0-2A8:2A8" --rand "(a0+38).b=0-8:8" --value "(a0+16).b=C" \
     --value "(a0+19).b=20" --rand "(a0+1).b=4-84:80" --seed $((10430 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6B-c$i --delta --count 40 --value "(a0+0).b=6B" --value "(a0+24).b=2" --rand "(a0+28).b=0-7" \
     --rand "(a0+22).b=1-19:8" --rand FFFE60.b=0-FF --rand FFFE68.b=0-40 --rand FFFE7C.b=0-80 --value "(a0+30).w=300" \
     --value "(a0+34).w=1000" --rand "(a0+12).w=FFF0-FFF8:8" --value "(a0+38).b=8" --rand "(a0+C).w=0-7FF" --seed $((10440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6E-a$i --delta --count 80 --value "(a0+0).b=6E" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-3F" \
     --rand FFFE80.b=0-70 --rand FFFE84.b=0-70 --value "(a0+30).w=300" --value "(a0+34).w=1000" --rand FFF7DA.w=C80-1000:80 \
     --rand "(a0+23).b=0-1" --seed $((10450 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj70-a$i --delta --count 160 --value "(a0+0).b=70" --rand "(a0+24).b=0-2:2" --rand "(a0+22).b=0-1" \
     --rand FFFE05.b=0-F8:8 --rand "(a0+36).w=0-48:18" --rand "(a0+34).w=0-15:3" --rand "(a0+1A).b=0-1F" --value "(a0+32).w=1000" \
     --value "(a0+30).w=300" --rand FFF7DA.w=C80-1000:80 --seed $((10460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6C-a$i --delta --count 40 --value "(a0+0).b=6C" --value "(a0+24).b=0" --rand "(a0+28).b=0-29:4" \
     --rand "(a0+22).b=0-1" --seed $((10470 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj6C-c$i --delta --count 6 --value "(a0+0).b=6C" --value "(a0+24).b=0" --rand "(a0+28).b=80-82" \
     --seed $((10475 + i)) > /dev/null
  j=0; for p in 2825A 28284 282AE; do
    statefuzz "$b" --out "$FZ" --name Obj6C-b$i$j --delta --count 40 --value "(a0+0).b=6C" --value "(a0+24).b=2" --value "(a0+3C).l=$p" \
       --rand "(a0+38).b=0-24:4" --value "(a0+39).b=28" --rand "(a0+3A).b=4-FC:F8" --value "(a0+30).w=1000" --value "(a0+32).w=300" \
       --rand "(a0+8).w=FC0-1120:20" --value "(a0+C).w=300" --rand "(a0+34).w=1000-1020:20" --rand "(a0+36).w=300-301" \
       --rand FFF7DA.w=C80-1000:80 --value "(a0+19).b=10" --seed $((10480 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj6C-d$i$j --delta --count 24 --value "(a0+0).b=6C" --value "(a0+24).b=2" --value "(a0+3C).l=$p" \
       --rand "(a0+38).b=0-24:4" --value "(a0+39).b=28" --rand "(a0+3A).b=4-FC:F8" --value "(a0+30).w=1000" --value "(a0+32).w=300" \
       --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+34).w=1000" --value "(a0+36).w=300" --value "(a0+19).b=10" \
       --seed $((10490 + i)) > /dev/null
    j=$((j + 1))
  done
  statefuzz "$b" --out "$FZ" --name Obj73-a$i --delta --count 60 --value "(a0+0).b=73" --rand "(a0+24).b=0-4:4" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-3" --rand "(a0+36).w=FE0-1020" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FE0-1020 \
     --rand FFB00C.w=2E0-320 --rand FFF7DA.w=C80-1000:80 --seed $((10500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj73-b$i --delta --count 60 --value "(a0+0).b=73" --value "(a0+24).b=2" --rand "(a0+29).b=0-3" \
     --rand "(a0+2A).b=10-2F" --rand "(a0+2B).b=30-3F" --rand "(a0+2C).b=40-4F" --rand "(a0+2D).b=50-5F" --rand "(a0+3C).b=0-70:10" \
     --value "(a0+38).w=300" --value "(a0+3A).w=1000" --rand "(a0+3E).w=FC00-FFFF" --rand "(a0+26).w=0-FFFF" --rand FFF7DA.w=C80-1000:80 \
     --seed $((10510 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj75-a$i --delta --count 40 --value "(a0+0).b=75" --rand "(a0+24).b=0-4:4" --rand "(a0+28).b=1-F" \
     --rand "(a0+22).b=0-3" --value "(a0+1).b=4" --seed $((10520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj75-b$i --delta --count 60 --value "(a0+0).b=75" --value "(a0+24).b=2" --value "(a0+1).b=4" \
     --value "(a0+3C).l=FFFFCF80" --rand FFCF8F.b=0-6 --value "(a0+30).w=1000" --value "(a0+32).w=300" --rand "(a0+34).w=FC00-FFFF" \
     --rand "(a0+26).w=0-FFFF" --rand FFF7DA.w=C80-1000:80 --rand FFFFD8.w=0-1 --seed $((10530 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj75-c$i --delta --count 2 --value "(a0+0).b=75" --value "(a0+1).b=44" --seed $((10535 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj75-d$i --delta --count 8 --value "(a0+0).b=75" --value "(a0+24).b=0" --value "(a0+1).b=4" \
     --value "(a0+28).b=F" --rand "(a0+22).b=0-3" --seed $((10537 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj76-a$i --delta --count 160 --value "(a0+0).b=76" --rand "(a0+24).b=0-2:2" --value "(a0+28).b=0" \
     --rand "(a0+29).b=0-FF" --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=F20-10E0 \
     --rand FFB048.w=F20-10E0 --rand FFB00C.w=2E8-318 --rand FFB04C.w=2E8-318 --rand FFB022.b=0-2 --rand FFB062.b=0-2 \
     --value "(a0+19).b=40" --value "(a0+16).b=10" --rand "(a0+1).b=4-84:80" --seed $((10540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj76-b$i --delta --count 160 --value "(a0+0).b=76" --value "(a0+24).b=2" --value "(a0+28).b=2" \
     --rand "(a0+36).w=0-2" --rand "(a0+22).b=0-1" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FB0-1050 \
     --rand FFB048.w=FB0-1050 --rand FFB00C.w=2E8-318 --rand FFB04C.w=2E8-318 --rand FFB02B.b=0-2 --rand FFB06B.b=0-2 \
     --value "(a0+19).b=40" --value "(a0+16).b=10" --value "(a0+1).b=84" --rand FFB010.w=FF00-FFFF --rand FFB022.b=0-2:2 \
     --seed $((10550 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj77-a$i --delta --count 80 --value "(a0+0).b=77" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3" \
     --rand FFF7E0.b=0-1 --rand FFF7E1.b=0-1 --rand FFF7E2.b=0-1 --rand "(a0+34).b=0-1" --rand "(a0+1C).w=0-101" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1B).b=0-4" --rand "(a0+1A).b=0-1" --rand "(a0+22).b=0-18:8" --rand "(a0+1).b=4-84:80" --seed $((10560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj78-a$i --delta --count 160 --value "(a0+0).b=78" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-7" \
     --rand "(a0+22).b=0-1" --rand "(a0+2C).w=0-3" --rand "(a0+2E).b=0-3C:4" --rand "(a0+2F).b=34-3A:2" --value "(a0+3C).l=FFFFCF80" \
     --rand "(a0+34).w=7E-80" --rand FFCFB4.w=0-80 --rand FFCFB6.w=0-80 --rand FFCFB8.w=0-80 --rand FFCFBA.w=0-80 --value "(a0+32).w=300" \
     --value "(a0+30).w=1000" --value "(a0+19).b=10" --seed $((10570 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj78-b$i --delta --count 60 --value "(a0+0).b=78" --value "(a0+24).b=2" --rand "(a0+28).b=2-7" \
     --rand "(a0+2C).w=1-3C" --value "(a0+2E).b=0" --rand "(a0+2F).b=34-3A:2" --value "(a0+3C).l=FFFFCF80" --rand "(a0+34).w=FF80-FF82" \
     --value "(a0+32).w=300" --value "(a0+30).w=1000" --value "(a0+19).b=10" --seed $((10580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7A-a$i --delta --count 80 --value "(a0+0).b=7A" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-12:6" \
     --value "(a0+3C).l=FFFFCF80" --value "(a0+8).w=1000" --rand "(a0+32).w=FFE-1001" --rand "(a0+34).w=FFF-1003" --rand "(a0+36).b=0-1" \
     --rand FFF7DA.w=C80-1000:80 --rand "(a0+23).b=0-1" --rand FFFFD8.w=0-3 --rand FFFE10.b=B-D:2 --seed $((10590 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7A-b$i --delta --count 20 --value "(a0+0).b=7A" --value "(a0+24).b=2" --value "(a0+3C).l=FFFFCF80" \
     --value "(a0+8).w=1000" --value "(a0+32).w=F00" --value "(a0+34).w=1100" --rand "(a0+36).b=0-1" --rand FFF7DA.w=0-0 \
     --rand "(a0+23).b=0-1" --value FFFFD8.w=0 --seed $((10600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj7A-c$i --delta --count 12 --value "(a0+0).b=7A" --value "(a0+24).b=4" --value "(a0+3C).l=FFFFCF80" \
     --value "(a0+8).w=1000" --value "(a0+32).w=F00" --value "(a0+34).w=1100" --rand "(a0+36).b=0-1" --rand FFCFB6.b=0-1 \
     --rand FFCF88.w=FCE-FD2 --seed $((10610 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj80-a$i --delta --count 60 --value "(a0+0).b=80" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-FF" \
     --rand FFFE10.b=6-B:5 --rand "(a0+30).b=0-1" --rand "(a0+31).b=0-1" --value "(a0+2E).w=B0" --rand "(a0+38).w=0-B0:B0" \
     --rand "(a0+36).b=0-1" --value "(a0+3A).w=2" --value "(a0+3C).w=300" --rand "(a0+34).b=0-1" --seed $((10620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj80-b$i --delta --count 80 --value "(a0+0).b=80" --value "(a0+24).b=2" --rand "(a0+28).b=0-FF" \
     --rand "(a0+30).b=0-1" --rand "(a0+31).b=0-1" --value "(a0+2E).w=B0" --rand "(a0+38).w=2-A0:2" --rand "(a0+36).b=0-1" \
     --value "(a0+3A).w=2" --value "(a0+3C).w=300" --rand "(a0+34).b=0-1" --rand FFF604.w=0-F70:10 --rand FFF606.w=0-F70:10 \
     --rand FFB001.b=4-84:80 --rand FFB041.b=4-84:80 --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 --seed $((10630 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj80-c$i --delta --count 160 --value "(a0+0).b=80" --value "(a0+24).b=2" --rand "(a0+28).b=0-FF" \
     --value "(a0+30).w=0" --rand "(a0+32).b=0-1" --rand "(a0+33).b=0-1" --value "(a0+2E).w=B0" --value "(a0+38).w=0" --value "(a0+36).b=0" \
     --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand "(a0+34).b=0-1" --rand FFB008.w=FF0-1010 --rand FFB048.w=FF0-1010 \
     --rand FFB00C.w=388-39F --rand FFB04C.w=388-39F --rand FFB02A.b=0-80:80 --rand FFB024.b=2-4:2 --rand FFFE08.w=0-1 \
     --seed $((10640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj79-a$i --delta --count 160 --value "(a0+0).b=79" --rand "(a0+24).b=0-4:2" --rand "(a0+28).b=0-7" \
     --rand FFFE30.b=0-7 --rand FFFEE0.b=0-7 --rand FFFFD8.w=0-3 --rand FFFFB1.b=6-7 --rand FFFE20.w=31-33 --value "(a0+23).b=1" \
     --rand FFFC03.b=0-1 --rand "(a0+1C).b=0-2" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FF7-1008 \
     --rand FFB048.w=FF7-1008 --rand FFB00C.w=2BE-329 --rand FFB04C.w=2BE-329 --seed $((10650 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj79-b$i --delta --count 30 --value "(a0+0).b=79" --value "(a0+24).b=6" --rand "(a0+36).w=0-1" \
     --value "(a0+3E).w=CF80" --rand FFCF80.b=78-79 --rand "(a0+26).b=0-FF" --value "(a0+30).w=1000" --value "(a0+32).w=300" \
     --seed $((10660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj79-c$i --delta --count 160 --value "(a0+0).b=79" --value "(a0+24).b=8" --rand "(a0+36).w=0-210" \
     --rand "(a0+21).b=0-2" --rand "(a0+34).w=0-FFFF" --rand "(a0+1B).b=0-7" --value "(a0+30).w=1000" --value "(a0+32).w=300" \
     --seed $((10670 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj79-d$i --delta --count 4 --value "(a0+0).b=79" --value "(a0+24).b=8" --rand "(a0+36).w=7F-80" \
     --seed $((10680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj79_LoadData-a$i --delta --count 24 --rand FFFE31.b=0-83 --rand FFFE32.l=0-FFFFFF --rand FFFE36.l=0-FFFFFF \
     --rand FFFE3A.l=0-FFFFFF --rand FFFE3E.l=0-FFFFFF --rand FFFE42.l=0-FFFFFF --rand FFFE46.l=0-FFFFFF --rand FFFE4A.l=0-FFFFFF \
     --rand FFFE4E.l=0-FFFFFF --rand FFFE52.l=0-FFFFFF --rand FFFE56.l=0-FFFFFF --rand FFF730.b=0-1 --rand FFFE24.b=0-3B \
     --seed $((10690 + i)) > /dev/null
  i=$((i + 1))
done

# Aquatic Ruin's blocks (Obj82), Casino Night's plungers (85), blocks (D2), bombs (D3) and elevators
# (D5), Wing Fortress' bars (D9) and the continue screen (DA, DB), from the monitors' states.
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 250 == 1'); do
  for q in 0 1 2 3; do
    statefuzz "$b" --out "$FZ" --name Obj82-a$i$q --delta --count 8 --value "(a0+0).b=82" --value "(a0+24).b=0" --rand "(a0+28).b=${q}0-${q}7" \
       --rand FFF646.w=0-7FF --seed $((10700 + i + 4 * q)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj82-b$i --delta --count 160 --value "(a0+0).b=82" --value "(a0+24).b=2" --rand "(a0+28).b=0-7" \
     --rand "(a0+22).b=0-18:8" --rand "(a0+36).w=0-2" --rand "(a0+38).b=0-1" --rand "(a0+3E).b=0-40:4" --rand "(a0+3F).b=0-3" \
     --rand "(a0+C).w=0-7FF" --rand FFF646.w=0-7FF --rand "(a0+12).w=0-400" --rand "(a0+1).b=4-84:80" --value "(a0+19).b=10" \
     --value "(a0+16).b=10" --seed $((10710 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj82-c$i --delta --count 60 --value "(a0+0).b=82" --value "(a0+24).b=2" --rand "(a0+28).b=4-7" \
     --rand "(a0+12).w=FA00-FFFF" --rand "(a0+C).w=0-7FF" --rand FFF646.w=0-7FF --value "(a0+16).b=10" --value "(a0+38).b=1" \
     --rand "(a0+22).b=0-8:8" --rand "(a0+3E).b=0-40:40" --seed $((10720 + i)) > /dev/null
  for f in 0 81; do                                 # Obj85 up and diagonal
    r=$([ $f = 0 ] && echo 2 || echo 4)
    statefuzz "$b" --out "$FZ" --name Obj85-a$i$f --delta --count 60 --value "(a0+0).b=85" --value "(a0+24).b=$r" --value "(a0+28).b=$f" \
       --value "(a0+36).w=0" --rand "(a0+38).w=0-20:2" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+34).w=300" \
       --value "(a0+2E).w=1000" --rand FFB008.w=FD8-1028 --rand FFB048.w=FD8-1028 --rand FFB00C.w=2C0-320 --rand FFB04C.w=2C0-320 \
       --rand FFB012.w=0-7FF --rand FFB052.w=0-7FF --rand FFB022.b=0-6:2 --rand "(a0+22).b=0-18:8" --rand FFFE08.w=0-3 \
       --seed $((10730 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj85-b$i$f --delta --count 100 --value "(a0+0).b=85" --value "(a0+24).b=$r" --rand "(a0+28).b=${f}-81:81" \
       --rand "(a0+36).b=0-2" --rand "(a0+37).b=0-2" --rand "(a0+38).w=0-20:4" --rand "(a0+22).b=0-18:8" --rand FFF602.w=0-7000:1000 \
       --rand FFF606.w=0-7000:1000 --rand "(a0+32).b=0-1" --rand "(a0+33).b=0-1" --rand FFB001.b=4-84:80 --rand FFB041.b=4-84:80 \
       --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 --rand "(a0+B).b=1-5:4" --seed $((10740 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj85-e$i$f --delta --count 40 --value "(a0+0).b=85" --value "(a0+24).b=$r" --value "(a0+28).b=$f" \
       --rand "(a0+36).w=101-102" --rand "(a0+38).w=1B-20" --value "(a0+22).b=18" --rand FFF602.w=0-1000:1000 --value FFF606.w=0 \
       --value "(a0+32).b=0" --rand "(a0+33).b=0-1" --value FFB001.b=84 --value FFB041.b=84 --value FFB024.b=2 --value FFB064.b=2 \
       --rand "(a0+B).b=1-5:4" --seed $((10745 + i)) > /dev/null
    statefuzz "$b" --out "$FZ" --name Obj85-c$i$f --delta --count 16 --value "(a0+0).b=85" --value "(a0+24).b=0" --value "(a0+28).b=$f" \
       --rand FFF7DA.w=0-1F80:80 --rand FFFFD8.w=0-1 --rand "(a0+23).b=0-1" --value "(a0+36).w=0" --value "(a0+38).w=0" \
       --seed $((10750 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj85-d$i --delta --count 60 --value "(a0+0).b=85" --value "(a0+24).b=4" --value "(a0+28).b=81" \
     --value "(a0+36).w=0" --value "(a0+38).w=0" --value "(a0+8).w=1000" --value "(a0+C).w=300" --value "(a0+34).w=300" \
     --value "(a0+2E).w=1000" --rand FFB008.w=FDA-FEA --rand FFB048.w=1016-1026 --value FFB00C.w=300 --value FFB04C.w=300 \
     --value FFB012.w=0 --value FFB052.w=0 --rand FFB010.w=0-300 --rand FFB050.w=FD00-FFFF --value "(a0+22).b=0" --value FFFE08.w=0 \
     --seed $((10755 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD2-a$i --delta --count 100 --value "(a0+0).b=D2" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3" \
     --rand "(a0+22).b=0-19:8" --rand "(a0+38).w=0-3" --rand "(a0+3A).w=0-1" --rand "(a0+1A).b=0-F" --value "(a0+30).w=1000" \
     --value "(a0+32).w=300" --value "(a0+34).w=10" --value "(a0+36).w=18" --seed $((10760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD2-b$i --delta --count 32 --value "(a0+0).b=D2" --value "(a0+24).b=2" --rand "(a0+28).b=0-3" \
     --rand "(a0+22).b=1-19:8" --value "(a0+38).w=0" --value "(a0+3A).w=0" --rand "(a0+1A).b=C-F" --value "(a0+30).w=1000" \
     --value "(a0+32).w=300" --value "(a0+34).w=10" --value "(a0+36).w=18" --seed $((10765 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD3-a$i --delta --count 60 --value "(a0+0).b=D3" --rand "(a0+3C).w=1-2" --value "(a0+2A).l=FFFFD000" \
     --rand FFFF92.w=4-6 --rand "(a0+3F).b=0-1" --rand FFFED0.w=0-1 --rand FFFFD8.w=0-1 --rand FFFE20.w=0-1 --rand "(a0+30).l=0-FFFFFF" \
     --rand "(a0+34).l=0-FFFFFF" --rand "(a0+38).l=0-FFFFFF" --seed $((10770 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD5-a$i --delta --count 100 --value "(a0+0).b=D5" --rand "(a0+24).b=0-2:2" --rand "(a0+28).b=0-3F" \
     --rand "(a0+22).b=0-19:8" --rand "(a0+34).w=0-6:2" --value "(a0+32).w=300" --rand "(a0+C).w=280-380" --rand "(a0+12).w=FFF0-FFF8:8" \
     --value "(a0+10).w=0" --seed $((10780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD5-b$i --delta --count 60 --value "(a0+0).b=D5" --value "(a0+24).b=2" --rand "(a0+28).b=0-3F" \
     --rand "(a0+22).b=0-1" --rand "(a0+34).w=2-6:4" --value "(a0+32).w=300" --rand "(a0+C).w=280-380" --rand "(a0+12).w=8-10:8" \
     --value "(a0+10).w=0" --seed $((10785 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD9-a$i --delta --count 100 --value "(a0+0).b=D9" --rand "(a0+24).b=0-2:2" --value "(a0+30).w=0" \
     --rand "(a0+32).b=0-2" --rand "(a0+33).b=0-2" --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FE6-101A \
     --rand FFB048.w=FE6-101A --rand FFB00C.w=2FF-310 --rand FFB04C.w=2FF-310 --rand FFB02A.b=0-80:80 --rand FFB024.b=2-6:2 \
     --rand FFFE08.w=0-1 --seed $((10790 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD9-b$i --delta --count 40 --value "(a0+0).b=D9" --value "(a0+24).b=2" --rand "(a0+30).b=0-1" \
     --rand "(a0+31).b=0-1" --rand FFF604.w=0-F70:10 --rand FFF606.w=0-F70:10 --seed $((10800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjDA-a$i --delta --count 40 --value "(a0+0).b=DA" --rand "(a0+24).b=0-4:2" --rand FFFE18.b=0-12 \
     --rand FFFE0F.b=0-10 --rand FFB024.b=2-4:2 --rand FFB010.w=0-1 --seed $((10810 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjDA-b$i --delta --count 60 --value "(a0+0).b=DA" --value "(a0+24).b=6" --rand "(a0+28).b=0-1" \
     --rand FFFE0F.b=F-12 --rand FFB024.b=2-4:2 --rand FFB010.w=0-1 --rand "(a0+1A).b=4-5" --seed $((10820 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjDB-a$i --delta --count 60 --value "(a0+0).b=DB" --rand "(a0+24).b=0-A:2" --rand FFF605.b=0-80:80 \
     --rand "(a0+1C).b=20-21" --rand "(a0+1E).b=0-1" --rand "(a0+14).w=0-800:20" --rand "(a0+1B).b=0-3" --seed $((10830 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjDB-b$i --delta --count 24 --value "(a0+0).b=DB" --rand "(a0+24).b=8-A:2" --rand FFF605.b=0-80:80 \
     --value "(a0+1C).b=0" --rand "(a0+1E).b=0-1" --rand "(a0+14).w=708-720:18" --value "(a0+1B).b=0" --seed $((10840 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjDB-c$i --delta --count 4 --value "(a0+0).b=DB" --value "(a0+24).b=4" --value "(a0+14).w=800" \
     --value "(a0+1C).b=21" --seed $((10850 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjD5-c$i --delta --count 8 --value "(a0+0).b=D5" --value "(a0+24).b=0" --rand "(a0+28).b=0-3F" \
     --value "(a0+22).b=1" --seed $((10787 + i)) > /dev/null
  i=$((i + 1))
done

# Aquis (Obj50), the bosses' explosions (58) and shared routines, Crawl (C8) and the capsule (3E),
# from the monitors' states.
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 250 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj50-a$i --delta --count 24 --value "(a0+0).b=50" --value "(a0+24).b=0" --rand "(a0+28).b=0-FF" \
     --rand "(a0+22).b=0-1" --value "(a0+25).b=0" --rand "(a0+1).b=0-80:80" --seed $((10900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj50-b$i --delta --count 160 --value "(a0+0).b=50" --value "(a0+24).b=2" --rand "(a0+25).b=0-6:2" \
     --value "(a0+36).l=FFFFD000" --rand "(a0+3C).b=0-2" --rand "(a0+2D).b=0-1" --rand "(a0+2E).b=0-2" --rand "(a0+22).b=0-1" \
     --rand "(a0+1).b=4-84:80" --rand "(a0+1C).b=0-1" --rand "(a0+C).w=280-320" --rand FFB00C.w=280-380 --value "(a0+8).w=1000" \
     --rand FFB008.w=F80-1080 --rand "(a0+10).w=FF00-FFFF" --rand "(a0+12).w=0-100" --seed $((10910 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj50-c$i --delta --count 24 --value "(a0+0).b=50" --rand "(a0+24).b=4-6:2" \
     --value "(a0+36).l=FFFFD000" --rand FFD000.b=50-51 --rand FFD022.b=0-80:80 --rand "(a0+1C).b=2-3" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1B).b=0-1" --seed $((10920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj50-d$i --delta --count 8 --value "(a0+0).b=50" --value "(a0+24).b=4" --value "(a0+36).l=FFFFD000" \
     --rand FFD000.b=0-50:50 --value FFD022.b=0 --value "(a0+1C).b=3" --value "(a0+1B).b=0" --seed $((10925 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj58-a$i --delta --count 24 --value "(a0+0).b=58" --rand "(a0+24).b=0-2:2" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1A).b=0-6" --seed $((10930 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj58-b$i --delta --count 4 --value "(a0+0).b=58" --value "(a0+24).b=2" --value "(a0+1E).b=0" \
     --value "(a0+1A).b=6" --seed $((10935 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Boss_HandleHits-a$i --delta --count 60 --rand "(a0+26).b=0-A:2" --rand "(a0+32).b=0-2" \
     --rand "(a0+20).b=0-F:F" --rand "(a0+14).b=0-2" --rand FFFB22.w=0-EEE:EEE --rand d0=0-FFFFFFFF --seed $((10940 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Boss_Defeat-a$i --delta --count 4 --rand d0=0-FFFFFFFF --rand d1=0-FFFFFFFF \
     --seed $((10945 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Boss_MoveObject-a$i --delta --count 16 --rand FFF750.l=0-FFFFFFFF --rand FFF754.l=0-FFFFFFFF \
     --rand FFF758.l=0-FFFFFFFF --rand d0=0-FFFFFFFF --seed $((10950 + i)) > /dev/null
  j=0
  for a in 30288 30DC8 3160A 3209C 32D7A 33712; do
    statefuzz "$b" --out "$FZ" --name AnimateBoss-a$i$j --delta --count 40 --value a1=000$a --rand "(a0+B).b=0-1" --rand "(a0+F).b=0-7" \
       --rand FFF740.l=0-FFFFFFFF --rand FFF744.l=0-FFFFFFFF --rand FFF748.l=0-FFFFFFFF --rand FFF74C.l=0-FFFFFFFF \
       --rand d5=0-FFFFFFFF --seed $((10960 + 10 * i + j)) > /dev/null
    statefuzz "$b" --out "$FZ" --name AnimateBoss-b$i$j --delta --count 60 --value a1=000$a --rand "(a0+B).b=0-1" --rand "(a0+F).b=0-1" \
       --rand FFF740.b=0-77:11 --rand FFF742.b=0-77:11 --rand FFF741.b=0-70:10 --rand FFF743.b=0-70:10 \
       --seed $((11000 + 10 * i + j)) > /dev/null
    j=$((j + 1))
  done
  statefuzz "$b" --out "$FZ" --name Boss_LoadExplosion-a$i --delta --count 16 --rand FFFE0F.b=0-8:8 --rand FFF636.l=0-FFFFFFFF \
     --seed $((11050 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Boss_LoadExplosion-b$i --delta --count 4 --rand FFFE0F.b=1-7 --seed $((11055 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC8-a$i --delta --count 8 --value "(a0+0).b=C8" --value "(a0+24).b=0" --value "(a0+28).b=AC" \
     --rand "(a0+1).b=0-1" --seed $((11060 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC8-b$i --delta --count 80 --value "(a0+0).b=C8" --rand "(a0+24).b=2-4:2" --rand "(a0+2A).w=0-2" \
     --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=F80-1080 --rand FFB00C.w=280-380 --rand "(a0+10).w=FFE0-FFFF" \
     --value "(a0+1C).b=0" --rand "(a0+1B).b=0-2" --rand "(a0+1E).b=0-1" --rand "(a0+1).b=4-5" --seed $((11070 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC8-c$i --delta --count 200 --value "(a0+0).b=C8" --value "(a0+24).b=6" --rand "(a0+2C).b=2-4:2" \
     --value "(a0+8).w=1000" --value "(a0+C).w=300" --rand FFB008.w=FB8-1048 --rand FFB00C.w=2B8-348 --rand FFB048.w=FC0-1040 \
     --rand FFB04C.w=2C0-340 --rand "(a0+21).b=0-3" --rand FFB01C.b=1-2 --rand FFB05C.b=1-2 --rand FFB022.b=0-2:2 --rand FFB062.b=0-2:2 \
     --rand "(a0+22).b=0-1" --rand "(a0+1).b=84-85" --rand FFB02B.b=0-2:2 --seed $((11080 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC8-d$i --delta --count 8 --value "(a0+0).b=C8" --value "(a0+24).b=6" --value "(a0+22).b=8" \
     --value "(a0+8).w=1000" --value "(a0+C).w=300" --value FFB008.w=1000 --value FFB00C.w=300 --seed $((11090 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3E-a$i --delta --count 4 --value "(a0+0).b=3E" --value "(a0+24).b=0" --value "(a0+28).b=0" \
     --seed $((11100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3E-b$i --delta --count 60 --value "(a0+0).b=3E" --rand "(a0+24).b=2-4:2" --rand "(a0+25).b=0-4:2" \
     --value "(a0+38).w=D000" --value "(a0+3A).w=D040" --value "(a0+3C).w=D080" --rand FFD032.w=0-1 --rand "(a0+34).w=0-1" \
     --rand "(a0+1C).b=0-1" --rand "(a0+1B).b=0-4" --value "(a0+1E).b=0" --rand "(a0+22).b=0-18:8" --value "(a0+30).w=300" \
     --seed $((11110 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3E-c$i --delta --count 60 --value "(a0+0).b=3E" --rand "(a0+24).b=6-8:2" --rand "(a0+25).b=0-2:2" \
     --rand "(a0+1).b=4-84:80" --rand "(a0+1E).w=1-2" --rand FFFE0F.b=0-8:8 --rand FFF636.l=0-FFFFFFFF --seed $((11120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj3E-d$i --delta --count 8 --value "(a0+0).b=3E" --value "(a0+24).b=A" --rand FFB800.b=27-28 \
     --seed $((11130 + i)) > /dev/null
  i=$((i + 1))
done

# Hill Top's boss (Obj52) and Aquatic Ruin's (89), from the monitors' states: each part in each
# state, at the sides of every place and time it compares.
i=0
for b in $(ls "$ST"/Obj26.*.nmds 2>/dev/null | awk 'NR % 250 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj52-a$i --delta --count 2 --value "(a0+0).b=52" --value "(a0+A).b=0" --value "(a0+26).b=0" \
     --seed $((11200 + i)) > /dev/null
  for q in 5180 4FC0 5381 5481 5A00 5800; do        # each height, near it
    statefuzz "$b" --out "$FZ" --name Obj52-b$i$q --delta --count 24 --value "(a0+0).b=52" --value "(a0+A).b=2" --rand "(a0+26).b=0-6:6" \
       --rand FFF754.w=${q:0:3}-${q:0:2}F --rand FFF75A.w=FF20-FF21 --rand "(a0+2C).b=0-FF:FF" --rand "(a0+38).b=0-1" \
       --rand FFB008.w=2F00-3080 --rand "(a0+32).b=0-1" --rand "(a0+20).b=0-32:32" --rand "(a0+14).b=0-1" --value "(a0+8).w=2F40" \
       --rand "(a0+1A).b=0-FF" --seed $((11210 + i)) > /dev/null
  done
  statefuzz "$b" --out "$FZ" --name Obj52-c$i --delta --count 80 --value "(a0+0).b=52" --value "(a0+A).b=2" --rand "(a0+26).b=2-4:2" \
     --rand "(a0+3E).b=0-2" --rand "(a0+1A).b=0-FF" --rand "(a0+32).b=0-2" --rand "(a0+20).b=0-32:32" --rand "(a0+14).b=0-2" \
     --rand "(a0+B).b=1-4" --rand "(a0+F).b=0-1" --rand FFF740.b=0-77:11 --rand FFF742.b=0-77:11 --rand FFF741.b=0-20:10 \
     --rand FFF754.w=4F0-520 --rand FFF750.w=2F40-3040:100 --rand FFFB22.w=0-EEE:EEE --seed $((11220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj52-d$i --delta --count 8 --value "(a0+0).b=52" --value "(a0+A).b=2" --value "(a0+26).b=2" \
     --value "(a0+3E).b=E9" --rand "(a0+1).b=4-5" --value "(a0+20).b=32" --value "(a0+32).b=8" --rand FFF740.l=0-FFFFFFFF \
     --seed $((11230 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj52-e$i --delta --count 60 --value "(a0+0).b=52" --value "(a0+A).b=2" --value "(a0+26).b=8" \
     --rand FFF75C.w=0-40 --rand FFFE0F.b=0-20:8 --seed $((11240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj52-f$i --delta --count 60 --value "(a0+0).b=52" --value "(a0+A).b=2" --value "(a0+26).b=8" \
     --rand FFF75C.w=FFC0-FFC8 --rand FFFE0F.b=0-20:8 --rand FFF7A7.b=0-1 --rand FFEECA.w=315E-3161 --rand "(a0+1).b=4-84:80" \
     --rand "(a0+2C).b=0-FF:FF" --rand "(a0+C).w=570-590" --seed $((11250 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj52-g$i --delta --count 24 --value "(a0+0).b=52" --value "(a0+A).b=4" --rand "(a0+25).b=0-2:2" \
     --rand "(a0+1).b=4-5" --value "(a0+1C).b=5" --rand "(a0+1B).b=0-1" --rand "(a0+1E).b=0-1" --value "(a0+10).w=FFFC" \
     --seed $((11260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj52-h$i --delta --count 40 --value "(a0+0).b=52" --value "(a0+A).b=6" --rand "(a0+25).b=0-2:2" \
     --rand "(a0+8).w=2F40-2F41" --rand "(a0+12).w=9C00-A000" --value "(a0+16).b=8" --value "(a0+17).b=8" --value "(a0+1C).b=7" \
     --seed $((11270 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj52-i$i --delta --count 40 --value "(a0+0).b=52" --value "(a0+A).b=6" --value "(a0+25).b=2" \
     --rand "(a0+12).w=1000-7000" --value "(a0+16).b=8" --value "(a0+17).b=8" --value "(a0+1C).b=7" --value "(a0+1B).b=0" \
     --seed $((11280 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj52-j$i --delta --count 12 --value "(a0+0).b=52" --value "(a0+A).b=8" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1A).b=0-3" --rand "(a0+2A).l=0-FFFFFFF" --seed $((11290 + i)) > /dev/null
  # Obj89
  statefuzz "$b" --out "$FZ" --name Obj89-a$i --delta --count 60 --value "(a0+0).b=89" --value "(a0+A).b=0" --rand FFFF70.w=0-1 \
     --rand FFF680.l=0-3 --rand FFB008.w=2A50-2B70 --rand FFB048.w=2A50-2B70 --rand FFB06A.b=80-81 --seed $((11300 + i)) > /dev/null
  for q in 0 1 2 3; do statefuzz "$b" --out "$FZ" --name Obj89-b$i$q --delta --count 60 --value "(a0+0).b=89" --value "(a0+A).b=2" \
     --value "(a0+26).b=$((2 * q))" --rand FFF754.w=42E-432 --rand FFF750.w=2AAE-2B12 --rand FFF758.w=FF38-FF39 --value FFF75A.w=0 \
     --rand "(a0+38).b=0-1" --rand "(a0+3E).b=0-1" --rand FFF75C.w=0-1 --rand "(a0+1A).b=BE-C0" --rand "(a0+1).b=44-45" \
     --rand "(a0+32).b=0-4" --rand "(a0+20).b=0-F:F" --rand "(a0+14).b=0-40:20" --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 \
     --seed $((11310 + 4 * i + q)) > /dev/null; done
  statefuzz "$b" --out "$FZ" --name Obj89-c$i --delta --count 24 --value "(a0+0).b=89" --value "(a0+A).b=2" --value "(a0+26).b=6" \
     --rand FFF75C.w=13-15 --rand "(a0+1).b=44-45" --value "(a0+32).b=8" --value "(a0+20).b=F" --rand FFF740.l=0-FFFFFFFF \
     --rand FFF744.l=0-FFFFFFFF --value "(a0+F).b=3" --seed $((11330 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-d$i --delta --count 60 --value "(a0+0).b=89" --value "(a0+A).b=2" --value "(a0+26).b=8" \
     --rand FFF75C.w=0-1 --rand "(a0+3A).w=530-550" --rand "(a0+2E).w=0-400" --value "(a0+F).b=3" --rand FFFE0F.b=0-8:8 \
     --rand FFF740.l=0-FFFFFFFF --seed $((11340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-e$i --delta --count 80 --value "(a0+0).b=89" --value "(a0+A).b=2" --value "(a0+26).b=A" \
     --rand FFF75C.w=FFEE-FFFF --value "(a0+2C).b=FF" --rand "(a0+3A).w=430-550" --value "(a0+F).b=3" --seed $((11350 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-f$i --delta --count 60 --value "(a0+0).b=89" --value "(a0+A).b=2" --value "(a0+26).b=A" \
     --rand FFF75C.w=0-21 --value "(a0+2C).b=FF" --rand "(a0+3A).w=430-550" --value "(a0+F).b=3" --seed $((11360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-g$i --delta --count 24 --value "(a0+0).b=89" --value "(a0+A).b=2" --value "(a0+26).b=C" \
     --rand FFEECA.w=2BFE-2C01 --rand "(a0+1).b=44-C4:80" --value "(a0+2C).b=FF" --value "(a0+F).b=3" --seed $((11370 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-h$i --delta --count 160 --value "(a0+0).b=89" --value "(a0+A).b=4" --rand "(a0+25).b=0-4:2" \
     --value "(a0+2A).l=FFFFD000" --value FFD026.b=4 --rand FFD03E.b=0-1 --rand FFD038.b=0-FF:FF --rand "(a0+1).b=4-5" \
     --rand "(a0+38).b=0-1" --rand "(a0+30).w=0-2" --rand FFFE0F.b=0-3 --rand "(a0+C).w=486-48A" --rand FFF636.l=0-FFFFFFFF \
     --seed $((11380 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-i$i --delta --count 40 --value "(a0+0).b=89" --value "(a0+A).b=4" --rand "(a0+25).b=4-8:4" \
     --value "(a0+2A).l=FFFFD000" --rand FFD026.b=4-8:4 --rand "(a0+30).w=0-2" --rand "(a0+C).w=50E-512" --seed $((11390 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-j$i --delta --count 160 --value "(a0+0).b=89" --value "(a0+A).b=4" --value "(a0+25).b=6" \
     --value "(a0+2A).l=0000D000" --rand "(a0+2A).b=0-8:2" --value "(a0+38).l=FFFFD000" --rand FFD026.b=6-8:2 --value "(a0+34).l=FFFFD040" \
     --rand "(a0+28).b=0-1" --rand "(a0+10).w=FFFD-FFFF:2" --rand "(a0+8).w=2A74-2A7B" --rand "(a0+22).b=0-98:8" --rand "(a0+30).w=0-2" \
     --rand "(a0+C).w=4E0-4F0" --value "(a0+12).w=4" --value "(a0+1C).b=0" --rand "(a0+1B).b=0-F" --rand "(a0+1E).b=0-1" \
     --seed $((11400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-k$i --delta --count 24 --value "(a0+0).b=89" --value "(a0+A).b=4" --value "(a0+25).b=6" \
     --value "(a0+2A).b=2" --value "(a0+38).l=FFFFD000" --value FFD026.b=6 --value "(a0+10).w=3" --rand "(a0+8).w=2B40-2B4A" \
     --rand "(a0+22).b=0-80:80" --seed $((11410 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-l$i --delta --count 4 --value "(a0+0).b=89" --value "(a0+A).b=2" --rand "(a0+26).b=0-6:2" \
     --value "(a0+32).b=8" --value "(a0+20).b=0" --value "(a0+14).b=1" --seed $((11415 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj89-m$i --delta --count 8 --value "(a0+0).b=89" --value "(a0+A).b=4" --value "(a0+25).b=6" \
     --value "(a0+2A).b=4" --value "(a0+38).l=FFFFD000" --value FFD026.b=6 --value "(a0+30).w=0" --value "(a0+8).w=2A77" \
     --value "(a0+C).w=498" --value "(a0+22).b=8" --value FFB022.b=8 --rand FFB008.w=2A60-2A90 --value FFB00C.w=484 --value "(a0+1C).b=0" \
     --value "(a0+1B).b=0" --value FFFE08.w=0 --seed $((11417 + i)) > /dev/null
  i=$((i + 1))
done
# Hill Top's lava ball where it meets the floor, from its fight.
i=0
for b in $(ls "$ST"/Obj52.bhtz*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj52-k$i --delta --count 12 --value "(a0+0).b=52" --value "(a0+A).b=6" --value "(a0+25).b=2" \
     --rand "(a0+2A).w=2F70-2FD0" --rand "(a0+C).w=500-520" --rand "(a0+10).w=0-FFF" --rand "(a0+12).w=0-FFF" --value "(a0+16).b=8" \
     --value "(a0+17).b=8" --value "(a0+1C).b=7" --value "(a0+1B).b=0" --seed $((11420 + i)) > /dev/null
  i=$((i + 1))
done
# Emerald Hill's boss (Obj56) and Mystic Cave's (57), from their fights: every state of every
# part, at the sides of the places and times each compares.
i=0
for b in $(ls "$ST"/Obj56.behz*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj56-a$i --delta --count 1 --value "(a0+24).b=0" --value "(a0+25).b=0" --seed $((11500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-b$i --delta --count 30 --value "(a0+24).b=2" --rand "(a0+25).b=0-8:2" --rand "(a0+2C).b=0-2:2" \
     --rand "(a0+2A).w=0-1" --rand "(a0+3C).w=0-1" --rand "(a0+8).w=289E-28A2" --rand "(a0+C).w=41C-420" --rand "(a0+20).b=0-F:F" \
     --rand "(a0+3E).b=0-2" --rand "(a0+22).b=0-81:80" --value "(a0+34).l=FFFFD000" --value FFD000.b=56 --rand "(a0+10).w=FE00-FE01" \
     --rand "(a0+2D).b=0-F" --rand FFFE0F.b=0-8:8 --seed $((11520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-c$i --delta --count 16 --value "(a0+24).b=2" --rand "(a0+25).b=0-4:4" --rand "(a0+8).w=29CE-29D1" \
     --rand "(a0+22).b=0-1" --value "(a0+20).b=F" --value "(a0+34).l=FFFFD000" --rand "(a0+2E).w=800-900" --seed $((11540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-d$i --delta --count 16 --value "(a0+24).b=2" --value "(a0+25).b=4" --rand "(a0+8).w=2B05-2B0A" \
     --rand "(a0+22).b=0-1" --value "(a0+20).b=F" --value "(a0+34).l=FFFFD000" --seed $((11560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-e$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+25).b=A" --rand "(a0+2C).b=0-4:2" \
     --rand "(a0+2A).w=0-1" --rand FFEECA.w=2AAE-2AB1 --rand "(a0+1).b=4-84:80" --value "(a0+34).l=FFFFD000" --value FFD000.b=56 \
     --seed $((11580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-f$i --delta --count 40 --rand "(a0+24).b=4-C:8" --rand "(a0+25).b=0-2:2" --value "(a0+34).l=FFFFD000" \
     --rand FFD000.b=55-56 --rand FFD02D.b=0-1 --rand "(a0+2A).w=0-1" --rand "(a0+1C).b=0-2" --value "(a0+1B).b=0" --rand FFFE0F.b=0-20:10 \
     --seed $((11600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-g$i --delta --count 12 --value "(a0+24).b=4" --value "(a0+25).b=2" --rand "(a0+2A).w=FFEF-FFF3" \
     --seed $((11620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-h$i --delta --count 30 --value "(a0+24).b=6" --rand "(a0+25).b=0-2:2" --rand FFEEC8.w=28EF-28F0 \
     --rand "(a0+8).w=29CF-29D1" --value "(a0+34).l=FFFFD000" --rand FFD02D.b=0-7 --rand FFD022.b=0-81:80 --seed $((11640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-i$i --delta --count 60 --value "(a0+24).b=8" --rand "(a0+25).b=0-8:2" --rand "(a0+28).b=0-2" \
     --rand FFEEC8.w=28EF-28F0 --value "(a0+34).l=FFFFD000" --value FFD000.b=56 --rand FFD02D.b=0-3 --rand FFD022.b=0-81:80 \
     --rand "(a0+18).b=2-3" --rand "(a0+2A).w=0-1" --value "(a0+16).b=10" --value "(a0+17).b=10" --rand "(a0+1C).b=0-2" \
     --rand "(a0+C).w=410-440" --seed $((11660 + i)) > /dev/null
  j=0; for x in 29EC 29C4 29A4; do statefuzz "$b" --out "$FZ" --name Obj56-j$i$j --delta --count 3 --value "(a0+24).b=8" \
     --value "(a0+25).b=0" --value "(a0+28).b=$j" --rand "(a0+8).w=$x-${x%?}F" --value "(a0+C).w=400" --value FFEEC8.w=28F0 --value "(a0+1C).b=1" \
     --value "(a0+16).b=10" --value "(a0+17).b=10" --seed $((11680 + 4 * i + j)) > /dev/null; j=$((j + 1)); done
  statefuzz "$b" --out "$FZ" --name Obj56-k$i --delta --count 4 --value "(a0+24).b=8" --rand "(a0+25).b=2-4:2" --rand FFD000.b=0-55 \
     --value "(a0+34).l=FFFFD000" --seed $((11740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-l$i --delta --count 60 --value "(a0+24).b=A" --rand "(a0+25).b=0-2:2" --rand FFEEC8.w=28EF-28F0 \
     --rand "(a0+8).w=2999-299B" --rand FFB008.w=2990-29A5 --value "(a0+34).l=FFFFD000" --value FFD000.b=56 --rand FFD02D.b=0-F \
     --rand FFD022.b=0-1 --rand FFD021.b=1-2 --rand "(a0+1C).b=0-2" --rand "(a0+22).b=0-1" --seed $((11760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-m$i --delta --count 2 --value "(a0+24).b=A" --value "(a0+25).b=2" --rand FFD000.b=0-55 \
     --value "(a0+34).l=FFFFD000" --seed $((11780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj56-n$i --delta --count 16 --value "(a0+24).b=E" --value "(a0+34).l=FFFFD000" --rand FFD03E.b=1E-1F \
     --rand "(a0+1C).b=0-4" --value "(a0+1B).b=0" --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 --seed $((11800 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj57.bmcz*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj57-a$i --delta --count 1 --value "(a0+A).b=0" --seed $((11900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-b$i --delta --count 60 --value "(a0+A).b=2" --rand "(a0+26).b=0-6:2" --rand FFF75C.w=0-1 \
     --rand FFF754.w=55F-561 --rand FFF75A.w=FF40-FF41 --rand FFB008.w=2100-2220 --rand FFFE0F.b=0-40:8 --rand FFF636.l=0-FFFFFFFF \
     --rand "(a0+38).b=0-1" --rand FFF750.w=2118-2208 --rand FFF758.w=FE00-FE01 --rand "(a0+32).b=0-3" --rand "(a0+20).b=0-F:F" \
     --rand "(a0+14).b=0-20:20" --seed $((11920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-c$i --delta --count 60 --value "(a0+A).b=2" --rand "(a0+26).b=0-4:2" --rand FFF75C.w=27-2A \
     --rand FFF754.w=61C-622 --rand FFF75A.w=0-180 --rand FFFE0F.b=0-40 --rand FFF636.l=0-FFFFFFFF --value "(a0+32).b=8" \
     --rand "(a0+20).b=0-F:F" --rand "(a0+14).b=0-2" --rand "(a0+1).b=44-45" --seed $((11940 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-d$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+26).b=4" --rand FFF754.w=65D-662 \
     --rand FFF75A.w=80-180 --rand FFB008.w=2100-2220 --rand FFF750.w=2120-2200 --value "(a0+32).b=8" --rand "(a0+20).b=0-F:F" \
     --rand FFF740.l=0-FFFFFFFF --rand FFF744.l=0-FFFFFFFF --seed $((11960 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-e$i --delta --count 30 --value "(a0+A).b=2" --value "(a0+26).b=6" --rand FFF75C.w=FFF0-FFFF \
     --rand "(a0+38).b=0-1" --rand FFF750.w=2118-2208 --rand FFF758.w=0-200 --value "(a0+32).b=8" --rand FFF741.b=0-20:10 \
     --seed $((11980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-f$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+26).b=8" --rand FFF75C.w=0-B3 \
     --rand "(a0+3A).w=6A0-6F8" --rand "(a0+34).w=6A0-6F8" --rand "(a0+2E).w=0-400" --rand "(a0+30).w=0-400" --rand FFFE0F.b=0-8 \
     --seed $((12000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-g$i --delta --count 2 --value "(a0+A).b=2" --value "(a0+26).b=8" --value FFF75C.w=0 \
     --seed $((12020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-h$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+26).b=A" --rand FFF75C.w=FFEE-FFFF \
     --rand FFF754.w=61E-622 --value "(a0+2C).b=FF" --value a2=FFFFD000 --seed $((12040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-i$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+26).b=A" --rand FFF75C.w=0-21 \
     --value "(a0+2C).b=FF" --value a2=FFFFD000 --seed $((12060 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-j$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+26).b=C" --rand FFEECA.w=223E-2241:1 \
     --rand "(a0+1).b=44-C4:80" --value "(a0+2C).b=FF" --seed $((12080 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj57-k$i --delta --count 4 --value "(a0+A).b=4" --rand "(a0+C).w=6E0-6F8" --seed $((12100 + i)) > /dev/null
  i=$((i + 1))
done
# Casino Night's boss (Obj51), Metropolis' (54) with its balls (53) and Oil Ocean's (55), from
# their fights: every state of every part, at the sides of the places and times each compares.
i=0
for b in $(ls "$ST"/Obj51.bcnz*.nmds 2>/dev/null | awk 'NR % 15 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj51-a$i --delta --count 1 --value "(a0+A).b=0" --seed $((12200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-b$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+26).b=0" \
     --value "(a0+8).w=2900" --value "(a0+32).b=8" --rand "(a0+38).b=0-2:2" --rand "(a0+3F).b=0-1" --rand FFB008.w=28EC-2914 \
     --rand FFB00C.w=670-6C0 --rand "(a0+2D).b=0-3" --rand FFF75C.w=3D-40 --rand FFFE0F.b=0-20:20 --rand FFF73F.b=0-2 \
     --seed $((12220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-c$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+26).b=0" --value "(a0+38).b=0" \
     --value FFB008.w=2000 --value "(a0+3F).b=0" --rand FFF750.w=28BE-28C4 --rand FFF75C.w=7D-80 --rand "(a0+1).b=44-45" \
     --seed $((12240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-d$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+26).b=0" --value "(a0+38).b=2" \
     --value FFB008.w=2000 --value "(a0+3F).b=1" --rand FFF750.w=29BA-29C2 --rand FFF75C.w=BD-C0 --rand "(a0+1).b=44-45" \
     --seed $((12260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-e$i --delta --count 12 --value "(a0+A).b=2" --value "(a0+26).b=2" \
     --rand FFF75C.w=FFEB-FFEF --seed $((12280 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-f$i --delta --count 4 --value "(a0+A).b=2" --value "(a0+26).b=2" --rand FFF75C.w=0-2 \
     --seed $((12300 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-g$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+26).b=4" \
     --rand "(a0+3E).b=0-FF:FF" --rand "(a0+C).w=650-684" --rand "(a0+1).b=44-45" --seed $((12320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-h$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+26).b=6" --rand FFF75C.w=0-B3 \
     --rand "(a0+3A).w=6A0-6F8" --rand "(a0+34).w=6A0-6F8" --rand "(a0+2E).w=0-400" --rand "(a0+30).w=0-400" --rand FFFE0F.b=0-8 \
     --seed $((12340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-i$i --delta --count 2 --value "(a0+A).b=2" --value "(a0+26).b=6" --value FFF75C.w=0 \
     --seed $((12360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-j$i --delta --count 20 --value "(a0+A).b=2" --value "(a0+26).b=8" --value "(a0+2C).b=FF" \
     --rand FFF75C.w=FFEE-FFFF --seed $((12380 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-k$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+26).b=8" --value "(a0+2C).b=FF" \
     --rand FFF75C.w=0-21 --seed $((12400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-l$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+26).b=A" --value "(a0+2C).b=FF" \
     --rand FFEECA.w=2B1E-2B20:2 --rand "(a0+1).b=44-C4:80" --seed $((12420 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-m$i --delta --count 40 --value "(a0+A).b=2" --rand "(a0+26).b=0-4:2" \
     --rand "(a0+32).b=0-2" --rand "(a0+20).b=0-F:F" --rand "(a0+14).b=0-2" --rand FFFB22.w=0-1 --seed $((12440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-n$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+20).b=0" --value "(a0+32).b=8" \
     --rand "(a0+26).b=0-4:2" --rand "(a0+14).b=2E-31" --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 --rand FFF746.b=0-6 \
     --seed $((12460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-o$i --delta --count 40 --value "(a0+A).b=4" --value "(a0+34).l=FFFFD000" \
     --rand "(a0+25).b=0-4:2" --rand FFD026.b=0-6:2 --rand "(a0+28).w=2B-2F" --rand FFF75C.w=0-1 --seed $((12480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-p$i --delta --count 30 --value "(a0+A).b=4" --value "(a0+34).l=FFFFD000" \
     --value "(a0+25).b=4" --value FFD026.b=0 --value "(a0+16).b=8" --value "(a0+17).b=8" --rand "(a0+8).w=28D0-29B0" \
     --rand "(a0+C).w=6D0-700" --rand "(a0+12).w=0-300" --seed $((12500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj51-q$i --delta --count 16 --value "(a0+A).b=4" --value "(a0+34).l=FFFFD000" \
     --value "(a0+25).b=6" --value FFD026.b=0 --value "(a0+1C).b=7" --rand "(a0+C).w=6F0-708" --rand "(a0+12).w=0-300" \
     --rand "(a0+1B).b=0-1" --rand "(a0+1E).b=0-1" --seed $((12520 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj54.bmtz*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj54-a$i --delta --count 1 --value "(a0+A).b=0" --seed $((12540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-b$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=0" \
     --rand FFF754.w=49C-4A2 --rand FFB008.w=2A80-2C00 --seed $((12560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-c$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=2" \
     --rand "(a0+2B).b=0-40:40" --rand FFF750.w=2ACC-2AD4 --seed $((12580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-d$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=2" \
     --rand "(a0+2B).b=80-C0:40" --rand FFF750.w=2BCC-2BD4 --seed $((12600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-e$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=4" \
     --rand FFF754.w=46D-472 --rand FFF750.w=2B4D-2B53 --rand FFF758.w=0-100:100 --rand FFF75A.w=0-100:100 \
     --rand "(a0+2B).b=0-80:80" --seed $((12620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-f$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+32).b=8" \
     --rand "(a0+26).b=6-8:2" --rand "(a0+33).b=66-69" --rand "(a0+39).b=1-2" --seed $((12640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-g$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=8" \
     --rand "(a0+33).b=25-28" --rand "(a0+39).b=25-28" --seed $((12660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-h$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=A" \
     --rand "(a0+39).b=0-1" --rand "(a0+33).b=26-28" --rand FFF754.w=41C-424 --rand "(a0+2C).b=0-1" --rand "(a0+3A).b=0-FF:FF" \
     --seed $((12680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-i$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=C" \
     --rand "(a0+3E).b=0-1" --rand "(a0+3A).b=0-80:80" --rand "(a0+39).b=26-27" --rand "(a0+2B).b=0-C0:40" \
     --seed $((12700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-j$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=E" \
     --value "(a0+2B).b=0" --rand "(a0+2F).b=0-1" --rand "(a0+2E).b=0-2:2" --rand FFF754.w=41C-424 --rand FFF750.w=2AEC-2AF4 \
     --rand FFF75C.w=0-2 --rand "(a0+2D).b=0-3" --seed $((12720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-k$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=E" \
     --value "(a0+2B).b=80" --value "(a0+2F).b=0" --rand "(a0+2E).b=0-2:2" --rand FFF754.w=41C-424 --rand FFF750.w=2BAC-2BB4 \
     --rand FFF75C.w=0-2 --rand "(a0+2D).b=0-3" --seed $((12740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-l$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=E" \
     --value "(a0+2B).b=0" --value "(a0+2F).b=0" --value "(a0+2E).b=2" --rand FFF754.w=49A-4A4 --rand FFF750.w=2ACC-2AD4 \
     --rand FFF75C.w=1-2 --rand "(a0+2D).b=0-3" --seed $((12760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-m$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=E" \
     --value "(a0+2B).b=80" --value "(a0+2F).b=0" --value "(a0+2E).b=2" --rand FFF754.w=49A-4A4 --rand FFF750.w=2BCC-2BD4 \
     --rand FFF75C.w=1-2 --rand "(a0+2D).b=0-3" --seed $((12780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-n$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=E" \
     --value "(a0+2F).b=0" --value "(a0+2E).b=4" --rand "(a0+2B).b=0-80:80" --rand FFF754.w=41C-480 --rand FFF75C.w=1-2 \
     --rand "(a0+2D).b=0-3" --seed $((12800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-o$i --delta --count 30 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=10" \
     --rand FFF75C.w=0-EF --rand FFFE0F.b=0-8:8 --seed $((12820 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-p$i --delta --count 4 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=10" \
     --rand FFF75C.w=0-1 --seed $((12840 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-q$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=12" \
     --rand FFEECA.w=2BEC-2BF0:2 --rand "(a0+1).b=44-C4:80" --rand FFF7A7.b=0-1 --seed $((12860 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-r$i --delta --count 40 --value "(a0+A).b=2" --rand "(a0+26).b=0-C:2" \
     --rand "(a0+32).b=0-2" --rand "(a0+20).b=0-F:F" --rand "(a0+14).b=0-2" --rand FFFB22.w=0-1 --rand FFB024.b=2-4:2 \
     --rand FFB064.b=2-4:2 --rand FFF742.b=0-6 --seed $((12880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-s$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+20).b=0" --value "(a0+32).b=8" \
     --rand "(a0+26).b=0-C:2" --rand "(a0+14).b=3F-41" --rand "(a0+3E).b=0-1" --seed $((12900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-t$i --delta --count 16 --value "(a0+A).b=4" --value "(a0+34).l=FFFFD000" \
     --rand "(a0+25).b=0-2:2" --rand FFD001.b=44-45 --rand FFD008.w=2B00-2BA0 --rand "(a0+8).w=2AAE-2AB8" \
     --seed $((12920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-u$i --delta --count 12 --value "(a0+A).b=4" --value "(a0+25).b=2" \
     --value "(a0+10).w=400" --rand "(a0+8).w=2BE8-2BF0" --seed $((12940 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj54-v$i --delta --count 12 --value "(a0+A).b=6" --value "(a0+34).l=FFFFD000" \
     --rand FFD000.b=53-54 --rand FFD001.b=44-45 --seed $((12960 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj53.bmtz*.nmds 2>/dev/null | awk 'NR % 45 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj53-a$i --delta --count 1 --value "(a0+24).b=0" --seed $((12980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-b$i --delta --count 60 --value "(a0+24).b=2" --value "(a0+34).l=FFFFD000" \
     --rand FFD033.b=27-68 --rand FFD039.b=0-68 --rand FFD03A.b=0-80:80 --rand FFD038.b=0-1 --rand "(a0+8).w=2AE0-2BC0" \
     --rand "(a0+21).b=1-2" --rand "(a0+3C).b=0-41" --rand "(a0+28).b=0-FF" --rand "(a0+3B).b=0-FF" --rand FFB008.w=2AC0-2BE0 \
     --rand FFD008.w=2AF0-2BB0 --rand FFD00C.w=400-4A0 --seed $((13000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-c$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+34).l=FFFFD000" \
     --value FFD03A.b=FF --value FFD038.b=0 --rand FFD033.b=27-68 --rand "(a0+3C).b=3E-41" --rand "(a0+28).b=0-FF" \
     --rand "(a0+29).b=0-FF" --seed $((13020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-d$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+34).l=FFFFD000" \
     --value FFD038.b=0 --rand FFD033.b=0-30 --rand "(a0+28).b=0-FF" --rand "(a0+29).b=0-FF" --rand "(a0+3B).b=0-FF" \
     --rand "(a0+30).w=0-10" --seed $((13040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-e$i --delta --count 40 --value "(a0+24).b=4" --value "(a0+1B).b=0" \
     --rand "(a0+32).b=0-1" --rand "(a0+12).w=140-1C0" --rand "(a0+C).w=4A6-4B0" --rand "(a0+21).b=FC-FF" --rand "(a0+1C).b=2-3" \
     --rand "(a0+1E).b=0-1" --rand FFB008.w=2AC0-2BE0 --seed $((13060 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-f$i --delta --count 12 --value "(a0+24).b=4" --value "(a0+21).b=2" \
     --value "(a0+32).b=FF" --rand "(a0+C).w=4A0-4AA" --rand "(a0+12).w=0-400" --seed $((13080 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-g$i --delta --count 50 --value "(a0+24).b=6" --value "(a0+2E).w=4AC" \
     --value "(a0+21).b=2" --rand "(a0+32).b=0-1" --rand "(a0+1A).b=A-B" --rand "(a0+2C).b=0-FF" --rand FFB024.b=2-4:2 \
     --rand FFB064.b=2-4:2 --rand "(a0+1).b=4-5" --rand FFB008.w=2AC0-2BE0 --rand "(a0+1C).b=2-3" --rand "(a0+1B).b=0-1" \
     --seed $((13100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-h$i --delta --count 30 --value "(a0+24).b=6" --value "(a0+2E).w=4AC" \
     --value "(a0+1A).b=B" --value FFB024.b=2 --value FFB064.b=2 --value "(a0+32).b=FF" --rand "(a0+21).b=FC-FF" \
     --rand "(a0+2C).b=70-90" --rand "(a0+1).b=4-5" --rand FFB008.w=2AC0-2BE0 --seed $((13120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-i$i --delta --count 40 --value "(a0+24).b=6" --value "(a0+2E).w=4AC" \
     --value "(a0+1A).b=B" --value FFB024.b=2 --value FFB064.b=2 --value "(a0+32).b=FF" --value "(a0+21).b=2" \
     --rand "(a0+2C).b=0-82" --rand "(a0+1).b=4-5" --rand FFB008.w=2AC0-2BE0 --seed $((13140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj53-j$i --delta --count 2 --value "(a0+24).b=8" --value "(a0+34).l=FFFFD000" \
     --rand FFD02C.b=1-2 --seed $((13160 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj55.booz*.nmds 2>/dev/null | awk 'NR % 18 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj55-a$i --delta --count 1 --value "(a0+A).b=0" --seed $((13180 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-b$i --delta --count 30 --value "(a0+A).b=2" --value "(a0+32).b=8" \
     --rand "(a0+26).b=0-2:2" --rand FFB008.w=2938-293C --rand FFF754.w=28D-294 --rand "(a0+2A).b=0-80:80" \
     --seed $((13200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-c$i --delta --count 12 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=4" \
     --rand FFF75C.w=0-1 --rand "(a0+2A).b=0-80:80" --seed $((13220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-d$i --delta --count 16 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=6" \
     --value "(a0+2A).b=0" --rand FFF754.w=289-28F --seed $((13240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-e$i --delta --count 20 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=6" \
     --rand "(a0+2A).b=40-C0:80" --rand FFF754.w=2CC-2D2 --seed $((13260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-f$i --delta --count 40 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=8" \
     --rand FFF75C.w=0-40 --rand FFFE0F.b=0-8:8 --rand FFF7A7.b=0-1 --seed $((13280 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-g$i --delta --count 24 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+26).b=8" \
     --value FFF75C.w=0 --rand FFF7A7.b=0-1 --rand FFEECA.w=2A1C-2A22:2 --rand "(a0+C).w=2CE-2D2" \
     --seed $((13300 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-h$i --delta --count 40 --value "(a0+A).b=2" --rand "(a0+26).b=2-6:2" \
     --rand "(a0+32).b=0-2" --rand "(a0+20).b=0-F:F" --rand "(a0+14).b=0-2" --rand FFFB22.w=0-1 --seed $((13320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-i$i --delta --count 6 --value "(a0+A).b=2" --value "(a0+32).b=8" --value "(a0+20).b=0" \
     --value "(a0+14).b=0" --rand "(a0+26).b=2-6:2" --seed $((13340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-j$i --delta --count 40 --value "(a0+A).b=4" --rand "(a0+26).b=0-4:2" \
     --rand FFF754.w=23E-242 --rand "(a0+2C).b=0-2" --rand FFF75C.w=0-2 --rand "(a0+38).b=0-3" --rand "(a0+3E).b=0-7" \
     --rand FFB008.w=2920-2960 --rand FFF636.l=0-FFFFFFFF --rand "(a0+1A).b=0-FF" --seed $((13360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-k$i --delta --count 50 --value "(a0+A).b=4" --value "(a0+26).b=6" \
     --rand FFF75C.w=236-23A --rand FFF754.w=234-23C --rand FFF75A.w=80-FF80:FF00 --rand "(a0+1A).b=0-FF" --rand "(a0+1).b=44-45" \
     --rand FFB008.w=2920-2960 --seed $((13380 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-l$i --delta --count 16 --value "(a0+A).b=4" --value "(a0+26).b=8" \
     --rand FFF754.w=2AE-2B2 --rand "(a0+2C).b=0-2" --rand "(a0+1A).b=0-FF" --rand FFB008.w=2920-2960 \
     --seed $((13400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-m$i --delta --count 4 --value "(a0+A).b=6" --value "(a0+26).b=0" \
     --rand FFB008.w=2938-293C --seed $((13420 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-n$i --delta --count 50 --value "(a0+A).b=6" --value "(a0+26).b=2" \
     --rand "(a0+1A).b=0-FF" --rand "(a0+1).b=44-45" --rand FFF750.w=28C0-29C0:100 --seed $((13440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-o$i --delta --count 10 --value "(a0+A).b=6" --value "(a0+26).b=2" \
     --rand "(a0+1A).b=FB-FF" --seed $((13460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-p$i --delta --count 40 --value "(a0+A).b=8" --value "(a0+34).l=FFFFD000" \
     --value "(a0+1C).b=2" --rand "(a0+25).b=0-6:2" --rand FFD001.b=44-45 --rand "(a0+32).w=0-1" --rand "(a0+36).b=0-1" \
     --rand "(a0+10).w=FC00-FC01" --rand "(a0+1B).b=0-7" --rand "(a0+1E).b=0-1" --seed $((13480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-v$i --delta --count 8 --value "(a0+A).b=8" --value "(a0+25).b=0" \
     --value "(a0+34).l=FFFFD000" --rand FFD001.b=44-45 --seed $((13500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-q$i --delta --count 30 --value "(a0+A).b=8" --value "(a0+25).b=2" \
     --value "(a0+10).w=FC00" --rand "(a0+8).w=28FE-2906" --rand "(a0+C).w=24F-252" --seed $((13520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-r$i --delta --count 30 --value "(a0+A).b=8" --value "(a0+25).b=2" \
     --value "(a0+10).w=400" --rand "(a0+8).w=297A-2982" --rand "(a0+C).w=24F-252" --seed $((13540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-s$i --delta --count 12 --value "(a0+A).b=8" --value "(a0+25).b=2" \
     --value "(a0+10).w=400" --value "(a0+C).w=240" --rand "(a0+8).w=2A08-2A10" --seed $((13560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-t$i --delta --count 12 --value "(a0+A).b=8" --value "(a0+25).b=2" \
     --value "(a0+10).w=FC00" --value "(a0+C).w=240" --rand "(a0+8).w=2870-2878" --seed $((13580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj55-u$i --delta --count 10 --value "(a0+A).b=8" --value "(a0+25).b=4" --value "(a0+32).w=0" \
     --value "(a0+1C).b=2" --rand "(a0+36).b=0-4" --rand "(a0+10).w=400-FC00:F800" --rand "(a0+1B).b=0-7" \
     --seed $((13600 + i)) > /dev/null
  i=$((i + 1))
done
# Chemical Plant's boss (Obj5D), from its fight: every state of every part, at the sides of the
# places and times each compares.
i=0
for b in $(ls "$ST"/Obj5D.bcpz*.nmds 2>/dev/null | awk 'NR % 170 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj5D-a$i --delta --count 2 --value "(a0+24).b=0" --rand "(a0+28).b=0-80:80" \
     --seed $((13700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-b$i --delta --count 60 --value "(a0+24).b=2" --value "(a0+34).l=FFFFD000" \
     --rand "(a0+25).b=0-6:2" --rand "(a0+38).w=4BE-4C1" --rand "(a0+22).b=0-83" --rand "(a0+20).b=0-F:F" --rand "(a0+3E).b=0-2" \
     --rand "(a0+2D).b=0-F" --rand "(a0+2E).b=0-1" --rand FFB008.w=2A00-2BA0 --rand "(a0+30).w=2A50-2B40" --rand FFFB22.w=0-1 \
     --rand "(a0+3F).b=0-FF" --seed $((13720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-c$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=2" --value "(a0+2D).b=0" \
     --value "(a0+22).b=0" --rand "(a0+30).w=2B2B-2B36" --rand "(a0+38).w=4BF-4C0" --seed $((13740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-d$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=2" --value "(a0+2D).b=8" \
     --value "(a0+22).b=1" --rand "(a0+30).w=2A4B-2A56" --rand "(a0+38).w=4BF-4C0" --seed $((13760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-e$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=6" --value "(a0+22).b=0" \
     --rand FFB008.w=29D4-29E4 --rand "(a0+30).w=2A26-2A2B" --seed $((13780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-f$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=6" --value "(a0+22).b=0" \
     --rand FFB008.w=2B1C-2B2C --rand "(a0+30).w=2B6D-2B71" --seed $((13800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-g$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=8" \
     --rand "(a0+3C).w=0-B3" --rand FFFE0F.b=0-8:8 --rand "(a0+22).b=80-83" --seed $((13820 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-h$i --delta --count 2 --value "(a0+24).b=2" --value "(a0+25).b=8" --value "(a0+3C).w=0" \
     --rand "(a0+22).b=80-83" --seed $((13840 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-i$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=A" \
     --rand "(a0+3C).w=FFDA-FFFF" --seed $((13860 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-j$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+25).b=A" \
     --rand "(a0+3C).w=0-39" --seed $((13880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-k$i --delta --count 16 --value "(a0+24).b=2" --value "(a0+25).b=C" \
     --value "(a0+34).l=FFFFD000" --rand FFEECA.w=2C2E-2C30:2 --rand "(a0+1).b=4-84:80" --seed $((13900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-l$i --delta --count 24 --value "(a0+24).b=14" --rand "(a0+30).b=0-3" \
     --rand "(a0+2A).w=0-1" --seed $((13920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-m$i --delta --count 24 --value "(a0+24).b=14" --value "(a0+30).b=F9" \
     --value "(a0+2A).w=0" --rand "(a0+C).w=576-584" --rand "(a0+12).w=0-400" --rand "(a0+10).w=FFFE-FFFF" \
     --seed $((13940 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-n$i --delta --count 16 --value "(a0+24).b=12" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --rand "(a0+22).b=0-80:80" --rand FFF636.l=0-FFFFFFFF --seed $((13960 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-o$i --delta --count 40 --value "(a0+24).b=4" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand "(a0+25).b=0-2:2" --rand "(a0+2C).w=0-C" \
     --rand FFD02E.b=0-1 --rand FFD122.b=0-80:80 --rand "(a0+22).b=0-80:80" --seed $((13980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-p$i --delta --count 50 --value "(a0+24).b=6" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand "(a0+25).b=0-4:2" --rand "(a0+30).b=1-2" \
     --rand "(a0+31).b=0-58:8" --rand "(a0+32).b=1-2" --rand FFD122.b=0-80:80 --rand "(a0+22).b=0-80:80" \
     --seed $((14000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-q$i --delta --count 12 --value "(a0+24).b=6" --value "(a0+25).b=2" --value "(a0+30).b=1" \
     --value FFD122.b=0 --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D \
     --rand "(a0+31).b=6-9" --seed $((14020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-r$i --delta --count 40 --value "(a0+24).b=8" --value "(a0+C).w=700" \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand "(a0+3C).b=0-1" \
     --rand "(a0+31).b=8-58:8" --rand FFC20C.w=708-758:8 --rand FFC200.b=5C-5D --rand FFD122.b=0-80:80 --rand "(a0+22).b=0-80:80" \
     --seed $((14040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-s$i --delta --count 40 --value "(a0+24).b=A" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --rand "(a0+25).b=0-4:2" --rand "(a0+30).b=1-2" --rand "(a0+3C).b=A-C" --rand "(a0+22).b=0-80:80" \
     --rand FFD001.b=4-5 --rand "(a0+1).b=4-5" --seed $((14060 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-t$i --delta --count 60 --value "(a0+24).b=10" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --rand "(a0+25).b=0-2:2" --rand FFD02E.b=0-FF --rand "(a0+2E).w=FF98-FFF8" --rand "(a0+2A).w=1-2" \
     --rand "(a0+22).b=0-80:80" --rand "(a0+1).b=4-5" --rand FFD001.b=4-5 --rand FFB008.w=2A00-2BA0 --rand FFD02D.b=0-F \
     --rand FFD008.w=2A28-2B70 --seed $((14080 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj5D.bcpz*.nmds 2>/dev/null | awk 'NR % 170 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj5D-ba$i --delta --count 30 --value "(a0+24).b=10" --value "(a0+25).b=2" \
     --value "(a0+22).b=0" --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --rand "(a0+2E).w=FFEC-FFF1" --rand FFD02E.b=4-14:10 \
     --rand FFD02D.b=0-2:2 --seed $((14100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bb$i --delta --count 30 --value "(a0+24).b=10" --value "(a0+25).b=2" \
     --value "(a0+22).b=0" --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --rand "(a0+2E).w=FFA6-FFAA" --rand FFD02E.b=4-14:10 \
     --rand "(a0+1).b=4-5" --seed $((14120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bc$i --delta --count 30 --value "(a0+24).b=10" --value "(a0+25).b=2" \
     --value "(a0+22).b=0" --value FFD02E.b=4 --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --rand "(a0+2E).w=FFBC-FFDA" \
     --rand "(a0+1).b=4-5" --rand FFD02D.b=0-2:2 --seed $((14140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bd$i --delta --count 30 --value "(a0+24).b=10" --value "(a0+25).b=2" \
     --value "(a0+22).b=0" --value FFD02E.b=4 --value "(a0+1).b=4" --value "(a0+2E).w=FFA8" --value FFD008.w=2B00 \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --rand FFB008.w=2AA2-2ACC --seed $((14160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-be$i --delta --count 30 --value "(a0+24).b=10" --value "(a0+25).b=2" \
     --value "(a0+22).b=0" --value FFD02E.b=4 --value "(a0+1).b=5" --value "(a0+2E).w=FFA8" --value FFD008.w=2B00 \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --rand FFB008.w=2B40-2B64 --seed $((14180 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bf$i --delta --count 40 --value "(a0+24).b=10" --value "(a0+25).b=A" \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --rand "(a0+2E).w=FFA0-FFF8:8" --rand "(a0+1).b=4-5" \
     --rand FFF636.l=0-FFFFFFFF --seed $((14200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bg$i --delta --count 50 --value "(a0+24).b=10" --value "(a0+25).b=6" \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand FFD12E.b=0-F \
     --rand "(a0+1C).b=A-17" --rand "(a0+22).b=0-80:80" --seed $((14220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bh$i --delta --count 16 --value "(a0+24).b=10" --value "(a0+25).b=6" \
     --value "(a0+1C).b=0" --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D \
     --rand FFD12E.b=0-F --seed $((14240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bi$i --delta --count 2 --value "(a0+24).b=10" --value "(a0+25).b=6" \
     --value "(a0+22).b=0" --value "(a0+34).l=FFFFD000" --value FFD034.l=0 --seed $((14260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bj$i --delta --count 20 --value "(a0+24).b=10" --value "(a0+25).b=4" \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand FFD12E.b=0-20:20 \
     --rand "(a0+1C).b=8-A" --rand "(a0+22).b=0-80:80" --seed $((14280 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bk$i --delta --count 8 --value "(a0+24).b=10" --value "(a0+25).b=8" \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand "(a0+2A).w=1-2" \
     --rand "(a0+22).b=0-80:80" --seed $((14300 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bl$i --delta --count 50 --value "(a0+24).b=C" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --value "(a0+17).b=4" --value "(a0+1C).b=19" \
     --rand "(a0+25).b=0-8:2" --rand FFD12D.b=0-4:4 --rand "(a0+C).w=500-520" --rand "(a0+12).w=0-400" --rand "(a0+2A).w=0-1" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=24-27" --rand "(a0+28).b=0-1" --rand "(a0+16).b=4-20:1C" --rand "(a0+8).w=2A50-2B80" \
     --seed $((14320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bm$i --delta --count 30 --value "(a0+24).b=C" --value "(a0+25).b=2" \
     --value "(a0+16).b=20" --value "(a0+17).b=4" --value "(a0+1C).b=19" --value "(a0+34).l=FFFFD000" --value FFD000.b=5D \
     --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand "(a0+C).w=4F0-512" --rand "(a0+12).w=0-400" --rand "(a0+8).w=2A50-2B80" \
     --seed $((14340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bn$i --delta --count 20 --value "(a0+24).b=C" --value "(a0+25).b=8" \
     --value "(a0+34).l=FFFFD000" --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand "(a0+1E).b=0-1" \
     --rand "(a0+1A).b=24-28" --seed $((14360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bo$i --delta --count 40 --value "(a0+24).b=C" --value "(a0+25).b=4" \
     --value "(a0+16).b=4" --value "(a0+17).b=4" --rand "(a0+28).b=0-1" --rand "(a0+1).b=4-5" --rand "(a0+C).w=4F0-528" \
     --rand "(a0+12).w=0-400" --rand "(a0+8).w=2A50-2B80" --rand FFF636.l=0-FFFFFFFF --seed $((14380 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bp$i --delta --count 20 --value "(a0+24).b=16" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --value "(a0+1B).b=0" --rand FFD03E.b=1E-1F --rand FFB024.b=2-4:2 --rand FFB064.b=2-4:2 \
     --rand "(a0+1C).b=0-4" --seed $((14400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bq$i --delta --count 40 --value "(a0+24).b=18" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --rand "(a0+22).b=0-80:80" --rand FFD022.b=0-80:80 --rand FFD02E.b=0-40:40 --rand "(a0+1E).b=0-1" \
     --rand "(a0+2A).b=0-2" --rand "(a0+1A).b=0-1" --seed $((14420 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-br$i --delta --count 8 --value "(a0+24).b=18" --value "(a0+22).b=0" \
     --value "(a0+1A).b=FF" --value "(a0+1E).b=1" --value "(a0+34).l=FFFFD000" --value FFD000.b=5D \
     --seed $((14440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bs$i --delta --count 20 --value "(a0+24).b=1A" --value "(a0+34).l=FFFFD000" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=2-4" --rand FFD000.b=0-5D:5D --seed $((14460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bu$i --delta --count 2 --value "(a0+24).b=2" --value "(a0+25).b=A" \
     --value "(a0+3C).w=FFFF" --seed $((14480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bv$i --delta --count 4 --value "(a0+24).b=8" --value "(a0+C).w=700" \
     --value "(a0+3C).b=0" --value "(a0+31).b=58" --value FFC20C.w=758 --value "(a0+34).l=FFFFD000" --value FFD000.b=5D \
     --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand FFC200.b=5C-5D --seed $((14500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj5D-bt$i --delta --count 4 --value "(a0+24).b=E" --value "(a0+34).l=FFFFD000" \
     --value FFD000.b=5D --value FFD034.l=FFFFD100 --value FFD100.b=5D --rand FFD122.b=0-80:80 --rand "(a0+22).b=0-80:80" \
     --rand "(a0+25).b=0-4:4" --seed $((14520 + i)) > /dev/null
  i=$((i + 1))
done

# Wing Fortress's boss (ObjC5), from its fight: every state of every part.
i=0
for b in $(ls "$ST"/ObjC5.bwfz*.nmds 2>/dev/null | awk 'NR % 210 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjC5-a$i --delta --count 12 --value "(a0+24).b=0" --rand "(a0+28).b=92-A2:2" \
     --seed $((14600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-b$i --delta --count 60 --value "(a0+24).b=2" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --value "(a0+8).w=2B00" --value "(a0+C).w=4B0" --rand "(a0+25).b=0-1E:2" \
     --rand "(a0+2A).w=0-1" --rand "(a0+21).b=1-3" --rand "(a0+20).b=0-6:6" --rand "(a0+30).b=0-2" --rand "(a0+22).b=0-7F" \
     --rand FFFB22.w=0-1 --rand "(a0+10).w=0-FFFF" --rand FFB008.w=2A80-2B80 --rand FFB048.w=2A80-2B80 --rand FFD0A2.b=0-4:4 \
     --rand "(a0+34).w=2AF8-2B00" --rand "(a0+36).w=2B00-2B08" --rand "(a0+1E).b=0-1" --rand "(a0+1C).b=0-1" \
     --seed $((14620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-c$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=2" \
     --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --value "(a0+8).w=2B00" --value "(a0+C).w=4B0" \
     --rand FFB008.w=2AD8-2B28 --rand FFB048.w=2AD8-2B28 --rand "(a0+22).b=0-7F" --seed $((14640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-d$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+2A).w=20" \
     --value "(a0+34).w=2AFF" --value "(a0+36).w=2B01" --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" \
     --rand "(a0+25).b=A-16:C" --rand "(a0+8).w=2AFE-2B02" --rand "(a0+10).w=0-FFFF:100" --seed $((14660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-e$i --delta --count 12 --value "(a0+24).b=2" --value "(a0+21).b=0" \
     --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+25).b=0-1C:2" --rand "(a0+22).b=0-7F" \
     --seed $((14680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-f$i --delta --count 16 --value "(a0+24).b=2" --value "(a0+25).b=1E" \
     --value "(a0+21).b=FF" --value "(a0+20).b=0" --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" \
     --rand "(a0+30).w=0-2" --rand "(a0+22).b=0-7F" --rand FFFE0F.b=0-8:8 --seed $((14700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-g$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+20).b=0" \
     --value "(a0+25).b=14" --value "(a0+21).b=3" --value "(a0+2A).w=9" --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" \
     --value "(a0+3E).w=D080" --rand "(a0+30).b=0-2" --rand "(a0+22).b=0-7F:10" --rand FFFB22.w=0-1 \
     --seed $((14720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-h$i --delta --count 40 --value "(a0+24).b=4" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --value "(a0+8).w=2B00" --value "(a0+C).w=4B0" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+2F).b=0-1" --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-5" --rand "(a0+30).b=0-2" --rand FFD022.b=0-20:20 \
     --rand "(a0+22).b=0-78:8" --rand FFB008.w=2AD0-2B30 --rand FFB00C.w=460-500 --rand FFB012.w=0-FFFF --rand FFB022.b=0-3 \
     --seed $((14740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-i$i --delta --count 50 --value "(a0+24).b=4" --value "(a0+25).b=4" \
     --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --value "(a0+8).w=2B00" --value "(a0+C).w=4B0" \
     --rand "(a0+2F).b=0-1" --rand "(a0+1E).b=FC-FF" --rand "(a0+1B).b=0-5" --rand "(a0+30).b=0-1" --rand "(a0+22).b=0-78:8" \
     --rand FFB008.w=2AD0-2B30 --rand FFB00C.w=460-500 --rand FFB012.w=0-FFFF --rand FFB022.b=0-3 \
     --seed $((14760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-j$i --delta --count 50 --value "(a0+24).b=6" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+25).b=0-8:2" --rand "(a0+2A).w=0-2" --rand "(a0+2E).b=0-3" \
     --rand "(a0+30).b=0-1" --rand "(a0+31).b=0-1" --rand "(a0+32).b=0-1" --rand FFD022.b=0-24:4 --rand FFD000.b=C4-C5 \
     --rand FFFE0F.b=0-8:8 --seed $((14780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-k$i --delta --count 30 --value "(a0+24).b=6" --value "(a0+25).b=6" --value "(a0+2A).w=1" \
     --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+2E).b=0-3" --rand "(a0+30).b=0-1" \
     --rand "(a0+31).b=0-1" --rand "(a0+32).b=0-1" --rand FFD022.b=0-4:4 --seed $((14800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-l$i --delta --count 60 --value "(a0+24).b=8" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --value "(a0+8).w=2B00" --value "(a0+C).w=4B0" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+2A).w=0-2" --rand "(a0+34).w=4AE-4B2" --rand FFD022.b=0-20:20 --rand "(a0+22).b=0-1F" --rand "(a0+10).w=0-FFFF" \
     --rand "(a0+1C).b=2-3" --rand "(a0+1E).b=0-1" --rand FFB008.w=2AD0-2B30 --rand FFB00C.w=460-500 --rand FFB012.w=0-FFFF \
     --rand FFB022.b=0-3 --seed $((14820 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-m$i --delta --count 12 --value "(a0+24).b=A" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+25).b=0-2:2" --rand FFD022.b=0-20:20 --rand FFD00C.w=400-500 \
     --seed $((14840 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-n$i --delta --count 16 --value "(a0+24).b=C" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+25).b=0-4:2" --rand FFD022.b=0-20:20 --rand FFD00C.w=400-500 \
     --seed $((14860 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-o$i --delta --count 50 --value "(a0+24).b=E" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+25).b=0-8:2" --rand "(a0+2A).w=0-1" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1B).b=1-3" --rand "(a0+2E).b=0-5" --rand "(a0+2F).b=0-1" --rand FFD022.b=0-F --seed $((14880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-p$i --delta --count 30 --value "(a0+24).b=E" --value "(a0+25).b=2" --value FFD022.b=0 \
     --value "(a0+2C).w=D000" --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+1E).b=FC-FF" --rand "(a0+1B).b=0-3" \
     --rand "(a0+2F).b=0-1" --seed $((14900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-q$i --delta --count 24 --value "(a0+24).b=10" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand "(a0+25).b=0-4:2" --rand "(a0+2A).w=0-1" --rand FFD022.b=0-20:20 \
     --rand "(a0+1C).b=0-1" --rand "(a0+1E).b=0-1" --seed $((14920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC5-r$i --delta --count 4 --value "(a0+24).b=12" --value "(a0+2C).w=D000" \
     --value "(a0+3C).w=D040" --value "(a0+3E).w=D080" --rand FFD00C.w=400-600 --seed $((14940 + i)) > /dev/null
  i=$((i + 1))
done
# Death Egg's robot (ObjC7), from its fight: the body with its parts at known places, its
# moves by script and place in it, then each part, the end and the start of the ending.
i=0
for b in $(ls "$ST"/ObjC7.bdez*.nmds 2>/dev/null | awk 'NR % 300 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjC7-a$i --delta --count 12 --value "(a0+24).b=0" --rand "(a0+28).b=2-1E:2" \
     --seed $((14960 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-b$i --delta --count 50 --value "(a0+24).b=2" --value "(a0+2C).l=D000D040" \
     --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" \
     --rand "(a0+25).b=0-A:2" --rand "(a0+1E).b=0-1" --rand "(a0+22).b=0-FF" --rand "(a0+21).b=1-3" --rand "(a0+20).b=0-16:16" \
     --rand "(a0+2A).b=0-2" --rand FFD160.b=0-2A:2A --rand FFFB22.w=0-1 --rand "(a0+26).b=0-3" --rand "(a0+1).b=4-5" \
     --seed $((14980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-c$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+2A).b=0" \
     --value "(a0+20).b=16" --value FFD160.b=0 --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" \
     --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" --rand "(a0+25).b=8-C:2" \
     --rand "(a0+21).b=0-1" --rand "(a0+22).b=0-7F" --seed $((15000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-d$i --delta --count 30 --value "(a0+1C).b=0" --value "(a0+24).b=2" --value "(a0+25).b=C" \
     --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" --value FFD160.b=2A --value "(a0+2C).l=D000D040" \
     --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" \
     --rand "(a0+1D).b=0-4:4" --rand "(a0+1E).b=0-1" --rand "(a0+1).b=4-5" --seed $((15020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-e$i --delta --count 40 --value "(a0+1C).b=0" --value "(a0+1D).b=2" --value "(a0+24).b=2" \
     --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" --value FFD160.b=2A \
     --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" \
     --value "(a0+3C).l=D200D240" --rand "(a0+1B).b=0-4" --rand "(a0+1F).b=0-1F" --rand "(a0+1).b=4-5" \
     --seed $((15040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-f$i --delta --count 40 --value "(a0+1C).b=0" --value "(a0+1D).b=2" --value "(a0+24).b=2" \
     --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" --value FFD160.b=2A \
     --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" \
     --value "(a0+3C).l=D200D240" --rand "(a0+1B).b=6-B" --rand "(a0+1F).b=0-1F" --rand "(a0+1).b=4-5" \
     --seed $((15060 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-g$i --delta --count 60 --value "(a0+1C).b=0" --value "(a0+1D).b=2" --value "(a0+24).b=2" \
     --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" --value FFD160.b=2A \
     --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" \
     --value "(a0+3C).l=D200D240" --rand "(a0+1B).b=D-12" --rand "(a0+1F).b=0-1F" --rand "(a0+1).b=4-5" \
     --seed $((15080 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-h$i --delta --count 40 --value "(a0+1C).b=0" --value "(a0+1D).b=2" --value "(a0+1F).b=0" \
     --value "(a0+24).b=2" --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" \
     --value FFD160.b=2A --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" \
     --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" --rand "(a0+1B).b=19-1B:2" --rand "(a0+1).b=4-5" \
     --seed $((15100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-i$i --delta --count 60 --value "(a0+1C).b=0" --value "(a0+1D).b=6" --value "(a0+24).b=2" \
     --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" --value FFD160.b=2A \
     --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" \
     --value "(a0+3C).l=D200D240" --rand "(a0+1B).b=0-5" --rand "(a0+1F).b=0-1F" --rand "(a0+1).b=4-5" \
     --seed $((15120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-j$i --delta --count 30 --value "(a0+1C).b=2" --value "(a0+24).b=2" --value "(a0+25).b=C" \
     --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" --value FFD160.b=2A --value "(a0+2C).l=D000D040" \
     --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" \
     --rand "(a0+1D).b=0-E:2" --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-3" --rand "(a0+1F).b=0-1F" --rand "(a0+1).b=4-5" \
     --rand "(a0+28).w=77E-781" --rand FFFE0F.b=0-3 --seed $((15140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-k$i --delta --count 20 --value "(a0+1C).b=2" --value "(a0+1D).b=4" \
     --value "(a0+1E).b=20" --value "(a0+24).b=2" --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" \
     --value "(a0+2A).b=0" --value FFD160.b=2A --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" \
     --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" --rand FFFE0F.b=0-20:20 \
     --rand "(a0+1).b=4-5" --seed $((15160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-l$i --delta --count 20 --value "(a0+1C).b=2" --value "(a0+1D).b=8" --value "(a0+24).b=2" \
     --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" --value FFD160.b=2A \
     --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" \
     --value "(a0+3C).l=D200D240" --rand "(a0+28).w=0-1:1" --rand "(a0+1).b=4-5" --seed $((15180 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-m$i --delta --count 60 --value "(a0+1C).b=2" --value "(a0+1D).b=C" \
     --value "(a0+8).w=780" --value "(a0+24).b=2" --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" \
     --value "(a0+2A).b=0" --value FFD160.b=2A --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" \
     --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" --rand "(a0+1B).b=0-9" \
     --rand "(a0+1F).b=0-1F" --rand "(a0+1).b=4-5" --rand FFB008.w=700-800 --rand FFB048.w=700-800 \
     --seed $((15200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-n$i --delta --count 60 --value "(a0+1C).b=4" --value "(a0+8).w=780" \
     --value "(a0+24).b=2" --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" --value "(a0+2A).b=0" \
     --value FFD160.b=2A --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" \
     --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" --rand "(a0+1D).b=0-A:2" --rand "(a0+1B).b=0-4" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1F).b=0-1F" --rand "(a0+1).b=4-5" --rand FFB008.w=700-800 --rand FFB048.w=700-800 \
     --seed $((15220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-o$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+25).b=E" \
     --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" \
     --value "(a0+3C).l=D200D240" --rand "(a0+1C).b=0-4:2" --rand "(a0+C).w=140-170" --rand "(a0+12).w=0-FFFF" \
     --rand "(a0+1E).b=0-1" --rand FFEE00.w=83E-841 --rand FFFE0F.b=0-8:8 --seed $((15240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-p$i --delta --count 20 --value "(a0+24).b=2" --value "(a0+25).b=E" --value "(a0+1C).b=0" \
     --value "(a0+C).w=15C" --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" --value "(a0+34).l=D100D140" \
     --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" --rand "(a0+12).w=0-1000" --seed $((15260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-q$i --delta --count 30 --value "(a0+24).b=20" --value "(a0+2A).w=20" \
     --rand "(a0+25).b=0-2:2" --rand FFFE0F.b=0-20:20 --rand FFB008.w=EBE-EC1 --rand "(a0+1E).b=1-2" --rand FFF626.w=3F-40 \
     --seed $((15280 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-r$i --delta --count 30 --value "(a0+2C).w=D000" --rand "(a0+24).b=4-16:2" \
     --rand "(a0+25).b=0-2:2" --rand FFD001.b=4-5 --rand FFD022.b=0-FF --rand "(a0+22).b=0-7F" --rand FFF660.w=B000-B040:40 \
     --seed $((15300 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-s$i --delta --count 60 --value "(a0+2C).w=D000" --value "(a0+8).w=780" \
     --value "(a0+C).w=140" --rand "(a0+24).b=8-14:C" --rand "(a0+25).b=0-8:2" --rand "(a0+2A).w=0-1" --rand FFD022.b=0-FF \
     --rand "(a0+22).b=0-7F" --rand FFB00C.w=20-240 --rand FFB008.w=700-800 --rand FFB048.w=700-800 --rand FFB04C.w=20-240 \
     --rand "(a0+1).b=4-5" --rand "(a0+2E).w=100-180" --seed $((15320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-t$i --delta --count 30 --value "(a0+24).b=E" --value "(a0+2C).w=D000" \
     --value FFF660.w=D040 --rand "(a0+25).b=0-8:2" --rand "(a0+2A).w=0-1" --rand FFD062.b=0-8:8 --rand "(a0+1E).b=0-1" \
     --rand "(a0+1B).b=0-7" --seed $((15340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-u$i --delta --count 20 --value "(a0+24).b=10" --value "(a0+2C).w=D000" \
     --rand "(a0+25).b=0-8:2" --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-1" --rand "(a0+1D).b=0-3" \
     --seed $((15360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-v$i --delta --count 40 --value "(a0+24).b=18" --value "(a0+2C).w=D000" \
     --rand "(a0+25).b=0-4:2" --rand "(a0+2A).w=0-1" --rand "(a0+26).b=0-1" --rand "(a0+27).b=0-18" --rand FFB010.w=0-FFFF \
     --rand "(a0+1E).b=0-1" --rand "(a0+3C).l=0-FFFFFFFF" --seed $((15380 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-w$i --delta --count 8 --value "(a0+24).b=18" --value "(a0+25).b=2" \
     --value "(a0+2C).w=D000" --value "(a0+2A).w=20" --rand FFB010.w=0-1 --rand FFB012.w=0-1 --rand "(a0+26).b=0-1" \
     --seed $((15400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-x$i --delta --count 16 --value "(a0+24).b=1A" --value "(a0+2C).w=D000" \
     --rand "(a0+25).b=0-2:2" --rand "(a0+2A).w=1-2" --rand FFD000.b=0-C7:C7 --seed $((15420 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-y$i --delta --count 50 --value "(a0+24).b=1C" --value "(a0+2C).w=D000" \
     --rand "(a0+25).b=0-6:2" --rand "(a0+2A).w=0-1" --rand FFD022.b=0-80:80 --rand "(a0+C).w=160-178" --rand "(a0+12).w=0-200" \
     --rand "(a0+1E).b=0-1" --rand "(a0+1A).b=3-7" --rand FFD001.b=4-5 --seed $((15440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-ia$i --delta --count 2 --value "(a0+1C).b=0" --value "(a0+1D).b=6" --value "(a0+1B).b=7" \
     --value "(a0+1F).b=0" --value "(a0+24).b=2" --value "(a0+25).b=C" --value "(a0+21).b=5" --value "(a0+20).b=16" \
     --value "(a0+2A).b=0" --value FFD160.b=2A --value "(a0+2C).l=D000D040" --value "(a0+30).l=D080D0C0" \
     --value "(a0+34).l=D100D140" --value "(a0+38).l=D180D1C0" --value "(a0+3C).l=D200D240" --rand "(a0+1).b=4-5" \
     --seed $((15460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-sa$i --delta --count 8 --value "(a0+2C).w=D000" --value "(a0+8).w=780" \
     --value "(a0+C).w=140" --value "(a0+25).b=4" --value "(a0+2A).w=0" --value FFB048.w=600 --rand "(a0+24).b=8-14:C" \
     --rand FFB008.w=600-640 --rand "(a0+1).b=4-5" --seed $((15480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjC7-z$i --delta --count 6 --value "(a0+24).b=1E" --rand "(a0+2A).w=0-1" \
     --seed $((15500 + i)) > /dev/null
  i=$((i + 1))
done

# The ending's objects, from the three endings: every state in each, PAL or not, with every
# step of their tables.
i=0
for b in $(ls "$ST"/ObjCA.end*.nmds 2>/dev/null | awk 'NR % 340 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjCA-a$i --delta --count 40 --rand "(a0+24).b=0-E:2" --rand "(a0+3C).w=0-2" \
     --rand "(a0+30).w=0-1" --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 --seed $((15520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCA-b$i --delta --count 12 --value "(a0+24).b=8" --rand "(a0+2E).w=0-10:4" \
     --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 --seed $((15540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCA-c$i --delta --count 12 --value "(a0+24).b=E" --value "(a0+3C).w=5" \
     --rand "(a0+32).w=E3F-E40" --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 --seed $((15560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCA-d$i --delta --count 12 --value "(a0+24).b=E" --value "(a0+3C).w=5" \
     --rand "(a0+32).w=113F-1140" --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 --seed $((15580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCA-e$i --delta --count 2 --value "(a0+24).b=8" --value "(a0+2E).w=10" --value FFF750.w=4 \
     --rand FFFFF8.b=80-C0:40 --seed $((15600 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjCB.end*.nmds 2>/dev/null | awk 'NR % 400 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjCB-a$i --delta --count 30 --rand "(a0+24).b=0-4:2" --rand FFF636.l=0-FFFFFFFF \
     --rand FFB134.b=0-1 --rand "(a0+8).w=0-FFFF" --rand "(a0+C).w=0-FFFF" --seed $((15620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCB-b$i --delta --count 12 --value "(a0+24).b=4" --value FFB134.b=FF \
     --value "(a0+10).w=FF00" --rand "(a0+8).w=FFDE-FFE3" --seed $((15640 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjCC.end*.nmds 2>/dev/null | awk 'NR % 130 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjCC-a$i --delta --count 40 --rand "(a0+24).b=0-2:2" --rand "(a0+25).b=0-A:2" \
     --rand "(a0+3C).w=0-1" --rand "(a0+32).w=0-C:4" --rand "(a0+31).b=0-1" --rand "(a0+30).b=0-1" --rand "(a0+35).b=0-2" \
     --rand FFFE19.b=0-FF:FF --rand FFFF70.w=0-2 --rand "(a0+8).w=9F-A0" --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 \
     --seed $((15660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCC-b$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+25).b=4" --value "(a0+3C).w=0" \
     --rand "(a0+32).w=0-1C" --rand FFFE19.b=0-FF:FF --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 \
     --seed $((15680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCC-c$i --delta --count 40 --value "(a0+24).b=2" --value "(a0+25).b=6" --value "(a0+3C).w=9" \
     --value "(a0+31).b=0" --value FFFE19.b=FF --rand "(a0+32).w=0-7C:4" --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 \
     --seed $((15700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCC-d$i --delta --count 16 --value "(a0+24).b=2" --value "(a0+25).b=8" --value "(a0+3C).w=0" \
     --rand "(a0+32).w=0-1C:4" --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 --seed $((15720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCC-e$i --delta --count 16 --value "(a0+24).b=2" --value "(a0+25).b=A" --value "(a0+31).b=0" \
     --value FFFE19.b=FF --rand "(a0+32).w=0-24:4" --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 \
     --seed $((15740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCC-f$i --delta --count 30 --value "(a0+24).b=2" --value "(a0+25).b=2" --value "(a0+30).w=0" \
     --rand "(a0+3C).w=0-1" --rand "(a0+32).w=0-2" --rand "(a0+35).b=0-1" --rand FFFE19.b=0-FF:FF --rand FFF750.w=0-4:2 \
     --rand FFFFF8.b=80-C0:40 --seed $((15760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCC-g$i --delta --count 8 --value "(a0+24).b=2" --value "(a0+25).b=6" --value "(a0+3C).w=0" \
     --rand FFFE19.b=0-FF:FF --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 --seed $((15780 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjCD.end*.nmds 2>/dev/null | awk 'NR % 400 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjCD-a$i --delta --count 30 --rand "(a0+24).b=0-2:2" --rand "(a0+25).b=0-4:2" \
     --rand "(a0+3C).w=0-1" --rand FFF636.l=0-FFFFFFFF --rand "(a0+32).w=40-60" --rand "(a0+C).w=40-60" \
     --seed $((15800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjCD-b$i --delta --count 12 --value "(a0+24).b=2" --value "(a0+25).b=4" \
     --rand "(a0+3C).w=0-1" --seed $((15820 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjCE.end*.nmds 2>/dev/null | awk 'NR % 8 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjCE-a$i --delta --count 30 --value "(a0+2C).w=B080" --rand "(a0+24).b=0-6:2" \
     --rand "(a0+3C).w=0-1" --rand "(a0+34).w=0-4:2" --rand FFB0A2.b=0-8:8 --rand FFE000.w=0-FFFF --rand FFF616.w=0-FFFF \
     --rand FFF750.w=0-4:2 --rand FFFFF8.b=80-C0:40 --seed $((15840 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjCF.end*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjCF-a$i --delta --count 10 --rand "(a0+24).b=0-2:2" --rand "(a0+1E).b=0-1" \
     --rand "(a0+1C).b=0-2" --rand FFE000.w=0-FFFF --rand FFF616.w=0-FFFF --seed $((15860 + i)) > /dev/null
  i=$((i + 1))
done

# The palettes (palfade.c): the steps of each fade on random colors and on ones at the edges
# of each part, with and without water, over ranges of any start; any palette loaded.
i=0
for b in $(ls "$ST"/Pal_FadeFromBlack.UpdateAllColours.attract*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromBlack.UpdateAllColours-a$i --delta --count 30 --value FFF626.b=0 \
     --value FFF627.b=6 --rand FFFB00.w=0-EEE:2 --rand FFFB80.w=0-EEE:2 --rand FFFB02.w=0-EEE:2 --rand FFFB82.w=0-EEE:2 \
     --rand FFFB04.w=0-EEE:2 --rand FFFB84.w=0-EEE:2 --rand FFFB06.w=0-EEE:2 --rand FFFB86.w=0-EEE:2 --rand FFFB08.w=0-EEE:2 \
     --rand FFFB88.w=0-EEE:2 --rand FFFB0A.w=0-EEE:2 --rand FFFB8A.w=0-EEE:2 --rand FFFB0C.w=0-EEE:2 --rand FFFB8C.w=0-EEE:2 \
     --rand FFF730.b=0-1 --seed $((15880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromBlack.UpdateAllColours-b$i --delta --count 20 --value FFF626.b=0 \
     --value FFF627.b=6 --value FFF730.b=1 --rand FFF080.w=0-EEE:2 --rand FFF000.w=0-EEE:2 --rand FFF082.w=0-EEE:2 \
     --rand FFF002.w=0-EEE:2 --rand FFF084.w=0-EEE:2 --rand FFF004.w=0-EEE:2 --rand FFF086.w=0-EEE:2 --rand FFF006.w=0-EEE:2 \
     --rand FFF088.w=0-EEE:2 --rand FFF008.w=0-EEE:2 --rand FFF08A.w=0-EEE:2 --rand FFF00A.w=0-EEE:2 --rand FFF08C.w=0-EEE:2 \
     --rand FFF00C.w=0-EEE:2 --seed $((15900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromBlack.UpdateAllColours-c$i --delta --count 20 --value FFF626.b=0 \
     --value FFF627.b=6 --rand FFFB00.w=0-EEE:222 --rand FFFB80.w=0-EEE:222 --rand FFFB02.w=0-EEE:222 --rand FFFB82.w=0-EEE:222 \
     --rand FFFB04.w=0-EEE:222 --rand FFFB84.w=0-EEE:222 --rand FFFB06.w=0-EEE:222 --rand FFFB86.w=0-EEE:222 \
     --rand FFFB08.w=0-EEE:222 --rand FFFB88.w=0-EEE:222 --rand FFFB0A.w=0-EEE:222 --rand FFFB8A.w=0-EEE:222 \
     --rand FFFB0C.w=0-EEE:222 --rand FFFB8C.w=0-EEE:222 --rand FFF730.b=0-1 --seed $((15920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromBlack.UpdateAllColours-d$i --delta --count 10 --rand FFF626.b=0-40:2 \
     --rand FFF627.b=0-1F --rand FFF730.b=0-1 --seed $((15940 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Pal_FadeToBlack.UpdateAllColours.attract*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Pal_FadeToBlack.UpdateAllColours-a$i --delta --count 30 --value FFF626.b=0 --value FFF627.b=6 \
     --rand FFFB00.w=0-EEE:2 --rand FFFB80.w=0-EEE:2 --rand FFFB02.w=0-EEE:2 --rand FFFB82.w=0-EEE:2 --rand FFFB04.w=0-EEE:2 \
     --rand FFFB84.w=0-EEE:2 --rand FFFB06.w=0-EEE:2 --rand FFFB86.w=0-EEE:2 --rand FFFB08.w=0-EEE:2 --rand FFFB88.w=0-EEE:2 \
     --rand FFFB0A.w=0-EEE:2 --rand FFFB8A.w=0-EEE:2 --rand FFFB0C.w=0-EEE:2 --rand FFFB8C.w=0-EEE:2 --rand FFF730.b=0-1 \
     --seed $((15960 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeToBlack.UpdateAllColours-b$i --delta --count 20 --value FFF626.b=0 --value FFF627.b=6 \
     --value FFF730.b=1 --rand FFF080.w=0-EEE:2 --rand FFF000.w=0-EEE:2 --rand FFF082.w=0-EEE:2 --rand FFF002.w=0-EEE:2 \
     --rand FFF084.w=0-EEE:2 --rand FFF004.w=0-EEE:2 --rand FFF086.w=0-EEE:2 --rand FFF006.w=0-EEE:2 --rand FFF088.w=0-EEE:2 \
     --rand FFF008.w=0-EEE:2 --rand FFF08A.w=0-EEE:2 --rand FFF00A.w=0-EEE:2 --rand FFF08C.w=0-EEE:2 --rand FFF00C.w=0-EEE:2 \
     --seed $((15980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeToBlack.UpdateAllColours-c$i --delta --count 20 --value FFF626.b=0 --value FFF627.b=6 \
     --rand FFFB00.w=0-EEE:222 --rand FFFB80.w=0-EEE:222 --rand FFFB02.w=0-EEE:222 --rand FFFB82.w=0-EEE:222 \
     --rand FFFB04.w=0-EEE:222 --rand FFFB84.w=0-EEE:222 --rand FFFB06.w=0-EEE:222 --rand FFFB86.w=0-EEE:222 \
     --rand FFFB08.w=0-EEE:222 --rand FFFB88.w=0-EEE:222 --rand FFFB0A.w=0-EEE:222 --rand FFFB8A.w=0-EEE:222 \
     --rand FFFB0C.w=0-EEE:222 --rand FFFB8C.w=0-EEE:222 --rand FFF730.b=0-1 --seed $((16000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeToBlack.UpdateAllColours-d$i --delta --count 10 --rand FFF626.b=0-40:2 \
     --rand FFF627.b=0-1F --rand FFF730.b=0-1 --seed $((16020 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Pal_FadeFromWhite.UpdateAllColours.ss*.nmds 2>/dev/null | awk 'NR % 6 == 1'); do
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromWhite.UpdateAllColours-a$i --delta --count 30 --value FFF626.b=0 \
     --value FFF627.b=6 --rand FFFB00.w=0-EEE:2 --rand FFFB80.w=0-EEE:2 --rand FFFB02.w=0-EEE:2 --rand FFFB82.w=0-EEE:2 \
     --rand FFFB04.w=0-EEE:2 --rand FFFB84.w=0-EEE:2 --rand FFFB06.w=0-EEE:2 --rand FFFB86.w=0-EEE:2 --rand FFFB08.w=0-EEE:2 \
     --rand FFFB88.w=0-EEE:2 --rand FFFB0A.w=0-EEE:2 --rand FFFB8A.w=0-EEE:2 --rand FFFB0C.w=0-EEE:2 --rand FFFB8C.w=0-EEE:2 \
     --rand FFF730.b=0-1 --seed $((16040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromWhite.UpdateAllColours-b$i --delta --count 20 --value FFF626.b=0 \
     --value FFF627.b=6 --value FFF730.b=1 --rand FFF080.w=0-EEE:2 --rand FFF000.w=0-EEE:2 --rand FFF082.w=0-EEE:2 \
     --rand FFF002.w=0-EEE:2 --rand FFF084.w=0-EEE:2 --rand FFF004.w=0-EEE:2 --rand FFF086.w=0-EEE:2 --rand FFF006.w=0-EEE:2 \
     --rand FFF088.w=0-EEE:2 --rand FFF008.w=0-EEE:2 --rand FFF08A.w=0-EEE:2 --rand FFF00A.w=0-EEE:2 --rand FFF08C.w=0-EEE:2 \
     --rand FFF00C.w=0-EEE:2 --seed $((16060 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromWhite.UpdateAllColours-c$i --delta --count 20 --value FFF626.b=0 \
     --value FFF627.b=6 --rand FFFB00.w=0-EEE:222 --rand FFFB80.w=0-EEE:222 --rand FFFB02.w=0-EEE:222 --rand FFFB82.w=0-EEE:222 \
     --rand FFFB04.w=0-EEE:222 --rand FFFB84.w=0-EEE:222 --rand FFFB06.w=0-EEE:222 --rand FFFB86.w=0-EEE:222 \
     --rand FFFB08.w=0-EEE:222 --rand FFFB88.w=0-EEE:222 --rand FFFB0A.w=0-EEE:222 --rand FFFB8A.w=0-EEE:222 \
     --rand FFFB0C.w=0-EEE:222 --rand FFFB8C.w=0-EEE:222 --rand FFF730.b=0-1 --seed $((16080 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromWhite.UpdateAllColours-d$i --delta --count 10 --rand FFF626.b=0-40:2 \
     --rand FFF627.b=0-1F --rand FFF730.b=0-1 --seed $((16100 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Pal_FadeToWhite.UpdateAllColours.ss*.nmds 2>/dev/null | awk 'NR % 6 == 1'); do
  statefuzz "$b" --out "$FZ" --name Pal_FadeToWhite.UpdateAllColours-a$i --delta --count 30 --value FFF626.b=0 --value FFF627.b=6 \
     --rand FFFB00.w=0-EEE:2 --rand FFFB80.w=0-EEE:2 --rand FFFB02.w=0-EEE:2 --rand FFFB82.w=0-EEE:2 --rand FFFB04.w=0-EEE:2 \
     --rand FFFB84.w=0-EEE:2 --rand FFFB06.w=0-EEE:2 --rand FFFB86.w=0-EEE:2 --rand FFFB08.w=0-EEE:2 --rand FFFB88.w=0-EEE:2 \
     --rand FFFB0A.w=0-EEE:2 --rand FFFB8A.w=0-EEE:2 --rand FFFB0C.w=0-EEE:2 --rand FFFB8C.w=0-EEE:2 --rand FFF730.b=0-1 \
     --seed $((16120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeToWhite.UpdateAllColours-b$i --delta --count 20 --value FFF626.b=0 --value FFF627.b=6 \
     --value FFF730.b=1 --rand FFF080.w=0-EEE:2 --rand FFF000.w=0-EEE:2 --rand FFF082.w=0-EEE:2 --rand FFF002.w=0-EEE:2 \
     --rand FFF084.w=0-EEE:2 --rand FFF004.w=0-EEE:2 --rand FFF086.w=0-EEE:2 --rand FFF006.w=0-EEE:2 --rand FFF088.w=0-EEE:2 \
     --rand FFF008.w=0-EEE:2 --rand FFF08A.w=0-EEE:2 --rand FFF00A.w=0-EEE:2 --rand FFF08C.w=0-EEE:2 --rand FFF00C.w=0-EEE:2 \
     --seed $((16140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeToWhite.UpdateAllColours-c$i --delta --count 20 --value FFF626.b=0 --value FFF627.b=6 \
     --rand FFFB00.w=0-EEE:222 --rand FFFB80.w=0-EEE:222 --rand FFFB02.w=0-EEE:222 --rand FFFB82.w=0-EEE:222 \
     --rand FFFB04.w=0-EEE:222 --rand FFFB84.w=0-EEE:222 --rand FFFB06.w=0-EEE:222 --rand FFFB86.w=0-EEE:222 \
     --rand FFFB08.w=0-EEE:222 --rand FFFB88.w=0-EEE:222 --rand FFFB0A.w=0-EEE:222 --rand FFFB8A.w=0-EEE:222 \
     --rand FFFB0C.w=0-EEE:222 --rand FFFB8C.w=0-EEE:222 --rand FFF730.b=0-1 --seed $((16160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeToWhite.UpdateAllColours-d$i --delta --count 10 --rand FFF626.b=0-40:2 \
     --rand FFF627.b=0-1F --rand FFF730.b=0-1 --seed $((16180 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Pal_FadeToWhite.UpdateColour.ss*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Pal_FadeToWhite.UpdateColour-a$i --delta --count 60 --rand "(a0+0).w=0-EEE:2" \
     --seed $((16200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeToWhite.UpdateColour-b$i --delta --count 60 --rand "(a0+0).w=0-EEE:22" \
     --seed $((16220 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/PalLoad_ForFade.attract*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name PalLoad_ForFade-a$i --delta --count 50 --rand d0.w=0-27 --seed $((16240 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/PalLoad_Now.attract*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name PalLoad_Now-a$i --delta --count 50 --rand d0.w=0-27 --seed $((16260 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/PalLoad_Water_Now.attract*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name PalLoad_Water_Now-a$i --delta --count 50 --rand d0.w=0-27 --seed $((16280 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/PalLoad_Water_ForFade.attract*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name PalLoad_Water_ForFade-a$i --delta --count 50 --rand d0.w=0-27 \
     --seed $((16300 + i)) > /dev/null
  i=$((i + 1))
done
# The DMA queue (dma.c): any slot, the last one and none left; and the queue full.
i=0
for b in $(ls "$ST"/QueueDMATransfer.ehz*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name QueueDMATransfer-a$i --delta --count 60 --rand FFDCFC.l=FFFFDC00-FFFFDCFC:E \
     --rand d1.l=0-FFFFFF --rand d2.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF --seed $((16320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name QueueDMATransfer-b$i --delta --count 10 --rand FFDCFC.l=FFFFDCEE-FFFFDCFC:E \
     --rand d1.l=FF0000-FFFFFF:2 --rand d2.w=0-FFFF:20 --rand d3.w=0-800 --seed $((16340 + i)) > /dev/null
  i=$((i + 1))
done
b=$(first "$ST"/ProcessDMAQueue.ehz*.nmds)
w=(9310 9400 9500 9600 9700 4000 0080); v=()
for ((k = 0; k < 126; k += 2)); do v+=(--value "$(printf 'FFDC%02X.l=%s%s' $((2 * k)) "${w[k % 7]}" "${w[(k + 1) % 7]}")"); done
"$T/nmd-statefuzz" "$b" --out "$TMPF" --name dma1 --count 1 "${v[@]:0:32}" > /dev/null
"$T/nmd-statefuzz" "$TMPF/dma1.00000.nmds" --out "$TMPF" --name dma2 --count 1 "${v[@]:32:32}" > /dev/null
"$T/nmd-statefuzz" "$TMPF/dma2.00000.nmds" --out "$TMPF" --name dma3 --count 1 "${v[@]:64:32}" > /dev/null
statefuzz "$TMPF/dma3.00000.nmds" --out "$FZ" --name ProcessDMAQueue-full --count 1 "${v[@]:96}" > /dev/null
# The water, the wind and the oil (water.c): each zone with water and each act; the wind's two
# areas and their edges; the oil's chunks, at every speed around the stop, with every pad.
i=0
for b in $(ls "$ST"/UpdateWaterSurface.arz*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name UpdateWaterSurface-a$i --delta --count 20 --rand FFF730.b=0-1 --rand FFFE05.b=0-1 \
     --rand FFEE00.w=0-FFFF --seed $((16360 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/WaterEffects.arz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name WaterEffects-a$i --delta --count 60 --rand FFF730.b=0-1 --rand FFEEDC.b=0-1 \
     --rand FFB024.b=0-8:2 --rand FFFE10.b=8-F --rand FFFE11.b=0-1 --rand FFF648.w=0-800 --rand FFF64A.w=0-800 --rand FFF64C.b=0-2 \
     --rand FFEE04.w=0-800 --rand FFFE60.b=0-FF --rand FFEE00.w=1DD0-1DF0 --seed $((16380 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-b$i --delta --count 40 --value FFF730.b=1 --value FFEEDC.b=0 --value FFB024.b=2 \
     --value FFFE10.w=D01 --rand FFF648.w=50F-512 --rand FFF64A.w=50F-512 --rand FFF64C.b=0-2 --rand FFEE04.w=42F-514 \
     --rand FFFE60.b=0-FF --rand FFEE00.w=1DDE-1DE1 --seed $((16400 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-c$i --delta --count 30 --value FFF730.b=1 --value FFFE10.w=F00 --value FFF64C.b=0 \
     --rand FFF648.w=500-503 --rand FFEE04.w=420-424 --seed $((16420 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-d$i --delta --count 30 --value FFF730.b=1 --value FFFE10.w=F00 --value FFF64C.b=0 \
     --rand FFF648.w=500-503 --rand FFEE04.w=4FE-505 --seed $((16440 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/WaterEffects.wfz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name WaterEffects-wa$i --delta --count 60 --value FFF730.b=0 --value FFFE10.b=6 --rand FFFE08.w=0-1 \
     --rand FFF7C9.b=0-1 --rand FFF7C7.b=0-1 --rand FFB024.b=0-6:2 --rand FFB008.w=14F0-1B10 --rand FFB00C.w=3E0-5A0 \
     --rand FFF604.b=0-3 --seed $((16460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-wb$i --delta --count 60 --value FFF730.b=0 --value FFFE10.b=6 --value FFFE08.w=0 \
     --rand FFF7C9.b=0-1 --rand FFF7C7.b=0-1 --rand FFB024.b=0-6:2 --rand FFB008.w=20E0-2510 --rand FFB00C.w=600-690 \
     --rand FFF604.b=0-3 --seed $((16480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-wc$i --delta --count 40 --value FFF730.b=0 --value FFFE10.b=6 --value FFFE08.w=0 \
     --value FFF7C9.b=0 --value FFB024.b=2 --value FFB00C.w=400 --rand FFF7C7.b=0-1 --rand FFB008.w=150E-1512 --rand FFF604.b=0-3 \
     --seed $((16500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-wd$i --delta --count 40 --value FFF730.b=0 --value FFFE10.b=6 --value FFFE08.w=0 \
     --value FFF7C9.b=0 --value FFB024.b=2 --value FFB008.w=1AEF --rand FFF7C7.b=0-1 --rand FFB00C.w=57D-582 --rand FFF604.b=0-3 \
     --seed $((16520 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/WaterEffects.ooz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name WaterEffects-oa$i --delta --count 80 --value FFFE10.b=A --rand FF8000.b=2F-3C \
     --rand FFB014.w=0-FFFF --rand FFB054.w=0-FFFF --rand FFB008.w=0-7F --rand FFB00C.w=0-7F --rand FFB048.w=0-7F \
     --rand FFB04C.w=0-7F --rand FFB022.b=0-3 --rand FFB062.b=0-3 --rand FFB02B.b=0-80:80 --rand FFB06B.b=0-80:80 \
     --rand FFF602.b=0-F --rand FFF66A.b=0-F --rand FFFE0F.b=0-3 --seed $((16540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-ob$i --delta --count 40 --value FFFE10.b=A --rand FF8000.b=C7-C8 \
     --rand FFB014.w=0-C --rand FFB054.w=FFF4-FFFF --rand FFB008.w=0-7F --rand FFB00C.w=0-7F --rand FFB048.w=0-7F \
     --rand FFB04C.w=0-7F --rand FFB022.b=0-3 --rand FFB062.b=0-3 --rand FFB02B.b=0-80:80 --rand FFB06B.b=0-80:80 \
     --rand FFF602.b=0-F --rand FFF66A.b=0-F --rand FFFE0F.b=0-3 --seed $((16560 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-oc$i --delta --count 40 --value FFFE10.b=A --rand FF8000.b=D7-D8 \
     --rand FFB014.w=0-C --rand FFB054.w=FFF4-FFFF --rand FFB008.w=0-7F --rand FFB00C.w=0-7F --rand FFB048.w=0-7F \
     --rand FFB04C.w=0-7F --rand FFB022.b=0-3 --rand FFB062.b=0-3 --rand FFB02B.b=0-80:80 --rand FFB06B.b=0-80:80 \
     --rand FFF602.b=0-F --rand FFF66A.b=0-F --rand FFFE0F.b=0-3 --seed $((16580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-od$i --delta --count 40 --value FFFE10.b=A --rand FF8000.b=E6-EB:5 \
     --rand FFB014.w=FFF4-FFFF --rand FFB054.w=0-C --rand FFB008.w=0-7F --rand FFB00C.w=0-7F --rand FFB048.w=0-7F \
     --rand FFB04C.w=0-7F --rand FFB022.b=0-3 --rand FFB062.b=0-3 --rand FFB02B.b=0-80:80 --rand FFB06B.b=0-80:80 \
     --rand FFF602.b=0-F --rand FFF66A.b=0-F --rand FFFE0F.b=0-3 --seed $((16600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-oe$i --delta --count 60 --value FFFE10.b=A --rand FF8000.b=2F-3C \
     --rand FFB014.w=0-C --rand FFB054.w=FFF4-FFFF --rand FFB008.w=0-7F --rand FFB00C.w=0-7F --rand FFB048.w=0-7F \
     --rand FFB04C.w=0-7F --rand FFB022.b=0-3 --rand FFB062.b=0-3 --rand FFB02B.b=0-80:80 --rand FFB06B.b=0-80:80 \
     --rand FFF602.b=0-F --rand FFF66A.b=0-F --rand FFFE0F.b=0-3 --seed $((16620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name WaterEffects-of$i --delta --count 40 --value FFFE10.b=A --rand FF8000.b=BD-CE:11 \
     --rand FFB014.w=700-900:80 --rand FFB054.w=F700-F900:80 --rand FFB008.w=0-7F --rand FFB00C.w=0-7F --rand FFB048.w=0-7F \
     --rand FFB04C.w=0-7F --rand FFB022.b=0-3 --rand FFB062.b=0-3 --rand FFB02B.b=0-80:80 --rand FFB06B.b=0-80:80 \
     --rand FFF602.b=0-F --rand FFF66A.b=0-F --rand FFFE0F.b=0-3 --seed $((16640 + i)) > /dev/null
  i=$((i + 1))
done
# The demos (demo.c): each script, an entry over or not, start pressed, an ending's demo.
i=0
for b in $(ls "$ST"/MoveSonicInDemo.ehz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name MoveSonicInDemo-a$i --delta --count 50 --rand FFFFF0.w=0-1 --rand FFF605.b=0-80:80 \
     --rand FFF607.b=0-80:80 --rand FFF600.b=8-10:8 --rand FFFE10.b=0-10 --rand FFF790.w=0-20:2 --rand FFF792.b=0-1 \
     --rand FFF732.w=0-20:2 --rand FFF734.b=0-1 --seed $((16660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name MoveSonicInDemo-b$i --delta --count 20 --value FFFFF0.w=FFFF --rand FFF605.b=0-80:80 \
     --rand FFF600.b=8-10:8 --rand FFFE10.b=0-1 --rand FFF790.w=0-20:2 --rand FFF792.b=0-1 --rand FFF732.w=0-20:2 \
     --rand FFF734.b=0-1 --seed $((16680 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/PauseGame.ehz*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name PauseGame-a$i --delta --count 10 --value FFFE12.b=0 --rand FFF63A.w=0-1 --rand FFF605.b=0-FF \
     --rand FFF607.b=0-FF --seed $((16700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name PauseGame-b$i --delta --count 10 --value FFF63A.w=0 --rand FFFE12.b=0-3 --rand FFF605.b=0-7F \
     --rand FFF607.b=0-7F --seed $((16720 + i)) > /dev/null
  i=$((i + 1))
done
# The level's small parts (levelframe.c).
i=0
for b in $(ls "$ST"/LoadCollisionIndexes.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name LoadCollisionIndexes-a$i --delta --count 24 --rand FFFE10.b=0-10 \
     --seed $((16740 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/OscillateNumInit.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name OscillateNumInit-a$i --delta --count 4 --rand d1.l=0-FFFFFFFF \
     --seed $((16760 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/OscillateNumDo.ehz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name OscillateNumDo-a$i --delta --count 60 --rand FFFFD8.w=0-1 --rand FFB024.b=0-8:2 \
     --rand FFFE5E.w=0-FFFF --rand FFFE60.l=0-FFFFFFFF --rand FFFE64.l=0-FFFFFFFF --rand FFFE68.l=0-FFFFFFFF \
     --rand FFFE6C.l=0-FFFFFFFF --rand FFFE70.l=0-FFFFFFFF --rand FFFE74.l=0-FFFFFFFF --rand FFFE78.l=0-FFFFFFFF \
     --rand FFFE7C.l=0-FFFFFFFF --rand FFFE80.l=0-FFFFFFFF --rand FFFE84.l=0-FFFFFFFF --rand FFFE88.l=0-FFFFFFFF \
     --rand FFFE8C.l=0-FFFFFFFF --rand FFFE90.l=0-FFFFFFFF --seed $((16780 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name OscillateNumDo-b$i --delta --count 60 --rand FFFE5E.w=0-FFFF --rand FFFE60.b=0-FF \
     --rand FFFE64.b=0-FF --rand FFFE68.b=0-FF --rand FFFE6C.b=0-FF --rand FFFE70.b=0-FF --rand FFFE74.b=0-FF --rand FFFE78.b=0-FF \
     --rand FFFE7C.b=0-FF --rand FFFE80.b=0-FF --rand FFFE84.b=0-FF --rand FFFE88.b=0-FF --rand FFFE8C.b=0-FF --rand FFFE90.b=0-FF \
     --rand FFFE94.b=0-FF --rand FFFE98.b=0-FF --seed $((16800 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ChangeRingFrame.ehz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name ChangeRingFrame-a$i --delta --count 60 --rand FFFEA0.b=0-1 --rand FFFEA1.b=0-7 \
     --rand FFFEA2.b=0-1 --rand FFFEA3.b=0-3 --rand FFFEA4.b=0-1 --rand FFFEA5.b=0-5 --rand FFFEA6.b=0-3 --rand FFFEA8.w=0-FFFF \
     --seed $((16820 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SetLevelEndType.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name SetLevelEndType-a$i --delta --count 90 --rand FFFFD8.w=0-1 --rand FFFE10.b=0-10 \
     --rand FFFE11.b=0-1 --seed $((16840 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SetLevelEndType-b$i --delta --count 60 --value FFFFD8.w=0 --rand FFFE10.b=0-10 \
     --rand FFFE11.b=0-1 --seed $((16860 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/CheckLoadSignpostArt.ehz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name CheckLoadSignpostArt-a$i --delta --count 60 --rand FFFFC8.w=0-1 --rand FFFE08.w=0-1 \
     --rand FFFFD8.w=0-1 --rand FFEE00.w=EFF-F03 --rand FFEECA.w=FFF-1002 --rand FFEEC8.w=EFF-F02 --rand FFFE1E.b=0-1 \
     --rand FFEE20.w=EFF-F03 --rand FFEEFA.w=FFF-1002 --rand FFEEF8.w=EFF-F02 --rand FFFECA.b=0-1 \
     --seed $((16880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckLoadSignpostArt-b$i --delta --count 80 --value FFFFC8.w=1 --value FFFE08.w=0 \
     --rand FFFFD8.w=0-1 --rand FFEE00.w=EFF-F03 --rand FFEECA.w=FFF-1002 --rand FFEEC8.w=EFF-F02 --rand FFFE1E.b=0-1 \
     --rand FFEE20.w=EFF-F03 --rand FFEEFA.w=FFF-1002 --rand FFEEF8.w=EFF-F02 --rand FFFECA.b=0-1 \
     --seed $((16900 + i)) > /dev/null
  i=$((i + 1))
done

# The level's loading (levelsetup.c): every zone and act, in one and two players (a zone
# without two players would run LoadLevelBlocks_2P over the RAM), from a star post or not.
i=0
for b in $(ls "$ST"/LevelSizeLoad.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name LevelSizeLoad-a$i --delta --count 90 --value FFFE30.b=0 --rand FFFE10.b=0-10 \
     --rand FFFE11.b=0-1 --seed $((16920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name LevelSizeLoad-b$i --delta --count 60 --value FFFE30.b=1 --rand FFFE10.b=0-10 \
     --rand FFFE11.b=0-1 --rand FFFE32.w=0-3FFF --rand FFFE34.w=0-7FF --rand FFFE3C.w=0-3FFF --rand FFFE3E.w=0-7FF \
     --rand FFFE4C.w=0-7FF --seed $((16940 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/DrawInitialBG.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name DrawInitialBG-a$i --delta --count 24 --rand FFFE10.b=0-10 --rand FFFFD8.w=0-1 \
     --rand FFEE08.w=0-3FFF --rand FFEE0C.w=0-7FF --seed $((16960 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DrawInitialBG-b$i --delta --count 6 --value FFFE10.b=B --value FFFFD8.w=1 \
     --rand FFEE08.w=0-3FFF --rand FFEE0C.w=0-7FF --seed $((16980 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/loadZoneBlockMaps.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name loadZoneBlockMaps-a$i --delta --count 45 --rand FFFE10.b=0-10 --rand FFFE11.b=0-1 \
     --rand FFFFD8.w=0-1 --seed $((17000 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/loadLevelLayout.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name loadLevelLayout-a$i --delta --count 45 --rand FFFE10.b=0-10 --rand FFFE11.b=0-1 \
     --seed $((17020 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LoadAnimatedBlocks.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name LoadAnimatedBlocks-a$i --delta --count 50 --value FFFFD8.w=0 --rand FFFE10.b=0-10 \
     --seed $((17040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name LoadAnimatedBlocks-b$i --delta --count 12 --value FFFFD8.w=1 --rand FFFE10.b=B-C \
     --seed $((17060 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/PatchHTZTiles.htz*.nmds 2>/dev/null | awk 'NR % 2 == 1'); do
  statefuzz "$b" --out "$FZ" --name PatchHTZTiles-a$i --delta --count 4 --rand d1.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF \
     --seed $((17080 + i)) > /dev/null
  i=$((i + 1))
done

# The title card's plane (titlecardart.c): each part in, with any width, and leaving; none of
# them; one and two players. Its letters, for every zone.
i=0
for b in $(ls "$ST"/DrawLevelTitleCard.ehz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name DrawLevelTitleCard-a$i --delta --count 30 --value FFB0BE.w=0 --rand FFFFD8.w=0-1 \
     --rand FFB1BA.w=0-24:2 --rand FFB1FA.w=1-10 --rand FFB176.w=C000-DF80:80 --rand FFB178.w=C000-DF80:80 \
     --rand FFB1B6.w=C000-DF80:80 --rand FFB1B8.w=C000-DF80:80 --rand FFB1F6.w=C000-DF80:80 --rand FFB1F8.w=C000-DF80:80 \
     --seed $((17100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DrawLevelTitleCard-b$i --delta --count 20 --value FFB178.w=0 --value FFB1B8.w=0 \
     --value FFB1F8.w=0 --rand FFB0BE.w=0-1 --rand FFFFD8.w=0-1 --rand FFB1BA.w=0-24:2 --rand FFB1FA.w=1-10 \
     --rand FFB1B6.w=C000-DF80:80 --rand FFB1F6.w=C000-DF80:80 --rand FFB176.w=0-E0:10 --seed $((17120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DrawLevelTitleCard-c$i --delta --count 20 --value FFB0BE.w=1 --rand FFFFD8.w=0-1 \
     --rand FFB176.w=0-E0:10 --rand FFB1B6.w=C000-DF80:80 --rand FFB1B8.w=C000-DF80:80 --rand FFB1F6.w=C000-DF80:80 \
     --rand FFB1F8.w=C000-DF80:80 --seed $((17140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DrawLevelTitleCard-d$i --delta --count 6 --value FFB176.w=0 --value FFB178.w=0 \
     --value FFB1B6.w=0 --value FFB1B8.w=0 --value FFB1F6.w=0 --value FFB1F8.w=0 --value FFB1BA.w=2 --value FFB1FA.w=2 \
     --rand FFB0BE.w=0-1 --rand FFFFD8.w=0-1 --seed $((17160 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LoadTitleCard.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name LoadTitleCard-a$i --delta --count 40 --rand FFFE10.b=0-10 --seed $((17180 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LoadTitleCard0.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name LoadTitleCard0-a$i --delta --count 2 --rand d1.l=0-FFFFFFFF --seed $((17200 + i)) > /dev/null
  i=$((i + 1))
done
# The HUD's numbers and the clock (hudart.c): each number changed or not, the second and the
# minute turning, 9:59:59, the debug mode's, two players with either clock over and the loser's
# minute, its music and its end.
i=0
for b in $(ls "$ST"/HudUpdate.ehz*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name HudUpdate-a$i --delta --count 80 --value FFFFD8.w=0 --value FFFFFA.w=0 --value FFFE22.b=0 \
     --rand FFFE1F.b=0-1 --rand FFFE1D.b=0-80:80 --rand FFFE1E.b=0-1 --rand FFFE1C.b=0-1 --rand FFF7D6.b=0-1 --rand FFF63A.w=0-1 \
     --rand FFFE20.w=0-3E7 --rand FFFE26.l=0-98967F --rand FFFE12.b=0-63 --rand FFFE23.b=0-9 --rand FFFE24.b=3A-3B \
     --rand FFFE25.b=3A-3B --rand FFFF8E.w=0-270F --rand FFF7D2.w=0-270F --rand FFF7D4.w=0-270F --rand FFFF92.w=0-270F \
     --seed $((17220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name HudUpdate-b$i --delta --count 40 --value FFFFD8.w=0 --value FFFFFA.w=0 --value FFFE22.b=0 \
     --value FFFE1D.b=1 --value FFFE1F.b=1 --value FFF7D6.b=1 --value FFFE1C.b=1 --rand FFFE20.w=0-C --rand FFFE26.l=0-80 \
     --rand FFFE12.b=0-C --rand FFFF8E.w=0-80 --rand FFF7D2.w=0-C --rand FFF7D4.w=0-400 --rand FFFE23.b=0-9 --rand FFFE24.b=3A-3B \
     --rand FFFE25.b=3A-3B --seed $((17240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name HudUpdate-c$i --delta --count 16 --value FFFFD8.w=0 --value FFFFFA.w=0 --value FFFE1E.b=1 \
     --value FFF63A.w=0 --rand FFFE22.l=93B3A-93B3B --rand FFFE1D.b=0-1 --rand FFFE1F.b=0-1 --seed $((17260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name HudUpdate-d$i --delta --count 60 --value FFFFD8.w=0 --value FFFFFA.w=1 --value FFFE22.b=0 \
     --rand FFFE1D.b=0-80:80 --rand FFFE1E.b=0-1 --rand FFFE1C.b=0-1 --rand FFF7D6.b=0-1 --rand FFF63A.w=0-1 --rand FFFE20.w=0-3E7 \
     --rand FFFE26.l=0-98967F --rand FFFE12.b=0-63 --rand FFFE23.b=0-9 --rand FFFE24.b=3A-3B --rand FFFE25.b=3A-3B \
     --rand FFF62C.b=0-50 --rand FFEE00.w=0-FFFF --rand FFB008.w=0-FFFF --rand FFB00C.w=0-FFFF --seed $((17280 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/HudUpdate.attract*.nmds 2>/dev/null | awk 'NR % 14 == 1'); do
  statefuzz "$b" --out "$FZ" --name HudUpdate-p$i --delta --count 60 --value FFFFD8.w=1 --value FFFE22.b=0 --value FFFED2.b=0 \
     --rand FFF63A.w=0-1 --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 --rand FFFE23.b=0-9 --rand FFFE24.b=3A-3B --rand FFFE25.b=3A-3B \
     --rand FFFED3.b=0-9 --rand FFFED4.b=3A-3B --rand FFFED5.b=3A-3B --rand FFFE1C.b=0-1 --rand FFFEC8.b=0-1 --rand FFFE12.b=0-63 \
     --rand FFFEC6.b=0-63 --seed $((17300 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name HudUpdate-t$i --delta --count 12 --value FFFFD8.w=1 --value FFF63A.w=0 --value FFFE22.b=0 \
     --value FFFED2.b=0 --value FFFE24.w=3B3B --value FFFED4.w=3B3B --value FFFE1E.b=1 --value FFFECA.b=1 --rand FFFE23.b=7-9 \
     --rand FFFED3.b=7-9 --seed $((17320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name HudUpdate-q$i --delta --count 24 --value FFFFD8.w=1 --value FFF63A.w=0 \
     --rand FFFE22.l=93B3A-93B3B --rand FFFED2.l=93B3A-93B3B --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 \
     --seed $((17340 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name HudUpdate-r$i --delta --count 60 --value FFFFD8.w=1 --value FFF63A.w=0 --value FFFE22.l=0 \
     --value FFFED2.l=0 --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 --rand FFFEF8.b=0-D --rand FFFEF9.b=0-2 \
     --seed $((17360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name HudUpdate-s$i --delta --count 24 --value FFFFD8.w=1 --value FFF63A.w=0 --value FFFE22.l=0 \
     --value FFFED2.l=0 --value FFFEF9.b=1 --rand FFFE1E.b=0-1 --rand FFFECA.b=0-1 --rand FFFEF8.b=0-C:C \
     --seed $((17380 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Hud_Base.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name Hud_Base-a$i --delta --count 24 --rand FFFFD8.w=0-1 --rand FFFE12.b=0-63 --rand FFFEC6.b=0-63 \
     --seed $((17400 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Hud_Base.ehz*.nmds 2>/dev/null | awk 'NR % 9 == 1'); do
  statefuzz "$b" --out "$FZ" --name ContScrCounter-a$i --delta --count 24 --rand d1.l=0-63 --seed $((17420 + i)) > /dev/null
  i=$((i + 1))
done

# The two players' sprites (sprites2p.c, ringsdraw.c). BuildSprites_2P waits for the H-INT: its
# states have it seen (sprites2p_states.py), the captured ones as they were are out of the suite.
python3 -I "$ROOT/sonic2/scripts/sprites2p_states.py" "$FZ" $(ls "$ST"/BuildSprites_2P.*.nmds | awk 'NR % 6 == 1')
mkdir -p "$ST/not-seen"; mv "$ST"/BuildSprites_2P.*.nmds "$ST/not-seen"
i=0
for b in $(ls "$ST"/DrawSprite_2P.attract*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name DrawSprite_2P-a$i --delta --count 30 --rand d4=0-FF --rand d5=0-5F --rand d1.w=0-7 \
     --rand d2=0-FFFFFFFF --rand d3=0-FFFFFFFF --rand a3=0-FFFF --seed $((17440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DrawSprite_2P-b$i --delta --count 40 --rand d4=0-3 --rand d5=0-4F --rand d3.w=0-1FF \
     --seed $((17460 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ChkDrawSprite_2P.attract*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name ChkDrawSprite_2P-a$i --delta --count 30 --rand d4=0-FF --rand d5=0-5F --rand d1.w=0-7 \
     --rand d2=0-FFFFFFFF --rand d3=0-FFFFFFFF --rand a3=0-FFFF --seed $((17480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ChkDrawSprite_2P-b$i --delta --count 40 --rand d4=0-3 --rand d5=0-4F --rand d3.w=0-1FF \
     --seed $((17500 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/DrawSprite_2P_Loop.attract*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name DrawSprite_2P_Loop-a$i --delta --count 30 --rand d4=0-FF --rand d5=0-5F --rand d1.w=0-7 \
     --rand d2=0-FFFFFFFF --rand d3=0-FFFFFFFF --rand a3=0-FFFF --seed $((17520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DrawSprite_2P_Loop-b$i --delta --count 40 --rand d4=0-3 --rand d5=0-4F --rand d3.w=0-1FF \
     --seed $((17540 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/DrawSprite_2P.attract*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name DrawSprite_2P-c$i --delta --count 150 --rand d4=1-3:2 --rand d5=0-2F --rand d1.w=0-3 \
     --rand d3.w=0-1FF --seed $((17560 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Adjust2PArtPointer.attract*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name Adjust2PArtPointer-a$i --delta --count 20 --rand FFFFD8.w=0-1 --rand "(a0+2).w=0-FFFF" \
     --seed $((17580 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Adjust2PArtPointer2.attract*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name Adjust2PArtPointer2-a$i --delta --count 20 --rand FFFFD8.w=0-1 --rand "(a1+2).w=0-FFFF" \
     --seed $((17600 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/BuildRings.ehz*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name BuildRings-a$i --delta --count 40 --value FFF712.w=E806 --value FFF714.w=E830 \
     --value FFF716.w=E806 --value FFF718.w=E830 --value FFE806.w=0 --value FFE80C.w=604 --value FFE812.w=605 --value FFE818.w=606 \
     --value FFE81E.w=607 --value FFE824.w=FFFF --value FFE82A.w=0 --rand FFEE00.w=1000-1002 --rand FFEE20.w=1000-1002 \
     --rand FFEE04.w=0-3 --rand FFEE24.w=0-3 --rand FFFEA3.b=0-3 --rand FFE808.w=FF0-1150 --rand FFE80A.w=0-170 \
     --rand FFE80E.w=FF0-1150 --rand FFE810.w=0-170 --rand FFE814.w=FF0-1150 --rand FFE816.w=0-170 --rand FFE81A.w=FF0-1150 \
     --rand FFE81C.w=0-170 --rand FFE820.w=FF0-1150 --rand FFE822.w=0-170 --seed $((17620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name BuildRings-b$i --delta --count 10 --value FFF712.w=E806 --value FFF714.w=E806 \
     --value FFF716.w=E806 --value FFF718.w=E806 --seed $((17640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name BuildRings-c$i --delta --count 20 --rand FFEE00.w=0-2000 --rand FFEE20.w=0-2000 \
     --rand FFEE04.w=0-7FF --rand FFEE24.w=0-7FF --rand FFFEA3.b=0-3 --seed $((17660 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/BuildRings_P1.attract*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name BuildRings_P1-a$i --delta --count 40 --value FFF712.w=E806 --value FFF714.w=E830 \
     --value FFF716.w=E806 --value FFF718.w=E830 --value FFE806.w=0 --value FFE80C.w=604 --value FFE812.w=605 --value FFE818.w=606 \
     --value FFE81E.w=607 --value FFE824.w=FFFF --value FFE82A.w=0 --rand FFEE00.w=1000-1002 --rand FFEE20.w=1000-1002 \
     --rand FFEE04.w=0-3 --rand FFEE24.w=0-3 --rand FFFEA3.b=0-3 --rand FFE808.w=FF0-1150 --rand FFE80A.w=0-170 \
     --rand FFE80E.w=FF0-1150 --rand FFE810.w=0-170 --rand FFE814.w=FF0-1150 --rand FFE816.w=0-170 --rand FFE81A.w=FF0-1150 \
     --rand FFE81C.w=0-170 --rand FFE820.w=FF0-1150 --rand FFE822.w=0-170 --seed $((17680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name BuildRings_P1-b$i --delta --count 10 --value FFF712.w=E806 --value FFF714.w=E806 \
     --value FFF716.w=E806 --value FFF718.w=E806 --seed $((17700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name BuildRings_P1-c$i --delta --count 20 --rand FFEE00.w=0-2000 --rand FFEE20.w=0-2000 \
     --rand FFEE04.w=0-7FF --rand FFEE24.w=0-7FF --rand FFFEA3.b=0-3 --seed $((17720 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/BuildRings_P2.attract*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name BuildRings_P2-a$i --delta --count 40 --value FFF712.w=E806 --value FFF714.w=E830 \
     --value FFF716.w=E806 --value FFF718.w=E830 --value FFE806.w=0 --value FFE80C.w=604 --value FFE812.w=605 --value FFE818.w=606 \
     --value FFE81E.w=607 --value FFE824.w=FFFF --value FFE82A.w=0 --rand FFEE00.w=1000-1002 --rand FFEE20.w=1000-1002 \
     --rand FFEE04.w=0-3 --rand FFEE24.w=0-3 --rand FFFEA3.b=0-3 --rand FFE808.w=FF0-1150 --rand FFE80A.w=0-170 \
     --rand FFE80E.w=FF0-1150 --rand FFE810.w=0-170 --rand FFE814.w=FF0-1150 --rand FFE816.w=0-170 --rand FFE81A.w=FF0-1150 \
     --rand FFE81C.w=0-170 --rand FFE820.w=FF0-1150 --rand FFE822.w=0-170 --seed $((17740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name BuildRings_P2-b$i --delta --count 10 --value FFF712.w=E806 --value FFF714.w=E806 \
     --value FFF716.w=E806 --value FFF718.w=E806 --seed $((17760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name BuildRings_P2-c$i --delta --count 20 --rand FFEE00.w=0-2000 --rand FFEE20.w=0-2000 \
     --rand FFEE04.w=0-7FF --rand FFEE24.w=0-7FF --rand FFFEA3.b=0-3 --seed $((17780 + i)) > /dev/null
  i=$((i + 1))
done

# The two players' objects manager (objman2p.c): anywhere in the two-player levels
# (objman2p_states.py); its loader from the objects of a level. Casino Night's bumpers
# (cnzbumpers.c): their window with the camera anywhere, for one or two players; a bumper of
# each type in RAM (FF8000) with a player around it, at any speed.
b="$(first "$ST"/ObjectsManager_2P_Main.attract*.nmds)"
python3 -I "$ROOT/sonic2/scripts/objman2p_states.py" "$ROM" "$FZ" "$b" 600 25
i=0
for b in $(ls "$ST"/ObjectsManager_2P_Init.attract*.nmds 2>/dev/null | awk 'NR % 2 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjectsManager_2P_Init-a$i --delta --count 12 --rand FFFC80.w=0-FFFF --rand a0=0-FFFF \
     --rand FFEE00.b=0-1 --rand FFEE20.b=0-1 --rand FFBE00.b=0-1 --rand FFC100.b=0-1 --seed $((17820 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ChkLoadObj_2P.attract*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name ChkLoadObj_2P-a$i --delta --count 30 --rand a0=E6850-E6B6E:6 --rand d2.w=0-FF \
     --rand FFFC80.b=0-FF --seed $((17840 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ChkLoadObj_2P-b$i --delta --count 10 --value d2.w=7E --rand a0=E6850-E6B6E:6 \
     --rand FFFC80.b=0-FF --seed $((17860 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ChkLoadObj_2P-c$i --delta --count 20 --value d2.w=7E --rand a0=E6850-E6B6E:6 \
     --rand FFFC80.b=0-FF --rand "(a3+0).b=0-1" --rand "(a3+40).b=0-1" --rand "(a3+80).b=0-1" --rand "(a3+C0).b=0-1" \
     --rand "(a3+100).b=0-1" --rand "(a3+140).b=0-1" --rand "(a3+180).b=0-1" --rand "(a3+1C0).b=0-1" --rand "(a3+200).b=0-1" \
     --rand "(a3+240).b=0-1" --rand "(a3+280).b=0-1" --rand "(a3+2C0).b=0-1" --seed $((17880 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SpecialCNZBumpers.cnz*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name SpecialCNZBumpers-a$i --delta --count 30 --rand FFEE00.w=0-2A00 --rand FFEE20.w=0-2A00 \
     --rand FFFFD8.w=0-1 --seed $((17900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SpecialCNZBumpers-c2$i --delta --count 30 --rand FFEE00.w=0-2A00 --rand FFEE20.w=0-2A00 \
     --rand FFFFD8.w=0-1 --rand FFF71C.l=1781A-17950:6 --rand FFF720.l=1781A-17950:6 --rand FFF724.l=1781A-17950:6 \
     --rand FFF728.l=1781A-17950:6 --seed $((17920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SpecialCNZBumpers-b$i --delta --count 6 --rand FFEE00.w=0-A --rand FFEE20.w=0-A \
     --rand FFFFD8.w=0-1 --seed $((17940 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SpecialCNZBumpers-c$i --delta --count 20 --value FFF71A.b=0 --rand FFEE00.w=0-2A00 \
     --rand FFFE11.b=0-1 --seed $((17960 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Check_CNZ_bumpers.cnz*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Check_CNZ_bumpers-a$i --delta --count 400 --value FFF71C.l=FFFF8000 --value FFF720.l=FFFF800C \
     --value FFF724.l=FFFF8000 --value FFF728.l=FFFF800C --value FF8002.w=1000 --value FF8004.w=300 --value "(a0+16).b=13" \
     --value FF8006.w=0 --value FF8008.w=2000 --rand a0=FFFFB000-FFFFB040:40 --rand FF8000.w=0-A:2 --rand "(a0+8).w=FA8-1058" \
     --rand "(a0+C).w=2A8-358" --rand "(a0+10).w=0-FFFF" --rand "(a0+12).w=0-FFFF" --rand "(a0+22).b=0-3F" \
     --seed $((17980 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Check_CNZ_bumpers-b$i --delta --count 60 --value FFF71C.l=FFFF8000 --value FFF720.l=FFFF800C \
     --value FFF724.l=FFFF8000 --value FFF728.l=FFFF800C --value FF8002.w=1000 --value FF8004.w=300 --value FF8000.w=0 \
     --value FF8006.w=2 --value FF8008.w=1008 --value FF800A.w=308 --rand "(a0+16).b=E-13:5" --rand "(a0+1A).b=4D-4E" \
     --rand "(a0+8).w=FD8-1030" --rand "(a0+C).w=2D8-330" --rand "(a0+10).w=F000-F400" --rand "(a0+12).w=0-FFFF" \
     --seed $((18000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Check_CNZ_bumpers-c$i --delta --count 60 --value FFF71C.l=FFFF8000 --value FFF720.l=FFFF800C \
     --value FFF724.l=FFFF8000 --value FFF728.l=FFFF800C --value FF8002.w=1000 --value FF8004.w=300 --value "(a0+16).b=E" \
     --value FF8006.w=8 --value FF8008.w=1030 --rand FF8000.w=0-2:2 --rand "(a0+8).w=FE0-1020" --rand "(a0+C).w=2E0-320" \
     --rand "(a0+10).w=0-7FF" --rand "(a0+12).w=1-1000" --seed $((18020 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Check_CNZ_bumpers-e$i --delta --count 12 --value FFF71C.l=FFFF8000 --value FFF720.l=FFFF800C \
     --value FFF724.l=FFFF8000 --value FFF728.l=FFFF800C --value FF8002.w=1000 --value FF8004.w=300 --value "(a0+16).b=13" \
     --value FF8000.w=6 --value FF8006.w=0 --value FF8008.w=2000 --rand "(a0+8).w=FB8-FC0" --rand "(a0+C).w=2F9-304" \
     --seed $((18040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Check_CNZ_bumpers-d$i --delta --count 4 --value FFF71C.l=1781A --value FFF720.l=1781A \
     --value FFF724.l=1781A --value FFF728.l=1781A --seed $((18060 + i)) > /dev/null
  i=$((i + 1))
done

# Casino Night's slot machine (slotmachine.c): each of its states with any faces, speeds and
# positions. Tails' tails' DPLC, the Tornado's pilot, and what follows a boss: a level's music,
# its animals and explosions.
i=0
for b in $(ls "$ST"/SlotMachine.cnz*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name SlotMachine-a$i --delta --count 30 --rand FFFF4E.b=0-18:4 --rand FFFF4F.b=0-3 \
     --rand FFFF51.b=0-8:4 --rand FFFE0E.w=0-FFFF --rand FFFF54.w=0-7FF --rand FFFF58.w=0-7FF --rand FFFF5C.w=0-7FF \
     --rand FFFF56.b=0-60 --rand FFFF5A.b=0-60 --rand FFFF5E.b=0-60 --seed $((18080 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-b$i --delta --count 120 --value FFFF4E.b=8 --rand FFFE0E.w=0-FFFF \
     --rand FFFF54.w=0-7FF --rand FFFF58.w=0-7FF --rand FFFF5C.w=0-7FF --seed $((18100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-c$i --delta --count 60 --value FFFF4E.b=10 --rand FFFF4F.b=FE-FF \
     --rand FFFF51.b=0-8:4 --rand FFFF52.w=0-FFFF --rand FFFF54.w=0-7FF --rand FFFF58.w=0-7FF --rand FFFF5C.w=0-7FF \
     --rand FFFF56.b=0-60 --rand FFFF5A.b=0-60 --rand FFFF5E.b=0-60 --rand FFFF57.b=0-C:4 --rand FFFF5B.b=0-C:4 \
     --rand FFFF5F.b=0-C:4 --seed $((18120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-d$i --delta --count 120 --value FFFF4E.b=10 --rand FFFF4F.b=0-FF \
     --rand FFFF51.b=0-8:4 --rand FFFF52.w=0-777:111 --rand FFFF54.w=0-7FF --rand FFFF58.w=0-7FF --rand FFFF5C.w=0-7FF \
     --rand FFFF56.b=0-28 --rand FFFF5A.b=0-28 --rand FFFF5E.b=0-28 --rand FFFF57.b=4-8:4 --rand FFFF5B.b=4-8:4 \
     --rand FFFF5F.b=4-8:4 --seed $((18140 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-e$i --delta --count 30 --value FFFF4E.b=10 --rand FFFF4F.b=0-FF \
     --rand FFFF51.b=0-8:4 --rand FFFF52.w=0-777:111 --rand FFFF56.b=0-60 --rand FFFF5A.b=0-60 --rand FFFF5E.b=0-60 \
     --rand FFFF57.b=8-C:4 --rand FFFF5B.b=8-C:4 --rand FFFF5F.b=8-C:4 --rand FFFF54.w=0-710:10 --rand FFFF58.w=0-710:10 \
     --rand FFFF5C.w=0-710:10 --seed $((18160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-f$i --delta --count 90 --value FFFF4E.b=14 --rand FFFF52.b=0-5 \
     --rand FFFF53.b=0-55:11 --seed $((18180 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-g$i --delta --count 90 --value FFFF4E.b=14 --rand FFFF52.b=0-5 --rand FFFF53.b=0-5 \
     --seed $((18200 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-h$i --delta --count 30 --value FFFF4E.b=14 --rand FFFF52.b=0-5 \
     --rand FFFF53.b=30-35 --seed $((18220 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-i$i --delta --count 30 --value FFFF4E.b=14 --rand FFFF52.w=0-555 \
     --seed $((18240 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-j$i --delta --count 30 --value FFFF4E.b=10 --value FFFF57.b=C --value FFFF5B.b=C \
     --value FFFF5F.b=C --rand FFFF52.w=0-555 --rand FFFF54.w=0-7FF --rand FFFF58.w=0-7FF --rand FFFF5C.w=0-7FF \
     --rand FFFF56.b=0-60 --rand FFFF5A.b=0-60 --rand FFFF5E.b=0-60 --seed $((18260 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SlotMachine-k$i --delta --count 10 --value FFFF4E.b=4 --value FFFFD8.w=1 --rand FFFF4F.b=0-3 \
     --rand FFFF51.b=0-8:4 --rand FFFF54.w=0-7FF --rand FFFF58.w=0-7FF --rand FFFF5C.w=0-7FF --rand FFFF56.b=0-60 \
     --rand FFFF5A.b=0-60 --rand FFFF5E.b=0-60 --seed $((18280 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LoadTailsTailsDynPLC.ehz*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name LoadTailsTailsDynPLC-a$i --delta --count 40 --rand "(a0+1A).b=0-8A" --rand FFF7DF.b=0-2 \
     --seed $((18300 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ObjB2_Animate_Pilot.wfz*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name ObjB2_Animate_Pilot-a$i --delta --count 20 --rand "(a0+36).b=0-19" --rand "(a0+37).b=0-2" \
     --rand FFFF70.w=0-2 --seed $((18320 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name ObjB2_Animate_Pilot-b$i --delta --count 20 --value "(a0+37).b=0" --rand "(a0+36).b=0-17" \
     --rand FFFF70.w=0-2 --seed $((18340 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/BuildRings.ehz*.nmds 2>/dev/null | awk 'NR % 50 == 1'); do
  statefuzz "$b" --out "$FZ" --name PlayLevelMusic-a$i --delta --count 20 --rand FFFF90.w=81-9F --seed $((18360 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/BuildRings.ehz*.nmds 2>/dev/null | awk 'NR % 50 == 1'); do
  statefuzz "$b" --out "$FZ" --name LoadPLC_AnimalExplosion-a$i --delta --count 34 --rand FFFE10.b=0-10 \
     --seed $((18380 + i)) > /dev/null
  i=$((i + 1))
done

# The credits' screens and the last logo's colors (endgame.c).
i=0
for b in $(ls "$ST"/ShowCreditsScreen.end*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name ShowCreditsScreen-a$i --delta --count 30 --rand FFFF4C.w=0-14 \
     --seed $((18400 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/EndgameLogoFlash.end*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name EndgameLogoFlash-a$i --delta --count 60 --rand FFFF4C.w=0-26 --seed $((18420 + i)) > /dev/null
  i=$((i + 1))
done

# The special stage (ssmode.c, sstrack.c), from its captured states: the stars', checkpoint's
# and last colors at any count; the perspective of any frame; a segment's rings, bombs and
# messages from a list of its own, at every kind of end, or without an end until no object is
# free; the track at any segment, frame, fourth, side and plane, its turns' frames; the
# background's scroll at any frame of every animation.
i=0
for b in $(ls "$ST"/PalCycle_SS.ss0*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name PalCycle_SS-a$i --delta --count 60 --rand FFFE0F.b=0-7 --rand FFDB9E.b=0-FF \
     --rand FFDB9F.b=0-FF --rand FFFE16.b=5-6 --rand FFFE17.b=2-3 --rand FFDB87.b=0-1 --rand FFDB98.b=0-1 --rand FFDB99.b=0-FF \
     --rand FFFE20.w=0-3 --rand FFFED0.w=0-3 --rand FFDB8C.w=0-6 --seed $((18440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name PalCycle_SS-r$i --delta --count 30 --value FFDB98.b=1 --rand FFFE0F.b=0-8:8 \
     --rand FFFE16.b=0-6 --rand FFFE17.b=3-4 --rand FFDB87.b=0-1 --rand FFDB99.b=0-FF --rand FFFE20.w=0-3 --rand FFDB8C.w=0-6 \
     --seed $((18460 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SSLoadCurrentPerspective.ss0*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSLoadCurrentPerspective-a$i --delta --count 40 --rand FFDB0D.b=3-4 --rand FFDB10.b=0-37 \
     --rand d0.w=0-FFFF --seed $((18480 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SSObjectsManager.ss0*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSObjectsManager-a$i --delta --count 12 --rand FFDB0D.b=3-5 --rand FFDB0A.b=0-3 \
     --rand FFDB4C.b=0-3 --seed $((18500 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSObjectsManager-l$i --delta --count 60 --value FFDB0D.b=4 --value FFDB4C.b=FF \
     --value FFDB88.l=FFFFA600 --rand FFDB0A.b=0-7 --rand FFFE00.b=0-1 --rand FFDB9A.w=0-FF --rand FFA600.b=0-7F \
     --rand FFA601.b=0-FF --rand FFA602.b=0-7F --rand FFA603.b=0-FF --rand FFA604.b=0-FF --rand FFA605.b=0-FF \
     --rand FFA606.b=80-FF --rand FFDBA0.b=0-FF --seed $((18520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSObjectsManager-e$i --delta --count 40 --value FFDB0D.b=4 --value FFDB4C.b=FF \
     --value FFDB88.l=FFFFA600 --rand FFDB0A.b=0-7 --rand FFFE00.b=0-1 --rand FFA600.b=FB-FF --seed $((18540 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSObjectsManager-f$i --delta --count 2 --value FFDB0D.b=4 --value FFDB4C.b=FF \
     --value FFDB88.l=FFFFA600 --value FFA600.l=0 --value FFA604.l=0 --rand FFDB0A.b=0-7 --seed $((18560 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SSTrackSetOrientation.ss0*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSTrackSetOrientation-r$i --delta --count 40 --value FFDB8E.l=FFFFA600 \
     --rand FFDB00.l=CF000-CF640:2 --rand FFDB0A.b=0-1 --rand FFA600.b=0-80:80 --rand FFA601.b=0-80:80 --rand FFDB0D.b=0-5 \
     --rand FFDB21.b=0-5 --rand FFDB0E.b=0-FF:FF --rand FFDB0F.b=0-FF:FF --rand FFDB11.b=0-FF:FF --seed $((18580 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSTrackSetOrientation-s$i --delta --count 40 --value FFDB8E.l=FFFFA600 \
     --rand FFDB00.l=D0800-D0F60:2 --rand FFDB0A.b=0-1 --rand FFA600.b=0-80:80 --rand FFA601.b=0-80:80 --rand FFDB0D.b=0-5 \
     --rand FFDB21.b=0-5 --rand FFDB0E.b=0-FF:FF --rand FFDB0F.b=0-FF:FF --rand FFDB11.b=0-FF:FF --seed $((18600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSTrackSetOrientation-d$i --delta --count 40 --value FFDB8E.l=FFFFA600 \
     --rand FFDB00.l=D3000-D35E0:2 --rand FFDB0A.b=0-1 --rand FFA600.b=0-80:80 --rand FFA601.b=0-80:80 --rand FFDB0D.b=0-5 \
     --rand FFDB21.b=0-5 --rand FFDB0E.b=0-FF:FF --rand FFDB0F.b=0-FF:FF --rand FFDB11.b=0-FF:FF --seed $((18620 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SSTrack_Draw.ss0*.nmds 2>/dev/null | awk 'NR % 8 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSTrack_Draw-n$i --delta --count 60 --value FFDB3E.l=0 --value FFDB42.l=0 --value FFDB46.l=0 \
     --value FFDB0D.b=0 --value FFDB8E.l=FFFFA600 --rand FFDB0A.b=0-1 --rand FFA600.b=0-1 --rand FFA601.b=2-4 --rand FFDB0B.b=0-A \
     --rand FFDB0C.b=0-1 --rand FFDB0E.b=0-FF:FF --rand FFDB0F.b=0-FF:FF --rand FFDB21.b=0-5 --seed $((18640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSTrack_Draw-t$i --delta --count 60 --value FFDB3E.l=0 --value FFDB42.l=0 --value FFDB46.l=0 \
     --value FFDB0D.b=0 --value FFDB8E.l=FFFFA600 --rand FFDB0A.b=0-1 --rand FFA600.b=80-81 --rand FFA601.b=80-81 \
     --rand FFDB0B.b=6-17 --rand FFDB0C.b=0-1 --rand FFDB0E.b=0-FF:FF --rand FFDB0F.b=0-FF:FF --rand FFDB21.b=0-5 \
     --seed $((18660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SSTrack_Draw-l$i --delta --count 30 --value FFDB3E.l=0 --value FFDB42.l=0 --value FFDB46.l=0 \
     --value FFDB0D.b=0 --value FFDB8E.l=FFFFA600 --value FFDB0A.b=0 --rand FFA600.b=82-84 --rand FFDB0B.b=5-A --rand FFDB0C.b=0-1 \
     --rand FFDB0E.b=0-FF:FF --seed $((18680 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SSTrack_Draw.ss0*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSTrack_Draw-k$i --delta --count 12 --rand FFDB0C.b=0-1 --rand FFDB0E.b=0-FF:FF \
     --rand FFDB0F.b=0-FF:FF --rand FFDB21.b=0-5 --rand d0.w=0-FFFF --seed $((18700 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SS_ScrollBG.ss0*.nmds 2>/dev/null | awk 'NR % 12 == 1'); do
  statefuzz "$b" --out "$FZ" --name SS_ScrollBG-a$i --delta --count 60 --rand FFDB08.b=0-1 --rand FFDB09.b=0-17 \
     --rand FFDB0D.b=0-4 --rand FFDB0F.b=0-FF:FF --rand FFDB11.b=0-FF:FF --rand FFF618.w=0-FFFF --seed $((18720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SS_ScrollBG-b$i --delta --count 60 --rand FFDB08.b=2-4 --rand FFDB09.b=0-F --rand FFDB0D.b=0-4 \
     --rand FFDB0F.b=0-FF:FF --rand FFDB11.b=0-FF:FF --rand FFDB87.b=0-1 --rand FFF618.w=0-FFFF --seed $((18740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name SS_ScrollBG-t$i --delta --count 60 --rand FFDB08.b=0-2 --rand FFDB09.b=0-C --rand FFDB0D.b=0-4 \
     --rand FFDB0F.b=0-FF:FF --rand FFDB11.b=0-FF:FF --rand FFF618.w=0-FFFF --seed $((18760 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ssInitTableBuffers.ss0*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ssInitTableBuffers-a$i --delta --count 2 --rand d0.l=0-FFFFFFFF --rand d1.l=0-FFFFFFFF \
     --rand d2.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF --rand d4.l=0-FFFFFFFF --rand d5.l=0-FFFFFFFF --rand d6.l=0-FFFFFFFF \
     --rand d7.l=0-FFFFFFFF --seed $((18780 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ssLdComprsdData.ss0*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name ssLdComprsdData-a$i --delta --count 2 --rand d0.l=0-FFFFFFFF --rand d1.l=0-FFFFFFFF \
     --rand d2.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF --rand d4.l=0-FFFFFFFF --rand d5.l=0-FFFFFFFF --rand d6.l=0-FFFFFFFF \
     --rand d7.l=0-FFFFFFFF --seed $((18800 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SSPlaneB_Background.ss0*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSPlaneB_Background-a$i --delta --count 2 --rand d0.l=0-FFFFFFFF --rand d1.l=0-FFFFFFFF \
     --rand d2.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF --rand d4.l=0-FFFFFFFF --rand d5.l=0-FFFFFFFF --rand d6.l=0-FFFFFFFF \
     --rand d7.l=0-FFFFFFFF --seed $((18820 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/SSDecompressPlayerArt.ss0*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name SSDecompressPlayerArt-a$i --delta --count 2 --rand d0.l=0-FFFFFFFF --rand d1.l=0-FFFFFFFF \
     --rand d2.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF --rand d4.l=0-FFFFFFFF --rand d5.l=0-FFFFFFFF --rand d6.l=0-FFFFFFFF \
     --rand d7.l=0-FFFFFFFF --seed $((18840 + i)) > /dev/null
  i=$((i + 1))
done
# Obj59 (the emerald), from a stage won without rings: Init's wait and every emerald's colors;
# nearer and nearer, the music faded or not, rings enough or not; deleted when past; its
# shadow, of what is on the screen or not; the wait after too few; taken, bobbing (its last
# frame drops RunObjects' return address: RunObjects' own states have it).
i=0
for b in $(ls "$ST"/Obj59.ssemerald*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj59-i$i --delta --count 40 --value "(a0+24).b=0" --rand "(a0+2A).w=FFC4-FFC6" \
     --rand FFFE16.b=0-6 --seed $((18860 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj59-m$i --delta --count 100 --value "(a0+24).b=2" --value "(a0+34).l=FFFFB700" \
     --rand "(a0+30).w=1-36" --rand "(a0+1C).b=0-A" --rand "(a0+3E).b=0-1" --rand FFFE20.w=0-3 --rand FFFED0.w=0-3 \
     --rand FFDB8C.w=0-6 --rand FFDB0D.b=3-4 --rand "(a0+26).b=0-FF" --rand "(a0+1E).b=0-1" --rand "(a0+1B).b=0-1" \
     --rand "(a0+22).b=0-3" --rand FFDB10.b=0-37 --seed $((18880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj59-p$i --delta --count 30 --value "(a0+24).b=2" --rand "(a0+30).w=0-1" \
     --rand "(a0+22).b=0-80:80" --rand "(a0+34).l=0-FFFFB700:FFFFB700" --rand FFDB0D.b=3-4 --rand "(a0+1C).b=0-2" \
     --rand "(a0+32).w=0-FFFF" --seed $((18900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj59-s$i --delta --count 50 --value "(a0+24).b=4" --value "(a0+34).l=FFFFB700" \
     --rand "(a0+2A).b=0-1" --rand FFB701.b=0-FF --rand FFB71C.b=0-A --rand "(a0+2B).b=0-2" --seed $((18920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj59-n$i --delta --count 12 --value "(a0+24).b=6" --rand "(a0+2A).w=0-2" \
     --seed $((18940 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Obj59-t$i --delta --count 40 --value "(a0+24).b=8" --rand "(a0+2A).w=1-63" \
     --rand "(a0+3B).b=0-FF" --rand "(a0+3C).b=0-FF" --seed $((18960 + i)) > /dev/null
  i=$((i + 1))
done
# RunObjects when the emerald is gone: it returns from the object at once.
i=0
for b in $(ls "$ST"/RunObjects.ss0*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name RunObjects-em$i --delta --count 14 --value FFB400.b=59 --value FFB424.b=8 --value FFF623.b=0 \
     --rand FFB42A.w=0-1 --rand FFFE16.b=0-6 --rand FFFFB1.b=0-6 --seed $((18980 + i)) > /dev/null
  i=$((i + 1))
done

# The two players' results (vsresults.c), from every screen's start: any score, time, count of
# rings and boxes, any zone and act, acts won, tied, not played and lost with the game; Obj21.
i=0
for b in $(ls "$ST"/Setup2PResults_Act.menu*.nmds 2>/dev/null | awk 'NR % 2 == 1'); do
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Act-a$i --delta --count 60 --rand FFFE26.l=0-F423F --rand FFFED6.l=0-F423F \
     --rand FFFE22.w=0-9 --rand FFFE24.b=0-3B --rand FFFE25.b=0-3B --rand FFFED2.w=0-9 --rand FFFED4.b=0-3B --rand FFFED5.b=0-3B \
     --rand FFFE20.w=0-3E7 --rand FFFED0.w=0-3E7 --rand FFFEF0.w=0-3E7 --rand FFFEF2.w=0-3E7 --rand FFFEF4.w=0-63 \
     --rand FFFEF6.w=0-63 --rand FFFF88.b=0-3 --rand FFFF89.b=0-2 --seed $((19000 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Act-t$i --delta --count 30 --value FFFE26.l=2710 --value FFFED6.l=2710 \
     --rand FFFE22.w=1-2 --rand FFFE24.w=1-2 --rand FFFED2.w=1-2 --rand FFFED4.w=1-2 --rand FFFE20.w=0-2 --rand FFFED0.w=0-2 \
     --rand FFFEF0.w=0-2 --rand FFFEF2.w=0-2 --rand FFFEF4.w=0-2 --rand FFFEF6.w=0-2 --rand FFFF88.b=0-3 --rand FFFF89.b=0-2 \
     --seed $((19020 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Setup2PResults_Zone.menu*.nmds 2>/dev/null | awk 'NR % 2 == 1'); do
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Zone-a$i --delta --count 30 --rand FFFF20.w=0-303 --rand FFFF22.w=0-303 \
     --rand FFFF24.w=0-303 --rand FFFF26.w=0-303 --rand FFFF28.w=0-303 --rand FFFF2A.w=0-303 --rand FFFF2C.w=0-303 \
     --rand FFFF2E.w=0-303 --rand FFFF30.w=0-303 --rand FFFF32.w=0-303 --rand FFFF34.w=0-303 --rand FFFF36.w=0-303 \
     --rand FFFF88.b=0-3 --seed $((19040 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Zone-n$i --delta --count 40 --rand FFFF20.w=0-303 --rand FFFF22.w=FFFE-FFFF \
     --rand FFFF24.w=0-303 --rand FFFF26.w=FFFE-FFFF --rand FFFF28.w=0-303 --rand FFFF2A.w=0-303 --rand FFFF2C.w=FFFE-FFFF \
     --rand FFFF2E.w=0-303 --rand FFFF30.w=FFFE-FFFF --rand FFFF32.w=0-303 --rand FFFF34.w=0-303 --rand FFFF36.w=FFFE-FFFF \
     --rand FFFF88.b=0-3 --seed $((19060 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Zone-e$i --delta --count 12 --rand FFFF20.w=FFFE-FFFF --rand FFFF22.w=FFFE-FFFF \
     --rand FFFF24.w=FFFE-FFFF --rand FFFF26.w=FFFE-FFFF --rand FFFF28.w=FFFE-FFFF --rand FFFF2A.w=FFFE-FFFF \
     --rand FFFF2C.w=FFFE-FFFF --rand FFFF2E.w=FFFE-FFFF --rand FFFF30.w=FFFE-FFFF --rand FFFF32.w=FFFE-FFFF \
     --rand FFFF34.w=FFFE-FFFF --rand FFFF36.w=FFFE-FFFF --rand FFFF88.b=0-3 --seed $((19080 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Setup2PResults_SpecialZone.menu*.nmds 2>/dev/null | awk 'NR % 2 == 1'); do
  statefuzz "$b" --out "$FZ" --name Setup2PResults_SpecialZone-a$i --delta --count 30 --rand FFFF20.w=0-303 --rand FFFF22.w=0-303 \
     --rand FFFF24.w=0-303 --rand FFFF26.w=0-303 --rand FFFF28.w=0-303 --rand FFFF2A.w=0-303 --rand FFFF2C.w=0-303 \
     --rand FFFF2E.w=0-303 --rand FFFF30.w=0-303 --rand FFFF32.w=0-303 --rand FFFF34.w=0-303 --rand FFFF36.w=0-303 \
     --rand FFFF88.b=0-3 --seed $((19100 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Setup2PResults_SpecialZone-n$i --delta --count 40 --rand FFFF20.w=0-303 \
     --rand FFFF22.w=FFFE-FFFF --rand FFFF24.w=0-303 --rand FFFF26.w=FFFE-FFFF --rand FFFF28.w=0-303 --rand FFFF2A.w=0-303 \
     --rand FFFF2C.w=FFFE-FFFF --rand FFFF2E.w=0-303 --rand FFFF30.w=FFFE-FFFF --rand FFFF32.w=0-303 --rand FFFF34.w=0-303 \
     --rand FFFF36.w=FFFE-FFFF --rand FFFF88.b=0-3 --seed $((19120 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Setup2PResults_SpecialZone-e$i --delta --count 12 --rand FFFF20.w=FFFE-FFFF \
     --rand FFFF22.w=FFFE-FFFF --rand FFFF24.w=FFFE-FFFF --rand FFFF26.w=FFFE-FFFF --rand FFFF28.w=FFFE-FFFF \
     --rand FFFF2A.w=FFFE-FFFF --rand FFFF2C.w=FFFE-FFFF --rand FFFF2E.w=FFFE-FFFF --rand FFFF30.w=FFFE-FFFF \
     --rand FFFF32.w=FFFE-FFFF --rand FFFF34.w=FFFE-FFFF --rand FFFF36.w=FFFE-FFFF --rand FFFF88.b=0-3 \
     --seed $((19140 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Setup2PResults_Game.menu*.nmds 2>/dev/null | awk 'NR % 2 == 1'); do
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Game-a$i --delta --count 30 --rand FFFF20.w=0-303 --rand FFFF22.w=0-303 \
     --rand FFFF24.w=0-303 --rand FFFF26.w=0-303 --rand FFFF28.w=0-303 --rand FFFF2A.w=0-303 --rand FFFF2C.w=0-303 \
     --rand FFFF2E.w=0-303 --rand FFFF30.w=0-303 --rand FFFF32.w=0-303 --rand FFFF34.w=0-303 --rand FFFF36.w=0-303 \
     --rand FFFF88.b=0-3 --seed $((19160 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Game-n$i --delta --count 40 --rand FFFF20.w=0-303 --rand FFFF22.w=FFFE-FFFF \
     --rand FFFF24.w=0-303 --rand FFFF26.w=FFFE-FFFF --rand FFFF28.w=0-303 --rand FFFF2A.w=0-303 --rand FFFF2C.w=FFFE-FFFF \
     --rand FFFF2E.w=0-303 --rand FFFF30.w=FFFE-FFFF --rand FFFF32.w=0-303 --rand FFFF34.w=0-303 --rand FFFF36.w=FFFE-FFFF \
     --rand FFFF88.b=0-3 --seed $((19180 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Setup2PResults_Game-e$i --delta --count 12 --rand FFFF20.w=FFFE-FFFF --rand FFFF22.w=FFFE-FFFF \
     --rand FFFF24.w=FFFE-FFFF --rand FFFF26.w=FFFE-FFFF --rand FFFF28.w=FFFE-FFFF --rand FFFF2A.w=FFFE-FFFF \
     --rand FFFF2C.w=FFFE-FFFF --rand FFFF2E.w=FFFE-FFFF --rand FFFF30.w=FFFE-FFFF --rand FFFF32.w=FFFE-FFFF \
     --rand FFFF34.w=FFFE-FFFF --rand FFFF36.w=FFFE-FFFF --rand FFFF88.b=0-3 --seed $((19200 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Setup2PResults_SpecialAct.menu*.nmds 2>/dev/null | awk 'NR % 2 == 1'); do
  statefuzz "$b" --out "$FZ" --name Setup2PResults_SpecialAct-a$i --delta --count 40 --rand FFFF88.b=0-3 --rand FFFF89.b=0-2 \
     --rand FFFFA0.w=0-63 --rand FFFFA2.w=0-63 --rand FFFFA4.w=0-3E7 --rand FFFFA6.w=0-3E7 --rand FFFFA8.w=0-2 --rand FFFFAA.w=0-2 \
     --seed $((19220 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Obj21.menu*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Obj21-a$i --delta --count 30 --rand "(a0+24).b=0-2:2" --rand FFFF10.w=0-4 --rand FFFF38.b=0-2 \
     --rand FFFF39.b=0-2 --rand FFFE0F.b=0-F --rand "(a0+2).w=0-FFFF" --seed $((19240 + i)) > /dev/null
  i=$((i + 1))
done
# The menus (menus.c), from each: any button of both pads on any choice, held or not; every
# zone played or not; the sound test's codes at every step.
i=0
for b in $(ls "$ST"/LevelSelect2P_Controls.menu*.nmds 2>/dev/null | awk 'NR % 60 == 1'); do
  statefuzz "$b" --out "$FZ" --name LevelSelect2P_Controls-a$i --delta --count 30 --rand FFF605.b=0-FF --rand FFF607.b=0-FF \
     --rand FFFF88.b=0-3 --seed $((19260 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Update2PLevSelSelection.menu*.nmds 2>/dev/null | awk 'NR % 60 == 1'); do
  statefuzz "$b" --out "$FZ" --name Update2PLevSelSelection-a$i --delta --count 16 --rand FFFF88.b=0-3 --rand FFFF20.w=0-FFFF:FFFF \
     --rand FFFF22.w=0-FFFF:FFFF --rand FFFF24.w=0-FFFF:FFFF --rand FFFF26.w=0-FFFF:FFFF --rand FFFF28.w=0-FFFF:FFFF \
     --rand FFFF2A.w=0-FFFF:FFFF --rand FFFF2C.w=0-FFFF:FFFF --rand FFFF2E.w=0-FFFF:FFFF --rand FFFF30.w=0-FFFF:FFFF \
     --rand FFFF32.w=0-FFFF:FFFF --rand FFFF34.w=0-FFFF:FFFF --rand FFFF36.w=0-FFFF:FFFF --seed $((19280 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/Chk2PZoneCompletion.menu*.nmds 2>/dev/null | awk 'NR % 60 == 1'); do
  statefuzz "$b" --out "$FZ" --name Chk2PZoneCompletion-a$i --delta --count 16 --rand FFFF88.b=0-3 --rand FFFF20.w=0-FFFF:FFFF \
     --rand FFFF22.w=0-FFFF:FFFF --rand FFFF24.w=0-FFFF:FFFF --rand FFFF26.w=0-FFFF:FFFF --rand FFFF28.w=0-FFFF:FFFF \
     --rand FFFF2A.w=0-FFFF:FFFF --rand FFFF2C.w=0-FFFF:FFFF --rand FFFF2E.w=0-FFFF:FFFF --rand FFFF30.w=0-FFFF:FFFF \
     --rand FFFF32.w=0-FFFF:FFFF --rand FFFF34.w=0-FFFF:FFFF --rand FFFF36.w=0-FFFF:FFFF --seed $((19300 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ClearOld2PLevSelSelection.menu*.nmds 2>/dev/null | awk 'NR % 60 == 1'); do
  statefuzz "$b" --out "$FZ" --name ClearOld2PLevSelSelection-a$i --delta --count 16 --rand FFFF88.b=0-3 \
     --rand FFFF20.w=0-FFFF:FFFF --rand FFFF22.w=0-FFFF:FFFF --rand FFFF24.w=0-FFFF:FFFF --rand FFFF26.w=0-FFFF:FFFF \
     --rand FFFF28.w=0-FFFF:FFFF --rand FFFF2A.w=0-FFFF:FFFF --rand FFFF2C.w=0-FFFF:FFFF --rand FFFF2E.w=0-FFFF:FFFF \
     --rand FFFF30.w=0-FFFF:FFFF --rand FFFF32.w=0-FFFF:FFFF --rand FFFF34.w=0-FFFF:FFFF --rand FFFF36.w=0-FFFF:FFFF \
     --seed $((19320 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/MenuScreenTextToRAM.menu*.nmds 2>/dev/null | awk 'NR % 60 == 1'); do
  statefuzz "$b" --out "$FZ" --name MenuScreenTextToRAM-a$i --delta --count 6 --rand d0.l=0-FFFFFFFF --rand d1.l=0-FFFFFFFF \
     --seed $((19340 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/OptionScreen_Controls.menu*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name OptionScreen_Controls-a$i --delta --count 60 --rand FFFF8C.b=0-2 --rand FFF605.b=0-FF \
     --rand FFF607.b=0-F --rand FFFF72.w=0-2 --rand FFFF74.w=0-1 --rand FFFF84.w=0-7F --rand FFFFD4.w=0-3 --rand FFFFD6.w=0-3 \
     --seed $((19360 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name OptionScreen_Controls-s$i --delta --count 30 --value FFFF8C.b=2 --value FFF607.b=0 \
     --rand FFF605.b=0-70:10 --rand FFFF84.w=0-9 --rand FFFFD4.w=0-3 --rand FFFFD6.w=0-3 --seed $((19380 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/OptionScreen_DrawSelected.menu*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name OptionScreen_DrawSelected-a$i --delta --count 24 --rand FFFF8C.b=0-2 --rand FFFFF8.b=0-80:40 \
     --rand FFFF72.w=0-2 --rand FFFF74.w=0-1 --rand FFFF84.w=0-7F --rand d0.l=0-FFFFFFFF --seed $((19400 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/OptionScreen_DrawUnselected.menu*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name OptionScreen_DrawUnselected-a$i --delta --count 24 --rand FFFF8C.b=0-2 --rand FFFFF8.b=0-80:40 \
     --rand FFFF72.w=0-2 --rand FFFF74.w=0-1 --rand FFFF84.w=0-7F --rand d0.l=0-FFFFFFFF --seed $((19420 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LevSelControls.menu*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name LevSelControls-a$i --delta --count 60 --rand FFFF82.w=0-15 --rand FFF604.b=0-FF \
     --rand FFF605.b=0-FF --rand FFFF80.w=0-2 --rand FFFF84.w=0-7F --rand FFFFD4.w=0-7 --rand FFFFD6.w=0-3 \
     --seed $((19440 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name LevSelControls-e$i --delta --count 30 --value FFF605.b=0 --rand FFFF82.w=0-15:15 \
     --rand FFF604.b=0-3 --rand FFFF80.w=0-1 --seed $((19460 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name LevSelControls-l$i --delta --count 30 --value FFFF80.w=5 --rand FFFF82.w=0-15 \
     --rand FFF605.b=0-C:4 --seed $((19480 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name LevSelControls-s$i --delta --count 60 --value FFFF82.w=15 --value FFFF80.w=5 \
     --rand FFF605.b=0-FC:4 --rand FFFF84.w=0-7F --rand FFFFD4.w=0-7 --rand FFFFD6.w=0-3 --seed $((19500 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LevelSelect_MarkFields.menu*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name LevelSelect_MarkFields-a$i --delta --count 30 --rand FFFF82.w=0-15 --rand d3.w=0-6000:6000 \
     --rand FFFF84.w=0-7F --seed $((19520 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name LevelSelect_MarkFields-s$i --delta --count 10 --value FFFF82.w=15 --rand d3.w=0-6000:6000 \
     --rand FFFF84.w=0-7F --seed $((19540 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LevelSelect_DrawSoundNumber.menu*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name LevelSelect_DrawSoundNumber-a$i --delta --count 20 --rand d3.w=0-6000:6000 \
     --rand FFFF84.w=0-7F --seed $((19560 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/LevelSelect_DrawIcon.menu*.nmds 2>/dev/null | awk 'NR % 30 == 1'); do
  statefuzz "$b" --out "$FZ" --name LevelSelect_DrawIcon-a$i --delta --count 24 --rand FFFF82.w=0-15 \
     --seed $((19580 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/CheckCheats.menu*.nmds 2>/dev/null | awk 'NR % 3 == 1'); do
  statefuzz "$b" --out "$FZ" --name CheckCheats-oa$i --delta --count 30 --value a0.l=97B2 --value a1.l=FFFFFFD0 --value a2.l=97B7 \
     --value d2.l=0 --rand FFFF84.w=1-9 --rand FFFFD4.w=0-3 --rand FFFFD6.w=0-3 --seed $((19600 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-la$i --delta --count 30 --value a0.l=97BC --value a1.l=FFFFFFD2 --value a2.l=97C5 \
     --value d2.l=1 --rand FFFF84.w=1-9 --rand FFFFD4.w=0-7 --rand FFFFD6.w=0-3 --seed $((19620 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-oe0$i --delta --count 8 --value a0.l=97B2 --value a1.l=FFFFFFD0 --value a2.l=97B7 \
     --value d2.l=0 --value FFFF84.w=17 --value FFFFD6.w=3 --rand FFFFD4.w=0-3 --seed $((19640 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-oe1$i --delta --count 8 --value a0.l=97B2 --value a1.l=FFFFFFD0 --value a2.l=97B7 \
     --value d2.l=0 --value FFFF84.w=4 --value FFFFD6.w=3 --rand FFFFD4.w=0-3 --seed $((19660 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-le0$i --delta --count 8 --value a0.l=97BC --value a1.l=FFFFFFD2 --value a2.l=97C5 \
     --value d2.l=1 --value FFFF84.w=4 --value FFFFD6.w=3 --rand FFFFD4.w=0-7 --seed $((19680 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-le1$i --delta --count 8 --value a0.l=97BC --value a1.l=FFFFFFD2 --value a2.l=97C5 \
     --value d2.l=1 --value FFFF84.w=6 --value FFFFD6.w=3 --rand FFFFD4.w=0-7 --seed $((19700 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-of0$i --delta --count 4 --value a0.l=97B2 --value a1.l=FFFFFFD0 --value a2.l=97B7 \
     --value d2.l=0 --value FFFF84.w=17 --value FFFFD4.w=3 --rand FFFFD6.w=0-3 --seed $((19720 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-of1$i --delta --count 4 --value a0.l=97B2 --value a1.l=FFFFFFD0 --value a2.l=97B7 \
     --value d2.l=0 --value FFFF84.w=4 --value FFFFD4.w=3 --rand FFFFD6.w=0-3 --seed $((19740 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-lf0$i --delta --count 4 --value a0.l=97BC --value a1.l=FFFFFFD2 --value a2.l=97C5 \
     --value d2.l=1 --value FFFF84.w=4 --value FFFFD4.w=7 --rand FFFFD6.w=0-3 --seed $((19760 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name CheckCheats-lf1$i --delta --count 4 --value a0.l=97BC --value a1.l=FFFFFFD2 --value a2.l=97C5 \
     --value d2.l=1 --value FFFF84.w=6 --value FFFFD4.w=7 --rand FFFFD6.w=0-3 --seed $((19780 + i)) > /dev/null
  i=$((i + 1))
done
# The sound driver's loading keeps every register; the continue screen's letters.
i=0
for b in $(ls "$ST"/SoundDriverLoad.menu*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name SoundDriverLoad-a$i --delta --count 2 --rand d0.l=0-FFFFFFFF --rand d1.l=0-FFFFFFFF \
     --rand d2.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF --rand d4.l=0-FFFFFFFF --rand d5.l=0-FFFFFFFF --rand d6.l=0-FFFFFFFF \
     --rand d7.l=0-FFFFFFFF --seed $((19800 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/ContinueScreen_LoadLetters.menu*.nmds 2>/dev/null | awk 'NR % 5 == 1'); do
  statefuzz "$b" --out "$FZ" --name ContinueScreen_LoadLetters-a$i --delta --count 2 --rand d0.l=0-FFFFFFFF --rand d1.l=0-FFFFFFFF \
     --rand d2.l=0-FFFFFFFF --rand d3.l=0-FFFFFFFF --rand d4.l=0-FFFFFFFF --rand d5.l=0-FFFFFFFF --rand d6.l=0-FFFFFFFF \
     --rand d7.l=0-FFFFFFFF --seed $((19820 + i)) > /dev/null
  i=$((i + 1))
done
# Dynamic_Normal on the menus' script; Touch_ChkHurt2 (spikes.c) on both players.
i=0
for b in $(ls "$ST"/BuildRings.ehz*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Dynamic_Normal-a$i --delta --count 30 --value a2.l=87C6 --rand FFF7F0.b=0-1 \
     --rand FFF7F1.b=0-4 --rand FFF7F2.b=0-FF --rand FFDCFC.w=DC00-DC1C:E --seed $((19840 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/BuildRings.ehz*.nmds 2>/dev/null | awk 'NR % 10 == 1'); do
  statefuzz "$b" --out "$FZ" --name Touch_ChkHurt2-a$i --delta --count 50 --value a0.l=FFFFB400 --rand a1.l=FFFFB000-FFFFB040:40 \
     --rand "(a1+2B).b=0-2" --rand "(a1+30).w=0-1" --rand "(a1+24).b=2-4:2" --rand "(a1+12).w=0-FFFF" --rand FFFE20.w=0-2 \
     --rand "(a1+22).b=0-F" --rand FFFE19.b=0-1 --seed $((19860 + i)) > /dev/null
  i=$((i + 1))
done
# One color of the fade in (ObjC9 calls it too): any color toward any; the players dropped.
i=0
for b in $(ls "$ST"/Pal_FadeFromBlack.UpdateColour.*.nmds 2>/dev/null | awk 'NR % 40 == 1'); do
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromBlack.UpdateColour-a$i --delta --count 60 --rand "(a0+0).w=0-EEE:2" \
     --rand "(a1+0).w=0-EEE:2" --seed $((19800 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name Pal_FadeFromBlack.UpdateColour-b$i --delta --count 60 --rand "(a0+0).w=0-EEE:22" \
     --rand "(a1+0).w=0-EEE:22" --seed $((19820 + i)) > /dev/null
  i=$((i + 1))
done
i=0
for b in $(ls "$ST"/loc_3B7BC.*.nmds 2>/dev/null | awk 'NR % 20 == 1'); do
  statefuzz "$b" --out "$FZ" --name loc_3B7BC-a$i --delta --count 60 --rand "(a0+22).b=0-FF" --rand FFB022.b=0-FF \
     --rand FFB062.b=0-FF --seed $((19840 + i)) > /dev/null
  i=$((i + 1))
done
# Debug mode, from its states: any buttons, item, zone, step of its speed and place against the
# level's limits, two players' art, entered anew, the special stage's list; the two players'
# results of an act cleared; a player rolling (or already).
i=0
for b in $(ls "$ST"/DebugMode.*.nmds 2>/dev/null | awk 'NR % 25 == 1'); do
  statefuzz "$b" --out "$FZ" --name DebugMode-a$i --delta --count 100 --rand FFF604.b=0-7F --rand FFF605.b=0-7F \
     --rand FFFE06.b=0-20 --rand FFFE08.b=0-2:2 --rand FFFE0A.b=1-2 --rand FFFE0B.b=F8-FF --rand FFFE10.b=0-10 \
     --rand FFFFD8.w=0-1 --rand "(a0+C).w=0-800" --rand FFEEC6.w=0-800 --rand FFEECC.w=0-400 --rand "(a0+8).w=0-40" \
     --seed $((19860 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DebugMode-s$i --delta --count 60 --value FFF600.b=10 --rand FFF604.b=0-40:10 \
     --rand FFF605.b=0-70:10 --rand FFFE06.b=0-4 --rand FFFE08.b=0-2:2 --rand FFFE10.b=0-10 --rand FFFFD8.w=0-1 \
     --seed $((19880 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DebugMode-z$i --delta --count 60 --value FFFE08.b=0 --rand FFF604.b=0-40:40 \
     --rand FFF605.b=0-70:10 --rand FFFE06.b=0-20 --rand FFFE10.b=0-10 --rand FFEE04.w=0-FFFF --rand FFEE0C.w=0-FFFF \
     --rand "(a0+C).w=0-FFFF" --seed $((19900 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name DebugMode-w$i --delta --count 20 --value FFFE08.b=2 --value FFF605.b=0 \
     --value FFFE0A.b=1 --rand FFF604.b=1-F --rand FFFE0B.b=FE-FF --rand FFFE10.b=0-10 --seed $((19960 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name loc_212C4-a$i --delta --count 30 --rand a1.l=FFFFB000-FFFFB040:40 --rand FFB022.b=0-FF \
     --rand FFB062.b=0-FF --rand "(a1+C).w=0-FFFF" --seed $((19920 + i)) > /dev/null
  statefuzz "$b" --out "$FZ" --name sub_8476-a$i --delta --count 30 --rand FFFF88.b=0-4 --rand FFFF89.b=0-2 \
     --seed $((19940 + i)) > /dev/null
  i=$((i + 1))
done

# Tails_ResetOnFloor_Part2 from Sonic_ResetOnFloor (another object: here Tails at a0).
statefuzz "$(sonb Sonic_ResetOnFloor)" --out "$FZ" --name Sonic_ResetOnFloor-tails --delta --count 200 \
    --value "(a0+0).b=2" --rand "(a0+22).b=0-FF" --value "(a0+39).b=0" --rand "(a0+1C).b=12-16" --seed 1750 > /dev/null
statefuzz "$(o1b Sonic_RecordPos)" --out "$FZ" --name Sonic_RecordPos-r --delta --count 300 \
    --rand FFEED2.w=0-FC:4 --rand "(a0+8).w=0-FFFF" --rand "(a0+C).w=0-FFFF" --rand FFF602.w=0-FFFF \
    --rand "(a0+22).w=0-FFFF" --seed 1330 > /dev/null
# Sonic_JumpPeakDecelerate's left path without a borrow: x_vel = -1 only.
statefuzz "$(sonb Sonic_JumpPeakDecelerate)" --out "$FZ" --name Sonic_JumpPeakDecelerate-m1 --delta \
    --count 5 --value "(a0+10).w=FFFF" --rand "(a0+12).w=FC00-FFFF" --seed 951 > /dev/null

echo "packed files: $(awk '{print $2}' "$WORK/s2/packed.txt" | sort | uniq -c | tr '\n' ' ')"

join "fuzzed states"
phase "fuzzed and edge states"

# Suites with coverage of the original code: the largest first (so a long one does not start
# last), reported in the table's order.
shopt -s nullglob
suite() {
    local r=$1 states=("$ST/$1".*.nmds "$FZ/$1".*.nmds "$FZ/$1"-*.nmds)
    printf '%s\n' "${states[@]}" > "$COV/$r.states"     # not as arguments: macOS takes 1 MB of them
    "$B/s2-suite" "$ROM" --sym "$SYM" --call "$r" --regs "${REGS[$r]}" ${EXTRA[$r]:---max-cycles 40000000} --keep "$WORK/s2" \
        --coverage "$COV/$r.cov" --states "$COV/$r.states" > "$WORK/s2/suite-$r.log" 2>&1
}
for r in $(for r in "${ROUTINES[@]}"; do
               n=("$ST/$r".*.nmds "$FZ/$r".*.nmds "$FZ/$r"-*.nmds); echo "${#n[@]} $r"
           done | sort -rn | cut -d' ' -f2); do
    bg "suite-$r" suite "$r"
done
wait
for r in "${ROUTINES[@]}"; do
    tail -1 "$WORK/s2/suite-$r.log"
    if [ -e "$PAR/suite-$r.failed" ]; then echo "$r: FAILED ($WORK/s2/suite-$r.log)"; fail=1; fi
done
phase suites
# As Sonic 1's: the runs below need the room; KEEP_STATES=1 keeps them.
[ -n "${KEEP_STATES:-}" ] || rm -rf "${FZ:?}" "${ST:?}" "${TMPF:?}"

# Coverage: the instructions of each routine's original code no suite state reached
# (sonic1/scripts/coverage_report.py, game-agnostic: the listing and the symbols).
printf '%s\n' "${ROUTINES[@]}" > "$COV/routines.txt"
python3 -I "$ROOT/sonic1/scripts/coverage_report.py" "$WORK/s2/s2disasm/s2.lst" "$SYM" \
    "$COV/routines.txt" "$COV" --unreachable "$ROOT/sonic2/scripts/unreachable.txt" > "$WORK/s2/coverage.txt"
grep -E "^coverage total" "$WORK/s2/coverage.txt" || tail -3 "$WORK/s2/coverage.txt"

# The sound driver (smps.c) alone, from scripts: every song, sound and command, pauses,
# fades, 1-ups, PAL, random queues; the chips' accesses at their times, the driver's RAM.
python3 -I "$ROOT/sonic2/scripts/smps.py" "$B/s2-smps" "$T/nmd-tracediff" "$ROM" "$WORK/s2/smps" \
    --listing "$WORK/s2/s2disasm/s2.lst" --jobs "$JOBS" || fail=1
phase "sound driver"

# Hybrid runs with the C and with the original programs (the Z80's interpreted; from a state
# it starts from a reset, the only start it knows), and on the engine alone (--native: no
# oracle, every routine a run reaches must have C): the same traces and end states.
compares=()
compare() { compares+=("$1"); bg "compare-$1" compare_run "$@" > "$H/out-$1"; }
compare_run() {  # NAME FRAMES [OPTIONS...]   (the traces are large: two at a time)
    local name=$1 frames=$2 m; shift 2
    for m in noc c native; do
        local opt=; [ $m = noc ] && opt="--no-c --z80-original"; [ $m = native ] && opt=--native
        "$B/s2-hybrid" "${COMPARE_ROM:-$ROM}" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" --frames "$frames" $opt "$@" \
            --z80-reset --trace-z80-chips --trace "$H/$m-$name.trace" --state-out "$H/$m-$name.nmds" > "$H/$m-$name.log" 2>&1 ||
            { echo "$name ($m): FAILED"; tail -3 "$H/$m-$name.log"; rm -f "$H"/{noc,c,native}-"$name".trace; return 1; }
        [ $m != noc ] || continue
        if "$T/nmd-tracediff" "$H/noc-$name.trace" "$H/$m-$name.trace" > "$H/cmp-$m-$name.log" &&
           "$T/nmd-statediff" --ignore-ram "$STACK" $Z80OWN "$H/noc-$name.nmds" "$H/$m-$name.nmds" >> "$H/cmp-$m-$name.log"; then
            echo "$name ($m): $(tr '\n' ' ' < "$H/cmp-$m-$name.log")"
        else
            echo "$name ($m): FAILED"; tail -8 "$H/cmp-$m-$name.log"; rm -f "$H"/{noc,c,native}-"$name".trace; return 1
        fi
        rm -f "$H/$m-$name.trace"
    done
    rm -f "$H/noc-$name.trace"
}
compare attract "$FRAMES"                    # SEGA, title, the two-player demo (line waits)
compare attract-us 1500 --region us          # an overseas console: the SEGA screen keeps its TM
compare start 1000 --input "$WORK/s2/start.txt"   # START during the SEGA screen and on the title
compare title2p 1300 --input "$WORK/s2/title2p.txt"    # the title's menu: two players
compare options 1300 --input "$WORK/s2/options.txt"    # the title's menu: options
compare cheat 1300 --input "$WORK/s2/cheat.txt"        # a wrong press, up down down down up, START
compare lvlsel 900 --state "$WORK/s2/start-title.nmds" --pc MainGameLoop --input "$WORK/s2/lvlsel.txt"
compare ehz 4000 --input "$WORK/s2/game.txt"  # a game: Emerald Hill 1
compare ooz 1500 --state "$WORK/s2/start-ooz.nmds" --pc MainGameLoop --input "$WORK/s2/moves.txt"
compare ss 2500 --state "$WORK/s2/start-ss.nmds" --pc MainGameLoop          # the special stage
# ...won, its results and the level after them; the last one won; two players, their results
COMPARE_ROM="$WORK/s2/norings.bin" compare ssemerald 5000 --state "$WORK/s2/start-ss.nmds" --pc MainGameLoop
COMPARE_ROM="$WORK/s2/norings.bin" compare sslast 6500 --state "$WORK/s2/start-sslast.nmds" --pc MainGameLoop
compare sstwo 6000 --state "$WORK/s2/start-sstwo.nmds" --pc MainGameLoop
# The menus, the continue screen, the two players' results: every choice (menu_states.py)
while read -r n f s p; do
    compare "menu-$n" "$f" --state "$MENU/$s.nmds" --pc MainGameLoop --input "$MENU/$p.txt" < /dev/null
done < "$MENU/runs.txt"
# PauseGame's wait: START twice, and with the slow motion cheat (B and C while paused; A: title)
python3 -I - "$WORK/s2/start-ehz.nmds" "$WORK/s2/start-slow.nmds" <<'PY'
import sys
d = bytearray(open(sys.argv[1], 'rb').read()); d[76 + 0xFFD1] = 1; open(sys.argv[2], 'wb').write(d)
PY
compare pause 1000 --state "$WORK/s2/start-ehz.nmds" --pc MainGameLoop --input "$WORK/s2/pause.txt"
compare slow 1000 --state "$WORK/s2/start-slow.nmds" --pc MainGameLoop --input "$WORK/s2/pause.txt"

# Level (level.c): every zone's first act from its start (Metropolis 3, Hidden Palace and
# Chemical Plant 2 too: water), Sonic alone, Tails alone (Miles in Japan, Tails overseas),
# the debug cheat with A and C held, a real checkpoint (EHZ's second lamppost) with the time
# at 9:59: time over, the restart (Level_Inactive_flag) and a game over; that checkpoint in
# Aquatic Ruin (the saved water state); START in a demo. The ending demos (Demo_mode_flag
# negative) are dummied out in Sonic 2: their pointers crash the original, not run.
LV="$WORK/s2/level"; rm -rf "${LV:?}"; mkdir -p "$LV"
python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$LV/mtz3.nmds" 0C 05 0
python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$LV/hpz.nmds" 0C 08 0
python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$LV/cpz2.nmds" 0C 0D 1
python3 -I - "$WORK/s2/game.txt" "$LV" <<'PY'
import sys
o = open(sys.argv[1]).read().split()
o += [o[1100 + i % 3900] for i in range(10000)]           # the moves again, for 4500 frames
open(sys.argv[2] + '/game-long.txt', 'w').write('\n'.join(o) + '\n')
open(sys.argv[2] + '/hold-ac.txt', 'w').write('\n'.join(['60'] * 30 + ['0'] * 1470) + '\n')
open(sys.argv[2] + '/demostart.txt', 'w').write('\n'.join(['0'] * 1600 + ['80'] * 2 + ['0'] * 1400) + '\n')
PY
"$B/s2-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" --frames 4500 --no-c \
    --input "$LV/game-long.txt" --state-out "$LV/lamppost.nmds" > /dev/null
python3 -I - "$WORK/s2/start-ehz.nmds" "$LV/lamppost.nmds" "$LV" <<'PY'
import sys
R = 76                                                     # RAM in an NMDS file
def save(d, path, **ram):
    d = bytearray(d)
    for a, v in ram.items(): d[R + int(a[1:], 16)] = v
    d[8 + 60:8 + 64] = (0xFFFFFE00).to_bytes(4, 'big')     # A7, SR: entered at MainGameLoop
    d[8 + 64:8 + 66] = (0x2700).to_bytes(2, 'big')
    open(path, 'wb').write(d)
ehz, lamp, out = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read(), sys.argv[3]
assert lamp[R + 0xFE30], 'no lamppost reached'
save(ehz, out + '/sonicalone.nmds', AFF73=1)               # Player_option (low byte)
save(ehz, out + '/tailsalone.nmds', AFF73=2)
save(ehz, out + '/tailsus.nmds', AFF73=2, AFFF8=ehz[R + 0xFFF8] | 0x80)   # Graphics_Flags: overseas
save(ehz, out + '/debug.nmds', AFFD2=1)                    # Debug_options_flag
t = dict(AFE23=9, AFE24=0x3B, AFE39=9, AFE3A=0x3B, AF600=0x0C, AFE11=0)   # Timer, Saved_Timer 9:59
save(lamp, out + '/restart.nmds', AFE12=3, AFE10=0, **t)
save(lamp, out + '/gameover.nmds', AFE12=1, AFE10=0, **t)
save(lamp, out + '/arzcheck.nmds', AFE12=3, AFE10=0x0F, AFE53=1, **t)
PY
for z in cpz arz cnz htz mcz mtz scz wfz dez; do
    compare "level-$z" 1500 --state "$WORK/s2/start-$z.nmds" --pc MainGameLoop --input "$WORK/s2/moves.txt"
done
for n in mtz3 hpz cpz2 sonicalone tailsalone tailsus; do
    compare "level-$n" 1500 --state "$LV/$n.nmds" --pc MainGameLoop --input "$WORK/s2/moves.txt"
done
compare level-dezboss 2500 --state "$WORK/s2/dezboss.nmds" --pc 3388 --input "$WORK/s2/idle.txt"
for b in $BOSSES; do
    b=${b//:/ }; set -- $b
    compare "boss-$1" "$3" --state "$WORK/s2/boss/$1.nmds" --pc 3388 --input "$WORK/s2/boss/fight$2.txt"
done
for b in $ENDINGS; do
    b=${b//:/ }; set -- $b
    compare "end-$1" "$4" --state "$WORK/s2/boss/end$1.nmds" --pc MainGameLoop --input "$WORK/s2/endpad.txt"
done
compare level-debug 1500 --state "$LV/debug.nmds" --pc MainGameLoop --input "$LV/hold-ac.txt"
compare level-debugehz 700 --state "$WORK/s2/start-debugehz.nmds" --pc MainGameLoop --input "$WORK/s2/debugpad.txt"
compare level-debugscz 1060 --state "$WORK/s2/start-debugscz.nmds" --pc MainGameLoop --input "$WORK/s2/debugpad.txt"
for n in restart gameover arzcheck; do
    compare "level-$n" 2500 --state "$LV/$n.nmds" --pc MainGameLoop --input "$WORK/s2/moves.txt"
done
compare level-demostart 3000 --input "$LV/demostart.txt"
# Every act flown from end to end in debug mode, let go and played, in and out of it again: the
# engine alone draws the original's 4000 pictures and ends in its state.
python3 -I - "$LV/fly.txt" <<'PY'
import sys
p = ['0'] * 300 + ['10'] * 2 + ['0'] * 4 + ['1'] * 40 + ['8'] * 1000 + ['2'] * 150 + ['10'] * 2 + ['0'] * 4
p += (['8'] * 25 + ['28'] * 5) * 20                     # right, jumping
p += ['10'] * 2 + ['0'] * 4 + ['1'] * 60 + ['8'] * 300 + ['4'] * 500 + ['2'] * 100 + ['4'] * 300 + ['10'] * 2
p += ['0'] * 4 + (['8'] * 25 + ['28'] * 5) * 20
open(sys.argv[1], 'w').write('\n'.join(p) + '\n')
PY
fly() { compares+=("$1"); bg "compare-$1" fly_run "$@" > "$H/out-$1"; }
fly_run() {  # NAME ZONE ACT
    local name=$1 m opt
    python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$LV/$name.nmds" 0C "$2" "$3"
    python3 -I - "$LV/$name.nmds" <<'PY'
import sys
d = bytearray(open(sys.argv[1], 'rb').read())
d[76 + 0xFFD2] = d[76 + 0xFFFA] = 1                     # Debug_options_flag, Debug_mode_flag
d[76 + 0xFE12] = 9                                      # Life_count
open(sys.argv[1], 'wb').write(d)
PY
    for m in noc native; do
        opt=--native; [ $m = noc ] && opt="--no-c --z80-original"
        "$B/s2-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" --frames 4000 $opt \
            --state "$LV/$name.nmds" --pc MainGameLoop --input "$LV/fly.txt" --z80-reset --trace-z80-chips \
            --frame-hashes "$H/$m-$name.txt" --state-out "$H/$m-$name.nmds" > "$H/$m-$name.log" 2>&1 ||
            { echo "$name ($m): FAILED"; tail -3 "$H/$m-$name.log"; return 1; }
    done
    if [ "$(wc -l < "$H/noc-$name.txt")" = 4000 ] && cmp "$H/noc-$name.txt" "$H/native-$name.txt" > "$H/cmp-$name.log" 2>&1 &&
       "$T/nmd-statediff" --ignore-ram "$STACK" $Z80OWN "$H/noc-$name.nmds" "$H/native-$name.nmds" >> "$H/cmp-$name.log"; then
        echo "$name (native): 4000 pictures the same, $(tail -1 "$H/cmp-$name.log")"
    else echo "$name (native): FAILED"; tail -4 "$H/cmp-$name.log"; return 1; fi
}
for z in $ZONES 05:mtz3; do
    fly "fly-${z#*:}1" "${z%%:*}" 0
    case ${z#*:} in scz|wfz|dez|hpz|mtz3) ;; *) fly "fly-${z#*:}2" "${z%%:*}" 1;; esac
done
wait
for n in "${compares[@]}"; do cat "$H/out-$n"; [ ! -e "$PAR/compare-$n.failed" ] || fail=1; done
phase "hybrid compares"

# Savestates (s2_resume: Level_MainLoop after its WaitForVint, C or original code, then
# MainGameLoop): saved at frame 2000 of the Emerald Hill game, 2000 more frames played on;
# a second run loads the slot before its first frame and plays the same 2000 pad lines: the
# same pictures frame by frame and the same end state, with and without the C (without it
# MainGameLoop is original code too) and on the engine alone; the music too: the driver goes
# on from its RAM.
SS="$WORK/s2/savestate"; mkdir -p "$SS"
tail -n +2001 "$WORK/s2/game.txt" | head -2000 > "$SS/in-after.txt"
for m in c noc native; do
    opt=; [ $m = noc ] && opt=--no-c; [ $m = native ] && opt=--native
    "$B/s2-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" $opt --frames 4000 \
        --input "$WORK/s2/game.txt" --savestate-out 2000:"$SS/$m.nmsv" --frame-hashes "$SS/$m-run.txt" \
        --state-out "$SS/$m-run.nmds" > /dev/null &&
    "$B/s2-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" $opt --frames 2000 \
        --input "$SS/in-after.txt" --savestate-in 0:"$SS/$m.nmsv" --frame-hashes "$SS/$m-load.txt" \
        --state-out "$SS/$m-load.nmds" > /dev/null || fail=1
    tail -n +2001 "$SS/$m-run.txt" | cut -d' ' -f2 > "$SS/a.txt"; cut -d' ' -f2 "$SS/$m-load.txt" > "$SS/b.txt"
    d=$("$T/nmd-statediff" --ignore-ram "$STACK" "$SS/$m-run.nmds" "$SS/$m-load.nmds" || true)
    if cmp -s "$SS/a.txt" "$SS/b.txt" && [ "$(wc -l < "$SS/b.txt")" = 2000 ] && [ "$d" = "states match" ]; then
        echo "savestate ($m): 2000 frames after a load identical"
    else echo "savestate ($m): FAILED"; fail=1; fi
done

# ChecksumError: the ROM with its header checksum off by one. The red screen, for ever: the
# original's bra.s * (interrupts masked) is these runs' idle loop.
python3 -I - "$ROM" "$WORK/s2/badsum.bin" <<'PY'
import sys
r = bytearray(open(sys.argv[1], 'rb').read())
r[0x18F] ^= 1
open(sys.argv[2], 'wb').write(r)
PY
for m in noc c native; do
    opt=; [ $m = noc ] && opt=--no-c; [ $m = native ] && opt=--native
    "$B/s2-hybrid" "$WORK/s2/badsum.bin" --frames 120 --sym "$SYM" --idle 3EE:3F0 $opt \
        --trace "$H/sum$m.trace" --state-out "$H/sum$m.nmds" > "$H/sum$m.log" 2>&1 || { cat "$H/sum$m.log"; fail=1; }
done
for m in c native; do
    { "$T/nmd-tracediff" "$H/sumnoc.trace" "$H/sum$m.trace" &&
      "$T/nmd-statediff" --ignore-ram "$STACK" "$H/sumnoc.nmds" "$H/sum$m.nmds"; } > "$H/cmpsum$m.log" || fail=1
    echo "checksum error ($m): $(tr '\n' ' ' < "$H/cmpsum$m.log")"
done
rm -f "$H"/sum*.trace

# The host's pause menu (menu.c, s2-menu): each zone's first act 400 frames in (the title
# card gone), its place, title card, lives HUD, counters and boxes (the players' at least);
# the title and the special stage. The hooks only read (nmd_ram, nmd_vram, nmd_rom).
MN="$WORK/s2/menu"; rm -rf "${MN:?}"; mkdir -p "$MN"
python3 -I "$ROOT/sonic2/scripts/teleport.py" "$WORK/s2/base.nmds" "$WORK/s2/start-mtz3.nmds" 0C 05 0
declare -A PLACE=([ehz]="Emerald Hill Zone, act 1" [cpz]="Chemical Plant Zone, act 1" [arz]="Aquatic Ruin Zone, act 1"
    [cnz]="Casino Night Zone, act 1" [htz]="Hill Top Zone, act 1" [mcz]="Mystic Cave Zone, act 1"
    [ooz]="Oil Ocean Zone, act 1" [mtz]="Metropolis Zone, act 1" [mtz3]="Metropolis Zone, act 3"
    [scz]="Sky Chase Zone" [wfz]="Wing Fortress Zone" [dez]="Death Egg Zone")
for n in "${!PLACE[@]}"; do
    "$B/s2-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" --frames 400 --no-c \
        --state "$WORK/s2/start-$n.nmds" --pc MainGameLoop --input "$WORK/s2/moves.txt" \
        --state-out "$MN/$n.nmds" > "$MN/$n.log" 2>&1 &
done
wait
menu_ok=0; menu_n=0
for n in "${!PLACE[@]}"; do
    menu_n=$((menu_n + 1))
    o=$("$B/s2-menu" "$ROM" "$MN/$n.nmds" "$MN/$n")
    if grep -qx "place: ${PLACE[$n]}" <<< "$o" && grep -qx "menu_allowed: 1" <<< "$o" &&
       grep -q "^place_image: [0-9]" <<< "$o" && grep -qx "status_image: 48x16" <<< "$o" &&
       grep -qx "counter 0: 16x16 value 3" <<< "$o" && grep -q "^counter 1: 16x16" <<< "$o" &&
       grep -q "kind 0$" <<< "$o"; then menu_ok=$((menu_ok + 1))
    else echo "menu $n: FAILED"; echo "$o" | head -8; fail=1; fi
done
for s in title:"Title":0 ss:"Special Stage":1; do
    n=${s%%:*}; rest=${s#*:}; menu_n=$((menu_n + 1))
    o=$("$B/s2-menu" "$ROM" "$WORK/s2/start-$n.nmds")
    if grep -qx "place: ${rest%:*}" <<< "$o" && grep -qx "menu_allowed: ${rest##*:}" <<< "$o" &&
       grep -qx "place_image: none" <<< "$o"; then menu_ok=$((menu_ok + 1))
    else echo "menu $n: FAILED"; echo "$o" | head -4; fail=1; fi
done
echo "menu hooks: $menu_ok/$menu_n states as expected"
phase "savestates, checksum error, menu hooks"

# Sound against the reference emulators (nativemd's refemu cores, fetched and built on first
# use): the SEGA voice and the title music of a native run; then the original programs on the
# oracle, with their own timing (lag frames included, so that they stay aligned), the attract
# loop up to the demo's end, whole. The demo of a native run has its sound effects at other
# times: no lag. The two cores agree at ~0.92.
[ -x "$WORK/refemu/refemu" ] || WORK="$WORK" "$ROOT/nativemd/tools/refemu/fetch_cores.sh" > "$WORK/s2/refemu.log" 2>&1
case "$(uname -s)" in Darwin) EXT=dylib ;; *) EXT=so ;; esac     # the reference cores
SND="$WORK/refemu/sound"; mkdir -p "$SND"
"$B/s2-hybrid" "$ROM" --sym "$SYM" --idle "$IDLE" --line-wait "$LINE" --frames 1000 --native \
    --wav "$SND/s2-title.wav" > /dev/null &
"$T/nmd-oracle" "$ROM" --sym "$SYM" --z80-original --frames 3000 --wav "$SND/s2-demo.wav" 2> /dev/null &
for core in gpgx:genesis_plus_gx blastem:blastem; do
    REFEMU_WAV="$SND/s2.${core%%:*}.wav" "$WORK/refemu/refemu" "$WORK/refemu/${core%%:*}/${core#*:}_libretro.$EXT" \
        "$ROM" 3100 /dev/null - > /dev/null 2>&1 &
done
wait
for core in gpgx blastem; do
    for w in "SEGA voice:title:2:3:0.95" "title music:title:5:8:0.92" "title and demo (oracle):demo:2:46:0.87"; do
        IFS=: read -r what wav from len min <<< "$w"
        echo -n "$what vs $core: "
        python3 -I "$ROOT/nativemd/tools/refemu/sndcmp.py" compare "$SND/s2-$wav.wav" "$SND/s2.$core.wav" \
            "$from" "$len" "$min" || fail=1
    done
done
phase "sound"

[ $fail = 0 ] && echo "sonic2: all checks pass" || { echo "sonic2: FAILURES" >&2; exit 1; }
