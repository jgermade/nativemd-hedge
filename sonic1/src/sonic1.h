/* sonic1.h - Sonic the Hedgehog (REV01) decompiled to C against nativemd. */
#ifndef SONIC1_H
#define SONIC1_H

#include "nativemd/nativemd.h"

/* Addresses from s1disasm (REV01). */
#define S1_RandomNumber 0x0029ACu
#define S1_CalcSine     0x0029D2u
#define S1_Sine_Data    0x0029EAu
#define S1_CalcAngle    0x002C6Au
#define S1_Angle_Data   0x002CD0u
#define S1_v_random     0xFFF636u

#define S1_AnimateSprite        0x00ADA2u
#define S1_ChkObjectVisible     0x00DF0Cu
#define S1_ChkPartiallyVisible  0x00DF34u
#define S1_v_screenposx         0xFFF700u
#define S1_v_screenposy         0xFFF704u

/* Objects (obj_ghz.c) */
#define S1_HUD              0x01CCFEu
#define S1_HUD_Index        0x01CD0Cu
#define S1_HUD_Main         0x01CD10u
#define S1_HUD_Flash        0x01CD3Au
#define S1_Map_HUD          0x01CD6Au
#define S1_ArtTile_HUD      0x06CAu
#define S1_Chopper          0x00B1AAu
#define S1_Chop_Index       0x00B1BCu
#define S1_Chop_Main        0x00B1C0u
#define S1_Chop_ChgSpeed    0x00B1F6u
#define S1_Ani_Chop         0x00B242u
#define S1_Map_Chop         0x00B254u
#define S1_ArtTile_Chopper  0x047Bu
#define S1_MotoBug              0x00FCA6u
#define S1_Moto_Index           0x00FCB4u
#define S1_Moto_Main            0x00FCBCu
#define S1_Moto_Action          0x00FD20u
#define S1_Moto_ActIndex        0x00FD70u
#define S1_Moto_Action_Ledge    0x00FD74u
#define S1_Moto_Action_Drive    0x00FD98u
#define S1_Moto_Smoke_Animate   0x00FDFCu
#define S1_Moto_Smoke_Delete    0x00FE0Au
#define S1_Ani_Moto             0x00FE0Eu
#define S1_Map_Moto             0x00FE2Cu
#define S1_ArtTile_Moto_Bug     0x04F0u
#define S1_Crabmeat             0x009B6Eu
#define S1_Crab_Index           0x009B7Cu
#define S1_Crab_Main            0x009B86u
#define S1_Crab_Action          0x009BDAu
#define S1_Crab_ActIndex        0x009BF6u
#define S1_Crab_Action_WaitFire 0x009BFAu
#define S1_Crab_Action_Scuttle  0x009C98u
#define S1_Crab_Delete          0x009D36u
#define S1_Crab_BallMain        0x009D3Cu
#define S1_Crab_BallMove        0x009D72u
#define S1_Ani_Crab             0x009D98u
#define S1_Map_Crab             0x009DCEu
#define S1_ArtTile_Crabmeat     0x0400u
#define S1_v_limitbtm2          0xFFF72Eu
#define S1_v_limitleft2         0xFFF728u
void abi_KillSonic(void);
#define S1_v_limitright2        0xFFF72Au
#define S1_f_restart            0xFFFE02u
#define S1_v_lastlamp           0xFFFE30u
#define S1_BuzzBomber           0x009E5Cu
#define S1_Buzz_Index           0x009E6Au
#define S1_Buzz_Main            0x009E70u
#define S1_Buzz_Action          0x009E9Au
#define S1_Buzz_ActIndex        0x009EB6u
#define S1_Buzz_Action_Wait     0x009EBAu
#define S1_Buzz_Action_Move     0x009F50u
#define S1_Buzz_Delete          0x009FAAu
#define S1_Missile              0x009FB0u
#define S1_Msl_Index            0x009FBEu
#define S1_Msl_Main             0x009FC8u
#define S1_Msl_Animate          0x00A012u
#define S1_Msl_FromBuzz         0x00A030u
#define S1_Msl_Delete           0x00A076u
#define S1_Msl_FromNewt         0x00A07Cu
#define S1_Ani_Buzz             0x00A096u
#define S1_Ani_Missile          0x00A0A8u
#define S1_Map_Buzz             0x00A0B4u
#define S1_Map_Missile          0x00A184u
#define S1_ArtTile_Buzz_Bomber  0x0444u
#define S1_UnusedExplosion      0x009370u
#define S1_v_player             0xFFD000u
#define S1_Newtron                    0x00E3F6u
#define S1_Newt_Index                 0x00E404u
#define S1_Newt_Main                  0x00E40Au
#define S1_Newt_Action                0x00E43Au
#define S1_Newt_ActIndex              0x00E456u
#define S1_Newt_Action_ChkDistance    0x00E460u
#define S1_Newt_Action_WaitDrop       0x00E4A2u
#define S1_Newt_Action_MoveOnFloor    0x00E516u
#define S1_Newt_Action_MoveInAir      0x00E536u
#define S1_Newt_Action_GreenNewtron   0x00E53Cu
#define S1_Newt_GreenDelete           0x00E5A4u
#define S1_Ani_Newt                   0x00E5A8u
#define S1_Map_Newt                   0x00E5D0u
#define S1_ArtTile_Newtron            0x049Bu
#define S1_RememberState    0x00FD38u
#define S1_v_objstate       0xFFFC00u
#define S1_v_rings          0xFFFE20u
#define S1_v_framebyte      0xFFFE05u
#define S1_v_timemin        0xFFFE23u

#define S1_ObjectFall       0x00DC40u
#define S1_SpeedToPos       0x00DC6Cu
#define S1_DisplaySprite    0x00DC92u
#define S1_DisplaySprite2   0x00DCB0u
#define S1_DeleteObject     0x00DCCEu
#define S1_DeleteChild      0x00DCD0u
#define S1_FindFreeObj      0x00E11Au
#define S1_FindNextFreeObj  0x00E130u
#define S1_v_spritequeue    0xFFAC00u
#define S1_v_objspace       0xFFD000u
#define S1_v_lvlobjspace    0xFFD800u
#define S1_v_lvlobjend      0xFFF000u

/* Rings (rings.c) */
#define S1_QueueSound1      0x00138Eu
#define S1_QueueSound2      0x001394u
#define S1_QueueSound3      0x00139Au
#define S1_v_soundqueue0    0xFFF00Au
#define S1_Rings            0x00A1A4u
#define S1_Ring_Index       0x00A1B2u
#define S1_Ring_PosData     0x00A1BCu
#define S1_Ring_Main        0x00A1DCu
#define S1_Ring_Animate     0x00A294u
#define S1_Ring_Collect     0x00A2BCu
#define S1_Ring_Sparkle     0x00A2E2u
#define S1_Ring_Delete      0x00A2F0u
#define S1_CollectRing      0x00A2F4u
#define S1_RingLoss         0x00A334u
#define S1_RLoss_Index      0x00A342u
#define S1_RLoss_Count      0x00A34Cu
#define S1_RLoss_Bounce     0x00A40Cu
#define S1_RLoss_Collect    0x00A45Eu
#define S1_RLoss_Sparkle    0x00A472u
#define S1_RLoss_Delete     0x00A480u
#define S1_Ani_Ring         0x00A608u
#define S1_Map_Ring         0x00A610u
#define S1_ArtTile_Ring     0x07B2u
#define S1_v_lives          0xFFFE12u
#define S1_v_lifecount      0xFFFE1Bu
#define S1_f_lifecount      0xFFFE1Cu
#define S1_f_ringcount      0xFFFE1Du
#define S1_v_vblank_byte    0xFFFE0Fu
#define S1_v_ani1_frame     0xFFFEC3u
#define S1_v_ani3_time      0xFFFEC6u
#define S1_v_ani3_frame     0xFFFEC7u

/* Solid objects and platforms (solid.c) */
#define S1_SolidObject              0x010062u
#define S1_SolidObject_NoRenderChk  0x0100A8u
#define S1_SolidObject_Heightmap    0x0100EEu
#define S1_Solid_ResetFloor         0x0102B8u
#define S1_MvSonicOnPtfm            0x0081A0u
#define S1_MvSonicOnPtfm2           0x0081ACu
#define S1_ExitPlatform             0x007C3Eu
#define S1_ExitPlatform2            0x007C40u
#define S1_Sonic_ResetOnFloor       0x013E74u
#define S1_Sonic_SlopeResistWalk       0x013BA8u
#define S1_Sonic_SlopeResistRoll       0x013BDEu
#define S1_Sonic_SlopeRepel            0x013C1Au
#define S1_Sonic_Move                  0x013584u
#define S1_Sonic_WallSpeedAdjust       0x0136E0u
#define S1_Sonic_MoveLeft              0x013752u
#define S1_Sonic_MoveRight             0x0137BEu
#define S1_Sonic_RollSpeed             0x013824u
#define S1_Sonic_RollLeft              0x0138D6u
#define S1_Sonic_RollRight             0x0138FAu
#define S1_Sonic_JumpDirection         0x01391Cu
#define S1_Sonic_LevelBound            0x0139D8u
#define S1_Sonic_Roll                  0x013A58u
#define S1_Sonic_JumpHeight            0x013B6Cu
#define S1_Sonic_Floor                 0x013C78u
#define S1_Sonic_Hurt                  0x013EC6u
#define S1_Sonic_HurtStop              0x013EFAu
#define S1_Sonic_Death                 0x013F36u
#define S1_Sonic_HandleDeath           0x013F52u
#define S1_Sonic_ResetLevel            0x013FD6u
#define S1_Sonic_RecordPosition        0x013432u
#define S1_Sonic_Animate               0x014098u
#define S1_Sonic_LoadGfx               0x014312u
#define S1_Sonic_Loops                 0x013FEAu
#define S1_Sonic_Water                 0x01344Cu
#define S1_SonicPlayer                 0x0132ACu
#define S1_Sonic_Main                  0x0132D0u
#define S1_Sonic_Control               0x013312u
#define S1_Sonic_Display               0x0133A2u
#define S1_Sonic_MdNormal              0x0134ECu
#define S1_Sonic_MdJump                0x013510u
#define S1_Sonic_MdRoll                0x01353Au
#define S1_Sonic_MdJump2               0x01355Au
#define S1_v_jpadhold2              0xFFF602u
#define S1_v_lookshift              0xFFF73Eu
#define S1_f_slidemode              0xFFF7CAu
#define S1_Sonic_JumpAngle             0x013C5Cu
#define S1_KillSonic                0x01B84Eu
#define S1_HurtSonic                0x01B7AAu
#define S1_f_playerctrl             0xFFF7C8u
#define S1_v_debuguse               0xFFFE08u

/* Items (items.c) */
#define S1_Springs                  0x00E14Cu
#define S1_Spring_Index             0x00E17Eu
#define S1_Spring_Powers            0x00E192u
#define S1_Spring_Main              0x00E196u
#define S1_Spring_Up                0x00E20Cu
#define S1_Spring_AniUp             0x00E262u
#define S1_Spring_ResetUp           0x00E26Cu
#define S1_Spring_LR                0x00E278u
#define S1_Spring_AniLR             0x00E2FAu
#define S1_Spring_ResetLR           0x00E304u
#define S1_Spring_Down              0x00E310u
#define S1_Spring_AniDown           0x00E376u
#define S1_Spring_ResetDown         0x00E380u
#define S1_Ani_Spring               0x00E38Cu
#define S1_Map_Spring               0x00E3A8u
#define S1_ArtTile_Spring_Horizontal 0x0523u
#define S1_ArtTile_Spring_Vertical  0x0533u

#define S1_Spikes                   0x00D4B6u
#define S1_Spikes_Index             0x00D4C4u
#define S1_Spikes_Config            0x00D4C8u
#define S1_Spikes_Main              0x00D4D4u
#define S1_Spikes_Solid             0x00D51Eu
#define S1_Spik_TypeIndex           0x00D5E4u
#define S1_Spikes_Type0             0x00D5EAu
#define S1_Spikes_Type1             0x00D5ECu
#define S1_Spikes_Type2             0x00D600u
#define S1_Map_Spike                0x00D676u
#define S1_ArtTile_Spikes           0x051Bu
#define S1_v_invinc                 0xFFFE2Du

#define S1_Monitor                  0x00A79Au
#define S1_Mon_Index                0x00A7A8u
#define S1_Mon_Main                 0x00A7B2u
#define S1_Mon_Solid                0x00A814u
#define S1_Mon_Animate              0x00A8F8u
#define S1_Mon_Display              0x00A902u
#define S1_Mon_BreakOpen            0x00A926u
#define S1_PowerUp                  0x00A984u
#define S1_Pow_Index                0x00A996u
#define S1_Pow_Main                 0x00A99Cu
#define S1_Pow_Move                 0x00A9DCu
#define S1_Pow_Delete               0x00AB0Eu
#define S1_Ani_Monitor              0x00AB92u
#define S1_Map_Monitor              0x00AC14u
#define S1_ArtTile_Monitor          0x0680u
#define S1_Plat_NoCheck             0x007B2Cu
#define S1_v_sonspeedmax            0xFFF760u
#define S1_v_sonspeedacc            0xFFF762u
#define S1_v_sonspeeddec            0xFFF764u
#define S1_f_lockscreen             0xFFF7AAu
#define S1_v_air                    0xFFFE14u
#define S1_v_shield                 0xFFFE2Cu
#define S1_v_shoes                  0xFFFE2Eu
#define S1_v_shieldobj              0xFFD180u
#define S1_v_starsobj1              0xFFD200u

/* Sonic's terrain probes (probes.c) */
#define S1_Sonic_CalcRoomAhead              0x015446u
#define S1_Sonic_CalcHeadroom               0x0154B0u
#define S1_Sonic_FindFloor                  0x0154D8u
#define S1_Sonic_FindFloor_Quick_UsePos     0x015550u
#define S1_Sonic_FindFloor_Quick            0x015558u
#define S1_Sonic_FindWallRight              0x0155B8u
#define S1_Sonic_FindWallRight_Quick_UsePos 0x01561Cu
#define S1_Sonic_FindWallRight_Quick        0x015624u
#define S1_ObjHitWallRight                  0x015642u
#define S1_Sonic_FindCeiling                0x015670u
#define S1_Sonic_FindCeiling_Quick_UsePos   0x0156DCu
#define S1_Sonic_FindCeiling_Quick          0x0156E4u
#define S1_ObjHitCeiling                    0x015706u
#define S1_Sonic_FindWallLeft               0x01573Eu
#define S1_Sonic_FindWallLeft_Quick_UsePos  0x0157AAu
#define S1_Sonic_FindWallLeft_Quick         0x0157B2u
#define S1_ObjHitWallLeft                   0x0157D4u
#define S1_Sonic_AnglePos                   0x014D56u
#define S1_Sonic_Angle                      0x014EB8u
#define S1_Sonic_WalkVertR                  0x014EE4u
#define S1_Sonic_WalkCeiling                0x014F80u
#define S1_Sonic_WalkVertL                  0x015022u
#define S1_v_anglebuffer2   0xFFF76Au

/* Object loop and loader (loop.c) */
#define S1_ExecuteObjects   0x00D9C6u
#define S1_Obj_Index        0x00DA10u
#define S1_ObjPosLoad       0x00DF68u
#define S1_OPL_Index        0x00DF76u
#define S1_OPL_Main         0x00DF7Au
#define S1_OPL_Next         0x00E00Eu
#define S1_ObjPos_Index     0x06B000u
#define S1_v_opl_routine    0xFFF76Cu
#define S1_v_opl_screen     0xFFF76Eu
#define S1_v_opl_data       0xFFF770u
#define S1_v_objstate_end   0xFFFCC0u
#define S1_v_zone           0xFFFE10u

