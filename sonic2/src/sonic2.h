/* sonic2.h - Sonic the Hedgehog 2 (REV01) decompiled to C against nativemd. */
#ifndef SONIC2_H
#define SONIC2_H

#include "nativemd/nativemd.h"

#include "decomp.h"
#include "maths.h"
#include "plc.h"
#include "obj.h"
#include "collide.h"

/* Addresses from s2disasm (REV01, commit fe84155; work/s2/s2.sym). */
#define S2_WaitForVint      0x003384u
#define S2_WaitForVint_loop 0x003388u   /* tst.b (Vint_routine).w / bne.s: the frame wait */
#define S2_RandomNumber     0x003390u
#define S2_MainGameLoop     0x000394u
/* The decompressors and maths shared with Sonic 1 (common/decomp.c, common/math.c). */
#define S2_NemDec           0x0014DEu
#define S2_NemDecToRAM      0x0014F0u
#define S2_EniDec           0x0017BCu
#define S2_KosDec           0x00193Au
#define S2_CalcSine         0x0033B6u
#define S2_CalcAngle        0x00364Eu
#define S2_LoadPLC          0x00161Eu   /* AddPLC */
#define S2_LoadPLC2         0x001650u   /* NewPLC */
#define S2_RunPLC_RAM       0x00168Au   /* RunPLC */
#define S2_RunPLC_ROM       0x00178Au   /* QuickPLC */
/* Object helpers (common/obj.c; objects.c: AllocateObject, DisplaySprite3). */
#define S2_ObjectMoveAndFall 0x016380u  /* ObjectFall */
#define S2_ObjectMove       0x0163ACu   /* SpeedToPos */
#define S2_DeleteObject     0x0164E6u
#define S2_DeleteObject2    0x0164E8u   /* DeleteChild */
#define S2_DisplaySprite    0x0164F4u
#define S2_DisplaySprite2   0x016512u
#define S2_DisplaySprite3   0x016530u
#define S2_AllocateObject   0x017FDAu   /* FindFreeObj, two-player aware */
#define S2_AllocateObjectAfterCurrent 0x017FFAu   /* FindNextFreeObj */
#define S2_AnimateSprite    0x016544u   /* not Sonic 1's (objects.c) */
#define S2_BuildSprites_P2  0x016A7Au   /* waits for the two-player HINT (a line wait) */
/* Level collision (common/collide.c; collision.c: Find_Tile). */
#define S2_Find_Tile        0x01E596u   /* not Sonic 1's FindNearestTile */
#define S2_FindFloor        0x01E7D0u
#define S2_FindFloor2       0x01E878u
#define S2_Ring_FindFloor   0x01E910u
#define S2_FindWall         0x01E9B0u
#define S2_FindWall2        0x01EA58u
/* Terrain probes (probes.c; not Sonic 1's). */
#define S2_CalcRoomInFront           0x01EB84u
#define S2_CalcRoomOverHead          0x01EC0Au
#define S2_Sonic_CheckFloor          0x01EC4Eu
#define S2_CheckFloorDist_Part2      0x01ECE6u
#define S2_ChkFloorEdge              0x01ED56u
#define S2_ChkFloorEdge_Part2        0x01ED5Au
#define S2_ChkFloorEdge2             0x01EDA8u
#define S2_ObjCheckFloorDist         0x01EDFAu
#define S2_FireCheckFloorDist        0x01EE30u
#define S2_RingCheckFloorDist        0x01EE56u
#define S2_CheckRightCeilingDist     0x01EE7Cu
#define S2_CheckRightWallDist        0x01EEDCu
#define S2_CheckRightWallDist_Part2  0x01EEE4u
#define S2_ObjCheckRightWallDist     0x01EF00u
#define S2_Sonic_CheckCeiling        0x01EF2Eu
#define S2_CheckCeilingDist_Part2    0x01EF9Eu
#define S2_ObjCheckCeilingDist       0x01EFBEu
#define S2_CheckLeftCeilingDist      0x01EFF6u
#define S2_CheckLeftWallDist         0x01F05Eu
#define S2_CheckLeftWallDist_Part2   0x01F066u
/* Sonic's movement subroutines (sonic.c; not Sonic 1's). */
#define S2_Sonic_ChgJumpDir          0x01A8E8u
#define S2_Obj01_Jump_ResetScr       0x01A932u
#define S2_Sonic_JumpPeakDecelerate  0x01A944u
#define S2_Sonic_LevelBound          0x01A974u
#define S2_Sonic_JumpHeight          0x01AAF0u
#define S2_Sonic_UpVelCap            0x01AB22u
#define S2_Sonic_SlopeResist         0x01AD96u
#define S2_Sonic_RollRepel           0x01ADCCu
#define S2_Sonic_SlopeRepel          0x01AE08u
#define S2_Sonic_JumpAngle           0x01AE4Au
#define S2_Obj01_UpdateSpeedOnGround 0x01A5F8u
#define S2_Obj01_Traction            0x01A630u
#define S2_Obj01_CheckWallsOnGround  0x01A64Eu
#define S2_Sonic_MoveLeft            0x01A6C0u
#define S2_Sonic_MoveRight           0x01A746u
#define S2_Sonic_RollSpeed           0x01A7C6u
#define S2_Sonic_RollLeft            0x01A8A2u
#define S2_Sonic_RollRight           0x01A8C6u
#define S2_Sonic_DoLevelCollision    0x01AEAAu
#define S2_Sonic_Move                0x01A35Au
#define S2_Sonic_Roll                0x01A9D2u
#define S2_Obj01_MdNormal_Checks     0x01A26Eu
#define S2_Obj01_MdNormal            0x01A2B8u
#define S2_Obj01_MdAir               0x01A2E0u
#define S2_Obj01_MdRoll              0x01A30Au
#define S2_Obj01_MdJump              0x01A330u
#define S2_Sonic_ResetOnFloor        0x01B0A0u
/* The players' objects around the movement (players.c). */
#define S2_Obj01                     0x019F50u
#define S2_Obj01_Init                0x019F76u
#define S2_Obj01_Control             0x01A030u
#define S2_Sonic_Display             0x01A0C6u
#define S2_Sonic_RecordPos           0x01A15Cu
#define S2_Sonic_Water               0x01A186u
#define S2_Obj02                     0x01B8A4u
#define S2_Obj02_Init                0x01B8D8u
#define S2_Obj02_Control             0x01B9B4u
#define S2_Tails_Display             0x01BA56u
#define S2_TailsCPU_Control          0x01BAD4u
#define S2_Tails_RecordPos           0x01BF38u
#define S2_Tails_Water               0x01BF52u
#define S2_Tails_ResetOnFloor_Part2 0x01CB5Cu
/* Tails' copies of the movement (sonic.c). */
#define S2_Tails_JumpPeakDecelerate     0x01C52Au
#define S2_Obj02_Jump_ResetScr          0x01C518u
#define S2_Tails_ChgJumpDir             0x01C4CEu
#define S2_Tails_LevelBound             0x01C55Au
#define S2_Tails_UpVelCap               0x01C6F8u
#define S2_Tails_JumpHeight             0x01C6CCu
#define S2_Tails_SlopeResist            0x01C846u
#define S2_Tails_RollRepel              0x01C87Cu
#define S2_Tails_SlopeRepel             0x01C8B8u
#define S2_Tails_JumpAngle              0x01C8FAu
#define S2_Obj02_CheckWallsOnGround     0x01C232u
#define S2_Obj02_Traction               0x01C214u
#define S2_Obj02_UpdateSpeedOnGround    0x01C1E8u
#define S2_Tails_MoveLeft               0x01C2A4u
#define S2_Tails_MoveRight              0x01C32Au
#define S2_Tails_RollSpeed              0x01C3AAu
#define S2_Tails_RollLeft               0x01C488u
#define S2_Tails_RollRight              0x01C4ACu
#define S2_Tails_DoLevelCollision       0x01C95Au
#define S2_Tails_ResetOnFloor           0x01CB50u
#define S2_Tails_Move                   0x01C0ACu
#define S2_Tails_Roll                   0x01C5B8u
#define S2_Obj02_MdNormal               0x01C00Au
#define S2_Obj02_MdAir                  0x01C032u
#define S2_Obj02_MdRoll                 0x01C05Cu
#define S2_Obj02_MdJump                 0x01C082u
/* The players hurt, dead, gone, respawning (players.c). */
#define S2_Obj01_Hurt                     0x01B120u
#define S2_Sonic_HurtStop                 0x01B184u
#define S2_Obj01_Dead                     0x01B1E6u
#define S2_CheckGameOver                  0x01B21Cu
#define S2_Obj01_Gone                     0x01B31Cu
#define S2_Obj01_Respawning               0x01B330u
#define S2_Obj02_Hurt                     0x01CBC6u
#define S2_Tails_HurtStop                 0x01CC08u
#define S2_Obj02_Dead                     0x01CC50u
#define S2_Obj02_CheckGameOver            0x01CC6Cu
#define S2_Obj02_Gone                     0x01CD90u
#define S2_Obj02_Respawning               0x01CDA4u
#define S2_Sonic_Super                 0x01ABA6u
/* The touch response (touch.c); Sonic_ResetOnFloor_Part2 (sonic.c). */
#define S2_TouchResponse                  0x03F554u
#define S2_Touch_ChkHurt                  0x03F862u
#define S2_HurtCharacter                  0x03F878u
#define S2_KillCharacter                  0x03F926u
#define S2_Sonic_ResetOnFloor_Part2       0x01B0ACu
/* Palette cycles (palcycle.c). */
#define S2_PalCycle_Load                            0x0019DCu
#define S2_PalCycle_SuperSonic                      0x00213Eu
#define S2_AniArt_Load                              0x03FCC4u
#define S2_BuildHUD                                 0x040804u
#define S2_BuildHUD_P1                              0x04085Au
#define S2_BuildHUD_P2                              0x0409C6u
#define S2_Obj08                                    0x01DD20u
#define S2_Obj11                                    0x00F66Cu
#define S2_Obj34                                    0x013C48u
#define S2_Obj65                                    0x026AE0u
#define S2_Obj86                                    0x02B140u
#define S2_ObjB2                                    0x03A790u
#define S2_Obj06                                    0x0214C4u
#define S2_Obj41                                    0x018888u
#define S2_Obj18                                    0x0104ACu
#define S2_Obj4B                                    0x02D068u
#define S2_Obj0A                                    0x01D320u
#define S2_ResumeMusic                              0x01D81Eu
#define S2_ObjAF                                    0x03972Cu
#define S2_Obj36                                    0x015900u
#define S2_Obj3C                                    0x015D44u
#define S2_BreakObjectToPieces                      0x015E18u
#define S2_Obj1A                                    0x0108BCu
#define S2_Obj1F                                    0x010A08u
#define S2_Obj42                                    0x026634u
#define S2_Obj37                                    0x012078u
#define S2_Obj03                                    0x01FCDCu
#define S2_Obj2D                                    0x01169Au
#define S2_Obj3F                                    0x02A7B0u
#define S2_ObjD6                                    0x02BB6Cu
#define S2_ObjD7                                    0x02C448u
#define S2_ObjA0                                    0x03815Cu
#define S2_Obj9D                                    0x037BFAu
#define S2_Obj81                                    0x02A000u
#define S2_Obj4A                                    0x02CA14u
#define S2_Obj13                                    0x0203ACu
#define S2_Obj84                                    0x02115Cu
#define S2_Obj33                                    0x023AF4u
#define S2_Obj64                                    0x026920u
#define S2_Obj22                                    0x025694u
#define S2_ObjA3                                    0x03873Eu
#define S2_Obj19                                    0x022018u
#define S2_ObjD8                                    0x02C6ACu
/* Level drawing (draw.c). */
#define S2_LoadTilesAsYouMove                       0x00DA5Cu
#define S2_DrawBlockRow_CustomWidth                 0x00DF8Au
#define S2_DrawBlockRow_AbsoluteXAbsoluteYCustomWidth 0x00DF9Au
#define S2_CalculateVRAMAddressOfBlockForPlayer1    0x00E286u
#define S2_CalculateVRAMAddressOfBlockForPlayer2    0x00E2C2u
#define S2_CalcVRAM_P1_AbsXAbsY_DoubleResolution    0x00E2ACu
/* Solid objects and platforms (solid.c). */
#define S2_SolidObject_Monitor                0x01271Cu
#define S2_SolidObject                        0x019718u
#define S2_SolidObject_Always                 0x019778u
#define S2_SolidObject_Always_SingleCharacter 0x01978Eu
#define S2_SlopedSolid                        0x0197D0u
#define S2_SlopedSolid_SingleCharacter        0x0197E6u
#define S2_SolidObject45                      0x019880u
#define S2_SolidObject_cont                   0x0199F0u
#define S2_MvSonicOnPtfm                      0x019B92u
#define S2_PlatformObject                     0x019C32u
#define S2_PlatformObject_SingleCharacter     0x019C48u
#define S2_SlopedPlatform                     0x019C8Au
#define S2_SlopedPlatform_SingleCharacter     0x019CA0u
#define S2_PlatformObject2                    0x019CE2u
#define S2_PlatformObjectD5                   0x019D3Au
#define S2_PlatformObject11_cont              0x019D9Cu
#define S2_RideObject_SetRide                 0x019E14u
#define S2_DropOnFloor                        0x019EF0u
/* MarkObjGone and its variants (objects.c). */
#define S2_MarkObjGone                    0x0163D2u
#define S2_MarkObjGone2                   0x01640Au
#define S2_MarkObjGone3                   0x01643Eu
#define S2_MarkObjGone_P1                 0x016472u
#define S2_MarkObjGone_P2                 0x0164A6u
/* The players' animations and DPLCs (anim.c). */
#define S2_Sonic_Animate                  0x01B350u
#define S2_LoadSonicDynPLC                0x01B848u
#define S2_LoadSonicDynPLC_Part2          0x01B84Eu
#define S2_Tails_Animate                  0x01CDC4u
#define S2_Tails_Animate_Part2            0x01CDCAu
#define S2_LoadTailsDynPLC                0x01D1ACu
#define S2_LoadTailsDynPLC_Part2          0x01D1B2u
#define S2_Sonic_CheckGoSuper     0x01AB38u
#define S2_JmpTo_KillCharacter    0x01B89Cu
#define S2_AnglePos                  0x01E234u
#define S2_Sonic_Angle               0x01E356u
#define S2_Sonic_WalkVertR           0x01E392u
#define S2_Sonic_WalkCeiling         0x01E43Au
#define S2_Sonic_WalkVertL           0x01E4E8u
#define S2_ObjCheckLeftWallDist      0x01F086u

