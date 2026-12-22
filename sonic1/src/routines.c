/* routines.c - Sonic 1 routine table: 68000 addresses that have C. */
#include "sonic1.h"

void abi_RandomNumber(void);
void abi_CalcSine(void);
void abi_CalcAngle(void);
void abi_ObjectFall(void);
void abi_SpeedToPos(void);
void abi_DisplaySprite(void);
void abi_DisplaySprite2(void);
void abi_DeleteObject(void);
void abi_DeleteChild(void);
void abi_FindFreeObj(void);
void abi_FindNextFreeObj(void);
void abi_AnimateSprite(void);
void abi_ChkObjectVisible(void);
void abi_ChkPartiallyVisible(void);
void obj_HUD(void);
void abi_RememberState(void);
void obj_Chopper(void);
void obj_MotoBug(void);
void obj_Crabmeat(void);
void obj_BuzzBomber(void);
void obj_Missile(void);
void obj_Newtron(void);
void abi_QueueSound1(void);
void abi_QueueSound2(void);
void abi_QueueSound3(void);
void abi_CollectRing(void);
void obj_Rings(void);
void obj_RingLoss(void);
void abi_SolidObject(void);
void abi_SolidObject_NoRenderChk(void);
void abi_SolidObject_Heightmap(void);
void abi_Solid_ResetFloor(void);
void abi_MvSonicOnPtfm(void);
void abi_MvSonicOnPtfm2(void);
void abi_ExitPlatform(void);
void abi_ExitPlatform2(void);
void obj_Springs(void);
void obj_Spikes(void);
void obj_Monitor(void);
void abi_ExecuteObjects(void);
void abi_ReactToItem(void);
void abi_HurtSonic(void);
void abi_KillSonic(void);
void abi_Sonic_SlopeResistWalk(void);
void abi_Sonic_SlopeResistRoll(void);
void abi_Sonic_SlopeRepel(void);
void abi_Sonic_JumpAngle(void);
void abi_Sonic_ResetOnFloor(void);
void abi_Sonic_Move(void);
void abi_Sonic_WallSpeedAdjust(void);
void abi_Sonic_MoveLeft(void);
void abi_Sonic_MoveRight(void);
void abi_Sonic_RollSpeed(void);
void abi_Sonic_RollLeft(void);
void abi_Sonic_RollRight(void);
void abi_Sonic_JumpDirection(void);
void abi_Sonic_LevelBound(void);
void abi_Sonic_Roll(void);
void abi_Sonic_JumpHeight(void);
void abi_Sonic_Floor(void);
void abi_Sonic_Hurt(void);
void abi_Sonic_HurtStop(void);
void abi_Sonic_Death(void);
void abi_Sonic_HandleDeath(void);
void abi_Sonic_ResetLevel(void);
void abi_Sonic_RecordPosition(void);
void abi_Sonic_Animate(void);
void abi_Sonic_LoadGfx(void);
void abi_Sonic_Loops(void);
void abi_Sonic_Water(void);
void abi_SonicPlayer(void);
void abi_Sonic_Main(void);
void abi_Sonic_Control(void);
void abi_Sonic_Display(void);
void abi_Sonic_MdNormal(void);
void abi_Sonic_MdJump(void);
void abi_Sonic_MdRoll(void);
void abi_Sonic_MdJump2(void);
void abi_ObjPosLoad(void);
void obj_PowerUp(void);
void abi_Plat_NoCheck(void);
void abi_Sonic_CalcRoomAhead(void);
void abi_Sonic_CalcHeadroom(void);
void abi_Sonic_FindFloor(void);
void abi_Sonic_FindFloor_Quick_UsePos(void);
void abi_Sonic_FindFloor_Quick(void);
void abi_Sonic_FindWallRight(void);
void abi_Sonic_FindWallRight_Quick_UsePos(void);
void abi_Sonic_FindWallRight_Quick(void);
void abi_ObjHitWallRight(void);
void abi_Sonic_FindCeiling(void);
void abi_Sonic_FindCeiling_Quick_UsePos(void);
void abi_Sonic_FindCeiling_Quick(void);
void abi_ObjHitCeiling(void);
void abi_Sonic_FindWallLeft(void);
void abi_Sonic_FindWallLeft_Quick_UsePos(void);
void abi_Sonic_FindWallLeft_Quick(void);
void abi_ObjHitWallLeft(void);
void abi_Sonic_AnglePos(void);
void abi_Sonic_Angle(void);
void abi_Sonic_WalkVertR(void);
void abi_Sonic_WalkCeiling(void);
void abi_Sonic_WalkVertL(void);
void abi_FindFloor2(void);
void abi_FindWall2(void);