/* Sonic and objects (react.c) */
#define S1_ReactToItem          0x01B59Au
#define S1_React_Sizes          0x01B5E4u
#define S1_React_PointsCombo    0x01B788u
#define S1_AddPoints            0x01CE42u
#define S1_v_itembonus          0xFFF7D0u
#define S1_f_debugmode          0xFFFFFAu

/* Level collision (collision.c) */
#define S1_FindNearestTile  0x0150C4u
#define S1_FindFloor        0x015136u
#define S1_FindFloor2       0x0151DCu
#define S1_FindWall         0x015274u
#define S1_FindWall2        0x01531Cu
#define S1_ObjFloorDist     0x015580u
#define S1_ObjFloorDist2    0x015584u
#define S1_AngleMap         0x062900u
#define S1_CollArray1       0x062A00u
#define S1_CollArray2       0x063A00u
#define S1_v_lvllayout_fg   0xFFA400u
#define S1_v_anglebuffer    0xFFF768u
#define S1_v_collindex      0xFFF796u

/*
 * Mods (mods.c; nativemd docs/mods.md). widescreen: on with --width > 320 (the engine's
 * wide picture, centred on the 320 view); s1_wide_side is the pixels more to draw on each
 * side, rounded up to the 16-pixel blocks (0: off).
 */
extern int s1_wide_side;
extern bool s1_wide_fill;       /* widescreen: the ends filled (mods.c) */
extern bool s1_fixbugs;         /* --mod fixbugs: the disassembly's FixBugs branches */
/* MOD(fixbugs): a value or branch of the FixBugs build, else the original's. */
#define FIX(fixed, original) (s1_fixbugs ? (fixed) : (original))
extern bool s1_transparency;    /* any see-through mod on (mods.c) */
void s1_mods_play_defaults(void);   /* s1-play's defaults (before the command line) */
void s1_transparency_sync(void);
/* MOD(sonic-sprites), sonic_sprites.c: Sonic drawn with Sonic 1 Definitive's sprites. */
extern int s1_sonic_sprites;      /* 0 off, 1 Definitive, 2 and its colours */
bool s1_sonic_sprites_load(const char *path);
bool s1_sonic_sprites_loaded(void);
bool s1_sonic_sprites_loadgfx(uint32_t a0);
const uint8_t *s1_sonic_sprites_map(uint32_t a0, unsigned frame, unsigned *pieces);
void s1_sonic_sprites_palette(uint32_t ram);
const uint8_t *s1_sonic_palette(void);   /* sonic_sprites.c: line 0 as loaded (Pal_Sonic) */
void s1_sonic_sprites_changed(void);
/* MOD(spindash), sonic.c: Sonic 2's spin dash in Sonic 1. */
extern bool s1_spindash;
extern bool s1_ss_smooth;            /* MOD(ss-smooth): the special stage turned smoothly (ss.c) */
bool s1_spindash_charging(void);  /* the pack entries as the switch wants them (VBlank) */
void s1_mods_vblank(void);        /* the mods' work at VBlank (a redraw after a width change) */
bool s1_place_image(uint32_t *argb, int max_w, int max_h, int *w, int *h, int *text_y, int *text_h);   /* mods.c: the title card */
int s1_counters(nmd_counter *out, int max);   /* mods.c: lives, continues */
bool s1_status_image(uint32_t *argb, int max_w, int max_h, int *w, int *h);   /* mods.c: the lives counter */
extern const nmd_option s1_options[];   /* the host menu's options (mods.c) */
extern const size_t s1_option_count;
int s1_nemesis_tiles(uint32_t at, uint8_t *out, int max_tiles);   /* a Nemesis archive from the ROM image */
void s1_transparency_frame0(uint32_t a0);
extern bool s1_input_early;     /* --mod input-early: VBlank's ReadJoypads when WaitForVBlank returns */
void s1_read_joypads_pending(void);   /* MOD(input-early): VBlank's ReadJoypads, deferred (vblank.c) */
extern bool s1_wide_hud_view;  /* --mod wide-hud=view: the HUD where the console had it */
extern int s1_wide_px;          /* the exact side in pixels (the HUD moves left by it) */
void s1_mods_from_args(int argc, char **argv);
void s1_wide_blank(unsigned *left, unsigned *right);   /* the sides' parts past the level */
void s1_wide_ends(void);
void s1_display_chkdel(bool (*out)(uint32_t), uint32_t a0);   /* MOD(fixbugs): display / range check order */
bool s1_offscreen(uint32_t a0);   /* tst.b obRender(a0): true when bit 7 is clear */
void s1_fix_fell_out(uint32_t a0);   /* MOD(fixbugs): obY > $7FF: deleted */   /* MOD(fixbugs): DisplaySprite + out_of_range */        /* the level's ends: plane A hidden past them */

/* The helix and the blank rolling ball (obj_scenery.c) */
#define S1_Helix            0x008320u
#define S1_RollingBall      0x008826u
void obj_Helix(void);
void obj_RollingBall(void);

/* Debug mode and the checksum error (debug.c) */
#define S1_Debug_Index      0x01D6F4u
#define S1_Debug_Init       0x01D6F8u
#define S1_Debug_Action     0x01D77Au
#define S1_DebugList        0x01D93Au
void abi_DebugMode(void);
void abi_CheckSumError(void);

extern const nmd_game sonic1_game;
/* z80prog.c: the Z80's programs (start-up code, DAC driver). */
extern const nmd_z80_routine sonic1_z80_routines[1];

/* Shared helpers (C equivalents of macros and of routines called directly). */
bool s1_out_of_range(uint32_t a0);
bool s1_out_of_range_pos(uint32_t pos);
uint32_t s1_routine_target(uint32_t index, unsigned field);
void abi_CalcSine(void);
void abi_QueueSound2(void);
void abi_CollectRing(void);
void abi_SolidObject(void);
void abi_MvSonicOnPtfm(void);
void abi_ExitPlatform(void);
void abi_Plat_NoCheck(void);
void abi_QueueSound1(void);
void abi_RememberState(void);
void abi_AnimateSprite(void);
void abi_FindFreeObj(void);
#include "obj.h"           /* common/obj.c: DeleteObject, ObjectFall, SpeedToPos, DisplaySprite, FindNextFreeObj */
void abi_FindNearestTile(void);
void abi_FindFloor(void);
void abi_FindWall(void);
void abi_ObjFloorDist(void);
void abi_ObjFloorDist2(void);
void abi_Sonic_CalcRoomAhead(void);

/* level.c: per-frame routines of the level main loop */
#define S1_OscillateNumDo           0x004170u
#define S1_OscillateNumDo_settings  0x0041C8u
#define S1_SynchroAnimate           0x004208u
#define S1_SignpostArtLoad          0x004276u
#define S1_NewPLC                   0x0015AAu
#define S1_v_oscillate              0xFFFE5Eu
#define S1_v_ani0_time              0xFFFEC0u
#define S1_v_ani0_frame             0xFFFEC1u
#define S1_v_ani1_time              0xFFFEC2u
#define S1_v_ani2_time              0xFFFEC4u
#define S1_v_ani2_frame             0xFFFEC5u
#define S1_v_ani3_buf               0xFFFEC8u
#define S1_v_act                    0xFFFE11u
#define S1_f_timecount              0xFFFE1Eu
#define S1_PaletteCycle             0x001934u
#define S1_PalCycle_Index           0x001946u
#define S1_PalCycle_Title           0x001954u
#define S1_PalCycle_GHZ             0x00195Cu
#define S1_Pal_TitleCyc_Water       0x001B5Eu
#define S1_Pal_GHZCyc_Water         0x001B7Eu
#define S1_v_pcyc_num               0xFFF632u
#define S1_v_pcyc_time              0xFFF634u
#define S1_v_palette_line_3         0xFFFB40u
#define S1_BuildSpr_Cameras         0x00DCDCu
#define S1_BuildSprites             0x00DCECu
#define S1_v_spritetablebuffer      0xFFF800u
#define S1_v_spritecount            0xFFF62Cu
void abi_BuildSprites(void);
void abi_OscillateNumDo(void);
void abi_PaletteCycle(void);
void abi_PalCycle_Title(void);
void abi_PalCycle_GHZ(void);
void abi_SynchroAnimate(void);
void abi_SignpostArtLoad(void);

/* scroll.c: camera and background scrolling */
#define S1_DeformLayers             0x00626Eu
#define S1_Deform_Index             0x0062AEu
#define S1_Deform_GHZ               0x0062BCu
#define S1_ScrollHoriz              0x0068DAu
#define S1_ScrollVertical           0x006972u
#define S1_BGScroll_Block1          0x006B94u
#define S1_BGScroll_Block2          0x006BC8u
#define S1_BGScroll_Block3          0x006BFCu
#define S1_DynamicLevelEvents       0x0073B6u
#define S1_f_nobgscroll             0xFFF744u
#define S1_v_fg_scroll_flags        0xFFF754u
#define S1_v_bg1_scroll_flags       0xFFF756u
#define S1_v_bg2_scroll_flags       0xFFF758u
#define S1_v_bg3_scroll_flags       0xFFF75Au
#define S1_v_scrposy_vdp            0xFFF616u
#define S1_v_bgscrposy_vdp          0xFFF618u
#define S1_v_bgscreenposx           0xFFF708u
#define S1_v_bgscreenposy           0xFFF70Cu
#define S1_v_bg2screenposx          0xFFF710u
#define S1_v_bg3screenposx          0xFFF718u
#define S1_v_scrshiftx              0xFFF73Au
#define S1_v_scrshifty              0xFFF73Cu
#define S1_v_hscrolltablebuffer     0xFFCC00u
#define S1_v_gamemode               0xFFF600u
#define S1_v_bgscroll_buffer        0xFFA800u
#define S1_v_fg_xblock              0xFFF74Au
#define S1_v_fg_yblock              0xFFF74Bu
#define S1_v_bg1_xblock             0xFFF74Cu
#define S1_v_bg2_xblock             0xFFF74Eu
#define S1_v_bg3_xblock             0xFFF750u
#define S1_v_limittop2              0xFFF72Cu
#define S1_f_debugcheat             0xFFFFE2u
#define S1_f_bgscrollvert           0xFFF75Cu
void abi_DeformLayers(void);
void abi_Deform_GHZ(void);
void abi_ScrollHoriz(void);
void abi_ScrollVertical(void);
void abi_BGScroll_Block1(void);
void abi_BGScroll_Block2(void);
void abi_BGScroll_Block3(void);

/* hud.c: the HUD counters */
#define S1_HUD_Update               0x01CE84u
#define S1_Hud_Base                 0x01CFEEu
#define S1_Hud_Base_Score           0x01D036u
#define S1_Hud_Base_Rings           0x01D042u
#define S1_Hud_100000               0x01D15Cu
#define S1_Hud_1000                 0x01D164u
#define S1_Hud_100                  0x01D168u
#define S1_Hud_10                   0x01D16Cu
#define S1_Hud_1                    0x01D170u
#define S1_Art_Hud                  0x01D2A6u
#define S1_Art_LivesNums            0x01D5A6u
#define S1_Art_Text                 0x0005F0u
#define S1_f_scorecount             0xFFFE1Fu
#define S1_f_endactbonus            0xFFF7D6u
#define S1_f_pause                  0xFFF63Au
#define S1_v_time                   0xFFFE22u
#define S1_v_timesec                0xFFFE24u
#define S1_v_score                  0xFFFE26u
#define S1_v_timebonus              0xFFF7D2u
#define S1_v_ringbonus              0xFFF7D4u
#define S1_f_timeover               0xFFFE1Au
void abi_HUD_Update(void);
void abi_Hud_Base(void);

/* bridge.c: the GHZ bridge and the platform checks */
#define S1_Bridge                   0x0079A6u
#define S1_Bri_Index                0x0079B4u
#define S1_Bri_Main                 0x0079C0u
#define S1_Bri_Action               0x007A82u
#define S1_Bri_StoodOn              0x007C06u
#define S1_Bri_Delete               0x007FA6u
#define S1_Bri_ChildLog             0x007FACu
#define S1_Bri_Data_Y_Max           0x007D4Au
#define S1_Bri_Data_Align           0x007E5Au
#define S1_Map_Bri                  0x007FB2u
#define S1_PlatformObject           0x007ACAu
#define S1_SlopeObject              0x007B9Eu
#define S1_PlatformObject_CustomHeight 0x007BDAu
void obj_Bridge(void);
void abi_ExitPlatform2(void);
void abi_PlatformObject(void);
void abi_SlopeObject(void);
void abi_PlatformObject_CustomHeight(void);

/* draw.c: level drawing as the camera moves */
#define S1_LoadTilesAsYouMove_BGOnly 0x006C30u
#define S1_LoadTilesAsYouMove       0x006C5Cu
#define S1_BG_ScrollBlockMap_SBZ    0x006DF4u
#define S1_BG_ScrollBlockMap_MZ     0x006EF2u
#define S1_DrawBG_XPosCopy_Ptrs     0x006FE4u
#define S1_DrawBG_XPos_Ptrs         0x0072B2u
#define S1_BG_ScrollBlockMap_GHZ    0x00724Au
#define S1_LoadTilesFromStart       0x0071ACu
#define S1_DrawChunks               0x0071F8u
#define S1_v_16x16                  0xFFB000u
#define S1_v_lvllayout_fg           0xFFA400u
#define S1_v_lvllayout_bg           0xFFA440u
#define S1_v_screenposx_dup         0xFFFF10u
#define S1_v_bgscreenposx_dup       0xFFFF18u
#define S1_v_bg2screenposx_dup      0xFFFF20u
#define S1_v_bg3screenposx_dup      0xFFFF28u
#define S1_v_fg_scroll_flags_dup    0xFFFF30u
#define S1_v_bg1_scroll_flags_dup   0xFFFF32u
#define S1_v_bg2_scroll_flags_dup   0xFFFF34u
#define S1_v_bg3_scroll_flags_dup   0xFFFF36u
void abi_LoadTilesAsYouMove(void);
void abi_LoadTilesAsYouMove_BGOnly(void);

/* vblank.c: the VBlank handler and its level routine */
#define S1_VBlank                   0x000B10u
#define S1_VBlank_Index             0x000B6Eu
#define S1_VBlank_Lag               0x000B88u
#define S1_VBlank_Paused            0x000C64u
#define S1_VBlank_Levels            0x000C6Eu
#define S1_VBlank_SpecialStage      0x000DA6u
#define S1_VBlank_Continue          0x000FA6u
#define S1_VBlank_UpdateScreen      0x000D84u
#define S1_ReadJoypads              0x0011E6u
#define S1_VBlank_Sega              0x000C32u
#define S1_VBlank_SegaPCM           0x000C36u
#define S1_VBlank_Title             0x000C44u
#define S1_VBlank_PaletteFade       0x000F9Au
#define S1_UpdateMusic              0x071B4Cu
#define S1_AnimateLevelGfx          0x01C7DAu
#define S1_ProcessPLC_3Tiles        0x001656u
#define S1_v_vblank_routine         0xFFF62Au
#define S1_v_megadrive              0xFFFFF8u
#define S1_f_hblank_pal             0xFFF644u
#define S1_v_vblank_count           0xFFFE0Cu
#define S1_f_wtr_state              0xFFF64Eu
#define S1_v_hblank_hreg            0xFFF624u
#define S1_v_hblank_line            0xFFF625u
#define S1_f_doupdatesinhblank      0xFFF64Fu
#define S1_f_sonframechg            0xFFF767u
#define S1_v_vdp_buffer2            0xFFF640u
#define S1_v_generictimer           0xFFF614u
void abi_VBlank(void);
void abi_VBlank_UpdateScreen(void);