/* V_Int, H_Int and the routines they call (vint.c). */
#define S2_V_Int                           0x000408u
#define S2_H_Int                           0x000F54u
#define S2_Vint_SwitchTbl                  0x000468u
#define S2_Vint_Lag                        0x000484u
#define S2_Vint_SEGA                       0x0005F0u
#define S2_Vint_PCM                        0x00062Au
#define S2_Vint_Title                      0x000660u
#define S2_Vint_Unused6                    0x000676u
#define S2_Vint_Pause                      0x00067Cu
#define S2_Vint_Level                      0x000686u
#define S2_Vint_S2SS                       0x000878u
#define S2_Vint_CtrlDMA                    0x000B4Eu
#define S2_Vint_TitleCard                  0x000B70u
#define S2_Vint_UnusedE                    0x000C5Eu
#define S2_Vint_Fade                       0x000C6Eu
#define S2_Vint_Ending                     0x000C7Au
#define S2_Vint_Menu                       0x000DF4u
#define S2_ReadJoypads                     0x00111Cu
#define S2_ProcessDMAQueue                 0x0014ACu
#define S2_ProcessDPLC                     0x0016E0u
#define S2_ProcessDPLC2                    0x0016FCu
#define S2_JmpTo_LoadTilesAsYouMove        0x0010E0u
#define S2_HudUpdate                       0x040D8Au
#define S2_DrawLevelTitleCard              0x015584u
#define S2_JmpTo_SegaScr_VInt              0x0010E6u
#define S2_PlaneMapToVRAM_H40              0x00140Eu
#define S2_SSAnim_Base_Duration            0x000B46u
#define S2_SS_PNTA_Transfer_Table          0x00097Au
#define S2_Vint_Ending_Table               0x000D3Cu   /* off_D3C */
#define S2_Vint_Ending_Fill1               0x000D40u   /* off_D3C's first entry: plane A cleared */
#define S2_Vint_Ending_Fill2               0x000D70u   /* its second: both planes, the end's layout */
#define S2_Water_flag                      0xFFF730u
#define S2_Graphics_Flags                  0xFFFFF8u
#define S2_Hint_flag                       0xFFF644u
#define S2_Water_fullscreen_flag           0xFFF64Eu
#define S2_Hint_counter_reserve            0xFFF624u
#define S2_Vscroll_Factor                  0xFFF616u
#define S2_Vscroll_Factor_P2               0xFFF61Eu
#define S2_Vscroll_Factor_P2_HInt          0xFFEEECu
#define S2_Teleport_timer                  0xFFF622u
#define S2_Teleport_flag                   0xFFF623u
#define S2_Game_paused                     0xFFF63Au
#define S2_Camera_RAM                      0xFFEE00u
#define S2_Camera_RAM_copy                 0xFFEE60u
#define S2_Camera_X_pos_P2                 0xFFEE20u
#define S2_Camera_P2_copy                  0xFFEE80u
#define S2_Scroll_flags                    0xFFEE50u
#define S2_Scroll_flags_copy               0xFFEEA0u
#define S2_Do_Updates_in_H_int             0xFFF64Fu
#define S2_Demo_Time_left                  0xFFF614u
#define S2_Vint_runcount                   0xFFFE0Cu
#define S2_DMA_data_thunk                  0xFFF640u
#define S2_SS_Last_Alternate_HorizScroll_Buf 0xFFDB11u
#define S2_SS_Alternate_HorizScroll_Buf    0xFFDB0Fu
#define S2_SSTrack_Orientation             0xFFDB0Eu
#define S2_SSTrack_drawing_index           0xFFDB0Du
#define S2_SS_Alternate_PNT                0xFFDB0Cu
#define S2_SS_Cur_Speed_Factor             0xFFDB16u
#define S2_SS_New_Speed_Factor             0xFFDB12u
#define S2_SSTrack_duration_timer          0xFFDB1Fu
#define S2_SS_player_anim_frame_timer      0xFFDB21u
#define S2_VIntSubE_RunCount               0xFFF628u
#define S2_Ending_VInt_Subrout             0xFFF662u
#define S2_Two_player_mode                 0xFFFFD8u
#define S2_VDP_Reg1_val                    0xFFF60Cu
#define S2_Sound_Queue                     0xFFFFE0u
#define S2_Underwater_palette              0xFFF080u