static const nmd_routine routines[] = {
    { S1_RandomNumber, abi_RandomNumber, "RandomNumber" },
    { S1_CalcSine,     abi_CalcSine,     "CalcSine"     },
    { S1_CalcAngle,    abi_CalcAngle,    "CalcAngle"    },
    { S1_ObjectFall,      abi_ObjectFall,      "ObjectFall"      },
    { S1_SpeedToPos,      abi_SpeedToPos,      "SpeedToPos"      },
    { S1_DisplaySprite,   abi_DisplaySprite,   "DisplaySprite"   },
    { S1_DisplaySprite2,  abi_DisplaySprite2,  "DisplaySprite2"  },
    { S1_DeleteObject,    abi_DeleteObject,    "DeleteObject"    },
    { S1_DeleteChild,     abi_DeleteChild,     "DeleteChild"     },
    { S1_FindFreeObj,     abi_FindFreeObj,     "FindFreeObj"     },
    { S1_FindNextFreeObj, abi_FindNextFreeObj, "FindNextFreeObj" },
    { S1_AnimateSprite,       abi_AnimateSprite,       "AnimateSprite"       },
    { S1_ChkObjectVisible,    abi_ChkObjectVisible,    "ChkObjectVisible"    },
    { S1_ChkPartiallyVisible, abi_ChkPartiallyVisible, "ChkPartiallyVisible" },
    { S1_RememberState, abi_RememberState, "RememberState" },
    { S1_HUD,     obj_HUD,     "HUD (object $21)"     },
    { S1_Chopper, obj_Chopper, "Chopper (object $2B)" },
    { S1_MotoBug, obj_MotoBug, "Moto Bug (object $40)" },
    { S1_Crabmeat, obj_Crabmeat, "Crabmeat (object $1F)" },
    { S1_BuzzBomber, obj_BuzzBomber, "Buzz Bomber (object $22)" },
    { S1_Missile,    obj_Missile,    "Missile (object $23)" },
    { S1_Newtron,    obj_Newtron,    "Newtron (object $42)" },
    { S1_QueueSound1, abi_QueueSound1, "QueueSound1" },
    { S1_QueueSound2, abi_QueueSound2, "QueueSound2" },
    { S1_QueueSound3, abi_QueueSound3, "QueueSound3" },
    { S1_CollectRing, abi_CollectRing, "CollectRing" },
    { S1_Rings,       obj_Rings,       "Rings (object $25)" },
    { S1_RingLoss,    obj_RingLoss,    "RingLoss (object $37)" },
    { S1_SolidObject,             abi_SolidObject,             "SolidObject"             },
    { S1_SolidObject_NoRenderChk, abi_SolidObject_NoRenderChk, "SolidObject_NoRenderChk" },
    { S1_SolidObject_Heightmap,   abi_SolidObject_Heightmap,   "SolidObject_Heightmap"   },
    { S1_Solid_ResetFloor,        abi_Solid_ResetFloor,        "Solid_ResetFloor"        },
    { S1_MvSonicOnPtfm,           abi_MvSonicOnPtfm,           "MvSonicOnPtfm"           },
    { S1_MvSonicOnPtfm2,          abi_MvSonicOnPtfm2,          "MvSonicOnPtfm2"          },
    { S1_ExitPlatform,            abi_ExitPlatform,            "ExitPlatform"            },
    { S1_ExitPlatform2,           abi_ExitPlatform2,           "ExitPlatform2"           },
    { S1_Springs, obj_Springs, "Springs (object $41)" },
    { S1_Spikes,  obj_Spikes,  "Spikes (object $36)" },
    { S1_Monitor, obj_Monitor, "Monitor (object $26)" },
    { S1_ExecuteObjects, abi_ExecuteObjects, "ExecuteObjects" },
    { S1_ReactToItem,    abi_ReactToItem,    "ReactToItem"    },
    { S1_HurtSonic,      abi_HurtSonic,      "HurtSonic"      },
    { S1_KillSonic,      abi_KillSonic,      "KillSonic"      },
    { S1_Sonic_SlopeResistWalk, abi_Sonic_SlopeResistWalk, "Sonic_SlopeResistWalk" },
    { S1_Sonic_SlopeResistRoll, abi_Sonic_SlopeResistRoll, "Sonic_SlopeResistRoll" },
    { S1_Sonic_SlopeRepel, abi_Sonic_SlopeRepel, "Sonic_SlopeRepel" },
    { S1_Sonic_JumpAngle, abi_Sonic_JumpAngle, "Sonic_JumpAngle" },
    { S1_Sonic_ResetOnFloor, abi_Sonic_ResetOnFloor, "Sonic_ResetOnFloor" },
    { S1_Sonic_Move, abi_Sonic_Move, "Sonic_Move" },
    { S1_Sonic_WallSpeedAdjust, abi_Sonic_WallSpeedAdjust, "Sonic_WallSpeedAdjust" },
    { S1_Sonic_MoveLeft, abi_Sonic_MoveLeft, "Sonic_MoveLeft" },
    { S1_Sonic_MoveRight, abi_Sonic_MoveRight, "Sonic_MoveRight" },
    { S1_Sonic_RollSpeed, abi_Sonic_RollSpeed, "Sonic_RollSpeed" },
    { S1_Sonic_RollLeft, abi_Sonic_RollLeft, "Sonic_RollLeft" },
    { S1_Sonic_RollRight, abi_Sonic_RollRight, "Sonic_RollRight" },
    { S1_Sonic_JumpDirection, abi_Sonic_JumpDirection, "Sonic_JumpDirection" },
    { S1_Sonic_LevelBound, abi_Sonic_LevelBound, "Sonic_LevelBound" },
    { S1_Sonic_Roll, abi_Sonic_Roll, "Sonic_Roll" },
    { S1_Sonic_JumpHeight, abi_Sonic_JumpHeight, "Sonic_JumpHeight" },
    { S1_Sonic_Floor, abi_Sonic_Floor, "Sonic_Floor" },
    { S1_Sonic_Hurt, abi_Sonic_Hurt, "Sonic_Hurt" },
    { S1_Sonic_HurtStop, abi_Sonic_HurtStop, "Sonic_HurtStop" },
    { S1_Sonic_Death, abi_Sonic_Death, "Sonic_Death" },
    { S1_Sonic_HandleDeath, abi_Sonic_HandleDeath, "Sonic_HandleDeath" },
    { S1_Sonic_ResetLevel, abi_Sonic_ResetLevel, "Sonic_ResetLevel" },
    { S1_Sonic_RecordPosition, abi_Sonic_RecordPosition, "Sonic_RecordPosition" },
    { S1_Sonic_Animate, abi_Sonic_Animate, "Sonic_Animate" },
    { S1_Sonic_LoadGfx, abi_Sonic_LoadGfx, "Sonic_LoadGfx" },
    { S1_Sonic_Loops, abi_Sonic_Loops, "Sonic_Loops" },
    { S1_Sonic_Water, abi_Sonic_Water, "Sonic_Water" },
    { S1_SonicPlayer, abi_SonicPlayer, "SonicPlayer" },
    { S1_Sonic_Main, abi_Sonic_Main, "Sonic_Main" },
    { S1_Sonic_Control, abi_Sonic_Control, "Sonic_Control" },
    { S1_Sonic_Display, abi_Sonic_Display, "Sonic_Display" },
    { S1_Sonic_MdNormal, abi_Sonic_MdNormal, "Sonic_MdNormal" },
    { S1_Sonic_MdJump, abi_Sonic_MdJump, "Sonic_MdJump" },
    { S1_Sonic_MdRoll, abi_Sonic_MdRoll, "Sonic_MdRoll" },
    { S1_Sonic_MdJump2, abi_Sonic_MdJump2, "Sonic_MdJump2" },
    { S1_ObjPosLoad,     abi_ObjPosLoad,     "ObjPosLoad"     },
    { S1_PowerUp, obj_PowerUp, "PowerUp (object $2E)" },
    { S1_Plat_NoCheck, abi_Plat_NoCheck, "Plat_NoCheck" },
    { S1_Sonic_CalcRoomAhead, abi_Sonic_CalcRoomAhead, "Sonic_CalcRoomAhead" },
    { S1_Sonic_CalcHeadroom, abi_Sonic_CalcHeadroom, "Sonic_CalcHeadroom" },
    { S1_Sonic_FindFloor, abi_Sonic_FindFloor, "Sonic_FindFloor" },
    { S1_Sonic_FindFloor_Quick_UsePos, abi_Sonic_FindFloor_Quick_UsePos, "Sonic_FindFloor_Quick_UsePos" },
    { S1_Sonic_FindFloor_Quick, abi_Sonic_FindFloor_Quick, "Sonic_FindFloor_Quick" },
    { S1_Sonic_FindWallRight, abi_Sonic_FindWallRight, "Sonic_FindWallRight" },
    { S1_Sonic_FindWallRight_Quick_UsePos, abi_Sonic_FindWallRight_Quick_UsePos, "Sonic_FindWallRight_Quick_UsePos" },
    { S1_Sonic_FindWallRight_Quick, abi_Sonic_FindWallRight_Quick, "Sonic_FindWallRight_Quick" },
    { S1_ObjHitWallRight, abi_ObjHitWallRight, "ObjHitWallRight" },
    { S1_Sonic_FindCeiling, abi_Sonic_FindCeiling, "Sonic_FindCeiling" },
    { S1_Sonic_FindCeiling_Quick_UsePos, abi_Sonic_FindCeiling_Quick_UsePos, "Sonic_FindCeiling_Quick_UsePos" },
    { S1_Sonic_FindCeiling_Quick, abi_Sonic_FindCeiling_Quick, "Sonic_FindCeiling_Quick" },
    { S1_ObjHitCeiling, abi_ObjHitCeiling, "ObjHitCeiling" },
    { S1_Sonic_FindWallLeft, abi_Sonic_FindWallLeft, "Sonic_FindWallLeft" },
    { S1_Sonic_FindWallLeft_Quick_UsePos, abi_Sonic_FindWallLeft_Quick_UsePos, "Sonic_FindWallLeft_Quick_UsePos" },
    { S1_Sonic_FindWallLeft_Quick, abi_Sonic_FindWallLeft_Quick, "Sonic_FindWallLeft_Quick" },
    { S1_ObjHitWallLeft, abi_ObjHitWallLeft, "ObjHitWallLeft" },
    { S1_Sonic_AnglePos, abi_Sonic_AnglePos, "Sonic_AnglePos" },
    { S1_Sonic_Angle, abi_Sonic_Angle, "Sonic_Angle" },
    { S1_Sonic_WalkVertR, abi_Sonic_WalkVertR, "Sonic_WalkVertR" },
    { S1_Sonic_WalkCeiling, abi_Sonic_WalkCeiling, "Sonic_WalkCeiling" },
    { S1_Sonic_WalkVertL, abi_Sonic_WalkVertL, "Sonic_WalkVertL" },
    { S1_FindNearestTile, abi_FindNearestTile, "FindNearestTile" },
    { S1_FindFloor,       abi_FindFloor,       "FindFloor"       },
    { S1_FindFloor2,      abi_FindFloor2,      "FindFloor2"      },
    { S1_FindWall,        abi_FindWall,        "FindWall"        },
    { S1_FindWall2,       abi_FindWall2,       "FindWall2"       },
    { S1_ObjFloorDist,    abi_ObjFloorDist,    "ObjFloorDist"    },
    { S1_ObjFloorDist2,   abi_ObjFloorDist2,   "ObjFloorDist2"   },
    { S1_OscillateNumDo,  abi_OscillateNumDo,  "OscillateNumDo"  },
    { S1_SynchroAnimate,  abi_SynchroAnimate,  "SynchroAnimate"  },
    { S1_SignpostArtLoad, abi_SignpostArtLoad, "SignpostArtLoad" },
    { S1_PaletteCycle,    abi_PaletteCycle,    "PaletteCycle"    },
    { S1_PalCycle_Title,  abi_PalCycle_Title,  "PalCycle_Title"  },
    { S1_PalCycle_GHZ,    abi_PalCycle_GHZ,    "PalCycle_GHZ"    },
    { S1_BuildSprites,      abi_BuildSprites,      "BuildSprites"      },
    { S1_DeformLayers,      abi_DeformLayers,      "DeformLayers"      },
    { S1_Deform_GHZ,        abi_Deform_GHZ,        "Deform_GHZ"        },
    { S1_ScrollHoriz,       abi_ScrollHoriz,       "ScrollHoriz"       },
    { S1_ScrollVertical,    abi_ScrollVertical,    "ScrollVertical"    },
    { S1_BGScroll_Block1,   abi_BGScroll_Block1,   "BGScroll_Block1"   },
    { S1_BGScroll_Block2,   abi_BGScroll_Block2,   "BGScroll_Block2"   },
    { S1_BGScroll_Block3,   abi_BGScroll_Block3,   "BGScroll_Block3"   },
    { S1_HUD_Update,        abi_HUD_Update,        "HUD_Update"        },
    { S1_Hud_Base,          abi_Hud_Base,          "Hud_Base"          },
    { S1_Bridge,            obj_Bridge,            "Bridge (object $11)" },
    { S1_PlatformObject,    abi_PlatformObject,    "PlatformObject"    },
    { S1_SlopeObject,       abi_SlopeObject,       "SlopeObject"       },
    { S1_PlatformObject_CustomHeight, abi_PlatformObject_CustomHeight, "PlatformObject_CustomHeight" },
    { S1_LoadTilesAsYouMove, abi_LoadTilesAsYouMove, "LoadTilesAsYouMove" },
    { S1_LoadTilesAsYouMove_BGOnly, abi_LoadTilesAsYouMove_BGOnly, "LoadTilesAsYouMove_BGOnly" },
    { S1_VBlank,            abi_VBlank,            "VBlank"            },
    { S1_VBlank_UpdateScreen, abi_VBlank_UpdateScreen, "VBlank_UpdateScreen" },
    { S1_Level_MainLoop,    abi_Level_MainLoop,    "Level_MainLoop"    },
    { S1_Level_MainLoop_Resume, abi_Level_MainLoop_Resume, "Level_MainLoop (savestate resume)" },
    { S1_PauseGame,         abi_PauseGame,         "PauseGame"         },
    { S1_WaitForVBlank,     abi_WaitForVBlank,     "WaitForVBlank"     },
    { S1_MoveSonicInDemo,   abi_MoveSonicInDemo,   "MoveSonicInDemo"   },
    { S1_NemDec,            abi_NemDec,            "NemDec"            },
    { S1_KosDec,            abi_KosDec,            "KosDec"            },
    { S1_EniDec,            abi_EniDec,            "EniDec"            },
    { S1_AddPLC,            abi_AddPLC,            "AddPLC"            },
    { S1_NewPLC,            abi_NewPLC,            "NewPLC"            },
    { S1_ClearPLC,          abi_ClearPLC,          "ClearPLC"          },
    { S1_RunPLC,            abi_RunPLC,            "RunPLC"            },
    { S1_ProcessPLC_9Tiles, abi_ProcessPLC_Frame, "ProcessPLC_9Tiles" },
    { S1_ProcessPLC_3Tiles, abi_ProcessPLC_3Tiles, "ProcessPLC_3Tiles" },
    { S1_QuickPLC,          abi_QuickPLC,          "QuickPLC"          },
    { S1_LoadTilesFromStart, abi_LoadTilesFromStart, "LoadTilesFromStart" },
    { S1_DrawChunks,        abi_DrawChunks,        "DrawChunks"        },
    { S1_LevelSizeLoad, abi_LevelSizeLoad, "LevelSizeLoad" },
    { S1_LevelLayoutLoad, abi_LevelLayoutLoad, "LevelLayoutLoad" },
    { S1_LevelDataLoad, abi_LevelDataLoad, "LevelDataLoad" },
    { S1_ColIndexLoad, abi_ColIndexLoad, "ColIndexLoad" },
    { S1_ClearScreen, abi_ClearScreen, "ClearScreen" },
    { S1_PalLoad_Fade, abi_PalLoad_Fade, "PalLoad_Fade" },
    { S1_PalLoad, abi_PalLoad, "PalLoad" },
    { S1_PalLoad_Fade_Water, abi_PalLoad_Fade_Water, "PalLoad_Fade_Water" },
    { S1_PalLoad_Water, abi_PalLoad_Water, "PalLoad_Water" },
    { S1_PaletteFadeIn, abi_PaletteFadeIn, "PaletteFadeIn" },
    { S1_PalFadeIn_Alt, abi_PalFadeIn_Alt, "PalFadeIn_Alt" },
    { S1_FadeIn_FromBlack, abi_FadeIn_FromBlack, "FadeIn_FromBlack" },
    { S1_PaletteFadeOut, abi_PaletteFadeOut, "PaletteFadeOut" },
    { S1_PaletteWhiteIn, abi_PaletteWhiteIn, "PaletteWhiteIn" },
    { S1_PalWhiteIn_Alt, abi_PalWhiteIn_Alt, "PalWhiteIn_Alt" },
    { S1_PaletteWhiteOut, abi_PaletteWhiteOut, "PaletteWhiteOut" },
    { S1_FadeOut_ToBlack, abi_FadeOut_ToBlack, "FadeOut_ToBlack" },
    { S1_WhiteIn_FromWhite, abi_WhiteIn_FromWhite, "WhiteIn_FromWhite" },
    { S1_WhiteOut_ToWhite, abi_WhiteOut_ToWhite, "WhiteOut_ToWhite" },
    { S1_TitleCard,         obj_TitleCard,         "TitleCard (object $34)" },
    { S1_GM_Level,          abi_GM_Level,          "GM_Level"          },
    { S1_OscillateNumInit,  abi_OscillateNumInit,  "OscillateNumInit"  },
    { S1_ConvertCollisionArray, abi_ConvertCollisionArray, "ConvertCollisionArray" },
    { S1_GM_Sega, abi_GM_Sega, "GM_Sega" },
    { S1_PalCycle_Sega, abi_PalCycle_Sega, "PalCycle_Sega" },
    { S1_TilemapToVRAM, abi_TilemapToVRAM, "TilemapToVRAM" },
    { S1_DACDriverLoad, abi_DACDriverLoad, "DACDriverLoad" },
    { S1_GM_Title, abi_GM_Title, "GM_Title" },
    { S1_LevSelControls, abi_LevSelControls, "LevSelControls" },
    { S1_LevSelTextLoad, abi_LevSelTextLoad, "LevSelTextLoad" },
    { S1_TitleSonic, obj_TitleSonic, "TitleSonic (object $0E)" },
    { S1_PSBTM, obj_PSBTM, "PSBTM (object $0F)" },
    { S1_CreditsText, obj_CreditsText, "CreditsText (object $8A)" },
    { S1_ExplosionItem, obj_ExplosionItem, "ExplosionItem (object $27)" },
    { S1_Explosion, obj_Explosion, "Explosion (object $3F)" },
    { S1_Animals, obj_Animals, "Animals (object $28)" },
    { S1_Points, obj_Points, "Points (object $29)" },
    { S1_Scenery, obj_Scenery, "Scenery (object $1C)" },
    { S1_PurpleRock, obj_PurpleRock, "PurpleRock (object $3B)" },
    { S1_WaterSound, obj_WaterSound, "WaterSound (object $49)" },
    { S1_EdgeWalls, obj_EdgeWalls, "EdgeWalls (object $44)" },
    { S1_BasicPlatform, obj_BasicPlatform, "BasicPlatform (object $18)" },
    { S1_CollapseLedge, obj_CollapseLedge, "CollapseLedge (object $1A)" },
    { S1_Lamppost, obj_Lamppost, "Lamppost (object $79)" },
    { S1_Lamp_LoadInfo, abi_Lamp_LoadInfo, "Lamp_LoadInfo" },
    { S1_ShieldItem, obj_ShieldItem, "ShieldItem (object $38)" },
    { S1_AnimateLevelGfx, abi_AnimateLevelGfx, "AnimateLevelGfx" },
    { S1_Signpost, obj_Signpost, "Signpost (object $0D)" },
    { S1_GotThroughAct, abi_GotThroughAct, "GotThroughAct" },
    { S1_GotThroughCard, obj_GotThroughCard, "GotThroughCard (object $3A)" },
    { S1_SwingingPlatform, obj_SwingingPlatform, "SwingingPlatform (object $15)" },
    { S1_GiantRing, obj_GiantRing, "GiantRing (object $4B)" },
    { S1_RingFlash, obj_RingFlash, "RingFlash (object $7C)" },
    { S1_HiddenBonus, obj_HiddenBonus, "HiddenBonus (object $7D)" },
    { S1_SmashWall, obj_SmashWall, "SmashWall (object $3C)" },
    { S1_SmashObject, abi_SmashObject, "SmashObject" },
    { S1_AddPoints, abi_AddPoints, "AddPoints" },
    { S1_DynamicLevelEvents, abi_DynamicLevelEvents, "DynamicLevelEvents" },
    { S1_LZWaterFeatures, abi_LZWaterFeatures, "LZWaterFeatures" },
    { S1_HBlank, abi_HBlank, "HBlank" },
    { S1_PalCycle_LZ, abi_PalCycle_LZ, "PalCycle_LZ" },
    { S1_Deform_LZ, abi_Deform_LZ, "Deform_LZ" },
    { S1_BGScroll_XY, abi_BGScroll_XY, "BGScroll_XY" },
    { S1_BGScroll_YRelative, abi_BGScroll_YRelative, "BGScroll_YRelative" },
    { S1_ResumeMusic, abi_ResumeMusic, "ResumeMusic" },
    { S1_DrownCount, obj_DrownCount, "DrownCount (object $0A)" },
    { S1_Bubble, obj_Bubble, "Bubble (object $64)" },
    { S1_WaterSurface, obj_WaterSurface, "WaterSurface (object $1B)" },
    { S1_Splash, obj_Splash, "Splash (object $08)" },
    { S1_Waterfall, obj_Waterfall, "Waterfall (object $65)" },
    { S1_Jaws, obj_Jaws, "Jaws (object $2C)" },
    { S1_Harpoon, obj_Harpoon, "Harpoon (object $16)" },
    { S1_FlapDoor, obj_FlapDoor, "FlapDoor (object $0C)" },
    { S1_Invisibarrier, obj_Invisibarrier, "Invisibarrier (object $71)" },
    { S1_Pole, obj_Pole, "Pole (object $0B)" },
    { S1_Burrobot, obj_Burrobot, "Burrobot (object $2D)" },
    { S1_Gargoyle, obj_Gargoyle, "Gargoyle (object $62)" },
    { S1_Button, obj_Button, "Button (object $32)" },
    { S1_Orbinaut, obj_Orbinaut, "Orbinaut (object $60)" },
    { S1_LabyrinthBlock, obj_LabyrinthBlock, "LabyrinthBlock (object $61)" },
    { S1_SpikeBall, obj_SpikeBall, "SpikeBall (object $57)" },
    { S1_MovingBlock, obj_MovingBlock, "MovingBlock (object $52)" },
    { S1_LabyrinthConvey, obj_LabyrinthConvey, "LabyrinthConvey (object $63)" },
    { S1_FloatingBlock, obj_FloatingBlock, "FloatingBlock (object $56)" },
    { S1_ScrapStomp, obj_ScrapStomp, "ScrapStomp (object $6B)" },
    { S1_Prison, obj_Prison, "Prison (object $3E)" },
    { S1_BossDefeated, abi_BossDefeated, "BossDefeated" },
    { S1_BossMove, abi_BossMove, "BossMove" },
    { S1_BossLabyrinth, obj_BossLabyrinth, "BossLabyrinth (object $77)" },
    { S1_Deform_MZ, abi_Deform_MZ, "Deform_MZ" },
    { S1_BGScroll_YAbsolute, abi_BGScroll_YAbsolute, "BGScroll_YAbsolute" },
    { S1_BGScroll_X, abi_BGScroll_X, "BGScroll_X" },
    { S1_LavaTag, obj_LavaTag, "LavaTag (object $54)" },
    { S1_MarbleBrick, obj_MarbleBrick, "MarbleBrick (object $46)" },
    { S1_SmashBlock, obj_SmashBlock, "SmashBlock (object $51)" },
    { S1_LavaWall, obj_LavaWall, "LavaWall (object $4E)" },
    { S1_Basaran, obj_Basaran, "Basaran (object $55)" },
    { S1_LavaMaker, obj_LavaMaker, "LavaMaker (object $13)" },
    { S1_LavaBall, obj_LavaBall, "LavaBall (object $14)" },
    { S1_GlassBlock, obj_GlassBlock, "GlassBlock (object $30)" },
    { S1_GeyserMaker, obj_GeyserMaker, "GeyserMaker (object $4C)" },
    { S1_LavaGeyser, obj_LavaGeyser, "LavaGeyser (object $4D)" },
    { S1_ChainStomp, obj_ChainStomp, "ChainStomp (object $31)" },
    { S1_CollapseFloor, obj_CollapseFloor, "CollapseFloor (object $53)" },
    { S1_LargeGrass, obj_LargeGrass, "LargeGrass (object $2F)" },
    { S1_GrassFire, obj_GrassFire, "GrassFire (object $35)" },
    { S1_PushBlock, obj_PushBlock, "PushBlock (object $33)" },
    { S1_Caterkiller, obj_Caterkiller, "Caterkiller (object $78)" },
    { S1_GameOverCard, obj_GameOverCard, "GameOverCard (object $39)" },
    { S1_BossMarble, obj_BossMarble, "BossMarble (object $73)" },
    { S1_BossFire, obj_BossFire, "BossFire (object $74)" },
    { S1_Solid_ChkCollision, abi_Solid_ChkCollision, "Solid_ChkCollision" },
    { S1_SlopeObject_AssumeStoodOn, abi_SlopeObject_AssumeStoodOn, "SlopeObject_AssumeStoodOn" },
    { S1_Deform_SYZ, abi_Deform_SYZ, "Deform_SYZ" },
    { S1_BGScroll_Y, abi_BGScroll_Y, "BGScroll_Y" },
    { S1_PalCycle_SYZ, abi_PalCycle_SYZ, "PalCycle_SYZ" },
    { S1_SpinningLight, obj_SpinningLight, "SpinningLight (object $12)" },
    { S1_Bumper, obj_Bumper, "Bumper (object $47)" },
    { S1_BigSpikeBall, obj_BigSpikeBall, "BigSpikeBall (object $58)" },
    { S1_Roller, obj_Roller, "Roller (object $43)" },
    { S1_Yadrin, obj_Yadrin, "Yadrin (object $50)" },
    { S1_ChkHitLeftRightWall, abi_ChkHitLeftRightWall, "ChkHitLeftRightWall" },
    { S1_BossSpringYard, obj_BossSpringYard, "BossSpringYard (object $75)" },
    { S1_BossBlock, obj_BossBlock, "BossBlock (object $76)" },
    { S1_Deform_SLZ, abi_Deform_SLZ, "Deform_SLZ" },
    { S1_PalCycle_SLZ, abi_PalCycle_SLZ, "PalCycle_SLZ" },
    { S1_Elevator, obj_Elevator, "Elevator (object $59)" },
    { S1_CirclingPlatform, obj_CirclingPlatform, "CirclingPlatform (object $5A)" },
    { S1_Staircase, obj_Staircase, "Staircase (object $5B)" },
    { S1_Pylon, obj_Pylon, "Pylon (object $5C)" },
    { S1_Fan, obj_Fan, "Fan (object $5D)" },
    { S1_Seesaw, obj_Seesaw, "Seesaw (object $5E)" },
    { S1_Bomb, obj_Bomb, "Bomb (object $5F)" },
    { S1_BossStarLight, obj_BossStarLight, "BossStarLight (object $7A)" },
    { S1_BossSpikeball, obj_BossSpikeball, "BossSpikeball (object $7B)" },
    { S1_Sonic_ChkRoll, abi_Sonic_ChkRoll, "Sonic_ChkRoll" },
    { S1_Deform_SBZ, abi_Deform_SBZ, "Deform_SBZ" },
    { S1_PalCycle_SBZ, abi_PalCycle_SBZ, "PalCycle_SBZ" },
    { S1_AutoDoor, obj_AutoDoor, "AutoDoor (object $2A)" },
    { S1_Conveyor, obj_Conveyor, "Conveyor (object $68)" },
    { S1_Flamethrower, obj_Flamethrower, "Flamethrower (object $6D)" },
    { S1_Electro, obj_Electro, "Electro (object $6E)" },
    { S1_Girder, obj_Girder, "Girder (object $70)" },
    { S1_VanishPlatform, obj_VanishPlatform, "VanishPlatform (object $6C)" },
    { S1_SpinPlatform, obj_SpinPlatform, "SpinPlatform (object $69)" },
    { S1_BallHog, obj_BallHog, "BallHog (object $1E)" },
    { S1_Cannonball, obj_Cannonball, "Cannonball (object $20)" },
    { S1_Junction, obj_Junction, "Junction (object $66)" },
    { S1_RunningDisc, obj_RunningDisc, "RunningDisc (object $67)" },
    { S1_Saws, obj_Saws, "Saws (object $6A)" },
    { S1_SpinConvey, obj_SpinConvey, "SpinConvey (object $6F)" },
    { S1_Teleport, obj_Teleport, "Teleport (object $72)" },
    { S1_ScrapEggman, obj_ScrapEggman, "ScrapEggman (object $82)" },
    { S1_FalseFloor, obj_FalseFloor, "FalseFloor (object $83)" },
    { S1_BossFinal, obj_BossFinal, "BossFinal (object $85)" },
    { S1_EggmanCylinder, obj_EggmanCylinder, "EggmanCylinder (object $84)" },
    { S1_BossPlasma, obj_BossPlasma, "BossPlasma (object $86)" },
    { S1_EntryPoint, abi_EntryPoint, "EntryPoint (reset)" },
    { S1_MainGameLoop, abi_MainGameLoop, "MainGameLoop" },
    { S1_JoypadInit, abi_JoypadInit, "JoypadInit" },
    { S1_VDPSetupGame, abi_VDPSetupGame, "VDPSetupGame" },
    { S1_FMSilenceAll, abi_FMSilenceAll, "FMSilenceAll" },
    { S1_FMNoteOn, abi_FMNoteOn, "FMNoteOn" },
    { S1_FMNoteOff, abi_FMNoteOff, "FMNoteOff" },
    { S1_SendFMNoteOff, abi_SendFMNoteOff, "SendFMNoteOff" },
    { S1_WriteFMIorIIMain, abi_WriteFMIorIIMain, "WriteFMIorIIMain" },
    { S1_WriteFMIorII, abi_WriteFMIorII, "WriteFMIorII" },
    { S1_WriteFMI, abi_WriteFMI, "WriteFMI" },
    { S1_WriteFMII, abi_WriteFMII, "WriteFMII" },
    { S1_SetPSGVolume, abi_SetPSGVolume, "SetPSGVolume" },
    { S1_PSGSendVolume, abi_PSGSendVolume, "PSGSendVolume" },
    { S1_VolEnvHold, abi_VolEnvHold, "VolEnvHold" },
    { S1_PSGNoteOff, abi_PSGNoteOff, "PSGNoteOff" },
    { S1_SendPSGNoteOff, abi_SendPSGNoteOff, "SendPSGNoteOff" },
    { S1_PSGSilenceAll, abi_PSGSilenceAll, "PSGSilenceAll" },
    { S1_UpdateMusic, abi_UpdateMusic, "UpdateMusic" },
    { S1_SetVoice, abi_SetVoice, "SetVoice" },
    { S1_SendVoiceTL, abi_SendVoiceTL, "SendVoiceTL" },
    { S1_TempoWait, abi_TempoWait, "TempoWait" },
    { S1_SpeedUpMusic, abi_SpeedUpMusic, "SpeedUpMusic" },
    { S1_SlowDownMusic, abi_SlowDownMusic, "SlowDownMusic" },
    { S1_CycleSoundQueue, abi_CycleSoundQueue, "CycleSoundQueue" },
    { S1_StopAllSound, abi_StopAllSound, "StopAllSound" },
    { S1_InitMusicPlayback, abi_InitMusicPlayback, "InitMusicPlayback" },
    { S1_PauseMusic, abi_PauseMusic, "PauseMusic" },
    { S1_Sound_PlaySFX, abi_Sound_PlaySFX, "Sound_PlaySFX" },
    { S1_Sound_PlaySpecial, abi_Sound_PlaySpecial, "Sound_PlaySpecial" },
    { S1_StopSFX, abi_StopSFX, "StopSFX" },
    { S1_StopSpecialSFX, abi_StopSpecialSFX, "StopSpecialSFX" },
    { S1_FadeOutMusic, abi_FadeOutMusic, "FadeOutMusic" },
    { S1_DoFadeOut, abi_DoFadeOut, "DoFadeOut" },
    { S1_DoFadeIn, abi_DoFadeIn, "DoFadeIn" },
    { S1_GM_Special, abi_GM_Special, "GM_Special" },
    { S1_SS_BGLoad, abi_SS_BGLoad, "SS_BGLoad" },
    { S1_PalCycle_SS, abi_PalCycle_SS, "PalCycle_SS" },
    { S1_SS_BGAnimate, abi_SS_BGAnimate, "SS_BGAnimate" },
    { S1_SS_ShowLayout, abi_SS_ShowLayout, "SS_ShowLayout" },
    { S1_SS_AnimateBlocks, abi_SS_AnimateBlocks, "SS_AnimateBlocks" },
    { S1_SS_FindFreeAnimationSlot, abi_SS_FindFreeAnimationSlot, "SS_FindFreeAnimationSlot" },
    { S1_SS_ExecuteAnimationQueue, abi_SS_ExecuteAnimationQueue, "SS_ExecuteAnimationQueue" },
    { S1_SS_Load, abi_SS_Load, "SS_Load" },
    { S1_BuildSpr_Normal, abi_BuildSpr_Normal, "BuildSpr_Normal" },
    { S1_SonicSpecial, obj_SonicSpecial, "SonicSpecial (object $09)" },
    { S1_SSResult, obj_SSResult, "SSResult (object $7E)" },
    { S1_SSRChaos, obj_SSRChaos, "SSRChaos (object $7F)" },
    { S1_GM_Continue, abi_GM_Continue, "GM_Continue" },
    { S1_ContScrCounter, abi_ContScrCounter, "ContScrCounter" },
    { S1_ContScrItem, obj_ContScrItem, "ContScrItem (object $80)" },
    { S1_ContSonic, obj_ContSonic, "ContSonic (object $81)" },
    { S1_GM_Ending, abi_GM_Ending, "GM_Ending" },
    { S1_End_MoveSonic, abi_End_MoveSonic, "End_MoveSonic" },
    { S1_EndSonic, obj_EndSonic, "EndSonic (object $87)" },
    { S1_EndChaos, obj_EndChaos, "EndChaos (object $88)" },
    { S1_EndSTH, obj_EndSTH, "EndSTH (object $89)" },
    { S1_GM_Credits, abi_GM_Credits, "GM_Credits" },
    { S1_EndingDemoLoad, abi_EndingDemoLoad, "EndingDemoLoad" },
    { S1_EndEggman, obj_EndEggman, "EndEggman (object $8B)" },
    { S1_TryChaos, obj_TryChaos, "TryChaos (object $8C)" },
    { S1_BossGreenHill, obj_BossGreenHill, "BossGreenHill (object $3D)" },
    { S1_BossBall, obj_BossBall, "BossBall (object $48)" },
    { S1_GBall_Move, abi_GBall_Move, "GBall_Move" },
    { S1_DebugMode, abi_DebugMode, "DebugMode" },
    { S1_Helix, obj_Helix, "Helix (object $17)" },
    { S1_RollingBall, obj_RollingBall, "RollingBall (object $19)" },
    { S1_CheckSumError, abi_CheckSumError, "CheckSumError" },
};