/* mainloop.c: the level frame loop */
#define S1_Level_MainLoop           0x003ADEu
#define S1_Level_MainLoop_Resume    0x003AECu   /* after its bsr.w WaitForVBlank (savestates) */
#define S1_GM_Level                 0x00379Eu
#define S1_PauseGame                0x0013A0u
#define S1_WaitForVBlank            0x0029A0u
#define S1_MoveSonicInDemo          0x003FD2u
#define S1_LZWaterFeatures          0x003BCCu
#define S1_RunPLC                   0x0015E4u
#define S1_FadeOut_ToBlack          0x001E6Au
#define S1_DemoDataPtr              0x004082u
#define S1_DemoEndDataPtr           0x0040A2u
#define S1_v_framecount             0xFFFE04u
#define S1_f_demo                   0xFFFFF0u
#define S1_v_pfade_start            0xFFF626u
#define S1_v_palchgspeed            0xFFF794u
#define S1_f_slomocheat             0xFFFFE1u
#define S1_v_jpadpress1             0xFFF605u
#define S1_v_jpadhold1              0xFFF604u
#define S1_v_btnpushtime1           0xFFF790u
#define S1_v_btnpushtime2           0xFFF792u
#define S1_v_creditsnum             0xFFFFF4u
#define S1_f_pausemusic             0xFFF003u
void abi_Level_MainLoop(void);
void abi_Level_MainLoop_Resume(void);
const char *s1_resume(nmd_resume *r);   /* savestates (nmd_game.resume) */
void abi_ExecuteObjects(void);
void abi_ObjPosLoad(void);
void abi_PauseGame(void);
void abi_WaitForVBlank(void);
void abi_MoveSonicInDemo(void);

/* decomp.c: decompressors, pattern load cues */
#define S1_NemDec                   0x001438u
#define S1_AddPLC                   0x001578u
#define S1_ClearPLC                 0x0015D6u
#define S1_ProcessPLC_9Tiles        0x00163Au
#define S1_QuickPLC                 0x0016E4u
#define S1_EniDec                   0x001716u
#define S1_EniDec_Masks             0x001864u
#define S1_KosDec                   0x001894u
#define S1_ArtLoadCues              0x01DD86u
#define S1_v_ngfx_buffer            0xFFAA00u
#define S1_v_plc_buffer             0xFFF680u
#define S1_v_plc_ptrnemcode         0xFFF6E0u
#define S1_v_plc_repeatcount        0xFFF6E4u
#define S1_v_plc_paletteindex       0xFFF6E8u
#define S1_v_plc_previousrow        0xFFF6ECu
#define S1_v_plc_dataword           0xFFF6F0u
#define S1_v_plc_shiftvalue         0xFFF6F4u
#define S1_v_plc_patternsleft       0xFFF6F8u
#define S1_v_plc_framepatternsleft  0xFFF6FAu
void abi_NemDec(void);
void abi_KosDec(void);
void abi_EniDec(void);
#include "plc.h"           /* common/plc.c: AddPLC .. QuickPLC (ProcessPLC_9Tiles: abi_ProcessPLC_Frame) */
void abi_LoadTilesFromStart(void);
void abi_DrawChunks(void);

/* levelload.c: level size, layout, data, collision index */
#define S1_BgScroll_End             0x00623Cu
#define S1_BgScroll_GHZ             0x0061E2u
#define S1_BgScroll_Index           0x0061D4u
#define S1_BgScroll_LZ              0x0061FEu
#define S1_BgScroll_MZ              0x006206u
#define S1_BgScroll_SBZ             0x00622Eu
#define S1_BgScroll_SLZ             0x006208u
#define S1_BgScroll_SYZ             0x006218u
#define S1_ColPointers              0x004102u
#define S1_EndingStLocArray         0x00607Au
#define S1_Lamp_LoadInfo            0x0177F8u
#define S1_LevelHeaders             0x01DD16u
#define S1_LevelSizeArray           0x005F2Au
#define S1_Level_Index              0x068B96u
#define S1_LoopChunkNums            0x00618Eu
#define S1_PalLoad_Fade             0x0020F4u
#define S1_StartLocArray            0x00611Eu
#define S1_v_256loop1               0xFFF7ACu
#define S1_v_256x256                0x00FF0000u
#define S1_v_bg2screenposy          0xFFF714u
#define S1_v_bg3screenposy          0xFFF71Cu
#define S1_v_dle_routine            0xFFF742u
#define S1_v_limitleft1             0xFFF720u
#define S1_v_limitright1            0xFFF722u
#define S1_v_limitleft3             0xFFF732u
#define S1_v_limittop1              0xFFF724u
#define S1_v_unused10               0xFFF748u
#define S1_v_unused11               0xFFF730u
#define S1_v_unused7                0xFFF740u
#define S1_v_unused8                0xFFF741u
#define S1_v_unused9                0xFFF746u
#define S1_LevelSizeLoad         0x005ECCu
#define S1_LevelLayoutLoad       0x00735Cu
#define S1_LevelDataLoad         0x0072F0u
#define S1_ColIndexLoad          0x0040F2u
void abi_BgScrollSpeed(void);
void abi_LevelSizeLoad(void);
void abi_LevelLayoutLoad(void);
void abi_LevelDataLoad(void);
void abi_ColIndexLoad(void);

/* screen.c: ClearScreen, palette loading */
#define S1_ClearScreen              0x0012C4u
#define S1_PalLoad                  0x002110u
#define S1_PalLoad_Fade_Water       0x002128u
#define S1_PalLoad_Water            0x002144u
#define S1_Pal_Index                0x002160u
#define S1_v_scrposx_vdp            0xFFF61Au
#define S1_v_palette                0xFFFB00u
#define S1_v_palette_fading         0xFFFB80u
void abi_ClearScreen(void);
void abi_PalLoad_Fade(void);
void abi_PalLoad(void);
void abi_PalLoad_Fade_Water(void);
void abi_PalLoad_Water(void);

/* screen.c: palette fading */
#define S1_PaletteFadeIn            0x001DA4u
#define S1_PalFadeIn_Alt            0x001DAAu
#define S1_FadeIn_FromBlack         0x001DDCu
#define S1_PaletteFadeOut           0x001E4Au
#define S1_PaletteWhiteIn           0x001EC8u
#define S1_PalWhiteIn_Alt           0x001ECEu
#define S1_WhiteIn_FromWhite        0x001F02u
#define S1_PaletteWhiteOut          0x001F74u
#define S1_WhiteOut_ToWhite         0x001F94u
#define S1_v_pfade_size             0xFFF627u
void abi_PaletteFadeIn(void);
void abi_PalFadeIn_Alt(void);
void abi_FadeIn_FromBlack(void);
void abi_PaletteFadeOut(void);
void abi_FadeOut_ToBlack(void);
void abi_WhiteIn_FromWhite(void);
void abi_WhiteOut_ToWhite(void);
void abi_PaletteWhiteIn(void);
void abi_PalWhiteIn_Alt(void);
void abi_PaletteWhiteOut(void);

/* titlecard.c: the zone title cards (object $34) */
#define S1_TitleCard                0x00C990u
#define S1_Card_Index               0x00C99Eu
#define S1_Card_LoadForZone         0x00C9A6u
#define S1_Card_MoveIn              0x00CA3Eu
#define S1_Card_Wait                0x00CA64u
#define S1_Card_ItemData            0x00CAC2u
#define S1_Card_ConData             0x00CAD2u
#define S1_Map_Card                 0x00D074u
#define S1_ArtTile_Title_Card       0x0580u
void obj_TitleCard(void);

/* mainloop.c: GM_Level; level.c: OscillateNumInit; levelload.c: ConvertCollisionArray */
#define S1_OscillateNumInit         0x00411Au
#define S1_OscillateNumInit_baselines 0x00412Eu
#define S1_ConvertCollisionArray    0x0153B4u
void abi_GM_Level(void);
void abi_OscillateNumInit(void);
void abi_ConvertCollisionArray(void);

/* screens.c: the Sega screen */
#define S1_GM_Sega                  0x002DD2u
#define S1_PalCycle_Sega            0x002002u
#define S1_TilemapToVRAM            0x001418u
#define S1_DACDriverLoad            0x00134Au
#define S1_DACDriver                0x072E7Cu
#define S1_Pal_Sega1                0x0020B8u
#define S1_Pal_Sega2                0x0020C4u
#define S1_Nem_SegaLogo             0x01E700u
#define S1_Eni_SegaLogo             0x01EB70u
#define S1_v_vdp_buffer1            0xFFF60Cu
#define S1_v_pal_buffer             0xFFF650u
void abi_GM_Sega(void);
void abi_PalCycle_Sega(void);
void abi_TilemapToVRAM(void);
void abi_DACDriverLoad(void);

/* titlescreen.c: the title screen and level select */
#define S1_Ani_PSBTM                  0x00AD9Cu
#define S1_Ani_TSon                   0x00AD8Eu
#define S1_Blk16_GHZ                  0x03C19Cu
#define S1_Blk256_GHZ                 0x03F544u
#define S1_Cred_Display               0x017A88u
#define S1_Cred_Index                 0x017A1Eu
#define S1_Cred_Main                  0x017A22u
#define S1_Demo_Levels                0x003454u
#define S1_Eni_JapNames               0x02178Eu
#define S1_Eni_Title                  0x01EC6Cu
#define S1_LevSelCode_J               0x003396u
#define S1_LevSelCode_US              0x00339Eu
#define S1_LevSel_Ptrs                0x00336Cu
#define S1_LevelMenuText              0x00359Eu
#define S1_Map_Cred                   0x017A8Eu
#define S1_Map_PSB                    0x00AE4Eu
#define S1_Map_TSon                   0x00AF12u
#define S1_Nem_CreditText             0x06203Au
#define S1_Nem_GHZ_1st                0x03CB3Cu
#define S1_Nem_JapNames               0x02184Cu
#define S1_Nem_TitleFg                0x01ED80u
#define S1_Nem_TitleSonic             0x01FD8Cu
#define S1_Nem_TitleTM                0x02175Au
#define S1_PSB_Exit                   0x00AD82u
#define S1_PSB_Index                  0x00AD38u
#define S1_PSB_Main                   0x00AD3Eu
#define S1_PSB_PrsStart               0x00AD84u
#define S1_TSon_Animate               0x00AD16u
#define S1_TSon_Delay                 0x00ACF0u
#define S1_TSon_Index                 0x00ACB4u
#define S1_TSon_Main                  0x00ACBCu
#define S1_TSon_Move                  0x00AD00u
#define S1_f_creditscheat             0xFFFFE3u
#define S1_f_levselcheat              0xFFFFE0u
#define S1_v_continues                0xFFFE18u
#define S1_v_demonum                  0xFFFFF2u
#define S1_v_emeralds                 0xFFFE57u
#define S1_v_emldlist                 0xFFFE58u
#define S1_v_lastspecial              0xFFFE16u
#define S1_v_levseldelay              0xFFFF80u
#define S1_v_levselitem               0xFFFF82u
#define S1_v_levselsound              0xFFFF84u
#define S1_v_palette_fading_line_3    0xFFFBC0u
#define S1_v_scorelife                0xFFFFC0u
#define S1_v_title_ccount             0xFFFFE6u
#define S1_v_title_dcount             0xFFFFE4u
#define S1_v_unused2                  0xFFFFEAu
#define S1_GM_Title                0x002EF4u
#define S1_TitleSonic              0x00ACA6u
#define S1_PSBTM                   0x00AD26u
#define S1_CreditsText             0x017A10u
#define S1_v_sonicteam             0xFFD080u   /* object slots of the title screen */
#define S1_v_titlesonic            0xFFD040u
#define S1_v_pressstart            0xFFD080u
#define S1_v_titletm               0xFFD0C0u
#define S1_v_ttlsonichide          0xFFD100u
#define S1_LevSelControls          0x00345Cu
#define S1_LevSelTextLoad          0x0034E2u
void abi_GM_Title(void);
void abi_LevSelControls(void);
void abi_LevSelTextLoad(void);
void obj_TitleSonic(void);
void obj_PSBTM(void);
void obj_CreditsText(void);
void abi_PalCycle_Title(void);
void abi_PaletteCycle(void);

/* obj_destroy.c: explosions, animals, points */
#define S1_Anml_ChkFloor              0x0097A8u
#define S1_Anml_FromPrison            0x0098BEu
#define S1_Anml_Index                 0x0095AEu
#define S1_Anml_Main                  0x00968Au
#define S1_Anml_NormalGravity         0x009802u
#define S1_Anml_SlowGravity           0x00983Eu
#define S1_Anml_VarIndex              0x0095D8u
#define S1_Anml_Variables             0x0095E4u
#define S1_ExItem_Animal              0x0093F4u
#define S1_ExItem_Animate             0x009456u
#define S1_ExItem_Index               0x0093EEu
#define S1_ExItem_Main                0x009416u
#define S1_Expl_Index                 0x009482u
#define S1_Expl_Main                  0x009486u
#define S1_Map_ExplodeBomb            0x00958Au
#define S1_Map_ExplodeItem            0x009544u
#define S1_Map_Points                 0x009B2Cu
#define S1_Poi_Index                  0x009AA2u
#define S1_Poi_Main                   0x009AA6u
#define S1_Poi_Slower                 0x009AD0u
#define S1_v_bossstatus               0xFFF7A7u
#define S1_ExplosionItem              0x0093E0u
#define S1_Explosion                  0x009474u
#define S1_Animals                    0x0095A0u
#define S1_Points                     0x009A90u
void abi_RandomNumber(void);
void obj_ExplosionItem(void);
void obj_Explosion(void);
void obj_Animals(void);
void obj_Points(void);

/* obj_scenery.c: scenery, purple rock, waterfall sound, edge walls */
#define S1_Edge_Display               0x00E8BAu
#define S1_Edge_Index                 0x00E870u
#define S1_Edge_Main                  0x00E876u
#define S1_Edge_Solid                 0x00E8AEu
#define S1_Map_Edge                   0x00E8DEu
#define S1_Map_PRock                  0x00D79Cu
#define S1_Rock_Index                 0x00D6ECu
#define S1_Rock_Main                  0x00D6F0u
#define S1_Rock_Solid                 0x00D714u
#define S1_Scen_ChkDel                0x008E8Au
#define S1_Scen_Index                 0x008E56u
#define S1_Scen_Main                  0x008E5Au
#define S1_Scen_Values                0x008EACu
#define S1_WSnd_Index                 0x00D75Au
#define S1_WSnd_Main                  0x00D75Eu
#define S1_WSnd_PlaySnd               0x00D768u
#define S1_Scenery                    0x008E48u
#define S1_PurpleRock                 0x00D6DEu
#define S1_WaterSound                 0x00D74Cu
#define S1_EdgeWalls                  0x00E862u
void obj_Scenery(void);
void obj_PurpleRock(void);
void obj_WaterSound(void);
void obj_EdgeWalls(void);

/* obj_platform.c: platforms */
#define S1_BasicPlatform              0x0084B0u
#define S1_Map_Plat_GHZ               0x0087BAu
#define S1_Map_Plat_SLZ               0x008818u
#define S1_Map_Plat_SYZ               0x008806u
#define S1_Plat_Action                0x008568u
#define S1_Plat_Delete                0x008774u
#define S1_Plat_DownUp                0x00864Au
#define S1_Plat_DownUp_LargeGHZ2      0x008738u
#define S1_Plat_DownUp_Slow           0x00862Cu
#define S1_Plat_FallAfterStand        0x008662u
#define S1_Plat_FallingDown           0x00868Au
#define S1_Plat_Index                 0x0084BEu
#define S1_Plat_LeftRight             0x0085F4u
#define S1_Plat_Main                  0x0084C8u
#define S1_Plat_RightLeft             0x008604u
#define S1_Plat_RiseOnSwitch          0x0086F4u
#define S1_Plat_Rising                0x008720u
#define S1_Plat_Solid                 0x008554u
#define S1_Plat_Stationary            0x0085F2u
#define S1_Plat_StoodOn               0x008578u
#define S1_Plat_TypeIndex             0x0085D8u
#define S1_Plat_UpDown                0x00863Au
#define S1_Plat_UpDown_Slow           0x00861Cu
#define S1_f_switch                   0xFFF7E0u
void obj_BasicPlatform(void);
void abi_MvSonicOnPtfm2(void);
void abi_ExitPlatform(void);
void abi_PlatformObject(void);
void abi_CalcSine(void);