/* Boot and the game modes (boot.c). */
#define S2_EntryPoint                      0x000206u
#define S2_SetupValues                     0x000294u
#define S2_GameModesArray                  0x0003A2u
#define S2_ChecksumError                   0x0003CEu
#define S2_LevelSelectMenu2P               0x0003F0u
#define S2_JmpTo_EndingSequence            0x0003F6u
#define S2_OptionsMenu                     0x0003FCu
#define S2_LevelSelectMenu                 0x000402u
#define S2_JoypadInit                      0x0010ECu
#define S2_VDPSetupGame                    0x001158u
#define S2_VDPSetupArray                   0x0011E2u
#define S2_ClearScreen                     0x001208u
#define S2_JmpTo_SoundDriverLoad           0x00130Au
#define S2_SegaScreen                      0x0037B8u
#define S2_TitleScreen                     0x003998u
#define S2_Level                           0x003EC4u
#define S2_SpecialStage                    0x004F64u
#define S2_ContinueScreen                  0x007870u
#define S2_TwoPlayerResults                0x007D50u
#define S2_PlayMusic                       0x00135Eu
#define S2_PlaySound                       0x001370u
#define S2_PlaySound2                      0x001376u
#define S2_PlaySoundLocal                  0x00137Cu
#define S2_PlaneMapToVRAM_H80_SpecialStage 0x00142Eu
#define S2_NemDec                          0x0014DEu
#define S2_ClearPLC                        0x00167Cu
#define S2_EniDec                          0x0017BCu
#define S2_Pal_FadeToBlack                 0x00246Au
#define S2_PalLoad_Now                     0x00272Eu
#define S2_PlaneMapToVRAM_H80_Sega         0x00396Eu
#define S2_JmpTo_RunObjects                0x003990u
#define S2_RunObjects                      0x015F9Cu
#define S2_BuildSprites                    0x016604u
#define S2_ArtNem_SEGA                     0x074876u
#define S2_MapEng_SEGA                     0x074D0Eu
#define S2_ArtNem_IntroTrails              0x074CF6u
#define S2_ArtNem_SilverSonic              0x08BE12u
#define S2_Chunk_Table                     0xFF0000u
#define S2_Object_RAM                      0xFFB000u
#define S2_SegaScreenObject                0xFFB040u
#define S2_SegaHideTM                      0xFFB080u
#define S2_Misc_Variables                  0xFFF700u
#define S2_PalCycle_Frame                  0xFFF632u
#define S2_PalCycle_Timer                  0xFFF634u
#define S2_SegaScr_PalDone_Flag            0xFFF660u
#define S2_SegaScr_VInt_Subrout            0xFFF662u
#define S2_Ctrl_1_Press                    0xFFF605u
#define S2_Ctrl_2_Press                    0xFFF607u
#define S2_LoadPLC2                        0x001650u
#define S2_RunPLC_RAM                      0x00168Au
#define S2_Pal_FadeFromBlack               0x0023C6u
#define S2_PalLoad_ForFade                 0x002712u
#define S2_TailsNameCheat                  0x003DB4u
#define S2_JmpTo_SwScrl_Title              0x003E98u
#define S2_Demo_mode_flag                  0xFFFFF0u
#define S2_Ctrl_1                          0xFFF604u
#define S2_unk_F61A                        0xFFF61Au
#define S2_Horiz_Scroll_Buf                0xFFE000u
#define S2_Sprite_Table                    0xFFF800u
#define S2_CrossResetRAM                   0xFFFE00u
#define S2_Checksum_fourcc                 0xFFFFFCu

#define S2_Game_Mode        0xFFF600u
#define S2_Level_SetPlayerMode       0x004450u
#define S2_InitPlayers               0x00446Eu

/* What the menu's hooks read (menu.c). */
#define S2_Current_Zone              0xFFFE10u
#define S2_Current_Act               0xFFFE11u
#define S2_Life_count                0xFFFE12u
#define S2_Continue_count            0xFFFE18u
#define S2_Player_mode               0xFFFF70u
#define S2_Camera_X_pos              0xFFEE00u
#define S2_Camera_Y_pos              0xFFEE04u
#define S2_MainCharacter             0xFFB000u
#define S2_Sidekick                  0xFFB040u
#define S2_Dynamic_Object_RAM        0xFFB400u
#define S2_Dynamic_Object_RAM_End    0xFFD000u
#define S2_Touch_Sizes               0x03F600u
#define S2_ArtNem_TitleCard          0x07D22Cu
#define S2_ArtNem_TitleCard2         0x07D58Au
#define S2_MapUnc_TitleCards         0x0147BAu
#define S2_TitleCardLetters          0x015832u
#define S2_Off_TitleCardLetters      0x015820u
#define S2_Obj34_TitleCardData       0x013CD4u
#define S2_ArtNem_Sonic_life_counter 0x079346u
#define S2_ArtNem_MilesLife          0x07B946u
#define S2_ArtNem_TailsLife          0x07C20Cu
#define S2_ArtNem_MiniSonic          0x07C0AAu
#define S2_ArtNem_MiniTails          0x07C2F2u
#define S2_Vint_routine     0xFFF62Au
#define S2_RNG_seed         0xFFF636u

/* Routines with C (abi_: registers in M68K as the 68000 code has them). */
void abi_WaitForVint(void);
void abi_WaitForVint_loop(void);
void abi_V_Int(void);
void abi_H_Int(void);
void abi_EntryPoint(void);
void abi_MainGameLoop(void);
void abi_JoypadInit(void);
void abi_ReadJoypads(void);
void abi_VDPSetupGame(void);
void abi_ClearScreen(void);
void abi_PlaneMapToVRAM_H40(void);
void abi_PlaneMapToVRAM_H80_SpecialStage(void);
void abi_PlaneMapToVRAM_H80_Sega(void);
void abi_SegaScreen(void);
void abi_TitleScreen(void);
void abi_TailsNameCheat(void);
void abi_PlayMusic(void);
void abi_PlaySound(void);
void abi_PlaySound2(void);
void abi_PlaySoundLocal(void);
void abi_Level(void);
#define S2_Level_MainLoop_AfterWait 0x00436Eu           /* addq.w #1,(Level_frame_counter).w */
void abi_Level_MainLoop_AfterWait(void);
bool s2_level_waiting(void);                            /* level.c: in Level_MainLoop's wait */
void abi_Level_SetPlayerMode(void);
void abi_InitPlayers(void);