/* Where the game is (nmd_game.place: a savestate slot's caption, the menu's title), read
 * off the bus: the zone and act in a level ($0C, and its title card $8C), the special
 * stage, else the screen. */
static void s1_place(char *out, size_t size)
{
    static const char *const zone[] = { "Green Hill Zone", "Labyrinth Zone", "Marble Zone",
                                        "Star Light Zone", "Spring Yard Zone", "Scrap Brain Zone" };
    const uint8_t *ram = nmd_ram();
    unsigned mode = ram[S1_v_gamemode & 0xFFFF] & 0x7F, z = ram[S1_v_zone & 0xFFFF], act = ram[S1_v_act & 0xFFFF];
    if (mode == 0x0C || mode == 0x08) {             /* a level (0x08: the demos) */
        if (z == 5 && act == 2) snprintf(out, size, "Final Zone");
        else if (z == 1 && act == 3) snprintf(out, size, "Scrap Brain Zone, act 3");
        else if (z < 6) snprintf(out, size, "%s, act %u", zone[z], act + 1);
        else snprintf(out, size, "Ending");
    } else if (mode == 0x10) snprintf(out, size, "Special Stage");
    else if (mode == 0x14) snprintf(out, size, "Continue");
    else if (mode == 0x18 || mode == 0x1C) snprintf(out, size, "Ending");
    else if (mode == 0x04) snprintf(out, size, "Title");
    else out[0] = 0;
}