/* obj_ledge.c: the collapsing ledge */
#define S1_CollapseData_GHZLedge      0x008B7Eu
#define S1_CollapseLedge              0x00888Eu
#define S1_Ledge_ChkTouch             0x0088E4u
#define S1_Ledge_Delete               0x008998u
#define S1_Ledge_FragmentPiece        0x008938u
#define S1_Ledge_Index                0x00889Cu
#define S1_Ledge_Main                 0x0088A8u
#define S1_Ledge_OnPlatform           0x008908u
#define S1_Ledge_SlopeData            0x008BEEu
#define S1_Ledge_WalkOff              0x00891Au
#define S1_Map_Ledge                  0x008C1Eu
void obj_CollapseLedge(void);
void abi_SlopeObject(void);
void abi_RememberState(void);

/* obj_lamp.c: the lamppost */
#define S1_Lamp_Blue                  0x01765Au
#define S1_Lamp_Finish                0x01773Eu
#define S1_Lamp_Index                 0x0175EEu
#define S1_Lamp_Main                  0x0175F6u
#define S1_Lamp_Twirl                 0x017740u
#define S1_Lamppost                   0x0175DAu
#define S1_Map_Lamp                   0x0178A4u
#define S1_v_lamp_bg2scrx             0xFFFE48u
#define S1_v_lamp_bg2scry             0xFFFE4Au
#define S1_v_lamp_bg3scrx             0xFFFE4Cu
#define S1_v_lamp_bg3scry             0xFFFE4Eu
#define S1_v_lamp_bgscrx              0xFFFE44u
#define S1_v_lamp_bgscry              0xFFFE46u
#define S1_v_lamp_dle                 0xFFFE3Cu
#define S1_v_lamp_limitbtm            0xFFFE3Eu
#define S1_v_lamp_lives               0xFFFE54u
#define S1_v_lamp_rings               0xFFFE36u
#define S1_v_lamp_scrx                0xFFFE40u
#define S1_v_lamp_scry                0xFFFE42u
#define S1_v_lamp_time                0xFFFE38u
#define S1_v_lamp_wtrpos              0xFFFE50u
#define S1_v_lamp_wtrrout             0xFFFE52u
#define S1_v_lamp_wtrstat             0xFFFE53u
#define S1_v_lamp_xpos                0xFFFE32u
#define S1_v_lamp_ypos                0xFFFE34u
#define S1_v_limitbtm1                0xFFF726u
#define S1_v_waterpos2                0xFFF648u
#define S1_v_wtr_routine              0xFFF64Du
void obj_Lamppost(void);
void abi_Lamp_LoadInfo(void);

/* obj_shield.c: shield and invincibility stars */
#define S1_Ani_Shield                 0x014AB4u
#define S1_Map_Shield                 0x014B1Au
#define S1_Shi_Index                  0x0148CEu
#define S1_Shi_Main                   0x0148D4u
#define S1_Shi_Shield                 0x01490Cu
#define S1_Shi_Stars                  0x014944u
#define S1_ShieldItem                 0x0148C0u
#define S1_v_trackpos                 0xFFF7A8u
#define S1_v_tracksonic               0xFFCB00u
void obj_ShieldItem(void);

#endif

/* aniart.c */
#define S1_AniArt_Index      0x01C7FCu
#define S1_AniArt_GHZ        0x01C80Au
#define S1_AniArt_FlowerSeq  0x01C8C4u
#define S1_AniArt_none       0x01CB6Cu
#define S1_LoadTiles         0x01CB6Eu
#define S1_AniArt_GiantRing  0x01CCC6u
#define S1_Art_GhzWater      0x066A96u
#define S1_Art_GhzFlower1    0x066C96u
#define S1_Art_GhzFlower2    0x067096u
#define S1_Art_BigRing       0x06A2E4u
#define S1_v_gfxbigring      0xFFF7BEu
#define S1_v_lani0_frame     0xFFF7B0u
#define S1_v_lani0_time      0xFFF7B1u
#define S1_v_lani1_frame     0xFFF7B2u
#define S1_v_lani1_time      0xFFF7B3u
#define S1_v_lani2_frame     0xFFF7B4u
#define S1_v_lani2_time      0xFFF7B5u
void abi_AnimateLevelGfx(void);

/* obj_signpost.c */
#define S1_Signpost          0x00F1B4u
#define S1_Sign_Index        0x00F1F0u
#define S1_Sign_Main         0x00F1FAu
#define S1_Sign_Touch        0x00F21Eu
#define S1_Sign_Spin         0x00F248u
#define S1_Sign_SparkPos     0x00F2D0u
#define S1_Sign_SonicRun     0x00F2E0u
#define S1_GotThroughAct     0x00F316u
#define S1_TimeBonuses       0x00F37Cu
#define S1_Sign_Exit         0x00F3A6u
#define S1_Ani_Sign          0x00F3A8u
#define S1_Map_Sign          0x00F3C4u
#define S1_v_endcard         0xFFD5C0u
#define S1_f_lockctrl        0xFFF7CCu
void obj_Signpost(void);
void abi_GotThroughAct(void);

/* obj_gotcard.c */
#define S1_GotThroughCard        0x00CC00u
#define S1_Got_Index             0x00CC0Eu
#define S1_Got_ChkPLC            0x00CC20u
#define S1_Got_MoveIn            0x00CC78u
#define S1_Got_Wait              0x00CCC2u
#define S1_Got_Bonus             0x00CCD0u
#define S1_Got_NextLevel         0x00CD3Cu
#define S1_LevelOrder            0x00CD82u
#define S1_Got_SBZ2_MoveOut      0x00CDB2u
#define S1_Got_SBZ2_Boundary     0x00CDF4u
#define S1_Got_ItemData          0x00CE04u
#define S1_Map_Got               0x00D266u
#define S1_f_bigring             0xFFF7CDu
void obj_GotThroughCard(void);

/* obj_swing.c */
#define S1_SwingingPlatform      0x007FD0u
#define S1_Swing_Index           0x007FDEu
#define S1_Swing_Main            0x007FECu
#define S1_Swing_Platform        0x00815Au
#define S1_Swing_Swinging        0x00816Au
#define S1_Swing_StoodOn         0x008176u
#define S1_Swing_Delete          0x0082BCu
#define S1_Swing_ChainLink       0x0082C2u
#define S1_Map_Swing_GHZ         0x0082C6u
#define S1_Map_Swing_SLZ         0x0082E4u
#define S1_Map_GBall             0x008828u
#define S1_Map_BBall             0x011174u
void obj_SwingingPlatform(void);

/* obj_bonus.c, hud.c (AddPoints) */
#define S1_GiantRing             0x00A484u
#define S1_GRing_Index           0x00A492u
#define S1_GRing_Main            0x00A49Au
#define S1_GRing_Animate         0x00A4E4u
#define S1_GRing_Collect         0x00A50Cu
#define S1_GRing_Delete          0x00A550u
#define S1_RingFlash             0x00A554u
#define S1_Flash_Index           0x00A562u
#define S1_Flash_Main            0x00A568u
#define S1_Flash_ChkDel          0x00A592u
#define S1_Flash_Delete          0x00A604u
#define S1_Map_GRing             0x00A654u
#define S1_Map_Flash             0x00A6F6u
#define S1_SmashWall             0x00D7AAu
#define S1_Smash_Index           0x00D7BCu
#define S1_Smash_Main            0x00D7C2u
#define S1_Smash_Solid           0x00D7ECu
#define S1_Smash_Fragment        0x00D864u
#define S1_SmashObject           0x00D87Cu
#define S1_Smash_FragSpd1        0x00D904u
#define S1_Smash_FragSpd2        0x00D924u
#define S1_Map_Smash             0x00D944u
#define S1_HiddenBonus           0x01790Au
#define S1_Bonus_Index           0x017918u
#define S1_Bonus_ChkTouch        0x01791Cu
#define S1_Bonus_Points          0x0179BEu
#define S1_Bonus_Display         0x0179C6u
#define S1_Map_Bonus             0x0179F4u
void obj_GiantRing(void);
void obj_RingFlash(void);
void obj_HiddenBonus(void);
void obj_SmashWall(void);
void abi_SmashObject(void);
void abi_AddPoints(void);

/* dle.c */
#define S1_DLE_Index             0x00741Au
#define S1_DLE_GHZ               0x007428u
#define S1_DLE_GHZx              0x007438u
#define S1_DLE_GHZ1              0x00743Eu
#define S1_DLE_GHZ2              0x007454u
#define S1_DLE_GHZ3              0x007486u
#define S1_DLE_GHZ3_Index        0x007494u
#define S1_DLE_GHZ3_Main         0x00749Au
#define S1_DLE_GHZ3_Boss         0x0074EEu
#define S1_DLE_GHZ3_End          0x007534u
void abi_DynamicLevelEvents(void);

/* boot.c */
#define S1_EntryPoint            0x000206u
#define S1_MainGameLoop          0x000388u
#define S1_SetupValues           0x000294u
#define S1_CheckSumError         0x0003B8u
#define S1_JoypadInit            0x0011B6u
#define S1_VDPSetupGame          0x001222u
#define S1_VDPSetupArray         0x00129Eu
#define S1_GM_Special            0x0045DEu
#define S1_GM_Continue           0x004CECu
#define S1_GM_Ending             0x0050F2u
#define S1_GM_Credits            0x0057D2u
void abi_EntryPoint(void);
void abi_MainGameLoop(void);
void abi_JoypadInit(void);
void abi_VDPSetupGame(void);

/* sound.c */
#define S1_FMSilenceAll           0x07256Au
#define S1_FMNoteOn               0x0726E2u
#define S1_FMNoteOff              0x0726FEu
#define S1_SendFMNoteOff          0x07270Au
#define S1_WriteFMIorIIMain       0x072716u
#define S1_WriteFMIorII           0x072722u
#define S1_WriteFMI               0x07272Eu
#define S1_WriteFMII              0x072764u
#define S1_SetPSGVolume           0x07296Au
#define S1_PSGSendVolume          0x07297Cu
#define S1_VolEnvHold             0x07299Au
#define S1_PSGNoteOff             0x0729A0u
#define S1_SendPSGNoteOff         0x0729A6u
#define S1_PSGSilenceAll          0x0729B6u
void abi_FMSilenceAll(void);
void abi_FMNoteOn(void);
void abi_FMNoteOff(void);
void abi_SendFMNoteOff(void);
void abi_WriteFMIorIIMain(void);
void abi_WriteFMIorII(void);
void abi_WriteFMI(void);
void abi_WriteFMII(void);
void abi_SetPSGVolume(void);
void abi_PSGSendVolume(void);
void abi_VolEnvHold(void);
void abi_PSGNoteOff(void);
void abi_SendPSGNoteOff(void);
void abi_PSGSilenceAll(void);

/* sound_core.c */
#define S1_SetVoice                   0x072C4Eu
#define S1_SendVoiceTL                0x072CB4u
#define S1_DAC_sample_rate            0x071CC4u
#define S1_PauseMusic                 0x071E50u
#define S1_CycleSoundQueue            0x071F02u
#define S1_Sound_ExIndex              0x071F98u
#define S1_FMDACInitBytes             0x0721BAu
#define S1_PSGInitBytes               0x0721C2u
#define S1_Sound_PlaySFX              0x0721C6u
#define S1_SFX_BGMChannelRAM          0x0722CCu
#define S1_Sound_PlaySpecial          0x07230Cu
#define S1_FadeOutMusic               0x0724E6u
#define S1_DoFadeOut                  0x072504u
#define S1_StopAllSound               0x07259Eu
#define S1_InitMusicPlayback          0x0725CAu
#define S1_TempoWait                  0x07260Cu
#define S1_SpeedUpMusic               0x072624u
#define S1_SlowDownMusic              0x072652u
#define S1_DoFadeIn                   0x07267Cu
#define S1_FMFrequencies              0x072790u
#define S1_PSGFrequencies             0x0729CEu
#define S1_coordflagLookup            0x072A64u
#define S1_FMSlotMask                 0x072CACu
#define S1_FMInstrumentOperatorTable  0x072D18u
#define S1_FMInstrumentTLTable        0x072D2Cu
#define S1_Go_SpeedUpIndex            0x0719A0u
#define S1_Go_MusicIndex              0x071998u
#define S1_Go_PSGIndex                0x0719A4u
void abi_UpdateMusic(void);
void abi_SetVoice(void);
void abi_SendVoiceTL(void);

/* sound_play.c */
#define S1_Go_SoundPriorities         0x071990u
#define S1_Go_SpecSoundIndex          0x071994u
#define S1_Go_SoundIndex              0x07199Cu
#define S1_SFX_SFXChannelRAM          0x0722ECu
#define S1_StopSFX                    0x0723E0u
#define S1_StopSpecialSFX             0x07247Cu
void abi_TempoWait(void);
void abi_SpeedUpMusic(void);
void abi_SlowDownMusic(void);
void abi_CycleSoundQueue(void);
void abi_StopAllSound(void);
void abi_InitMusicPlayback(void);
void abi_PauseMusic(void);
void abi_Sound_PlaySFX(void);
void abi_Sound_PlaySpecial(void);
void abi_StopSFX(void);
void abi_StopSpecialSFX(void);
void abi_FadeOutMusic(void);
void abi_DoFadeOut(void);
void abi_DoFadeIn(void);
#define S1_VBlank_TitleCards     0x000E72u
void abi_LZWaterFeatures(void);

/* lzwater.c */
#define S1_DynWater_Index        0x003C5Eu
#define S1_DynWater_LZ1          0x003C66u
#define S1_DynWater_LZ2          0x003CF8u
#define S1_DynWater_LZ3          0x003D1Au
#define S1_DynWater_SBZ3         0x003E1Eu
#define S1_LZWind_Data           0x003F0Eu
#define S1_Slide_Speeds          0x003FC2u
#define S1_Slide_Chunks_End      0x003FD1u

/* LZ systems */
#define S1_HBlank                0x001126u
#define S1_PalCycle_LZ           0x00198Au
#define S1_PCycLZ_ConveyorSequence 0x001A34u
#define S1_Pal_LZCyc_Waterfall   0x001B9Eu
#define S1_Pal_LZCyc_Conveyor    0x001BBEu
#define S1_Pal_LZCyc_ConveyorUW  0x001BD0u
#define S1_Pal_SBZ3Cyc_Waterfall 0x001BE2u
#define S1_v_pal_buffer          0xFFF650u
#define S1_f_conveyrev           0xFFF7C0u
void abi_HBlank(void);
void abi_PalCycle_LZ(void);
#define S1_Deform_LZ             0x0063B6u
#define S1_BGScroll_XY           0x006AC4u
#define S1_BGScroll_YRelative    0x006AF8u
#define S1_Lz_Scroll_Data        0x006448u
#define S1_Drown_WobbleData      0x0144F0u
#define S1_v_lz_deform           0xFFF7D8u
#define S1_DLE_LZ                0x00753Cu
#define S1_DLE_LZx               0x00754Cu
#define S1_DLE_LZ12              0x007554u
#define S1_DLE_LZ3               0x007556u
#define S1_DLE_SBZ3              0x0075B0u
#define S1_ResumeMusic           0x0147E2u
#define S1_v_air                 0xFFFE14u
void abi_Deform_LZ(void);
void abi_BGScroll_XY(void);
void abi_BGScroll_YRelative(void);
void abi_ResumeMusic(void);