/* objects.c: the object loop */
void abi_RunObjects(void);
#define S2_ObjectsManager                  0x017AA4u
#define S2_ObjectsManager_Init             0x017AB8u
#define S2_ObjectsManager_Main             0x017B84u
#define S2_Obj2E                                    0x012854u
#define S2_Obj44                                    0x01F730u
#define S2_Obj07                                    0x024020u
#define S2_Obj9F                                    0x03800Cu
#define S2_ObjBD                                    0x03BC1Cu
#define S2_Obj2B                                    0x025A5Au
#define S2_Obj28                                    0x01188Cu
#define S2_Obj83                                    0x02A4FCu
#define S2_Obj1E                                    0x02259Cu
#define S2_Obj2C                                    0x026104u
#define S2_Obj24                                    0x01F8A8u
#define S2_Obj40                                    0x026370u
#define S2_Obj7B                                    0x029590u
#define S2_Obj32                                    0x02351Au
#define S2_SmashableObject_LoadPoints             0x0236A8u
#define S2_Obj91                                    0x036DACu
#define S2_Obj1D                                    0x022408u
#define S2_Obj8D                                    0x036A76u
#define S2_Obj8F                                    0x036B88u
#define S2_Obj90                                    0x036BD4u
#define S2_LoadSubObject                            0x0365F4u
#define S2_LoadSubObject_Part2                      0x0365FAu
#define S2_LoadSubObject_Part3                      0x036602u
#define S2_Obj_GetOrientationToPlayer               0x0366D6u
#define S2_Obj_CapSpeed                             0x03671Au
#define S2_Obj_MoveStop                             0x036754u
#define S2_Obj_AlignChildXY                         0x036760u
#define S2_loc_36776                                0x036776u
#define S2_Obj_DeleteBehindScreen                   0x036788u
#define S2_InheritParentXYFlip                      0x0367AAu
#define S2_LoadChildObject                          0x0367D0u
#define S2_Obj_CreateProjectiles                    0x03681Au
#define S2_AnimateSprite_Checked                    0x036870u
#define S2_Obj_DeleteOffScreen                      0x0368F8u
#define S2_Obj23                                    0x02588Cu
#define S2_Obj16                                    0x021DACu
#define S2_Obj9E                                    0x037E16u
#define S2_ObjA4                                    0x03899Cu
#define S2_Obj98                                    0x0376E8u
#define S2_Obj99                                    0x0377C8u
#define S2_Obj9A                                    0x037936u
#define S2_Obj9B                                    0x037A06u
#define S2_Obj9C                                    0x037A82u
#define S2_loc_37ABE                                0x037ABEu
#define S2_ObjD4                                    0x02B8ECu
#define S2_ObjA7                                    0x038DBAu
#define S2_ObjA8                                    0x038F66u
#define S2_ObjA9                                    0x039032u
#define S2_ObjAA                                    0x039066u
#define S2_ObjAB                                    0x0390A2u
#define S2_ObjA5                                    0x038AEAu
#define S2_ObjA6                                    0x038B86u
#define S2_Obj2A                                    0x0115C4u
#define S2_Obj74                                    0x020EE0u
#define S2_Obj5C                                    0x02D394u
#define S2_Obj05                                    0x01D200u
#define S2_Obj88                                    0x034A5Cu
#define S2_Obj67                                    0x02715Cu
#define S2_Obj5E                                    0x006FC0u
#define S2_Obj49                                    0x020B9Eu
#define S2_Obj47                                    0x024CF4u
#define S2_Obj04                                    0x0208DCu
#define S2_Obj63                                    0x0340A4u
#define S2_Obj7F                                    0x0297E4u
#define S2_Obj72                                    0x02893Cu
#define S2_Obj7C                                    0x020FD2u
#define S2_Obj92                                    0x036F0Eu
#define S2_Obj93                                    0x036FE6u
#define S2_Obj27                                    0x021088u
#define S2_Obj29                                    0x011DC6u
#define S2_Obj38                                    0x01D8F2u
#define S2_Obj35                                    0x01D97Eu
#define S2_Obj7E                                    0x01E0F0u
#define S2_Obj1C                                    0x0111D4u
#define S2_Obj71                                    0x0112F0u
#define S2_ObjB3                                    0x03B2DEu
#define S2_ObjB4                                    0x03B36Au
#define S2_ObjB5                                    0x03B3FAu
#define S2_ObjB6                                    0x03B5D0u
#define S2_ObjB7                                    0x03B8A6u
#define S2_ObjBE                                    0x03BD7Au
#define S2_ObjB8                                    0x03B968u
#define S2_ObjB9                                    0x03BABAu
#define S2_ObjBA                                    0x03BB4Cu
#define S2_ObjBB                                    0x03BB7Cu
#define S2_ObjBC                                    0x03BBBCu
#define S2_ObjBF                                    0x03BEAAu
#define S2_ObjC3                                    0x03C3D6u
#define S2_ObjC0                                    0x03BF04u
#define S2_ObjC1                                    0x03C0ACu
#define S2_ObjC2                                    0x03C328u
#define S2_ObjC6                                    0x03CED0u
#define S2_Obj8B                                    0x021392u
#define S2_Obj8C                                    0x036924u
#define S2_Obj8A                                    0x03EAC8u
#define S2_Obj94                                    0x037322u
#define S2_Obj97                                    0x0373D0u
#define S2_Obj95                                    0x0370FEu
#define S2_ObjAC                                    0x03937Au
#define S2_ObjAD                                    0x03941Cu
#define S2_Obj1B                                    0x0222ACu
#define S2_Obj26                                    0x012670u
#define S2_ObjB0                                    0x03A1DCu
#define S2_ObjB1                                    0x03A3F8u
#define S2_Scale_2x                                 0x03E89Eu
#define S2_SegaScr_VInt                             0x03A68Au
#define S2_Obj0E                                    0x012E18u
#define S2_ObjC9                                    0x0132F0u
#define S2_Obj0F                                    0x013600u
#define S2_Obj09                                    0x0338ECu
#define S2_Obj10                                    0x0347ECu
#define S2_loc_33D02                                0x033D02u
#define S2_Obj60                                    0x034FA0u
#define S2_Obj61                                    0x034EB0u
#define S2_Obj61_TestCollision                      0x0350A0u
#define S2_Obj5B                                    0x0353FEu
#define S2_SSRainbowPaletteColors                   0x035534u
#define S2_Obj5A                                    0x035554u
#define S2_Obj5A_CreateRingsToGoText                0x03561Eu
#define S2_Obj5A_CreateRingReqMessage               0x035CE2u
#define S2_Obj5A_PrintPhrase                        0x035DAAu
#define S2_SSClearObjs                              0x0361CCu
#define S2_Obj5F                                    0x0070F0u
#define S2_Obj87                                    0x007356u
#define S2_Obj25                                    0x011F44u
#define S2_ObjDC                                    0x0125E6u
#define S2_CollectRing                              0x011FC2u
#define S2_CollectRing_Sonic                        0x011FC8u
#define S2_CollectRing_1P                           0x011FD4u
#define S2_CollectRing_Tails                        0x01201Eu
#define S2_AddPoints                                0x040D06u
#define S2_AddPoints2                               0x040D42u
#define S2_Obj7D                                    0x01F624u
#define S2_Obj34_MoveTowardsTargetPosition          0x013E1Cu
#define S2_Obj39                                    0x013F74u
#define S2_Obj3A                                    0x014086u
#define S2_Obj6F                                    0x0143C0u
#define S2_Obj0D                                    0x0191B8u
#define S2_Load_EndOfAct                            0x019452u
#define S2_ObjA1                                    0x0383B4u
#define S2_ObjA2                                    0x0384A2u
#define S2_ObjAE                                    0x039452u
#define S2_Obj0B                                    0x02009Cu
#define S2_Obj0C                                    0x020210u
#define S2_Obj12                                    0x02031Cu
#define S2_Obj3B                                    0x015CC8u
#define S2_Obj31                                    0x020DECu
#define S2_Obj17                                    0x010310u
#define S2_Obj14                                    0x021928u
#define S2_Obj15                                    0x00FC9Cu
#define S2_Obj20                                    0x022FF8u
#define S2_Obj2F                                    0x023300u
#define S2_Obj30                                    0x0238DCu
#define S2_Obj43                                    0x023E40u
#define S2_Obj45                                    0x0240F8u
#define S2_Obj46                                    0x024A16u
#define S2_Obj66                                    0x026F58u
#define S2_Obj3D                                    0x024DD0u
#define S2_Obj48                                    0x025244u
#define S2_Obj68                                    0x027594u
#define S2_Obj6D                                    0x027794u
#define S2_Obj69                                    0x027884u
#define S2_Obj6A                                    0x027AB0u
#define S2_Obj6B                                    0x027D6Cu
#define S2_Obj6E                                    0x0283ACu
#define S2_Obj70                                    0x0285C0u
#define S2_Obj6C                                    0x028034u
#define S2_Obj73                                    0x0289D4u
#define S2_Obj75                                    0x028BC8u
#define S2_Obj76                                    0x028DF8u
#define S2_Obj77                                    0x028F88u
#define S2_Obj78                                    0x0291CCu
#define S2_Obj79                                    0x01F0B4u
#define S2_Obj79_LoadData                           0x01F35Eu
#define S2_Obj7A                                    0x0293A0u
#define S2_Obj80                                    0x02997Cu
#define S2_Obj82                                    0x02A290u
#define S2_Obj85                                    0x02AB84u
#define S2_ObjD2                                    0x02B528u
#define S2_ObjD3                                    0x02B84Cu
#define S2_ObjD5                                    0x02BA08u
#define S2_ObjD9                                    0x02C92Cu
#define S2_ObjDA                                    0x007A68u
#define S2_ObjDB                                    0x007B82u
#define S2_Obj50                                    0x02CCC8u
#define S2_Obj58                                    0x02D494u
#define S2_Boss_HandleHits                          0x02D57Cu
#define S2_Boss_Defeat                              0x02D5C4u
#define S2_Boss_MoveObject                          0x02D5DEu
#define S2_AnimateBoss                              0x02D604u
#define S2_Boss_LoadExplosion                       0x02D6CCu
#define S2_ObjC8                                    0x03D23Eu
#define S2_Obj3E                                    0x03F1E4u
#define S2_Obj52                                    0x02FC50u
#define S2_Obj89                                    0x030480u
#define S2_Obj56                                    0x02EF18u
#define S2_Obj57                                    0x030FA4u
#define S2_Obj51                                    0x0318F0u
#define S2_Obj54                                    0x032288u
#define S2_Obj53                                    0x032940u
#define S2_Obj55                                    0x032F90u
#define S2_Obj5D                                    0x02D734u
#define S2_ObjC5                                    0x03C442u
#define S2_ObjC7                                    0x03D4C8u
#define S2_ObjCA                                    0x00A1D6u
#define S2_ObjCC                                    0x00A3C8u
#define S2_ObjCE                                    0x00A894u
#define S2_ObjCF                                    0x00A988u
#define S2_ObjCB                                    0x00A9F2u
#define S2_ObjCD                                    0x00AAAEu
#define S2_ObjectsManager_2P_Init                   0x017C50u
#define S2_ObjectsManager_2P_Main                   0x017CCCu
#define S2_SlotMachine                              0x02BF24u
#define S2_LoadTailsTailsDynPLC                     0x01D184u
#define S2_ObjB2_Animate_Pilot                      0x03AF58u
#define S2_Obj59                                    0x035FBCu
#define S2_Obj21                                    0x0080BEu
#define S2_Touch_ChkHurt2                           0x015A90u
#define S2_Dynamic_Normal                           0x03FF2Cu
#define S2_SoundDriverLoad                          0x0EC000u
#define S2_ContinueScreen_LoadLetters               0x007A04u
#define S2_Setup2PResults_Act                       0x00819Au
#define S2_Setup2PResults_Zone                      0x0082FAu
#define S2_Setup2PResults_Game                      0x008328u
#define S2_Setup2PResults_SpecialAct                0x0083B0u
#define S2_Setup2PResults_SpecialZone               0x008452u
#define S2_MenuScreen                               0x008BD4u
#define S2_LevelSelect2P_Controls                   0x008E5Au
#define S2_Update2PLevSelSelection                  0x008E7Eu
#define S2_Chk2PZoneCompletion                      0x008EFEu
#define S2_ClearOld2PLevSelSelection                0x008F1Cu
#define S2_MenuScreenTextToRAM                      0x008FBEu
#define S2_OptionScreen_Controls                    0x0090E0u
#define S2_OptionScreen_DrawSelected                0x009186u
#define S2_OptionScreen_DrawUnselected              0x0091F8u
#define S2_LevSelControls                           0x0094DCu
#define S2_LevelSelect_MarkFields                   0x0095B8u
#define S2_LevelSelect_DrawSoundNumber              0x00965Au
#define S2_LevelSelect_DrawIcon                     0x009688u
#define S2_CheckCheats                              0x009746u
#define S2_PalCycle_SS                              0x00543Au
#define S2_SSLoadCurrentPerspective                 0x005514u
#define S2_SSObjectsManager                         0x005534u
#define S2_SSTrack_Draw                             0x005604u
#define S2_SSTrackSetOrientation                    0x006C0Au
#define S2_ssInitTableBuffers                       0x006C9Cu
#define S2_ssLdComprsdData                          0x006CE6u
#define S2_SSPlaneB_Background                      0x006D52u
#define S2_SSDecompressPlayerArt                    0x006DD4u
#define S2_SS_ScrollBG                              0x006DE4u
#define S2_EndingSequence                           0x009C7Cu
#define S2_EndgameCredits                           0x009EF4u
#define S2_EndgameLogoFlash                         0x00A0C0u
#define S2_ShowCreditsScreen                        0x00B262u
#define S2_CreditsText                              0x00B272u
#define S2_PlayLevelMusic                           0x00F626u
#define S2_LoadPLC_AnimalExplosion                  0x00F62Eu
#define S2_ChkLoadObj_2P                            0x017F80u
#define S2_SpecialCNZBumpers                        0x0173BCu
#define S2_Check_CNZ_bumpers                        0x0174C8u
#define S2_BuildSprites_2P                          0x01694Eu
#define S2_ChkDrawSprite_2P                         0x016DA6u
#define S2_DrawSprite_2P                            0x016DAEu
#define S2_DrawSprite_2P_Loop                       0x016DC6u
#define S2_Adjust2PArtPointer                       0x016D6Eu
#define S2_Adjust2PArtPointer2                      0x016D8Au
#define S2_BuildRings                               0x017178u
#define S2_BuildRings_P1                            0x0171F8u
#define S2_BuildRings_P2                            0x01720Eu
#define S2_LoadTitleCardSS                          0x0157A4u
#define S2_LoadTitleCard0                           0x0157B0u
#define S2_LoadTitleCard                            0x0157D2u
#define S2_Hud_Base                                 0x04106Eu
#define S2_ContScrCounter                           0x0411A4u
#define S2_LoadZoneTiles                            0x004E98u
#define S2_LevelSizeLoad                            0x00BFBCu
#define S2_DrawInitialBG                            0x00E300u
#define S2_loadZoneBlockMaps                        0x00E3C6u
#define S2_loadLevelLayout                          0x00E462u
#define S2_LoadAnimatedBlocks                       0x0402D4u
#define S2_PatchHTZTiles                            0x0407C0u
#define S2_Pal_FadeFromBlack_UpdateAllColours       0x0023FEu
#define S2_Pal_FadeFromBlack_UpdateColour           0x00243Eu
#define S2_loc_3B7BC                                0x03B7BCu
#define S2_ConvertCollisionArray                    0x01EAF0u
#define S2_DebugMode                                0x041A78u
#define S2_loc_212C4                                0x0212C4u
#define S2_sub_8476                                 0x008476u
#define S2_Pal_FadeToBlack_UpdateAllColours         0x00248Au
#define S2_Pal_FadeFromWhite                        0x0024E8u
#define S2_Pal_FadeFromWhite_UpdateAllColours       0x002522u
#define S2_Pal_FadeToWhite                          0x002592u
#define S2_Pal_FadeToWhite_UpdateAllColours         0x0025B2u
#define S2_Pal_FadeToWhite_UpdateColour             0x0025E0u
#define S2_PalLoad_Water_Now                        0x002746u
#define S2_PalLoad_Water_ForFade                    0x002764u
#define S2_QueueDMATransfer                         0x00144Eu
#define S2_UpdateWaterSurface                       0x0044E4u
#define S2_WaterEffects                             0x00450Eu
#define S2_MoveSonicInDemo                          0x00481Eu
#define S2_PauseGame                                0x001388u
#define S2_LoadCollisionIndexes                     0x0049BCu
#define S2_OscillateNumInit                         0x004A70u
#define S2_OscillateNumDo                           0x004AC6u
#define S2_ChangeRingFrame                          0x004B64u
#define S2_SetLevelEndType                          0x004BD2u
#define S2_CheckLoadSignpostArt                     0x004C48u
#define S2_EndingSequence_LoadCharacterArt          0x00ABE2u
#define S2_EndingSequence_LoadFlickyArt             0x00AC30u
#define S2_SSAllocateObject                         0x006F8Eu
#define S2_SSAllocateObjectAfterCurrent             0x006FA4u
#define S2_SSStartNewAct                            0x0076FAu
#define S2_SSSetGeometryOffsets                     0x007650u
#define S2_SSInitPalAndData                         0x0077A2u
#define S2_loc_1344C                                0x01344Cu
#define S2_loc_1348A                                0x01348Au
#define S2_TitleScreen_SetFinalState                0x0134BCu
#define S2_ChkLoadObj                      0x017F36u
#define S2_AllocateObject                  0x017FDAu
#define S2_AllocateObjectAfterCurrent      0x017FFAu
#define S2_AllocateObject_2P               0x018016u
void abi_ObjectsManager(void);
void abi_ObjectsManager_Init(void);
void abi_ObjectsManager_Main(void);
void abi_ChkLoadObj(void);
void abi_AllocateObject(void);
void abi_AllocateObjectAfterCurrent(void);
void abi_AllocateObject_2P(void);
#define S2_RingsManager                    0x016F88u
#define S2_RingsManager_Init               0x016F9Au
#define S2_RingsManager_Main               0x016FDEu
#define S2_RingsManager_Setup              0x0172A4u
#define S2_Touch_Rings                     0x0170BAu
void abi_RingsManager(void);
void abi_RingsManager_Init(void);
void abi_RingsManager_Main(void);
void abi_RingsManager_Setup(void);
void abi_Touch_Rings(void);