/* Whether the host's menu may open (nmd_game.menu_allowed): not on the screens that wait
 * for START (the SEGA logo $00, the title screen $04, the Continue screen $14), nor in a
 * demo ($08, from the title or in the credits), nor while one of them is loading ($80 set). */
static bool s1_menu_allowed(void)
{
    unsigned mode = nmd_ram()[S1_v_gamemode & 0xFFFF] & 0x7F;
    return mode != 0x00 && mode != 0x04 && mode != 0x08 && mode != 0x14;
}

/*
 * The collision boxes (nmd_game.boxes), as ReactToItem (react.c) measures them, read off RAM
 * and the ROM: Sonic's (x - 8 to x + 8; obHeight - 3 above and below y, from y - 4 and 20
 * tall on the ducking frame, its animation with fixbugs), then each level object on screen
 * with a collision type: React_Sizes[type & $3F] its half width and height, type & $C0 what
 * it is ($00 an enemy, $40 an item, $80 it hurts, $C0 special). In the view's pixels, the
 * camera at v_screenposx / y. Only in a level ($08 demo, $0C, $18 ending; not loading).
 */
static int s1_boxes(nmd_box *out, int max)
{
    const uint8_t *ram = nmd_ram();
    unsigned mode = ram[S1_v_gamemode & 0xFFFF];
    if (mode != 0x08 && mode != 0x0C && mode != 0x18) return 0;
    size_t rom_size;
    const uint8_t *rom = nmd_rom(&rom_size);
#define RW(a) ((int)(int16_t)(ram[(a) & 0xFFFF] << 8 | ram[((a) + 1) & 0xFFFF]))
    int cx = RW(S1_v_screenposx), cy = RW(S1_v_screenposy), n = 0;
    uint32_t sonic = S1_v_objspace;
    if (ram[sonic & 0xFFFF] == 0x01 && n < max) {           /* id_SonicPlayer */
        int x = RW(sonic + 0x08) - cx, y = RW(sonic + 0x0C) - cy;
        int h = (uint8_t)(ram[(sonic + 0x16) & 0xFFFF] - 3), top = y - h;
        bool duck = s1_fixbugs ? ram[(sonic + 0x1C) & 0xFFFF] == 0x08 : ram[(sonic + 0x1A) & 0xFFFF] == 0x39;
        if (duck) { top += 12; h = 10; }
        out[n++] = (nmd_box){ x - 8, top, 16, 2 * h, NMD_BOX_PLAYER };
    }
    for (int i = 0; i < 0x60 && n < max; i++) {
        uint32_t a = S1_v_lvlobjspace + (uint32_t)i * 0x40;
        uint8_t render = ram[(a + 0x01) & 0xFFFF], type = ram[(a + 0x20) & 0xFFFF];
        unsigned size = type & 0x3F;
        if (!(render & 0x80) || !type || !size) continue;   /* off screen; no collision */
        size_t t = S1_React_Sizes + (size - 1) * 2;
        if (t + 1 >= rom_size) continue;
        int hw = rom[t], hh = rom[t + 1];
        int x = RW(a + 0x08) - cx, y = RW(a + 0x0C) - cy;
        static const int kind[4] = { NMD_BOX_ENEMY, NMD_BOX_ITEM, NMD_BOX_HURT, NMD_BOX_SPECIAL };
        out[n++] = (nmd_box){ x - hw, y - hh, 2 * hw, 2 * hh, kind[type >> 6] };
    }
#undef RW
    return n;
}

const nmd_game sonic1_game = {
    .name = "sonic1",
    .routines = routines,
    .routine_count = sizeof routines / sizeof routines[0],
    .z80_routines = sonic1_z80_routines,
    .z80_routine_count = sizeof sonic1_z80_routines / sizeof sonic1_z80_routines[0],
    .options = s1_options,
    .option_count = 12,                                  /* s1_option_count (mods.c) */
    .resume = s1_resume,
    .place = s1_place,
    .place_image = s1_place_image,
    .counters = s1_counters,
    .status_image = s1_status_image,
    .menu_allowed = s1_menu_allowed,
    .boxes = s1_boxes,
};