/* obj_water.c */
#define S1_DrownCount            0x01436Cu
#define S1_Drown_Index           0x01437Au
#define S1_Drown_Main            0x01438Cu
#define S1_Drown_Animate         0x0143E4u
#define S1_Drown_ChkWater        0x0143F0u
#define S1_Drown_Display         0x014452u
#define S1_Drown_Delete          0x014466u
#define S1_Drown_AirLeft         0x01446Cu
#define S1_Drown_Countdown       0x0145F0u
#define S1_Ani_Drown             0x014820u
#define S1_Map_Bub               0x0130A0u
#define S1_Map_UnusedFace        0x0148B8u
void obj_DrownCount(void);
#define S1_Bubble                0x012D78u
#define S1_Bub_Index             0x012D86u
#define S1_Bub_Main              0x012D92u
#define S1_Bub_Inflate           0x012DF0u
#define S1_Bub_ChkWater          0x012E0Au
#define S1_Bub_Bursting          0x012EC4u
#define S1_Bub_BurstDelete       0x012EE2u
#define S1_Bub_BubbleMaker       0x012EE6u
#define S1_Bub_BblTypes          0x013020u
#define S1_Ani_Bub               0x013070u
#define S1_WaterSurface          0x01179Au
#define S1_Surf_Index            0x0117A8u
#define S1_Surf_Main             0x0117ACu
#define S1_Surf_Action           0x0117D0u
#define S1_Map_Surf              0x011840u
#define S1_Splash                0x014A58u
#define S1_Spla_Index            0x014A66u
#define S1_Spla_Main             0x014A6Cu
#define S1_Spla_Display          0x014A96u
#define S1_Spla_Delete           0x014AAEu
#define S1_Ani_Splash            0x014D2Cu
#define S1_Map_Splash            0x014D34u
#define S1_Waterfall             0x013172u
#define S1_WFall_Index           0x013180u
#define S1_WFall_Main            0x01318Au
#define S1_WFall_Animate         0x0131ECu
#define S1_WFall_Display         0x0131F8u
#define S1_WFall_OnWater         0x0131FCu
#define S1_WFall_Priority        0x01320Au
#define S1_Ani_WFall             0x013220u
#define S1_Map_WFall             0x013228u
void obj_Bubble(void);
void obj_WaterSurface(void);
void obj_Splash(void);
void obj_Waterfall(void);