/* sprites.c: the sprite table */
#define S2_ChkDrawSprite             0x01680Au
#define S2_DrawSprite                0x016812u
#define S2_DrawSprite_Loop           0x01682Au
void abi_BuildSprites(void);
void abi_ChkDrawSprite(void);
void abi_DrawSprite(void);
void abi_DrawSprite_Loop(void);

/* scroll.c: the camera */
#define S2_DeformBgLayer           0x00C3D0u
#define S2_SetHorizScrollFlags     0x00D6E2u
#define S2_ScrollHoriz             0x00D704u
#define S2_ScrollVerti             0x00D77Au
#define S2_SetVertiScrollFlags     0x00D878u
void abi_DeformBgLayer(void);
void abi_SetHorizScrollFlags(void);
void abi_ScrollHoriz(void);
void abi_ScrollVerti(void);
void abi_SetVertiScrollFlags(void);

/* events.c: the level events */
#define S2_RunDynamicLevelEvents     0x00E5D0u
#define S2_LevEvents_EHZ             0x00E658u
#define S2_LevEvents_MTZ3            0x00E75Au
void abi_RunDynamicLevelEvents(void);
void abi_LevEvents_EHZ(void);
void abi_LevEvents_MTZ3(void);
#define S2_LevEvents_CNZ             0x00F26Au
#define S2_LevEvents_SCZ             0x00F59Eu
void abi_LevEvents_CNZ(void);
void abi_LevEvents_SCZ(void);
#define S2_LevEvents_WFZ             0x00E842u
#define S2_LevEvents_HTZ             0x00E986u
void abi_LevEvents_WFZ(void);
void abi_LevEvents_HTZ(void);

/* bgscroll.c: the zones' background scrolling */
#define S2_SwScrl_Title              0x00C51Eu
#define S2_SwScrl_EHZ                0x00C57Eu
#define S2_SwScrl_WZ                 0x00C7BAu
#define S2_SwScrl_MTZ                0x00C7F2u
#define S2_SwScrl_SCZ                0x00D5DEu
#define S2_SwScrl_Minimal            0x00D666u
void abi_SwScrl_Title(void);
void abi_SwScrl_EHZ(void);
void abi_SwScrl_SCZ(void);
#define S2_SwScrl_WFZ                0x00C82Au
void abi_SwScrl_WFZ(void);
#define S2_SwScrl_HTZ                0x00C964u
void abi_SwScrl_HTZ(void);
#define S2_SwScrl_HPZ                0x00CBA0u
#define S2_SwScrl_OOZ                0x00CC66u
void abi_SwScrl_HPZ(void);
void abi_SwScrl_OOZ(void);
#define S2_SwScrl_MCZ                0x00CD2Cu
void abi_SwScrl_MCZ(void);
#define S2_SwScrl_CNZ                0x00D0C6u
void abi_SwScrl_CNZ(void);
#define S2_SwScrl_CPZ                0x00D27Cu
#define S2_SwScrl_DEZ                0x00D382u
void abi_SwScrl_CPZ(void);
void abi_SwScrl_DEZ(void);
#define S2_SwScrl_ARZ                0x00D4AEu
void abi_SwScrl_ARZ(void);
void abi_SwScrl_Minimal(void);
#define S2_SetHorizVertiScrollFlagsBG  0x00D89Au
#define S2_SetHorizScrollFlagsBG       0x00D904u
#define S2_SetVertiScrollFlagsBG       0x00D938u
#define S2_SetVertiScrollFlagsBG2      0x00D940u
#define S2_SetHorizScrollFlagsBG_ARZ   0x00D96Cu
#define S2_SetHorizScrollFlagsBG2      0x00D9C8u
#define S2_SetHorizScrollFlagsBG3      0x00D9FCu   /* no symbol in this disassembly's build */
void abi_SetHorizVertiScrollFlagsBG(void);
void abi_SetHorizScrollFlagsBG(void);
void abi_SetVertiScrollFlagsBG(void);
void abi_SetVertiScrollFlagsBG2(void);
void abi_SetHorizScrollFlagsBG_ARZ(void);
void abi_SetHorizScrollFlagsBG2(void);
void abi_SetHorizScrollFlagsBG3(void);