/* obj_lz.c */
#define S1_Jaws                  0x00B264u
#define S1_Jaws_Index            0x00B272u
#define S1_Jaws_Main             0x00B276u
#define S1_Jaws_Swim             0x00B2C4u
#define S1_Ani_Jaws              0x00B2F2u
#define S1_Map_Jaws              0x00B2FAu
#define S1_Harpoon               0x0125D8u
#define S1_Harp_Index            0x0125E6u
#define S1_Harp_Main             0x0125ECu
#define S1_Harp_Move             0x01261Cu
#define S1_Harp_ColTypes         0x012636u
#define S1_Harp_Wait             0x01263Cu
#define S1_Ani_Harp              0x012656u
#define S1_Map_Harp              0x01266Eu
#define S1_FlapDoor              0x011A1Au
#define S1_Flap_Index            0x011A28u
#define S1_Flap_Main             0x011A2Cu
#define S1_Flap_OpenClose        0x011A58u
#define S1_Flap_Animate          0x011A7Au
#define S1_Ani_Flap              0x011AB6u
#define S1_Map_Flap              0x011AC6u
#define S1_Invisibarrier         0x011AEEu
#define S1_Invis_Index           0x011AFCu
#define S1_Invis_Main            0x011B00u
#define S1_Invis_Solid           0x011B38u
#define S1_Map_Invis             0x011B8Au
#define S1_Pole                  0x0118DAu
#define S1_Pole_Index            0x0118E8u
#define S1_Pole_Main             0x0118EEu
#define S1_Pole_Action           0x011926u
#define S1_Pole_Display          0x0119F2u
#define S1_Map_Pole              0x0119F6u
void obj_Jaws(void);
void obj_Harpoon(void);
void obj_FlapDoor(void);
void obj_Invisibarrier(void);
void obj_Pole(void);
#define S1_Burrobot              0x00B32Eu
#define S1_Burro_Index           0x00B33Cu
#define S1_Burro_Main            0x00B340u
#define S1_Burro_Action          0x00B380u
#define S1_Burro_ActIndex        0x00B39Cu
#define S1_Burro_Action_TurnAround 0x00B3A4u
#define S1_Burro_Action_Move     0x00B3CEu
#define S1_Burro_Action_Jump     0x00B440u
#define S1_Burro_Action_ChkSonic 0x00B47Cu
#define S1_Ani_Burro             0x00B4CEu
#define S1_Map_Burro             0x00B4E6u
#define S1_Gargoyle              0x0128BCu
#define S1_Gar_Index             0x0128CEu
#define S1_Gar_SpitRate          0x0128D6u
#define S1_Gar_Main              0x0128DEu
#define S1_Gar_MakeFire          0x01291Cu
#define S1_Gar_FireBall          0x012958u
#define S1_Gar_AniFire           0x0129B4u
#define S1_Map_Gar               0x0129ECu
void obj_Burrobot(void);
void obj_Gargoyle(void);
#define S1_Button                0x00C3B8u
#define S1_But_Index             0x00C3C6u
#define S1_But_Main              0x00C3CAu
#define S1_But_Pressed           0x00C400u
#define S1_Map_But               0x00C52Eu
#define S1_Orbinaut              0x0123A2u
#define S1_Orb_Index             0x0123B0u
#define S1_Orb_Main              0x0123BAu
#define S1_Orb_CheckSonic        0x012492u
#define S1_Orb_DisplayAndMove    0x0124D0u
#define S1_Orb_CircleSpikeball   0x01252Eu
#define S1_Orb_FiredSpikeball    0x01259Au
#define S1_Ani_Orb               0x0125AAu
#define S1_Map_Orb               0x0125B8u
void obj_Button(void);
void obj_Orbinaut(void);
#define S1_LabyrinthBlock        0x0126A8u
#define S1_LBlk_Index            0x0126B6u
#define S1_LBlk_Var              0x0126BAu
#define S1_LBlk_Main             0x0126C2u
#define S1_LBlk_Action           0x012720u
#define S1_LBlk_Types            0x012782u
#define S1_LBlk_Stationary       0x012792u
#define S1_LBlk_CheckStand       0x012794u
#define S1_LBlk_Sink             0x0127BAu
#define S1_LBlk_Rise             0x0127DCu
#define S1_LBlk_SideSink         0x0127FCu
#define S1_LBlk_OnWater          0x01280Eu
#define S1_Map_LBlock            0x012896u
#define S1_SpikeBall             0x010E56u
#define S1_SBall_Index           0x010E64u
#define S1_SBall_Main            0x010E6Au
#define S1_SBall_Move            0x010F8Au
#define S1_SBall_Child           0x011026u
#define S1_Map_SBall             0x01102Au
#define S1_Map_SBall2            0x011032u
void obj_LabyrinthBlock(void);
/* Scrap Brain (obj_sbz.c) */
#define S1_v_obj6B                    0xFFF7CBu
#define S1_ScrapStomp                 0x01637Au
#define S1_Sto_Index                  0x016388u
#define S1_Sto_Var                    0x01638Cu
#define S1_Sto_Main                   0x0163A0u
#define S1_Sto_Action                 0x016472u
#define S1_Sto_TypeIndex              0x0164F0u
#define S1_Sto_Stationary             0x0164FCu
#define S1_Sto_SlidingPlatform_Extend 0x0164FEu
#define S1_Sto_SlidingPlatform_Retract 0x01656Au
#define S1_Sto_Stomper_DownAndRetract 0x0165C0u
#define S1_Sto_Stomper_UpAndDown      0x016614u
#define S1_Sto_AncientLift            0x016676u
#define S1_Map_Stomp                  0x0166D0u
void obj_ScrapStomp(void);
/* The prison capsule (obj_prison.c) */
#define S1_Prison                     0x01B2D8u
#define S1_Pri_Index                  0x01B30Eu
#define S1_Pri_Var                    0x01B31Eu
#define S1_Pri_Main                   0x01B32Eu
#define S1_Pri_BodyMain               0x01B378u
#define S1_Pri_Switch                 0x01B3B4u
#define S1_Pri_Explosion              0x01B418u
#define S1_Pri_Animals                0x01B4B0u
#define S1_Pri_EndAct                 0x01B500u
#define S1_Ani_Pri                    0x01B522u
#define S1_Map_Pri                    0x01B52Au
void obj_Prison(void);
/* The bosses (obj_boss.c) */
#define S1_BossDefeated               0x01800Cu
#define S1_BossMove                   0x018050u
#define S1_Ani_Eggman                 0x018468u
#define S1_Map_Eggman                 0x0184B8u
#define S1_BossLabyrinth              0x0185E2u
#define S1_BossLabyrinth_Index        0x0185F0u
#define S1_BossLabyrinth_ObjData      0x0185F8u
#define S1_BossLabyrinth_Main         0x0185FEu
#define S1_BossLabyrinth_ShipMain     0x018686u
#define S1_BossLabyrinth_ShipIndex    0x0186BAu
#define S1_BLZ_ShipStart              0x0186CAu
#define S1_BLZ_ShipMove1              0x01874Cu
#define S1_BLZ_ShipMove2              0x01878Cu
#define S1_BLZ_ShipMove3              0x0187CAu
#define S1_BLZ_ShipAtTop              0x018868u
#define S1_BLZ_ShipWait               0x0188A2u
#define S1_BLZ_Escape1                0x0188DAu
#define S1_BLZ_Escape2                0x018902u
#define S1_BossLabyrinth_FaceMain     0x018920u
#define S1_BossLabyrinth_FlameMain    0x01896Eu
void abi_BossDefeated(void);
void abi_BossMove(void);
void obj_BossLabyrinth(void);
/* Marble Zone's deformation (scroll.c) */
#define S1_Deform_MZ                  0x006548u
#define S1_BGScroll_YAbsolute         0x006B64u
#define S1_BGScroll_X                 0x0066CCu
void abi_Deform_MZ(void);
void abi_BGScroll_YAbsolute(void);
void abi_BGScroll_X(void);
/* Marble Zone's level events (dle.c) */
#define S1_DLE_MZ                     0x0075D8u
#define S1_DLE_MZx                    0x0075E8u
#define S1_DLE_MZ1                    0x0075EEu
#define S1_DLE_MZ1_Index              0x0075FCu
#define S1_DLE_MZ1_0                  0x007604u
#define S1_DLE_MZ1_2                  0x007634u
#define S1_DLE_MZ1_4                  0x007678u
#define S1_DLE_MZ1_6                  0x0076A2u
#define S1_DLE_MZ2                    0x0076F2u
#define S1_DLE_MZ3                    0x007708u
#define S1_DLE_MZ3_Index              0x007716u
#define S1_DLE_MZ3_Boss               0x00771Au
#define S1_DLE_MZ3_End                0x007768u
#define S1_PalCycle_MZ                0x001A3Cu
#define S1_AniArt_MZ                  0x01C8C8u
#define S1_v_lani3_frame              0xFFF7B6u
#define S1_AniArt_MZMagma             0x01CB84u
#define S1_Art_MzLava1                0x067516u
#define S1_Art_MzLava2                0x067816u
#define S1_Art_MzTorch                0x067E16u
void obj_SpikeBall(void);
#define S1_MovingBlock           0x010484u
#define S1_MBlock_Index          0x010492u
#define S1_MBlock_Var            0x010498u
#define S1_MBlock_Main           0x0104A2u
#define S1_MBlock_Platform       0x010522u
#define S1_MBlock_StandOn        0x010534u
#define S1_MBlock_TypeIndex      0x010586u
#define S1_MBlock_Stationary     0x01059Cu
#define S1_MBlock_LeftRight      0x01059Eu
#define S1_MBlock_NextWhenStoodOn 0x0105BEu
#define S1_MBlock_Right_StopOnWall 0x0105CCu
#define S1_MBlock_Right_FallOnWall 0x0105ECu
#define S1_MBlock_FallingDown    0x01060Cu
#define S1_MBlock_SecretLZ1Raft  0x01062Eu
#define S1_MBlock_UpDown         0x01065Au
#define S1_MBlock_SlideFast      0x01067Au
#define S1_Map_MBlock            0x0106D6u
#define S1_Map_MBlockLZ          0x01072Cu
void obj_MovingBlock(void);
#define S1_LabyrinthConvey       0x012A10u
#define S1_LCon_Index            0x012A66u
#define S1_LCon_Main             0x012A6Eu
#define S1_LCon_Platform         0x012B86u
#define S1_LCon_OnPlatform       0x012B96u
#define S1_LCon_Wheel            0x012BB2u
#define S1_LCon_Data             0x012CBCu
#define S1_Map_LConv             0x012D50u
#define S1_v_obj63               0xFFF7C1u
#define S1_ObjPos_Index          0x06B000u
void obj_LabyrinthConvey(void);
#define S1_FloatingBlock         0x010912u
#define S1_FBlock_Index          0x010920u
#define S1_FBlock_Var            0x010924u
#define S1_FBlock_Main           0x010934u
#define S1_FBlock_Action         0x010A34u
#define S1_FBlock_TypeIndex      0x010AA0u
#define S1_FBlock_Stationary     0x010ABCu
#define S1_FBlock_LeftRight_Small 0x010ABEu
#define S1_FBlock_LeftRight_Large 0x010ACAu
#define S1_FBlock_UpDown_Small   0x010AECu
#define S1_FBlock_UpDown_Large   0x010AF8u
#define S1_FBlock_LZSmallDoor_Open 0x010B1Au
#define S1_FBlock_LZSmallDoor_Close 0x010BAEu
#define S1_FBlock_HorizontalSYZ3 0x010C12u
#define S1_FBlock_LZHorizDoor_Open 0x010C4Eu
#define S1_FBlock_LZHorizDoor_Close 0x010CB0u
#define S1_FBlock_SLZStair_Smallest 0x010D14u
#define S1_FBlock_SLZStair_Small 0x010D26u
#define S1_FBlock_SLZStair_Large 0x010D36u
#define S1_FBlock_SLZStair_Largest 0x010D46u
#define S1_Map_FBlock            0x010DD4u
void obj_FloatingBlock(void);
/* Marble Zone's objects (obj_mz.c) */
#define S1_LavaTag                      0x00F844u
#define S1_LTag_Index                   0x00F852u
#define S1_LTag_ColTypes                0x00F856u
#define S1_LTag_Main                    0x00F85Au
#define S1_LTag_ChkDel                  0x00F878u
#define S1_Map_LTag                     0x00F89Cu
#define S1_MarbleBrick                  0x00EE5Eu
#define S1_Brick_Index                  0x00EE6Cu
#define S1_Brick_Main                   0x00EE70u
#define S1_Brick_Action                 0x00EEACu
#define S1_Brick_TypeIndex              0x00EEFCu
#define S1_Brick_Type00                 0x00EF06u
#define S1_Brick_Type01                 0x00EF20u
#define S1_Brick_Type02                 0x00EF08u
#define S1_Brick_Type03                 0x00EF40u
#define S1_Brick_Type04                 0x00EF7Cu
#define S1_Map_Brick                    0x00EF90u
#define S1_SmashBlock                   0x01031Eu
#define S1_Smab_Index                   0x010330u
#define S1_Smab_Main                    0x010336u
#define S1_Smab_Solid                   0x010360u
#define S1_Smab_Fragment                0x010430u
#define S1_Smab_Speeds                  0x010448u
#define S1_Smab_Scores                  0x010458u
#define S1_Map_Smab                     0x010460u
void obj_LavaTag(void);
void obj_MarbleBrick(void);
void obj_SmashBlock(void);
/* Marble Zone's objects (obj_mz.c), 2 */
#define S1_LavaWall                     0x00F6EAu
#define S1_LWall_Index                  0x00F6F8u
#define S1_LWall_Main                   0x00F702u
#define S1_LWall_Solid                  0x00F79Eu
#define S1_LWall_ChkSonic               0x00F762u
#define S1_LWall_BackChild              0x00F824u
#define S1_LWall_Delete                 0x00F840u
#define S1_Map_LWall                    0x00FBBAu
#define S1_Ani_LWall                    0x00F8CEu
#define S1_Basaran                      0x010734u
#define S1_Bas_Index                    0x010742u
#define S1_Bas_Main                     0x010746u
#define S1_Bas_Action                   0x010776u
#define S1_Bas_ActIndex                 0x010792u
#define S1_Bas_Action_ChkSonic          0x01079Au
#define S1_Bas_Action_DropDown          0x0107D6u
#define S1_Bas_Action_Fly               0x010818u
#define S1_Bas_Action_BackToCeiling     0x010854u
#define S1_Map_Bas                      0x0108CAu
#define S1_Ani_Bas                      0x0108B6u
#define S1_LavaMaker                    0x00E924u
#define S1_LavaM_Index                  0x00E936u
#define S1_LavaM_Rates                  0x00E93Au
#define S1_LavaM_Main                   0x00E940u
#define S1_LavaM_MakeLava               0x00E960u
#define S1_LavaBall                     0x00E992u
#define S1_LBall_Index                  0x00E9A4u
#define S1_LBall_Speeds                 0x00E9AAu
#define S1_LBall_Main                   0x00E9BCu
#define S1_LBall_Action                 0x00EA48u
#define S1_LBall_ChkDel                 0x00EA66u
#define S1_LBall_TypeIndex              0x00EA86u
#define S1_LBall_RiseAndFall            0x00EA98u
#define S1_LBall_Up                     0x00EAC0u
#define S1_LBall_Down                   0x00EAE2u
#define S1_LBall_Left                   0x00EB04u
#define S1_LBall_Right                  0x00EB28u
#define S1_LBall_DoNothing              0x00EB4Cu
#define S1_LBall_Delete                 0x00EB4Eu
#define S1_Map_Fire                     0x00B9F8u
#define S1_Ani_Fire                     0x00EB52u
void obj_LavaWall(void);
void obj_Basaran(void);
void obj_LavaMaker(void);
void obj_LavaBall(void);
/* Marble Zone's objects (obj_mz.c), 3 */
#define S1_GlassBlock                   0x00BA28u
#define S1_Glass_Index                  0x00BA5Cu
#define S1_Glass_Vars1                  0x00BA66u
#define S1_Glass_Vars2                  0x00BA6Cu
#define S1_Glass_Main                   0x00BA72u
#define S1_Glass_Pillar_UpDown          0x00BB16u
#define S1_Glass_Sheen_UpDown           0x00BB2Eu
#define S1_Glass_Pillar_Triggered       0x00BB3Cu
#define S1_Glass_Sheen_Triggered        0x00BB54u
#define S1_Glass_TypeIndex              0x00BB7Cu
#define S1_Glass_Type0_Stationary       0x00BB86u
#define S1_Glass_Type1_UpDown           0x00BB88u
#define S1_Glass_Type2_DownUp           0x00BB92u
#define S1_Glass_Type3_Stomp            0x00BBB4u
#define S1_Glass_Type4_Switch           0x00BC3Au
#define S1_Map_Glass                    0x00BC84u
void obj_GlassBlock(void);
/* Marble Zone's objects (obj_mz.c), 4 */
#define S1_GeyserMaker                  0x00F410u
#define S1_GMake_Index                  0x00F422u
#define S1_GMake_Main                   0x00F42Eu
#define S1_GMake_Wait                   0x00F458u
#define S1_GMake_ChkType                0x00F4CAu
#define S1_GMake_MakeLava               0x00F47Eu
#define S1_GMake_Display                0x00F4D6u
#define S1_GMake_Delete                 0x00F4E6u
#define S1_Map_Geyser                   0x00F8D6u
#define S1_Ani_Geyser                   0x00F8A0u
#define S1_LavaGeyser                   0x00F4FCu
#define S1_Geyser_Index                 0x00F50Eu
#define S1_Geyser_Speeds                0x00F516u
#define S1_Geyser_Main                  0x00F51Au
#define S1_Geyser_Action                0x00F606u
#define S1_Geyser_ChkDel                0x00F624u
#define S1_Geyser_Types                 0x00F644u
#define S1_Geyser_Type00                0x00F648u
#define S1_Geyser_Type01                0x00F668u
#define S1_Geyser_BigLavaWall           0x00F688u
#define S1_Geyser_Delete                0x00F6E6u
void obj_GeyserMaker(void);
void obj_LavaGeyser(void);
/* Marble Zone's objects (obj_mz.c), 5 */
#define S1_ChainStomp                   0x00BD06u
#define S1_CStom_Index                  0x00BD14u
#define S1_CStom_SwchNums               0x00BD1Eu
#define S1_CStom_Var                    0x00BD22u
#define S1_CStom_Lengths                0x00BD2Eu
#define S1_CStom_Main                   0x00BD3Cu
#define S1_CStom_MainBlock              0x00BE22u
#define S1_CStom_Var2                   0x00BE1Cu
#define S1_CStom_Chain                  0x00BE6Cu
#define S1_CStom_Spikes                 0x00BE88u
#define S1_CStom_Ceiling                0x00BE9Au
#define S1_CStom_ChkDel                 0x00BE9Eu
#define S1_CStom_TypeIndex              0x00BED0u
#define S1_CStom_SwitchActivated        0x00BEDEu
#define S1_CStom_AutoStomp              0x00BF7Au
#define S1_CStom_WaitForSonic           0x00C00Au
#define S1_CStom_UpdateBlockY           0x00BF6Au
#define S1_Map_CStom                    0x00C1D8u
#define S1_v_obj31ypos                  0xFFF7A4u
void obj_ChainStomp(void);
/* Collapsing floors (obj_ledge.c) */
#define S1_CollapseFloor                0x00899Eu
#define S1_CFlo_Index                   0x0089ACu
#define S1_CFlo_Main                    0x0089B8u
#define S1_CFlo_ChkTouch                0x008A02u
#define S1_CFlo_OnPlatform              0x008A44u
#define S1_CFlo_FragmentPiece           0x008A6Au
#define S1_CFlo_Delete                  0x008ACAu
#define S1_CFlo_WalkOff                 0x008A56u
#define S1_Map_CFlo                     0x008DC4u
#define S1_CollapseData_8x2_Swipe       0x008B98u
#define S1_CollapseData_8x2_Shuffle     0x008BA0u
void obj_CollapseFloor(void);
/* Marble Zone's objects (obj_mz.c), 6 */
#define S1_LargeGrass                   0x00B542u
#define S1_LGrass_Index                 0x00B550u
#define S1_LGrass_Data                  0x00B554u
#define S1_LGrass_Main                  0x00B560u
#define S1_LGrass_Action                0x00B5BEu
#define S1_LGrass_TypeIndex             0x00B63Cu
#define S1_LGrass_Stationary            0x00B648u
#define S1_LGrass_UpDown_Narrowest      0x00B64Au
#define S1_LGrass_UpDown_Narrow         0x00B654u
#define S1_LGrass_UpDown_Wide           0x00B65Eu
#define S1_LGrass_UpDown_Widest         0x00B668u
#define S1_LGrass_Burnable              0x00B688u
#define S1_Map_LGrass                   0x00B95Eu
#define S1_GrassFire                    0x00B866u
#define S1_GFire_Index                  0x00B874u
#define S1_GFire_Main                   0x00B87Au
#define S1_GFire_Spread                 0x00B8C2u
#define S1_GFire_Move                   0x00B93Cu
#define S1_Ani_GFire                    0x00B956u
#define S1_SlopeObject_AssumeStoodOn    0x008BA8u
void obj_LargeGrass(void);
void obj_GrassFire(void);
void abi_SlopeObject_AssumeStoodOn(void);
/* Marble Zone's objects (obj_mz.c), 7 */
#define S1_PushBlock                    0x00C55Cu
#define S1_PushB_Index                  0x00C56Au
#define S1_PushB_Var                    0x00C570u
#define S1_PushB_Main                   0x00C574u
#define S1_PushB_Action                 0x00C5F8u
#define S1_PushB_ChkVisible             0x00C6B6u
#define S1_Map_Push                     0x00C970u
#define S1_Solid_ChkCollision           0x010154u
void obj_PushBlock(void);
void abi_Solid_ChkCollision(void);
/* Marble Zone's objects (obj_mz.c), 8 */
#define S1_Caterkiller                  0x01709Cu
#define S1_Cat_Index                    0x0170AAu
#define S1_Cat_Main                     0x0170BAu
#define S1_Cat_Head                     0x0171AAu
#define S1_Cat_BodySeg1                 0x017354u
#define S1_Cat_BodySeg2                 0x017322u
#define S1_Cat_Delete                   0x01722Eu
#define S1_Cat_Fragment                 0x01746Cu
#define S1_Cat_HeadIndex                0x017234u
#define S1_Cat_Undulate                 0x017238u
#define S1_Cat_Floor                    0x01726Cu
#define S1_Cat_FragSpeed                0x017434u
#define S1_Map_Cat                      0x01751Au
#define S1_Ani_Cat                      0x01749Au
void obj_Caterkiller(void);
/* The game over card (obj_gameover.c) */
#define S1_GameOverCard                 0x00CB42u
#define S1_Over_Index                   0x00CB50u
#define S1_Over_ChkPLC                  0x00CB56u
#define S1_Over_MoveIn                  0x00CB96u
#define S1_Over_Wait                    0x00CBB8u
#define S1_Map_Over                     0x00D232u
void obj_GameOverCard(void);
/* Marble Zone's boss (obj_boss.c) */
#define S1_BossMarble                   0x0189E0u
#define S1_BossMarble_Index             0x0189EEu
#define S1_BossMarble_ObjData           0x0189F8u
#define S1_BossMarble_Main              0x018A04u
#define S1_BossMarble_ShipMain          0x018A78u
#define S1_BossMarble_ShipIndex         0x018AA8u
#define S1_BMZ_ShipStart                0x018AB2u
#define S1_BMZ_ShipMove                 0x018B5Au
#define S1_BMZ_Explode                  0x018CA6u
#define S1_BMZ_Recover                  0x018CDCu
#define S1_BMZ_Escape                   0x018D32u
#define S1_BMZ_ShipMove_Index           0x018B72u
#define S1_BMZ_ChgDir                   0x018B7Au
#define S1_BMZ_DropFire                 0x018C4Eu
#define S1_BossMarble_FaceMain          0x018D60u
#define S1_BossMarble_FlameMain         0x018DBAu
#define S1_BossMarble_TubeMain          0x018E26u
#define S1_Map_BossItems                0x018580u
#define S1_BossFire                     0x018E54u
#define S1_BossFire_Index               0x018E68u
#define S1_BossFire_Main                0x018E70u
#define S1_BossFire_Action              0x018ECAu
#define S1_BossFire_TempFire            0x019036u
#define S1_BossFire_TempFireDel         0x01905Cu
#define S1_BossFire_Index2              0x018EFAu
#define S1_BossFire_Drop                0x018F02u
#define S1_BossFire_MakeFlame           0x018F32u
#define S1_BossFire_Duplicate           0x018FA0u
#define S1_BossFire_FallEdge            0x018FE2u
void obj_BossMarble(void);
void obj_BossFire(void);
/* Spring Yard Zone's deformation, palette cycle, level events (scroll.c, level.c, dle.c) */
#define S1_Deform_SYZ                     0x006710u
#define S1_BGScroll_Y                     0x006B2Eu
#define S1_PalCycle_SYZ                   0x001A7Au
#define S1_Pal_SYZCyc_BlackYellow         0x001C6Eu
#define S1_Pal_SYZCyc_RedWhite            0x001C8Eu
#define S1_DLE_SYZ                        0x0077E6u
#define S1_DLE_SYZx                       0x0077F6u
#define S1_DLE_SYZ1                       0x0077FCu
#define S1_DLE_SYZ2                       0x0077FEu
#define S1_DLE_SYZ3                       0x007822u
#define S1_DLE_SYZ3_Index                 0x007830u
#define S1_DLE_SYZ3_Main                  0x007836u
#define S1_DLE_SYZ3_Boss                  0x00784Eu
#define S1_DLE_SYZ3_End                   0x007880u
void abi_Deform_SYZ(void);
void abi_BGScroll_Y(void);
void abi_PalCycle_SYZ(void);
/* Spring Yard Zone's objects (obj_syz.c) */
#define S1_SpinningLight                  0x00EF98u
#define S1_Light_Index                    0x00EFA6u
#define S1_Light_Main                     0x00EFAAu
#define S1_Light_Animate                  0x00EFCEu
#define S1_Map_Light                      0x00F00Eu
#define S1_Bumper                         0x00F05Cu
#define S1_Bump_Index                     0x00F06Au
#define S1_Bump_Main                      0x00F06Eu
#define S1_Bump_Hit                       0x00F098u
#define S1_Ani_Bump                       0x00F17Cu
#define S1_Map_Bump                       0x00F18Cu
#define S1_BigSpikeBall                   0x01104Au
#define S1_BBall_Index                    0x011058u
#define S1_BBall_Main                     0x01105Cu
#define S1_BBall_Move                     0x0110B6u
#define S1_BBall_Types                    0x0110ECu
#define S1_BBall_Type0_Stationary         0x0110F4u
#define S1_BBall_Type1_LeftRight          0x0110F6u
#define S1_BBall_Type2_UpDown             0x011118u
#define S1_BBall_Type2_Circling           0x01113Cu
#define S1_Map_BBall                      0x011174u
#define S1_Roller                         0x00E688u
#define S1_Roll_Index                     0x00E696u
#define S1_Roll_Main                      0x00E69Au
#define S1_Roll_Action                    0x00E6E2u
#define S1_Roll_ActIndex                  0x00E732u
#define S1_Roll_Action_FromLeft           0x00E73Au
#define S1_Roll_Action_Unfolded           0x00E764u
#define S1_Roll_Action_Rolling            0x00E78Cu
#define S1_Roll_Action_Jumping            0x00E7BEu
#define S1_Ani_Roll                       0x00E818u
#define S1_Map_Roll                       0x00E830u
#define S1_ChkHitLeftRightWall            0x00FE94u
#define S1_Yadrin                         0x00FEC6u
#define S1_Yad_Index                      0x00FED4u
#define S1_Yad_Main                       0x00FED8u
#define S1_Yad_Action                     0x00FF2Cu
#define S1_Yad_ActIndex                   0x00FF48u
#define S1_Yad_Action_Wait                0x00FF4Cu
#define S1_Yad_Action_Move                0x00FF70u
#define S1_Ani_Yad                        0x00FFA8u
#define S1_Map_Yad                        0x00FFBAu
void obj_SpinningLight(void);
void obj_Bumper(void);
void obj_BigSpikeBall(void);
void obj_Roller(void);
void obj_Yadrin(void);
void abi_ChkHitLeftRightWall(void);
/* Spring Yard Zone's boss and its blocks (obj_boss.c) */
#define S1_BossSpringYard                 0x01989Eu
#define S1_BossSpringYard_Index           0x0198ACu
#define S1_BossSpringYard_ObjData         0x0198B6u
#define S1_BossSpringYard_Main            0x0198C2u
#define S1_BossSpringYard_ShipMain        0x019940u
#define S1_BossSpringYard_ShipIndex       0x019970u
#define S1_BossSpringYard_FaceMain        0x019CD0u
#define S1_BossSpringYard_FlameMain       0x019D3Au
#define S1_BossSpringYard_SpikeMain       0x019DA6u
#define S1_BSYZ_ShipStart                 0x01997Cu
#define S1_BSYZ_ShipMove                  0x019A20u
#define S1_BSYZ_Attack                    0x019A9Cu
#define S1_BSYZ_Explode                   0x019C24u
#define S1_BSYZ_Recover                   0x019C5Cu
#define S1_BSYZ_Escape                    0x019CA2u
#define S1_BSYZ_Attack_Index              0x019AAAu
#define S1_BSYZ_Descend                   0x019AB2u
#define S1_BSYZ_Lift                      0x019AF8u
#define S1_BSYZ_LiftStop                  0x019B3Eu
#define S1_BSYZ_BreakBlock                0x019B80u
#define S1_BSYZ_FaceMain_Index            0x019CF6u
#define S1_BSYZ_Face_ChkHit               0x019D24u
#define S1_BSYZ_Face_Defeat               0x019D02u
#define S1_BSYZ_Face_Escape               0x019D06u
#define S1_BSYZ_Face_Attack               0x019D0Au
#define S1_BSYZ_FaceAttack_Index          0x019D18u
#define S1_BSYZ_Face_Attack_Other         0x019D20u
#define S1_BSYZ_Face_Attack_Lift          0x019D22u
#define S1_BossBlock                      0x019E42u
#define S1_BossBlock_Index                0x019E50u
#define S1_BossBlock_Main                 0x019E56u
#define S1_BossBlock_Action               0x019EB4u
#define S1_BossBlock_Frag                 0x019F12u
#define S1_BossBlock_FragSpeed            0x019F8Eu
#define S1_BossBlock_FragPos              0x019F9Eu
#define S1_Map_BossBlock                  0x019FAEu
void obj_BossSpringYard(void);
void obj_BossBlock(void);
/* Star Light Zone's deformation, palette cycle, level events (scroll.c, level.c, dle.c) */
#define S1_Deform_SLZ                     0x006640u
#define S1_PalCycle_SLZ                   0x001A3Eu
#define S1_Pal_SLZCyc_Lights              0x001C4Au
#define S1_DLE_SLZ                        0x007770u
#define S1_DLE_SLZx                       0x007780u
#define S1_DLE_SLZ12                      0x007786u
#define S1_DLE_SLZ3                       0x007788u
#define S1_DLE_SLZ3_Index                 0x007796u
#define S1_DLE_SLZ3_Main                  0x00779Cu
#define S1_DLE_SLZ3_Boss                  0x0077B0u
#define S1_DLE_SLZ3_End                   0x0077DCu
void abi_Deform_SLZ(void);
void abi_PalCycle_SLZ(void);
/* Star Light Zone's objects (obj_slz.c) */
#define S1_Elevator                       0x0111A6u
#define S1_Elev_Index                     0x0111D6u
#define S1_Elev_Main                      0x0111FEu
#define S1_Elev_Platform                  0x011276u
#define S1_Elev_StoodOn                   0x011286u
#define S1_Elev_Spawner                   0x0113D0u
#define S1_Elev_Var1                      0x0111DEu
#define S1_Elev_Var2                      0x0111E0u
#define S1_Elev_TypeIndex                 0x0112BEu
#define S1_Elev_Stationary                0x0112D2u
#define S1_Elev_NextOnTouch               0x0112D4u
#define S1_Elev_Rising                    0x0112E2u
#define S1_Elev_Descending                0x0112F6u
#define S1_Elev_RiseRight                 0x011308u
#define S1_Elev_DescendLeft               0x01132Au
#define S1_Elev_FromSpawner               0x01134Cu
#define S1_Map_Elev                       0x01141Cu
#define S1_CirclingPlatform               0x01142Eu
#define S1_Circ_Index                     0x01145Eu
#define S1_Circ_Main                      0x011464u
#define S1_Circ_ChkTouch                  0x011494u
#define S1_Circ_OnPlatform                0x0114A4u
#define S1_Circ_TypeIndex                 0x0114D4u
#define S1_Circ_Counterclockwise          0x0114D8u
#define S1_Circ_Clockwise                 0x011516u
#define S1_Map_Circ                       0x011556u
#define S1_Staircase                      0x011564u
#define S1_Stair_Index                    0x011594u
#define S1_Stair_Main                     0x01159Au
#define S1_Stair_Move                     0x01161Au
#define S1_Stair_Solid                    0x01162Eu
#define S1_Stair_TypeIndex                0x011676u
#define S1_Stair_Type00                   0x01167Eu
#define S1_Stair_Type01                   0x0116E4u
#define S1_Stair_Type02                   0x0116A0u
#define S1_Map_Stair                      0x011710u
#define S1_Pylon                          0x011718u
#define S1_Pyl_Index                      0x011726u
#define S1_Pyl_Main                       0x01172Au
#define S1_Pyl_Display                    0x011742u
#define S1_Map_Pylon                      0x01176Au
#define S1_Fan                            0x011BD0u
#define S1_Fan_Index                      0x011BDEu
#define S1_Fan_Main                       0x011BE2u
#define S1_Fan_Action                     0x011C06u
#define S1_Map_Fan                        0x011CE4u
#define S1_Seesaw                         0x011D10u
#define S1_See_Index                      0x011D44u
#define S1_See_Main                       0x011D50u
#define S1_See_Seesaw_Platform            0x011DBAu
#define S1_See_Seesaw_StoodOn             0x011DECu
#define S1_See_Spikeball_Setup            0x011E66u
#define S1_See_Spikeball_Action           0x011EBCu
#define S1_See_Spikeball_InAir            0x011F50u
#define S1_See_Spikeball_YOffsets         0x01200Eu
#define S1_See_DataSlope                  0x012018u
#define S1_See_DataFlat                   0x012048u
#define S1_Map_Seesaw                     0x012078u
#define S1_Map_SSawBall                   0x0120BAu
#define S1_Bomb                           0x0120CAu
#define S1_Bom_Index                      0x0120D8u
#define S1_Bom_Main                       0x0120E0u
#define S1_Bom_Action                     0x01211Cu
#define S1_Bom_Fuse                       0x012234u
#define S1_Bom_Shrapnel                   0x0122ACu
#define S1_Bom_ActIndex                   0x012138u
#define S1_Bom_Action_Waiting             0x01213Eu
#define S1_Bom_Action_Walking             0x01216Cu
#define S1_Bom_Action_WaitAndExplode      0x012192u
#define S1_Bom_ShrSpeed                   0x0122CCu
#define S1_Ani_Bomb                       0x0122DCu
#define S1_Map_Bomb                       0x0122FCu
void obj_Elevator(void);
void obj_CirclingPlatform(void);
void obj_Staircase(void);
void obj_Pylon(void);
void obj_Fan(void);
void obj_Seesaw(void);
void obj_Bomb(void);
/* Star Light Zone's boss and its spikeballs (obj_boss.c) */
#define S1_BossStarLight                  0x019068u
#define S1_BossStarLight_Index            0x019076u
#define S1_BossStarLight_ObjData          0x019080u
#define S1_BossStarLight_Main             0x01908Cu
#define S1_BossStarLight_ShipMain         0x01912Cu
#define S1_BossStarLight_ShipIndex        0x01915Cu
#define S1_BossStarLight_FaceMain         0x0193A0u
#define S1_BossStarLight_FlameMain        0x0193E4u
#define S1_BossStarLight_PipeMain         0x019454u
#define S1_BSLZ_ShipStart                 0x019168u
#define S1_BSLZ_ShipMove                  0x01920Eu
#define S1_BSLZ_MakeBall                  0x019282u
#define S1_BSLZ_Explode                   0x0192F8u
#define S1_BSLZ_Recover                   0x019330u
#define S1_BSLZ_Escape                    0x019376u
#define S1_BossSpikeball                  0x01947Eu
#define S1_BossSpikeball_Index            0x0194B4u
#define S1_BossSpikeball_Main             0x0194C0u
#define S1_BossSpikeball_Fall             0x01951Cu
#define S1_BossSpikeball_Bounce           0x019576u
#define S1_BossSpikeball_HitBoss          0x01965Au
#define S1_BossSpikeball_Explode          0x0197DAu
#define S1_BossSpikeball_MoveFrag         0x019860u
#define S1_BossSpikeball_SeesawYOffset    0x0197C8u
#define S1_BossSpikeball_BossHitbox       0x0197D2u
#define S1_BossSpikeball_BallHitbox       0x0197D6u
#define S1_BossSpikeball_FragSpeed        0x019850u
#define S1_Map_BSBall                     0x01988Eu
#define S1_Sonic_ChkRoll                  0x013A80u
void obj_BossStarLight(void);
void obj_BossSpikeball(void);
void abi_Sonic_ChkRoll(void);
/* Scrap Brain Zone's deformation, palette cycle, level events, animated art */
#define S1_Art_SbzSmoke                   0x068116u
#define S1_AniArt_SBZ                     0x01C9A2u
#define S1_Deform_SBZ                     0x0067BCu
#define S1_Deform_SBZ2                    0x0068A2u
#define S1_PalCycle_SBZ                   0x001AC0u
#define S1_Pal_SBZCycList_Act1            0x001C9Eu
#define S1_Pal_SBZCycList_Act2FZ          0x001CD6u
#define S1_Pal_SBZCyc_ConveyAct1          0x001D32u
#define S1_Pal_SBZCyc_ConveyAct2          0x001D98u
#define S1_DLE_SBZ                        0x007888u
#define S1_DLE_SBZx                       0x007898u
#define S1_DLE_SBZ1                       0x00789Eu
#define S1_DLE_SBZ2                       0x0078C2u
#define S1_DLE_SBZ2_Index                 0x0078D0u
#define S1_DLE_SBZ2_Main                  0x0078D8u
#define S1_DLE_SBZ2_Blocks                0x0078FAu
#define S1_DLE_SBZ2_Eggman                0x007918u
#define S1_DLE_SBZ2_End                   0x007936u
#define S1_DLE_SBZ2_SetBoundary           0x007940u
#define S1_DLE_FZ                         0x007948u
#define S1_DLE_FZ_Index                   0x007956u
#define S1_DLE_FZ_Main                    0x007960u
#define S1_DLE_FZ_Boss                    0x007974u
#define S1_DLE_FZ_Arena                   0x007992u
#define S1_DLE_FZ_Wait                    0x0079A0u
#define S1_DLE_FZ_End                     0x0079A2u
void abi_Deform_SBZ(void);
void abi_PalCycle_SBZ(void);
/* Scrap Brain Zone's objects (obj_scrap.c) */
#define S1_AutoDoor                       0x008FB2u
#define S1_ADoor_Index                    0x008FC0u
#define S1_ADoor_Main                     0x008FC4u
#define S1_ADoor_OpenShut                 0x008FE8u
#define S1_Ani_ADoor                      0x00904Eu
#define S1_Map_ADoor                      0x00906Au
#define S1_Conveyor                       0x015DF6u
#define S1_Conv_Index                     0x015E04u
#define S1_Conv_Main                      0x015E08u
#define S1_Conv_Action                    0x015E32u
#define S1_Flamethrower                   0x00EB6Eu
#define S1_Flame_Index                    0x00EB7Cu
#define S1_Flame_Main                     0x00EB80u
#define S1_Flame_Action                   0x00EBE4u
#define S1_Ani_Flame                      0x00EC4Au
#define S1_Map_Flame                      0x00EC82u
#define S1_Electro                        0x0168AEu
#define S1_Elec_Index                     0x0168BCu
#define S1_Elec_Main                      0x0168C0u
#define S1_Elec_Shock                     0x0168ECu
#define S1_Ani_Elec                       0x016930u
#define S1_Map_Elec                       0x016948u
#define S1_Girder                         0x016C92u
#define S1_Gird_Index                     0x016CA0u
#define S1_Gird_Main                      0x016CA4u
#define S1_Gird_Action                    0x016CDEu
#define S1_Gird_Settings                  0x016D70u
#define S1_Map_Gird                       0x016D90u
#define S1_VanishPlatform                 0x016760u
#define S1_VanP_Index                     0x01676Eu
#define S1_VanP_Main                      0x016776u
#define S1_VanP_Detect                    0x0167F4u
#define S1_VanP_StoodOn                   0x0167F4u
#define S1_VanP_Sync                      0x0167D0u
#define S1_Ani_Van                        0x01687Eu
#define S1_Map_VanP                       0x016892u
#define S1_SpinPlatform                   0x015E98u
#define S1_Spin_Index                     0x015EA6u
#define S1_Spin_Main                      0x015EACu
#define S1_Spin_Trapdoor                  0x015F2Au
#define S1_Spin_Spinner                   0x015F96u
#define S1_Ani_Spin                       0x01600Cu
#define S1_Map_Trap                       0x016048u
#define S1_Map_Spin                       0x0160A2u
#define S1_BallHog                        0x0091CAu
#define S1_Hog_Index                      0x0091D8u
#define S1_Hog_Main                       0x0091DCu
#define S1_Hog_Action                     0x00922Cu
#define S1_Ani_Hog                        0x0094C6u
#define S1_Map_Hog                        0x0094E0u
#define S1_Cannonball                     0x00929Au
#define S1_CBal_Index                     0x0092A8u
#define S1_CBal_Main                      0x0092ACu
#define S1_CBal_Bounce                    0x0092F0u
#define S1_Junction                       0x015802u
#define S1_Jun_Index                      0x015810u
#define S1_Jun_Main                       0x015818u
#define S1_Jun_Action                     0x015888u
#define S1_Jun_Display                    0x01591Cu
#define S1_Jun_Inside                     0x015920u
#define S1_Map_Jun                        0x0159FAu
#define S1_RunningDisc                    0x015C4Au
#define S1_Disc_Index                     0x015C58u
#define S1_Disc_Main                      0x015C5Cu
#define S1_Disc_Action                    0x015CCCu
#define S1_Map_Disc                       0x015DEEu
#define S1_Saws                           0x0160E4u
#define S1_Saw_Index                      0x0160F2u
#define S1_Saw_Main                       0x0160F6u
#define S1_Saw_Action                     0x016134u
#define S1_Saw_Types                      0x016170u
#define S1_Saw_Type0_PizzaStationary      0x01617Au
#define S1_Saw_Type1_PizzaLeftRight       0x01617Cu
#define S1_Saw_Type2_PizzaUpDown          0x0161CAu
#define S1_Saw_Type3_SpeedingFromLeft     0x01621Au
#define S1_Saw_Type4_SpeedingFromRight    0x01628Eu
#define S1_Map_Saw                        0x016300u
#define S1_SpinConvey                     0x0169D2u
#define S1_SpinC_Index                    0x016A2Au
#define S1_SpinC_Main                     0x016A2Eu
#define S1_SpinC_Solid                    0x016B40u
#define S1_SpinC_Data                     0x016C0Eu
#define S1_Ani_SpinConvey                 0x016BF2u
#define S1_ObjPosSBZPlatform_Index        0x06B080u
#define S1_Teleport                       0x016DD0u
#define S1_Tele_Index                     0x016E02u
#define S1_Tele_Main                      0x016E0Au
#define S1_Tele_Action                    0x016E30u
#define S1_Tele_PreBump                   0x016EC6u
#define S1_Tele_Teleporting               0x016F00u
#define S1_Tele_Data                      0x017014u
#define S1_ScrapEggman                    0x019FE2u
#define S1_SEgg_Index                     0x019FF0u
#define S1_SEgg_Main                      0x019FFCu
#define S1_SEgg_Eggman                    0x01A0A0u
#define S1_SEgg_Switch                    0x01A184u
#define S1_SEgg_ObjData                   0x019FF6u
#define S1_SEgg_EggIndex                  0x01A0BEu
#define S1_SEgg_ChkSonic                  0x01A0C6u
#define S1_SEgg_PreLeap                   0x01A0EAu
#define S1_SEgg_Leap                      0x01A106u
#define S1_SEgg_Move                      0x01A0E4u
#define S1_SEgg_SwIndex                   0x01A192u
#define S1_SEgg_SwChk                     0x01A196u
#define S1_SEgg_SwDisplay                 0x01A1ACu
#define S1_Ani_SEgg                       0x01A1B2u
#define S1_Map_SEgg                       0x01A1E4u
#define S1_FalseFloor                     0x01A310u
#define S1_FFloor_Index                   0x01A31Eu
#define S1_FFloor_Main                    0x01A32Au
#define S1_FFloor_ChkBreak                0x01A3ACu
#define S1_FFloor_Break                   0x01A3E6u
#define S1_FFloor_AllGone                 0x01A412u
#define S1_FFloor_Block                   0x01A422u
#define S1_FFloor_Frag                    0x01A430u
#define S1_FFloor_FragSpeed               0x01A4AAu
#define S1_FFloor_FragPos                 0x01A4B2u
#define S1_Map_FFloor                     0x01A4C2u
#define S1_Jun_ChgPos_xyOffset            0x0159DAu
void obj_AutoDoor(void);
void obj_Conveyor(void);
void obj_Flamethrower(void);
void obj_Electro(void);
void obj_Girder(void);
void obj_VanishPlatform(void);
void obj_SpinPlatform(void);
void obj_BallHog(void);
void obj_Cannonball(void);
void obj_Junction(void);
void obj_RunningDisc(void);
void obj_Saws(void);
void obj_SpinConvey(void);
void obj_Teleport(void);
void obj_ScrapEggman(void);
void obj_FalseFloor(void);
void s1_lcon_change_dir(uint32_t a0);
void s1_lcon_next_index(uint32_t a0);
/* The Final Zone's boss, cylinders and plasma (obj_boss.c) */
#define S1_BossFinal                      0x01A508u
#define S1_BossFinal_Index                0x01A516u
#define S1_BossFinal_Main                 0x01A57Eu
#define S1_BossFinal_Eggman               0x01A61Cu
#define S1_BossFinal_Panel                0x01AB44u
#define S1_BossFinal_Legs                 0x01AAFCu
#define S1_BossFinal_Cockpit              0x01AA7Cu
#define S1_BossFinal_EmptyShip            0x01AB62u
#define S1_BossFinal_Flame                0x01AA1Au
#define S1_BossFinal_ObjData              0x01A524u
#define S1_BossFinal_ObjData2             0x01A560u
#define S1_BossFinal_Eggman_Index         0x01A630u
#define S1_BossFinal_Eggman_Wait          0x01A640u
#define S1_BossFinal_Eggman_Crush         0x01A658u
#define S1_BossFinal_Eggman_Plasma        0x01A79Cu
#define S1_BossFinal_Eggman_Fall          0x01A7E0u
#define S1_BossFinal_Eggman_Run           0x01A82Au
#define S1_BossFinal_Eggman_Jump          0x01A8C8u
#define S1_BossFinal_Eggman_Ship          0x01A948u
#define S1_BossFinal_Eggman_Escape        0x01A98Au
#define S1_BossFinal_CylinderPairs        0x01A78Cu
#define S1_EggmanCylinder                 0x01AC04u
#define S1_EggmanCylinder_Index           0x01AC12u
#define S1_EggmanCylinder_Main            0x01AC28u
#define S1_EggmanCylinder_Action          0x01AC84u
#define S1_EggmanCylinder_Move            0x01AD34u
#define S1_EggmanCylinder_PosData         0x01AC18u
#define S1_EggmanCylinder_Move_Index      0x01AD46u
#define S1_EggmanCylinder_Bottom          0x01AD4Eu
#define S1_EggmanCylinder_Top             0x01ADBAu
#define S1_BossPlasma                     0x01AF90u
#define S1_BossPlasma_Index               0x01AF9Eu
#define S1_BossPlasma_Main                0x01AFA8u
#define S1_BossPlasma_Generator           0x01AFEAu
#define S1_BossPlasma_MakeBalls           0x01B060u
#define S1_BossPlasma_Finish              0x01B118u
#define S1_BossPlasma_Balls               0x01B138u
#define S1_BossPlasma_Index2              0x01B156u
#define S1_BossPlasma_Spread              0x01B15Cu
#define S1_BossPlasma_Drop                0x01B176u
#define S1_BossPlasma_Move                0x01B1D4u
#define S1_Map_EggCyl                     0x01AE2Cu
#define S1_Map_FZDamaged                  0x01AB90u
#define S1_Map_PLaunch                    0x01B20Cu
#define S1_Map_Plasma                     0x01B25Cu
#define S1_Ani_FZEgg                      0x01AB8Au
#define S1_Ani_PLaunch                    0x01B1F6u
#define S1_Ani_Plasma                     0x01B22Cu
void obj_BossFinal(void);
void obj_EggmanCylinder(void);
void obj_BossPlasma(void);

/* ss.c: the special stage */
#define S1_v_palss_num                    0xFFF79Au
#define S1_v_palss_time                   0xFFF79Cu
#define S1_v_palss_index                  0xFFF79Eu
#define S1_v_ssbganim                     0xFFF7A0u
#define S1_v_ss_scroll_bubbles            0xFFAA00u
#define S1_v_ss_scroll_clouds             0xFFAB00u
#define S1_SS_BGLoad                      0x0048A8u
#define S1_PalCycle_SS                    0x00496Eu
#define S1_SS_Timing_Values               0x004A48u
#define S1_SS_BG_Modes                    0x004AC8u
#define S1_Pal_SSCyc1                     0x004AD6u
#define S1_Pal_SSCyc2                     0x004B1Eu
#define S1_SS_BGAnimate                   0x004BF0u
#define S1_SS_Bubble_ScrollBlocks         0x004CC4u
#define S1_SS_Cloud_ScrollBlocks          0x004CD0u
#define S1_SS_Bubble_WobbleData           0x004CD8u
#define S1_Eni_SSBg1                      0x02D3C6u
#define S1_Eni_SSBg2                      0x02E18Au
void abi_SS_BGLoad(void);
void abi_PalCycle_SS(void);
void abi_SS_BGAnimate(void);
#define S1_v_ssangle                      0xFFF780u
#define S1_SS_ShowLayout                  0x01B904u
#define S1_SS_AnimateBlocks               0x01BA46u
#define S1_SS_Wall_Palettes_VRAM          0x01BBF0u
#define S1_SS_FindFreeAnimationSlot       0x01BC70u
#define S1_SS_ExecuteAnimationQueue       0x01BC86u
#define S1_SS_AniIndex                    0x01BCA6u
#define S1_SS_AniRingSparks               0x01BCBEu
#define S1_SS_AniRingData                 0x01BCE8u
#define S1_SS_AniBumper                   0x01BCEEu
#define S1_SS_AniBumpData                 0x01BD1Eu
#define S1_SS_Ani1Up                      0x01BD24u
#define S1_SS_Ani1UpData                  0x01BD4Eu
#define S1_SS_AniReverse                  0x01BD54u
#define S1_SS_AniRevData                  0x01BD84u
#define S1_SS_AniEmeraldSparks            0x01BD8Au
#define S1_SS_AniEmerData                 0x01BDC4u
#define S1_SS_AniGlassBlock               0x01BDCAu
#define S1_SS_AniGlassData                0x01BDF8u
#define S1_SS_LayoutIndex                 0x01BE02u
#define S1_SS_StartLoc                    0x01BE1Au
#define S1_SS_Load                        0x01BE32u
#define S1_SS_MapIndex                    0x01BEEEu
#define S1_SS_MapIndex_End                0x01C0C2u
#define S1_BuildSpr_Normal                0x00DDF0u
void abi_SS_ShowLayout(void);
void abi_SS_AnimateBlocks(void);
void abi_SS_FindFreeAnimationSlot(void);
void abi_SS_ExecuteAnimationQueue(void);
void abi_SS_Load(void);
void abi_BuildSpr_Normal(void);