/* objects.c (Sonic 2's own helpers), collision.c, probes.c, sonic.c: Sonic and the terrain */
void abi_DisplaySprite3(void);
void abi_AnimateSprite(void);
void abi_FindTile(void);
void abi_CalcRoomInFront(void);
void abi_CalcRoomOverHead(void);
void abi_Sonic_CheckFloor(void);
void abi_CheckFloorDist_Part2(void);
void abi_ChkFloorEdge(void);
void abi_ChkFloorEdge_Part2(void);
void abi_ChkFloorEdge2(void);
void abi_ObjCheckFloorDist(void);
void abi_FireCheckFloorDist(void);
void abi_RingCheckFloorDist(void);
void abi_CheckRightCeilingDist(void);
void abi_CheckRightWallDist(void);
void abi_CheckRightWallDist_Part2(void);
void abi_ObjCheckRightWallDist(void);
void abi_Sonic_CheckCeiling(void);
void abi_CheckCeilingDist_Part2(void);
void abi_ObjCheckCeilingDist(void);
void abi_CheckLeftCeilingDist(void);
void abi_CheckLeftWallDist(void);
void abi_CheckLeftWallDist_Part2(void);
void abi_ObjCheckLeftWallDist(void);
void abi_AnglePos(void);
void abi_Sonic_ChgJumpDir(void);
void abi_Obj01_Jump_ResetScr(void);
void abi_Sonic_JumpPeakDecelerate(void);
void abi_Sonic_LevelBound(void);
void abi_Sonic_JumpHeight(void);
void abi_Sonic_UpVelCap(void);
void abi_Sonic_SlopeResist(void);
void abi_Sonic_RollRepel(void);
void abi_Sonic_SlopeRepel(void);
void abi_Sonic_JumpAngle(void);
void abi_Sonic_DoLevelCollision(void);
void abi_Sonic_Move(void);
void abi_Sonic_Roll(void);
void abi_Obj01_MdNormal_Checks(void);
void abi_Obj01_MdNormal(void);
void abi_Obj01_MdAir(void);
void abi_Obj01_MdRoll(void);
void abi_Obj01_MdJump(void);
void abi_Tails_JumpPeakDecelerate(void);
void abi_Obj02_Jump_ResetScr(void);
void abi_Tails_ChgJumpDir(void);
void abi_Tails_LevelBound(void);
void abi_Tails_UpVelCap(void);
void abi_Tails_JumpHeight(void);
void abi_Tails_SlopeResist(void);
void abi_Tails_RollRepel(void);
void abi_Tails_SlopeRepel(void);
void abi_Tails_JumpAngle(void);
void abi_Obj02_CheckWallsOnGround(void);
void abi_Obj02_Traction(void);
void abi_Obj02_UpdateSpeedOnGround(void);
void abi_Tails_MoveLeft(void);
void abi_Tails_MoveRight(void);
void abi_Tails_RollSpeed(void);
void abi_Tails_RollLeft(void);
void abi_Tails_RollRight(void);
void abi_Tails_DoLevelCollision(void);
void abi_Tails_ResetOnFloor(void);
void abi_Tails_Move(void);
void abi_Tails_Roll(void);
void abi_Obj02_MdNormal(void);
void abi_Obj02_MdAir(void);
void abi_Obj02_MdRoll(void);
void abi_Obj02_MdJump(void);
/* players.c: hurt, dead, gone, respawning */
void abi_Obj01_Hurt(void);
void abi_Sonic_HurtStop(void);
void abi_Obj01_Dead(void);
void abi_CheckGameOver(void);
void abi_Obj01_Gone(void);
void abi_Obj01_Respawning(void);
void abi_Obj02_Hurt(void);
void abi_Tails_HurtStop(void);
void abi_Obj02_Dead(void);
void abi_Obj02_CheckGameOver(void);
void abi_Obj02_Gone(void);
void abi_Obj02_Respawning(void);
void abi_Sonic_CheckGoSuper(void);
void abi_Sonic_Super(void);
/* touch.c, sonic.c */
void abi_TouchResponse(void);
void abi_Touch_ChkHurt(void);
void abi_HurtCharacter(void);
void abi_KillCharacter(void);
void abi_Sonic_ResetOnFloor_Part2(void);
/* palcycle.c */
void abi_PalCycle_Load(void);
void abi_PalCycle_SuperSonic(void);
void abi_AniArt_Load(void);
void abi_BuildHUD(void);
void abi_BuildHUD_P1(void);
void abi_BuildHUD_P2(void);
void abi_Obj08(void);
void abi_Obj11(void);
void abi_Obj34(void);
void abi_Obj65(void);
void abi_Obj86(void);
void abi_ObjB2(void);
void abi_Obj06(void);
void abi_Obj41(void);
void abi_Obj18(void);
void abi_Obj4B(void);
void abi_Obj0A(void);
void abi_ResumeMusic(void);
void abi_ObjAF(void);
void abi_Obj36(void);
void abi_Obj3C(void);
void abi_BreakObjectToPieces(void);
void abi_Obj1A(void);
void abi_Obj1F(void);
void abi_Obj42(void);
void abi_Obj37(void);
void abi_Obj03(void);
void abi_Obj2D(void);
void abi_Obj3F(void);
void abi_ObjD6(void);
void abi_ObjD7(void);
void abi_ObjA0(void);
/* The objects after ObjA0: objops.h's helpers */
void abi_Obj9D(void);             /* coconuts.c */
void abi_Obj81(void);             /* drawbridge.c */
void abi_Obj4A(void);             /* octus.c */
void abi_Obj13(void);             /* hpzwaterfall.c */
void abi_Obj84(void);             /* pinballmode.c */
void abi_Obj33(void);             /* oozlid.c */
void abi_Obj64(void);             /* mtzpiston.c */
void abi_Obj22(void);             /* arrowshooter.c */
void abi_ObjA3(void);             /* flasher.c */
void abi_Obj19(void);             /* platform19.c */
void abi_ObjD8(void);             /* saucerbumper.c */
void abi_Obj2E(void);             /* monitoritem.c */
void abi_Obj44(void);             /* roundbumper.c */
void abi_Obj07(void);             /* oil.c */
void abi_Obj9F(void);             /* shellcracker.c */
void abi_ObjBD(void);             /* beltplatform.c */
void abi_Obj2B(void);             /* risingpillar.c */
void abi_Obj28(void);             /* animal.c */
void abi_Obj83(void);             /* tripleplatform.c */
void abi_Obj1E(void);             /* spintube.c */
void abi_Obj2C(void);             /* leaves.c */
void abi_Obj24(void);             /* bubbles.c */
void abi_Obj40(void);             /* springboard.c */
void abi_Obj7B(void);             /* pipespring.c */
void abi_Obj32(void);             /* rock.c */
void abi_SmashableObject_LoadPoints(void);   /* the points of a chain of smashed objects */
void abi_Obj91(void);             /* chopchop.c */
void abi_Obj1D(void);             /* blueballs.c */
void abi_Obj8D(void);             /* grounder.c */
void abi_Obj8F(void);             /* grounder.c */
void abi_Obj90(void);             /* grounder.c */
void abi_LoadSubObject(void);     /* subobjects.c */
void abi_LoadSubObject_Part2(void); /* subobjects.c */
void abi_LoadSubObject_Part3(void); /* subobjects.c */
void abi_Obj_GetOrientationToPlayer(void); /* subobjects.c */
void abi_Obj_CapSpeed(void);      /* subobjects.c */
void abi_Obj_MoveStop(void);      /* subobjects.c */
void abi_Obj_AlignChildXY(void);  /* subobjects.c */
void abi_loc_36776(void);         /* subobjects.c */
void abi_Obj_DeleteBehindScreen(void); /* subobjects.c */
void abi_InheritParentXYFlip(void); /* subobjects.c */
void abi_LoadChildObject(void);   /* subobjects.c */
void abi_Obj_CreateProjectiles(void); /* subobjects.c */
void abi_AnimateSprite_Checked(void); /* subobjects.c */
void abi_Obj_DeleteOffScreen(void); /* subobjects.c */
void abi_Obj23(void);             /* fallingpillar.c */
void abi_Obj16(void);             /* zipline.c */
void abi_Obj9E(void);             /* crawlton.c */
void abi_ObjA4(void);             /* asteron.c */
void abi_Obj98(void);             /* projectile.c */
void abi_Obj99(void);             /* nebula.c */
void abi_Obj9A(void);             /* turtloid.c */
void abi_Obj9B(void);             /* turtloid.c */
void abi_Obj9C(void);             /* turtloid.c */
void abi_loc_37ABE(void);         /* turtloid.c */
void abi_ObjD4(void);             /* bigblock.c */
void abi_ObjA7(void);             /* grabber.c */
void abi_ObjA8(void);             /* grabber.c */
void abi_ObjA9(void);             /* grabber.c */
void abi_ObjAA(void);             /* grabber.c */
void abi_ObjAB(void);             /* grabber.c */
void abi_ObjA5(void);             /* spiny.c */
void abi_ObjA6(void);             /* spiny.c */
void abi_Obj2A(void);             /* mczpillar.c */
void abi_Obj74(void);             /* invisibleblock.c */
void abi_Obj5C(void);             /* masher.c */
void abi_Obj05(void);             /* tailstails.c */
void abi_Obj88(void);             /* tailstails.c */
void abi_Obj67(void);             /* teleporter.c */
void abi_Obj5E(void);             /* sshud.c */
void abi_Obj49(void);             /* ehzwaterfall.c */
void abi_Obj47(void);             /* button.c */
void abi_Obj04(void);             /* watersurface.c */
void abi_Obj63(void);             /* ssshadow.c */
void abi_Obj7F(void);             /* vineswitch.c */
void abi_Obj72(void);             /* conveyor.c */
void abi_Obj7C(void);             /* cpzpylon.c */
void abi_Obj92(void);             /* spiker.c */
void abi_Obj93(void);             /* spiker.c */
void abi_Obj27(void);             /* explosion.c */
void abi_Obj29(void);             /* explosion.c */
void abi_Obj38(void);             /* shield.c */
void abi_Obj35(void);             /* shield.c */
void abi_Obj7E(void);             /* shield.c */
void abi_Obj1C(void);             /* scenery.c */
void abi_Obj71(void);             /* scenery.c */
void abi_ObjB3(void);             /* clouds.c */
void abi_ObjB4(void);             /* propeller.c */
void abi_ObjB5(void);             /* propeller.c */
void abi_ObjB6(void);             /* tiltplatform.c */
void abi_ObjB7(void);             /* tiltplatform.c */
void abi_ObjBE(void);             /* tiltplatform.c */
void abi_ObjB8(void);             /* wallturret.c */
void abi_ObjB9(void);             /* wfzscenery.c */
void abi_ObjBA(void);             /* wfzscenery.c */
void abi_ObjBB(void);             /* wfzscenery.c */
void abi_ObjBC(void);             /* wfzscenery.c */
void abi_ObjBF(void);             /* wfzscenery.c */
void abi_ObjC3(void);             /* wfzscenery.c */
void abi_ObjC0(void);             /* speedlauncher.c */
void abi_ObjC1(void);             /* breakplating.c */
void abi_ObjC2(void);             /* breakplating.c */
void abi_ObjC6(void);             /* eggmandez.c */
void abi_Obj8B(void);             /* palswitcher.c */
void abi_Obj8C(void);             /* whisp.c */
void abi_Obj8A(void);             /* creditstext.c */
void abi_Obj94(void);             /* rexon.c */
void abi_Obj97(void);             /* rexon.c */
void abi_Obj95(void);             /* sol.c */
void abi_ObjAC(void);             /* balkiry.c */
void abi_ObjAD(void);             /* balkiry.c */
void abi_Obj1B(void);             /* booster.c */
void abi_Obj26(void);             /* monitor.c */
void abi_ObjB0(void);             /* segalogo.c */
void abi_ObjB1(void);             /* segalogo.c */
void abi_Scale_2x(void);          /* segalogo.c */
void abi_SegaScr_VInt(void);      /* segalogo.c */
void abi_Obj0E(void);             /* titleintro.c */
void abi_ObjC9(void);             /* titleintro.c */
void abi_Obj0F(void);             /* titleintro.c */
void abi_Obj09(void);             /* ssplayer.c */
void abi_Obj10(void);             /* ssplayer.c */
void abi_loc_33D02(void);         /* ssplayer.c */
void abi_Obj60(void);             /* ssrings.c */
void abi_Obj61(void);             /* ssrings.c */
void abi_Obj61_TestCollision(void); /* ssrings.c */
void abi_Obj5B(void);             /* ssrings.c */
void abi_SSRainbowPaletteColors(void); /* ssrings.c */
void abi_Obj5A(void);             /* ssmessages.c */
void abi_Obj5A_CreateRingsToGoText(void); /* ssmessages.c */
void abi_Obj5A_CreateRingReqMessage(void); /* ssmessages.c */
void abi_Obj5A_PrintPhrase(void); /* ssmessages.c */
void abi_SSClearObjs(void);       /* ssmessages.c */
void abi_Obj5F(void);             /* ssstart.c */
void abi_Obj87(void);             /* ssstart.c */
void abi_Obj25(void);             /* ring.c */
void abi_ObjDC(void);             /* ring.c */
void abi_CollectRing(void);       /* ring.c */
void abi_CollectRing_Sonic(void); /* ring.c */
void abi_CollectRing_1P(void);    /* ring.c */
void abi_CollectRing_Tails(void); /* ring.c */
void abi_AddPoints(void);         /* points.c */
void abi_AddPoints2(void);        /* points.c */
void abi_Obj7D(void);             /* points.c */
void abi_Obj34_MoveTowardsTargetPosition(void); /* titlecard.c */
void abi_Obj39(void);             /* results.c */
void abi_Obj3A(void);             /* results.c */
void abi_Obj6F(void);             /* results.c */
void abi_Obj0D(void);             /* signpost.c */
void abi_Load_EndOfAct(void);     /* signpost.c */
void abi_ObjA1(void);             /* slicer.c */
void abi_ObjA2(void);             /* slicer.c */
void abi_ObjAE(void);             /* clucker.c */
void abi_Obj0B(void);             /* smallplatforms.c */
void abi_Obj0C(void);             /* smallplatforms.c */
void abi_Obj12(void);             /* smallplatforms.c */
void abi_Obj3B(void);             /* smallplatforms.c */
void abi_Obj31(void);             /* smallplatforms.c */
void abi_Obj17(void);             /* spikedlog.c */
void abi_Obj14(void);             /* seesaw.c */
void abi_Obj15(void);             /* swing.c */
void abi_Obj20(void);             /* lavabubble.c */
void abi_Obj2F(void);             /* smashground.c */
void abi_Obj30(void);             /* risinglava.c */
void abi_Obj43(void);             /* slidingspikes.c */
void abi_Obj45(void);             /* pushspring.c */
void abi_Obj46(void);             /* pushspring.c */
void abi_Obj66(void);             /* pushspring.c */
void abi_Obj3D(void);             /* launchers.c */
void abi_Obj48(void);             /* launchers.c */
void abi_Obj68(void);             /* mtzspikes.c */
void abi_Obj6D(void);             /* mtzspikes.c */
void abi_Obj69(void);             /* mtzspikes.c */
void abi_Obj6A(void);             /* tileplatforms.c */
void abi_Obj6B(void);             /* tileplatforms.c */
void abi_Obj6E(void);             /* tileplatforms.c */
void abi_Obj70(void);             /* tileplatforms.c */
void abi_Obj6C(void);             /* conveyor.c */
void abi_Obj73(void);             /* mczhazards.c */
void abi_Obj75(void);             /* mczhazards.c */
void abi_Obj76(void);             /* mczhazards.c */
void abi_Obj77(void);             /* mczhazards.c */
void abi_Obj78(void);             /* stairs.c */
void abi_Obj79(void);             /* starpost.c */
void abi_Obj79_LoadData(void);    /* starpost.c */
void abi_Obj7A(void);             /* pairplatform.c */
void abi_Obj80(void);             /* vine.c */
void abi_Obj82(void);             /* arzplatform.c */
void abi_Obj85(void);             /* plunger.c */
void abi_ObjD2(void);             /* cnzblocks.c */
void abi_ObjD3(void);             /* cnzblocks.c */
void abi_ObjD5(void);             /* cnzblocks.c */
void abi_ObjD9(void);             /* hangbar.c */
void abi_ObjDA(void);             /* continue.c */
void abi_ObjDB(void);             /* continue.c */
void abi_Obj50(void);             /* aquis.c */
void abi_Obj58(void);             /* boss.c */
void abi_Boss_HandleHits(void);   /* boss.c */
void abi_Boss_Defeat(void);       /* boss.c */
void abi_Boss_MoveObject(void);   /* boss.c */
void abi_AnimateBoss(void);       /* boss.c */
void abi_Boss_LoadExplosion(void); /* boss.c */
void abi_ObjC8(void);             /* crawl.c */
void abi_Obj3E(void);             /* eggprison.c */
void abi_Obj52(void);             /* htzboss.c */
void abi_Obj89(void);             /* arzboss.c */
void abi_Obj56(void);             /* ehzboss.c */
void abi_Obj57(void);             /* mczboss.c */
void abi_Obj51(void);             /* cnzboss.c */
void abi_Obj54(void);             /* mtzboss.c */
void abi_Obj53(void);             /* mtzboss.c */
void abi_Obj55(void);             /* oozboss.c */
void abi_Obj5D(void);             /* cpzboss.c */
void abi_ObjC5(void);             /* wfzboss.c */
void abi_ObjC7(void);             /* deatheggrobot.c */
void abi_ObjCA(void);             /* endingobjects.c */
void abi_ObjCC(void);             /* endingobjects.c */
void abi_ObjCE(void);             /* endingobjects.c */
void abi_ObjCF(void);             /* endingobjects.c */
void abi_ObjCB(void);             /* endingobjects.c */
void abi_ObjCD(void);             /* endingobjects.c */
void abi_EndingSequence_LoadCharacterArt(void); /* endingobjects.c */
void abi_EndingSequence_LoadFlickyArt(void); /* endingobjects.c */
void abi_SSAllocateObject(void);  /* ssstart.c */
void abi_SSAllocateObjectAfterCurrent(void); /* ssstart.c */
void abi_SSStartNewAct(void);     /* ssstart.c */
void abi_SSSetGeometryOffsets(void); /* ssstart.c */
void abi_SSInitPalAndData(void);  /* ssstart.c */
void abi_loc_1344C(void);         /* titleintro.c */
void abi_loc_1348A(void);         /* titleintro.c */
void abi_TitleScreen_SetFinalState(void); /* titleintro.c */
void abi_Pal_FadeFromBlack(void); /* palfade.c */
void abi_Pal_FadeFromBlack_UpdateAllColours(void); /* palfade.c */
void abi_Pal_FadeFromBlack_UpdateColour(void); /* palfade.c */
void abi_loc_3B7BC(void);         /* tiltplatform.c */
void abi_DebugMode(void);         /* debugmode.c */
void abi_loc_212C4(void);         /* pinballmode.c */
void abi_sub_8476(void);          /* results.c */
void abi_ChecksumError(void);     /* boot.c */
void abi_ConvertCollisionArray(void); /* level.c */
void abi_Pal_FadeToBlack(void);   /* palfade.c */
void abi_Pal_FadeToBlack_UpdateAllColours(void); /* palfade.c */
void abi_Pal_FadeFromWhite(void); /* palfade.c */
void abi_Pal_FadeFromWhite_UpdateAllColours(void); /* palfade.c */
void abi_Pal_FadeToWhite(void);   /* palfade.c */
void abi_Pal_FadeToWhite_UpdateAllColours(void); /* palfade.c */
void abi_Pal_FadeToWhite_UpdateColour(void); /* palfade.c */
void abi_PalLoad_ForFade(void);   /* palfade.c */
void abi_PalLoad_Now(void);       /* palfade.c */
void abi_PalLoad_Water_Now(void); /* palfade.c */
void abi_PalLoad_Water_ForFade(void); /* palfade.c */
void abi_QueueDMATransfer(void);  /* dma.c */
void abi_ProcessDMAQueue(void);   /* dma.c */
void abi_UpdateWaterSurface(void); /* water.c */
void abi_WaterEffects(void);      /* water.c */
void abi_MoveSonicInDemo(void);   /* demo.c */
void abi_PauseGame(void);         /* pause.c */
void abi_LoadCollisionIndexes(void); /* levelframe.c */
void abi_OscillateNumInit(void);  /* levelframe.c */
void abi_OscillateNumDo(void);    /* levelframe.c */
void abi_ChangeRingFrame(void);   /* levelframe.c */
void abi_SetLevelEndType(void);   /* levelframe.c */
void abi_CheckLoadSignpostArt(void); /* levelframe.c */
void abi_LoadZoneTiles(void);     /* levelsetup.c */
void abi_LevelSizeLoad(void);     /* levelsetup.c */
void abi_DrawInitialBG(void);     /* levelsetup.c */
void abi_loadZoneBlockMaps(void); /* levelsetup.c */
void abi_loadLevelLayout(void);   /* levelsetup.c */
void abi_LoadAnimatedBlocks(void); /* levelsetup.c */
void abi_PatchHTZTiles(void);     /* levelsetup.c */
void abi_DrawLevelTitleCard(void); /* titlecardart.c */
void abi_LoadTitleCardSS(void);   /* titlecardart.c */
void abi_LoadTitleCard0(void);    /* titlecardart.c */
void abi_LoadTitleCard(void);     /* titlecardart.c */
void abi_HudUpdate(void);         /* hudart.c */
void abi_Hud_Base(void);          /* hudart.c */
void abi_ContScrCounter(void);    /* hudart.c */
void abi_BuildSprites_2P(void);   /* sprites2p.c */
void abi_ChkDrawSprite_2P(void);  /* sprites2p.c */
void abi_DrawSprite_2P(void);     /* sprites2p.c */
void abi_DrawSprite_2P_Loop(void); /* sprites2p.c */
void abi_Adjust2PArtPointer(void); /* sprites2p.c */
void abi_Adjust2PArtPointer2(void); /* sprites2p.c */
void abi_BuildRings(void);        /* ringsdraw.c */
void abi_BuildRings_P1(void);     /* ringsdraw.c */
void abi_BuildRings_P2(void);     /* ringsdraw.c */
void abi_SpecialCNZBumpers(void); /* cnzbumpers.c */
void abi_Check_CNZ_bumpers(void); /* cnzbumpers.c */
void abi_ObjectsManager_2P_Init(void); /* objman2p.c */
void abi_ObjectsManager_2P_Main(void); /* objman2p.c */
void abi_ChkLoadObj_2P(void);     /* objman2p.c */
void abi_SlotMachine(void);       /* slotmachine.c */
void abi_LoadTailsTailsDynPLC(void); /* anim.c */
void abi_ObjB2_Animate_Pilot(void); /* tornado.c */
void abi_Obj59(void);             /* ssrings.c */
void abi_Obj21(void);             /* vsresults.c */
void abi_PlayLevelMusic(void);    /* events.c */
void abi_LoadPLC_AnimalExplosion(void); /* events.c */
void abi_EndingSequence(void);    /* endgame.c */
void abi_EndgameCredits(void);    /* endgame.c */
void abi_EndgameLogoFlash(void);  /* endgame.c */
void abi_ShowCreditsScreen(void); /* endgame.c */
void abi_CreditsText(void);       /* endgame.c */
void abi_SpecialStage(void);      /* ssmode.c */
void abi_PalCycle_SS(void);       /* ssmode.c */
void abi_SSLoadCurrentPerspective(void); /* ssmode.c */
void abi_SSObjectsManager(void);  /* ssmode.c */
void abi_SSTrack_Draw(void);      /* sstrack.c */
void abi_SSTrackSetOrientation(void); /* sstrack.c */
void abi_ssInitTableBuffers(void); /* ssmode.c */
void abi_ssLdComprsdData(void);   /* ssmode.c */
void abi_SSPlaneB_Background(void); /* ssmode.c */
void abi_SSDecompressPlayerArt(void); /* ssmode.c */
void abi_SS_ScrollBG(void);       /* ssmode.c */
void abi_Touch_ChkHurt2(void);    /* spikes.c */
void abi_Dynamic_Normal(void);    /* dynart.c */
void abi_SoundDriverLoad(void);   /* sounddriver.c */
void abi_ContinueScreen(void);    /* continuescreen.c */
void abi_ContinueScreen_LoadLetters(void); /* continuescreen.c */
void abi_TwoPlayerResults(void);  /* vsresults.c */
void abi_Setup2PResults_Act(void); /* vsresults.c */
void abi_Setup2PResults_Zone(void); /* vsresults.c */
void abi_Setup2PResults_Game(void); /* vsresults.c */
void abi_Setup2PResults_SpecialAct(void); /* vsresults.c */
void abi_Setup2PResults_SpecialZone(void); /* vsresults.c */
void abi_MenuScreen(void);        /* menus.c */
void abi_LevelSelectMenu2P(void); /* menus.c */
void abi_OptionsMenu(void);       /* menus.c */
void abi_LevelSelectMenu(void);   /* menus.c */
void abi_LevelSelect2P_Controls(void); /* menus.c */
void abi_Update2PLevSelSelection(void); /* menus.c */
void abi_Chk2PZoneCompletion(void); /* menus.c */
void abi_ClearOld2PLevSelSelection(void); /* menus.c */
void abi_MenuScreenTextToRAM(void); /* menus.c */
void abi_OptionScreen_Controls(void); /* menus.c */
void abi_OptionScreen_DrawSelected(void); /* menus.c */
void abi_OptionScreen_DrawUnselected(void); /* menus.c */
void abi_LevSelControls(void);    /* menus.c */
void abi_LevelSelect_MarkFields(void); /* menus.c */
void abi_LevelSelect_DrawSoundNumber(void); /* menus.c */
void abi_LevelSelect_DrawIcon(void); /* menus.c */
void abi_CheckCheats(void);       /* menus.c */
/* draw.c */
void abi_LoadTilesAsYouMove(void);
void abi_DrawBlockRow_CustomWidth(void);
void abi_DrawBlockRow_AbsoluteXAbsoluteYCustomWidth(void);
void abi_CalculateVRAMAddressOfBlockForPlayer1(void);
void abi_CalculateVRAMAddressOfBlockForPlayer2(void);
void abi_CalcVRAM_P1_AbsXAbsY_DoubleResolution(void);
/* solid.c */
void abi_SolidObject_Monitor(void);
void abi_SolidObject(void);
void abi_SolidObject_Always(void);
void abi_SolidObject_Always_SingleCharacter(void);
void abi_SlopedSolid(void);
void abi_SlopedSolid_SingleCharacter(void);
void abi_SolidObject45(void);
void abi_SolidObject_cont(void);
void abi_MvSonicOnPtfm(void);
void abi_PlatformObject(void);
void abi_PlatformObject_SingleCharacter(void);
void abi_SlopedPlatform(void);
void abi_SlopedPlatform_SingleCharacter(void);
void abi_PlatformObject2(void);
void abi_PlatformObjectD5(void);
void abi_PlatformObject11_cont(void);
void abi_RideObject_SetRide(void);
void abi_DropOnFloor(void);
/* objects.c: MarkObjGone */
void abi_MarkObjGone(void);
void abi_MarkObjGone2(void);
void abi_MarkObjGone3(void);
void abi_MarkObjGone_P1(void);
void abi_MarkObjGone_P2(void);
/* anim.c */
void abi_Sonic_Animate(void);
void abi_LoadSonicDynPLC(void);
void abi_LoadSonicDynPLC_Part2(void);
void abi_Tails_Animate(void);
void abi_Tails_Animate_Part2(void);
void abi_LoadTailsDynPLC(void);
void abi_LoadTailsDynPLC_Part2(void);
void abi_Tails_ResetOnFloor_Part2(void);
/* players.c */
void abi_Obj01(void);
void abi_Obj01_Init(void);
void abi_Obj01_Control(void);
void abi_Sonic_Display(void);
void abi_Sonic_RecordPos(void);
void abi_Sonic_Water(void);
void abi_Obj02(void);
void abi_Obj02_Init(void);
void abi_Obj02_Control(void);
void abi_Tails_Display(void);
void abi_TailsCPU_Control(void);
void abi_Tails_RecordPos(void);
void abi_Tails_Water(void);
void abi_Sonic_ResetOnFloor(void);
void abi_Obj01_UpdateSpeedOnGround(void);
void abi_Obj01_Traction(void);
void abi_Obj01_CheckWallsOnGround(void);
void abi_Sonic_MoveLeft(void);
void abi_Sonic_MoveRight(void);
void abi_Sonic_RollSpeed(void);
void abi_Sonic_RollLeft(void);
void abi_Sonic_RollRight(void);
void abi_Sonic_Angle(void);
void abi_Sonic_WalkVertR(void);
void abi_Sonic_WalkCeiling(void);
void abi_Sonic_WalkVertL(void);