/* obj_ss.c: Sonic in the special stage (object $09) */
#define S1_SonicSpecial                   0x01C13Au
#define S1_SonicSS_Index                  0x01C156u
#define S1_SonicSS_Main                   0x01C15Eu
#define S1_SonicSS_Control                0x01C19Au
#define S1_SonicSS_Modes                  0x01C1D2u
#define S1_SonicSS_ExitStage              0x01C396u
#define S1_SonicSS_ExitStage_Unused       0x01C3EAu
#define S1_DebugMode                      0x01D6E6u
#define S1_Map_Sonic                      0x021CF4u
void obj_SonicSpecial(void);
void abi_CalcAngle(void);
void abi_Sonic_Animate(void);
void abi_Sonic_LoadGfx(void);
void abi_GM_Special(void);

/* obj_ssresult.c: the special stage results (objects $7E, $7F) */
#define S1_SSResult                       0x00CE3Cu
#define S1_SSR_Index                      0x00CE4Au
#define S1_SSR_ChkPLC                     0x00CE60u
#define S1_SSR_Move                       0x00CED4u
#define S1_SSR_Wait                       0x00CF12u
#define S1_SSR_RingBonus                  0x00CF20u
#define S1_SSR_Exit                       0x00CF7Au
#define S1_SSR_Continue                   0x00CF84u
#define S1_SSR_ContAni                    0x00CFA8u
#define S1_SSR_ItemData                   0x00CFBCu
#define S1_SSRChaos                       0x00CFE4u
#define S1_SSRC_Index                     0x00CFF2u
#define S1_SSRC_PosData                   0x00CFF6u
#define S1_SSRC_Main                      0x00D002u
#define S1_SSRC_Flash                     0x00D05Au
void obj_SSResult(void);
void obj_SSRChaos(void);

/* cont.c: the continue screen */
#define S1_ContScrCounter                 0x01D104u
#define S1_ContScrItem                    0x004E4Eu
#define S1_CSI_Index                      0x004E5Cu
#define S1_CSI_Main                       0x004E64u
#define S1_CSI_Display                    0x004E94u
#define S1_CSI_MinSonXPos                 0x004E9Au
#define S1_CSI_MakeMiniSonic              0x004EB8u
#define S1_CSI_ShowMiniSonic              0x004F2Cu
#define S1_ContSonic                      0x004F68u
#define S1_CSon_Index                     0x004F7Cu
#define S1_CSon_Main                      0x004F84u
#define S1_CSon_ChkLand                   0x004FBAu
#define S1_CSon_Animate                   0x004FF2u
#define S1_CSon_RunRight                  0x00502Cu
#define S1_Ani_CSon                       0x005054u
void abi_ContScrCounter(void);
void obj_ContScrItem(void);
void obj_ContSonic(void);
void abi_GM_Continue(void);

/* the ending */
#define S1_AniArt_Ending                  0x01CA58u
#define S1_DLE_Ending                     0x0079A4u
#define S1_GM_Ending                      0x0050F2u
#define S1_End_MoveSonic                  0x00537Cu
#define S1_EndSonic                       0x0053EEu
#define S1_ESon_Index                     0x005402u
#define S1_ESon_Main                      0x005416u
#define S1_ESon_MakeEmeralds              0x00545Au
#define S1_ESon_LookUp                    0x005472u
#define S1_ESon_DeleteEmeralds            0x00548Eu
#define S1_ESon_MakeLogo                  0x0054BAu
#define S1_ESon_Animate                   0x0054D8u
#define S1_ESon_BadEnding                 0x0054E4u
#define S1_Ani_ESon                       0x005522u
#define S1_EndChaos                       0x005548u
#define S1_ECha_Index                     0x00555Cu
#define S1_ECha_Main                      0x005560u
#define S1_ECha_Move                      0x0055C8u
#define S1_EndSTH                         0x005622u
#define S1_ESth_Index                     0x005636u
#define S1_ESth_Main                      0x00563Cu
#define S1_ESth_Move                      0x005666u
#define S1_ESth_GotoCredits               0x005680u
void abi_GM_Ending(void);
void abi_End_MoveSonic(void);
void obj_EndSonic(void);
void obj_EndChaos(void);
void obj_EndSTH(void);
#define S1_Anml_EndSpeed                  0x00961Cu
#define S1_Anml_EndMap                    0x009648u
#define S1_Anml_EndVram                   0x009674u
#define S1_Anml_End_FlyLeft               0x0098DEu
#define S1_Anml_End_StayFace_Slow         0x0098FEu
#define S1_Anml_End_HopLeft               0x009938u
#define S1_Anml_End_DoubleHop             0x009954u
#define S1_Anml_End_StayFace_Fast         0x009992u
#define S1_Anml_End_HopAround             0x0099B0u
#define S1_Anml_End_DoubleFly             0x0099EEu
#define S1_EndingDemoLoad                 0x0058A6u
#define S1_EndDemo_Levels                 0x005906u
#define S1_EndDemo_LampVar                0x005916u
#define S1_TryAgainEnd                    0x00593Au
#define S1_EndEggman                      0x0059F0u
#define S1_EEgg_Index                     0x005A04u
#define S1_EEgg_Main                      0x005A0Cu
#define S1_EEgg_Animate                   0x005A5Cu
#define S1_EEgg_Juggle                    0x005A68u
#define S1_EEgg_Wait                      0x005A9Cu
#define S1_Ani_EEgg                       0x005AB0u
#define S1_TryChaos                       0x005AD0u
#define S1_TCha_Index                     0x005AE4u
#define S1_TCha_LoadEmeralds              0x005AE8u
#define S1_TCha_JuggleEmeralds            0x005B74u
void abi_GM_Credits(void);
void abi_EndingDemoLoad(void);
void obj_EndEggman(void);
void obj_TryChaos(void);

/* obj_boss.c: Green Hill's boss ($3D) and its wrecking ball ($48) */
#define S1_BossGreenHill                  0x017EACu
#define S1_BGHZ_Index                     0x017EBAu
#define S1_BGHZ_ObjData                   0x017EC2u
#define S1_BGHZ_Main                      0x017EC8u
#define S1_BGHZ_ShipMain                  0x017F36u
#define S1_BGHZ_ShipIndex                 0x017F68u
#define S1_BGHZ_ShipStart                 0x017F76u
#define S1_BGHZ_MakeBall                  0x018076u
#define S1_BGHZ_ShipMove                  0x0180C6u
#define S1_BGHZ_ChgDir                    0x018100u
#define S1_BGHZ_Explode                   0x018126u
#define S1_BGHZ_Recover                   0x018158u
#define S1_BGHZ_Escape                    0x0181A2u
#define S1_BGHZ_FaceMain                  0x0181D0u
#define S1_BGHZ_FlameMain                 0x018222u
#define S1_BossBall                       0x018290u
#define S1_GBall_Index                    0x01829Eu
#define S1_GBall_Main                     0x0182A8u
#define S1_GBall_PosData                  0x01835Eu
#define S1_GBall_Base                     0x018364u
#define S1_GBall_Base2                    0x0183C6u
#define S1_GBall_Link                     0x018414u
#define S1_GBall_Ball                     0x018430u
#define S1_GBall_Move                     0x0081F8u
void obj_BossGreenHill(void);
void obj_BossBall(void);
void abi_GBall_Move(void);