/* The host's pause menu (menu.c): nmd_game's hooks. */
void s2_place(char *out, size_t size);
bool s2_place_image(uint32_t *argb, int max_w, int max_h, int *w, int *h, int *text_y, int *text_h);
int  s2_counters(nmd_counter *out, int max);
bool s2_status_image(uint32_t *argb, int max_w, int max_h, int *w, int *h);
bool s2_menu_allowed(void);
bool s2_two_players(void);
const char *s2_resume(nmd_resume *r);
int  s2_boxes(nmd_box *out, int max);

extern const nmd_game sonic2_game;

/* mods.c: the mods (off by default) */
enum { S2_OPTION_COUNT = 12 };
extern bool s2_fix_bugs;                                /* MOD(fixbugs), mods.c */
extern const nmd_option s2_options[S2_OPTION_COUNT];
/* widescreen: the engine's wide picture, centred on the 320 view. s2_wide_px: the pixels more on
 * each side; s2_wide_side: the same up to the 16-pixel blocks. Both 0: off (always so with two
 * players). */
extern int s2_wide_px, s2_wide_side;
bool s2_wide_filled(void);                              /* s2_wide_fill; two players: always */
int  s2_play(int argc, char **argv);                    /* play.c: s2-play's arguments */
extern bool s2_wide_fill;                               /* past the level's ends: its first / last chunk again (or black) */
bool s2_wide_level(void);                               /* a level is on screen (else the sides are black) */
int  s2_wide_act_limit(int right);                      /* the act's own left (0) / right (1) camera limit */
bool s2_wide_empty_column(int chunk);                   /* the foreground has nothing in this column */
int  s2_wide_hud_x(void);                               /* the HUD's shift to the left */
/* A sprite's x past the 9 bits and still in the picture: put whole, bit 9 is the engine's (nmd_config.width) */
static inline bool s2_wide_far(int x) { return x >= 0x200 && x < 128 + 320 + s2_wide_px; }
void s2_wide_redraw(void);                              /* draw.c: both planes, for the width as it is now */
void s2_mods_resumed(void);                             /* a savestate was loaded */
extern int s2_see_shield, s2_see_waterfalls, s2_see_bushes;  /* seethrough.c */
int s2_shield_sprites(uint32_t obj, uint16_t x, uint16_t y, uint32_t *to, int n);
void s2_see_through_vblank(void);
extern int s2_walls, s2_soft_springs;             /* 0 off, 1 on */
void s2_player_drawn(int first, int count, uint16_t x, uint16_t y);     /* his or the shield's sprite entries */
/* sonic_sprites.c: MOD(sonic-sprites) */
extern int s2_sonic_sprites;                            /* 0 off, 1 Sonic 1 Definitive's */
bool s2_sonic_sprites_load(const char *path);
bool s2_sonic_sprites_loaded(void);
void s2_sonic_sprites_loadgfx(uint32_t a0);
void s2_sonic_sprites_other(void);
void s2_sonic_sprites_dma(void);
void s2_sonic_sprites_resumed(void);
bool s2_sonic_sprites_draw(uint32_t a0, uint8_t flags, uint16_t x, uint16_t y, uint32_t *to, int *n, int side, bool out, bool two);
void s2_mods_vblank(void);                              /* V-INT's end: changes made in the menu */
extern bool s2_input_early;                             /* --mod input-early */
extern int s2_two_picture;                              /* mods.c: the two-player picture */
void s2_mods_play_defaults(void);
void s2_mods_from_args(int argc, char **argv);
void s2_read_joypads(void);                             /* V-INT's ReadJoypads (deferred by the mod) */
void s2_read_joypads_pending(void);                     /* MOD(input-early): the deferred one */

/* z80prog.c: the Z80's programs (start-up code, sound driver). */
extern const nmd_z80_routine sonic2_z80_routines[2];

#endif
