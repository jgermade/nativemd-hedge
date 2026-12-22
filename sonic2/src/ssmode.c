/*
 * ssmode.c - the special stage (s2disasm: s2.asm SpecialStage and what only it calls:
 * PalCycle_SS, SSLoadCurrentPerspective, SSObjectsManager, ssInitTableBuffers,
 * ssLdComprsdData, SSPlaneB_Background, SSDecompressPlayerArt, SS_ScrollBG; REV01,
 * fixBugs = 0). Its track: sstrack.c; its start: ssstart.c.
 *
 * SpecialStage waits for frames: a hybrid-run check. Every register and flag as the original
 * leaves them. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 4F64-55FE, 6C9C-6F8E).
 */
#include "screen.h"

#define RAM_Start               0xFFFF0000u
#define SSRAM_MiscKoz_SpecialPerspective 0xFFFF6A60u
#define SSRAM_MiscNem_SpecialLevelLayout W(0x855C)
#define SSRAM_MiscKoz_SpecialObjectLocations W(0x8778)
#define Object_Display_Lists    W(0xAC00)
#define Object_RAM              W(0xB000)
#define Sidekick                W(0xB040)
#define SpecialStageHUD         W(0xB080)
#define SpecialStageStartBanner W(0xB0C0)
#define SpecialStageNumberOfRings W(0xB100)
#define SpecialStageResults     W(0xB800)
#define PNT_Buffer              W(0xD000)
#define SS_Horiz_Scroll_Buf_2   W(0xD700)
#define SSTrack_anim            W(0xDB08)
#define SSTrack_last_anim_frame W(0xDB09)
#define SpecialStage_CurrentSegment W(0xDB0A)
#define SSTrack_drawing_index   W(0xDB0D)
#define SS_Alternate_HorizScroll_Buf W(0xDB0F)
#define SSTrack_mapping_frame   W(0xDB10)
#define SS_Last_Alternate_HorizScroll_Buf W(0xDB11)
#define SS_New_Speed_Factor     W(0xDB12)
#define SSTrack_duration_timer  W(0xDB1F)
#define SpecialStage_Started    W(0xDB23)
#define SSTrack_LastVScroll     W(0xDB34)
#define SpecialStage_LastSegment2 W(0xDB4C)
#define SS_CurrentPerspective   W(0xDB82)
#define SS_Check_Rings_flag     W(0xDB86)
#define SS_Pause_Only_flag      W(0xDB87)
#define SS_CurrentLevelObjectLocations W(0xDB88)
#define SS_Ring_Requirement     W(0xDB8C)
#define SS_CurrentLevelLayout   W(0xDB8E)
#define SS_NoCheckpoint_flag    W(0xDB95)
#define SS_Checkpoint_Rainbow_flag W(0xDB98)
#define SS_Rainbow_palette      W(0xDB99)
#define SS_Perfect_rings_left   W(0xDB9A)
#define SS_Star_color_1         W(0xDB9E)
#define SS_Star_color_2         W(0xDB9F)
#define SS_NoCheckpointMsg_flag W(0xDBA0)
#define VDP_Command_Buffer      W(0xDC00)
#define VDP_Command_Buffer_Slot W(0xDCFC)
#define Horiz_Scroll_Buf        W(0xE000)
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Camera_X_pos_copy       W(0xEEF0)
#define Camera_Y_pos_copy       W(0xEEF4)
#define Game_Mode               W(0xF600)
#define Ctrl_1_Logical          W(0xF602)
#define Ctrl_1                  W(0xF604)
#define Ctrl_2                  W(0xF606)
#define Vscroll_Factor          W(0xF616)
#define Vscroll_Factor_BG       W(0xF618)
#define unk_F61A                W(0xF61A)
#define Hint_counter_reserve    W(0xF624)
#define Ctrl_2_Logical          W(0xF66A)
#define Plc_Buffer              W(0xF680)
#define Level_started_flag      W(0xF711)
#define SS_Offset_X             W(0xF73E)
#define SS_Offset_Y             W(0xF740)
#define Bonus_Countdown_1       W(0xF7D2)
#define Bonus_Countdown_2       W(0xF7D4)
#define Update_Bonus_score      W(0xF7D6)
#define Sprite_Table            W(0xF800)
#define Normal_palette          W(0xFB00)
#define SS_2p_Flag              W(0xFE00)
#define Level_Inactive_flag     W(0xFE02)
#define Vint_runcount_lo        W(0xFE0F)
#define Current_Special_Stage   W(0xFE16)
#define Current_Special_Act     W(0xFE17)
#define Update_HUD_score        W(0xFE1F)
#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)
#define Results_Screen_2P       W(0xFF10)
#define Perfect_rings_flag      W(0xFF42)
#define Player_mode             W(0xFF70)
#define Two_player_mode_copy    W(0xFF8A)
#define Total_Bonus_Countdown   W(0xFF8E)
#define SS2p_RingBuffer         W(0xFFA0)
#define Got_Emerald             W(0xFFB0)
#define Emerald_count           W(0xFFB1)
#define Sound_Queue             W(0xFFE0)

#define Pal_SpecialStageStars   0x00542Au
#define Rainbow_colors          0x0054C4u   /* three words each */
#define Ani_SSTrack_Len         0x0055FEu
#define SS_ScrollBG_Speeds      0x006DEEu   /* offsets to a speed per drawing index */
#define PlaneB_HorizOffsets     0x006E54u   /* by the track's animation: offsets to their code */
#define Vscroll_Offsets         0x006EFEu
#define Vscroll_Rise            0x006F12u   /* by its frame: a speed's offset, or negative */
#define Vscroll_Drop            0x006F34u
#define Vscroll_Straight        0x006F5Au
#define Text_SpecialStageOver   0x007822u   /* the results' letters */
#define ArtNem_SpecialStageResults 0x07EB58u
#define ArtKoz_Special          0x0DCA38u
#define MapEng_SpecialBackBottom 0x0DD1DEu
#define MapEng_SpecialBack      0x0DD30Cu
#define ArtNem_SpecialSonicAndTails 0x0DEEAEu
#define MiscKoz_SpecialPerspective 0x0E24FEu
#define MiscNem_SpecialLevelLayout 0x0E34EEu
#define MiscKoz_SpecialObjectLocations 0x0E35F2u

#define GameModeID_SpecialStage 0x10
#define VintID_Level            0x08
#define VintID_S2SS             0x0A
#define VintID_SSResults        0x1A

/* ---- the data ---------------------------------------------------------------------------- */

void abi_ssInitTableBuffers(void)       /* the scroll of the four parts of the track, both ways */
{
    A[1] = Horiz_Scroll_Buf;
    A[2] = SS_Horiz_Scroll_Buf_2;
    moveq(D(0), 0);
    M68K.d[1] = 0xFF000000u;
    M68K.d[2] = 0xFE000000u;
    M68K.d[3] = 0xFD000000u;
    moveq(D(4), 31);
    do {
        for (int n = 0; n < 8; n++) { mv32(A[1], M68K.d[n / 2]); A[1] += 4; }
        for (int n = 7; n >= 0; n--) { mv32(A[2], M68K.d[n / 2]); A[2] += 4; }
    } while (dbra(D(4)));
}

void abi_ssLdComprsdData(void)
{
    A[0] = ArtKoz_Special;                              /* the track's tiles: a line, eight times */
    A[1] = RAM_Start;
    call_routine(S2_KosDec);
    mv32(VDP_CTRL, 0x40000000u);
    A[1] = VDP_DATA;
    A[0] = RAM_Start;
    move_w(D(0), m68k_rd16(A[0]));
    A[0] += 2;
    sub_w(D(0), 1);
    do {
        for (int i = 0; i < 8; i++) mv32(A[1], m68k_rd32(A[0]));
        A[0] += 4;
    } while (dbra(D(0)));
    A[0] = MiscKoz_SpecialPerspective;
    A[1] = SSRAM_MiscKoz_SpecialPerspective;
    call_routine(S2_KosDec);
    A[0] = MiscNem_SpecialLevelLayout;
    A[4] = SSRAM_MiscNem_SpecialLevelLayout;
    call_routine(S2_NemDecToRAM);
    A[0] = MiscKoz_SpecialObjectLocations;
    A[1] = SSRAM_MiscKoz_SpecialObjectLocations;
    call_routine(S2_KosDec);
}

void abi_SSPlaneB_Background(void)                      /* 32 by 32 tiles, four times */
{
    M68K.sr = 0x2700;
    A[1] = RAM_Start;
    A[0] = MapEng_SpecialBack;
    move_w(D(0), 0x700);
    call_routine(S2_EniDec);
    A[1] = RAM_Start + 0x400;
    A[0] = MapEng_SpecialBackBottom;
    move_w(D(0), 0x700);
    call_routine(S2_EniDec);
    for (uint32_t x = 0; x < 4; x++) {
        A[1] = RAM_Start;
        M68K.d[0] = 0x60000002u + (x << 22);
        ccr_logic(M68K.d[0], 32);
        moveq(D(1), 31);
        moveq(D(2), 31);
        call_routine(S2_PlaneMapToVRAM_H80_SpecialStage);
    }
    M68K.sr = 0x2300;
}

void abi_SSDecompressPlayerArt(void)
{
    A[0] = ArtNem_SpecialSonicAndTails;
    A[4] = 0x00FF0000u;
    jump_routine(S2_NemDecToRAM);
}

/* ---- every frame ------------------------------------------------------------------------- */

static void star_color(uint32_t counter, uint32_t color)
{
    move_b(D(0), m68k_rd8(counter));
    addi_m8(counter, 1);
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    mv16(color, m68k_rd16(Pal_SpecialStageStars + idx(M68K.d[0])));
}
static bool colors_turn(void)           /* the last stage's end, with the rings: every other frame */
{
    if (!tst8(SS_Pause_Only_flag)) return false;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    and_b(D(0), 1);
    if (!f_eq()) return false;
    move_w(D(2), m68k_rd16(Ring_count));
    add_w(D(2), m68k_rd16(Ring_count_2P));
    cmp_w(M68K.d[2], m68k_rd16(SS_Ring_Requirement));
    if (f_lt()) return false;
    A[0] = Normal_palette + 2;
    A[1] = A[0];
    move_w(D(0), m68k_rd16(A[0]));
    A[0] += 2;
    moveq(D(1), 11);
    do {
        mv16(A[1], m68k_rd16(A[0]));
        A[0] += 2;
        A[1] += 2;
    } while (dbra(D(1)));
    mv16(A[1], lo_w(M68K.d[0]));
    return true;
}
void abi_PalCycle_SS(void)
{
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    and_b(D(0), 3);
    if (f_eq()) {
        star_color(SS_Star_color_1, Normal_palette + 0x1C);
        star_color(SS_Star_color_2, Normal_palette + 0x1E);
    }
    cmp_m8(Current_Special_Stage, 6);
    if (f_eq()) {
        cmp_m8(Current_Special_Act, 3);
        if (f_eq() && colors_turn()) return;
    }
    if (!tst8(SS_Checkpoint_Rainbow_flag)) return;
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    and_b(D(0), 7);
    if (!f_eq()) return;
    move_b(D(0), m68k_rd8(SS_Rainbow_palette));
    addi_m8(SS_Rainbow_palette, 1);
    and_b(D(0), 3);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    for (uint32_t i = 0; i < 6; i += 2)
        mv16(Normal_palette + 0x76 + i, m68k_rd16(Rainbow_colors + i + idx(M68K.d[0])));
}

void abi_SSLoadCurrentPerspective(void)                 /* the frame's, for the objects */
{
    cmp_m8(SSTrack_drawing_index, 4);
    if (!f_eq()) return;
    A[0] = SSRAM_MiscKoz_SpecialPerspective;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(SSTrack_mapping_frame));
    add_w(D(0), M68K.d[0]);
    A[0] += idx(m68k_rd16(A[0] + idx(M68K.d[0])));
    mv32(SS_CurrentPerspective, A[0]);
}

void abi_SSObjectsManager(void)                         /* a new segment's rings and bombs */
{
    cmp_m8(SSTrack_drawing_index, 4);
    if (!f_eq()) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(SpecialStage_CurrentSegment));
    cmp_b(M68K.d[0], m68k_rd8(SpecialStage_LastSegment2));
    if (f_eq()) return;
    mv8(SpecialStage_LastSegment2, lo_b(M68K.d[0]));
    A[1] = m68k_rd32(SS_CurrentLevelLayout);
    move_b(D(3), m68k_rd8(A[1] + idx(M68K.d[0])));
    and_w(D(3), 0x7F);
    A[0] = Ani_SSTrack_Len;
    move_b(D(3), m68k_rd8(A[0] + idx(M68K.d[3])));
    add_w(D(3), M68K.d[3]);
    add_w(D(3), M68K.d[3]);                             /* four steps per frame of it */
    A[0] = m68k_rd32(SS_CurrentLevelObjectLocations);
    for (;;) {
        call_routine(S2_SSAllocateObject);
        if (!f_eq()) return;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0]));
        A[0] += 1;
        if (f_mi()) break;
        move_b(D(1), M68K.d[0]);
        and_b(D(1), 0x40);
        if (f_eq()) {                                   /* a ring */
            add_m16(SS_Perfect_rings_left, 1);
            mv8(A[1], 0x60);
        } else {                                        /* a bomb */
            and_w(D(0), 0x3F);
            mv8(A[1], 0x61);
        }
        add_w(D(0), M68K.d[0]);
        add_w(D(0), M68K.d[0]);
        add_w(D(0), M68K.d[3]);
        mv16(A[1] + 0x30, lo_w(M68K.d[0]));             /* how far, and the angle */
        mv8(A[1] + o_angle, m68k_rd8(A[0]));
        A[0] += 1;
    }
    mv32(SS_CurrentLevelObjectLocations, A[0]);
    addi_b(D(0), 1);
    if (f_eq()) return;                                 /* FF: that is all */
    addi_b(D(0), 1);
    if (!f_eq()) {                                      /* FE: a checkpoint's message */
        addi_b(D(0), 1);
        if (f_eq()) {                                   /* FD: the emerald, or with two players FE */
            if (!tst8(SS_2p_Flag)) { mv8(A[1], 0x59); return; }
        } else {
            st8(SS_NoCheckpoint_flag);
            sf8(SS_NoCheckpointMsg_flag);
        }
    }
    mv8(A[1], 0x5A);
}

/* The background moves with the turns, and up and down with the rises and the drops */
static void speed(void)                                 /* d2 = the speed d1's, of this quarter */
{
    move_b(D(0), m68k_rd8(SSTrack_drawing_index));
    A[0] = SS_ScrollBG_Speeds;
    A[0] += idx(m68k_rd16(A[0] + idx(M68K.d[1])));
    move_b(D(2), m68k_rd8(A[0] + idx(M68K.d[0])));
}
static void scroll_sideways(void)                       /* SSPlaneB_SetHorizOffset */
{
    static const uint8_t before[5][2] = { { 1, 0 }, { 2, 2 }, { 10, 4 }, { 11, 2 }, { 12, 0 } };
    moveq(D(7), 0);
    moveq(D(6), 0);
    moveq(D(0), 0);
    move_b(D(2), m68k_rd8(SSTrack_last_anim_frame));
    move_b(D(0), m68k_rd8(SSTrack_anim));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(PlaneB_HorizOffsets + idx(M68K.d[0])));
    if (PlaneB_HorizOffsets + idx(M68K.d[0]) != 0x6E5E) return;    /* not turning */
    for (int i = 0;; i++) {
        if (i == 5) return;
        moveq(D(1), (int8_t)before[i][1]);
        cmp_b(M68K.d[2], before[i][0]);
        if (f_lt()) break;
    }
    moveq(D(0), 0);
    moveq(D(2), 0);
    speed();
    bool was = tst8(SS_Last_Alternate_HorizScroll_Buf) != 0;
    bool left = tst8(SS_Alternate_HorizScroll_Buf) != 0;
    if (left == was) left = tst8(SS_Alternate_HorizScroll_Buf) != 0;   /* (it looks twice) */
    A[1] = (left ? SS_Horiz_Scroll_Buf_2 : Horiz_Scroll_Buf) + 2;
    if (left) neg_w(D(2));
    move_w(D(0), 0xFF);
    do {
        sub_m16(A[1], lo_w(M68K.d[2]));
        A[1] += 4;
    } while (dbra(D(0)));
}
static void scroll_up_down(void)                        /* SSTrack_SetVscroll */
{
    mv16(SSTrack_LastVScroll, m68k_rd16(Vscroll_Factor_BG));
    moveq(D(7), 0);
    moveq(D(0), 0);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(SSTrack_last_anim_frame));
    move_b(D(0), m68k_rd8(SSTrack_anim));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(Vscroll_Offsets + idx(M68K.d[0])));
    uint32_t speeds;
    switch (Vscroll_Offsets + idx(M68K.d[0])) {
    case 0x6F0A: speeds = Vscroll_Rise; break;
    case 0x6F2A: speeds = Vscroll_Drop; M68K.d[7] = 0xFF; break;
    case 0x6F4C:
        if (tst8(SS_Pause_Only_flag)) return;
        speeds = Vscroll_Straight;
        break;
    default: return;
    }
    move_b(D(1), m68k_rd8(speeds + idx(M68K.d[2])));
    if (f_mi()) return;
    moveq(D(0), 0);                                     /* SSTrack_ApplyVscroll */
    moveq(D(2), 0);
    speed();
    tst_b(M68K.d[7]);
    if (f_mi()) add_m16(Vscroll_Factor_BG, lo_w(M68K.d[2]));
    else sub_m16(Vscroll_Factor_BG, lo_w(M68K.d[2]));
}
void abi_SS_ScrollBG(void)
{
    scroll_sideways();
    scroll_up_down();
}

/* ---- SpecialStage ------------------------------------------------------------------------ */

static void setup(void)
{
    cmp_m8(Current_Special_Stage, 7);
    if (!f_cs()) mv8(Current_Special_Stage, 0);
    move_w(D(0), 0xCA);                                 /* SndID_SpecStageEntry */
    call_routine(S2_PlaySound);
    move_b(D(0), 0xF9);                                 /* MusID_FadeOut */
    call_routine(S2_PlayMusic);
    call_routine(S2_Pal_FadeToWhite);
    if (tst16(Two_player_mode)) {
        mv16(Two_player_mode, 0);
        st8(SS_2p_Flag);
    } else sf8(SS_2p_Flag);
    M68K.sr = 0x2700;
    A[6] = VDP_CTRL;
    mv16(A[6], 0x8B03);
    mv16(A[6], 0x8004);
    mv16(Hint_counter_reserve, 0x8ADF);
    static const uint16_t regs[] = { 0x8230, 0x8405, 0x8C08, 0x9003, 0x8700, 0x8D3F, 0x857C };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) mv16(A[6], regs[i]);
    display_off();
    dma_fill_vram(0x941F93FFu, 0x40000082u);            /* both tables of the track, the background's */
    dma_fill_vram(0x941F93FFu, 0x40000083u);
    dma_fill_vram(0x941F93FFu, 0x60000082u);
    dma_fill_vram(0x9403937Fu, 0x7C000083u);            /* the scroll */
    clr32(Vscroll_Factor);
    clr32(unk_F61A);
    clr8(SpecialStage_Started);
    clear_ram(Sprite_Table, 0xA1);
    clear_ram(Horiz_Scroll_Buf, 0x101);
    clear_ram(PNT_Buffer, 0x301);
    clear_ram(Object_Display_Lists, 0x100);
    clear_ram(Object_RAM, 0x800);
    M68K.sr = 0x2300;
    A[6] = VDP_CTRL;
    mv16(A[6], 0x8F02);
    call_routine(S2_ssInitTableBuffers);
    call_routine(S2_ssLdComprsdData);
    mv16(SpecialStage_CurrentSegment, 0);
    moveq(D(0), 0x3C);                                  /* PLCID_SpecialStage */
    call_routine(S2_RunPLC_ROM);
    clr8(Level_started_flag);
    mv32(Camera_X_pos, 0);
    mv32(Camera_Y_pos, 0);
    mv32(Camera_X_pos_copy, 0);
    mv32(Camera_Y_pos_copy, 0);
    cmp_m16(Player_mode, 1);
    bool both = false;
    if (!f_gt()) {
        mv8(Object_RAM, 0x09);                          /* Sonic */
        both = tst16(Player_mode) == 0;
    } else both = true;
    if (both) mv8(Sidekick, 0x10);                      /* Tails */
    mv8(SpecialStageHUD, 0x5E);
    mv8(SpecialStageStartBanner, 0x5F);
    mv8(SpecialStageNumberOfRings, 0x87);
    mv16(SS_Offset_X, 0x80);
    mv16(SS_Offset_Y, 0x36);
    call_routine(S2_SSPlaneB_Background);
    call_routine(S2_SSDecompressPlayerArt);
    call_routine(S2_SSInitPalAndData);
    mv32(SS_New_Speed_Factor, 0x000C0000);
    clr16(Ctrl_1_Logical);
    clr16(Ctrl_2_Logical);
    do {
        wait_vint(VintID_S2SS);
        move_b(D(0), m68k_rd8(SSTrack_drawing_index));
    } while (!f_eq());
    call_routine(S2_SSTrack_Draw);
    do {                                                /* the first frame of the track */
        wait_vint(VintID_S2SS);
        call_routine(S2_SSTrack_Draw);
        call_routine(S2_SSLoadCurrentPerspective);
        call_routine(S2_SSObjectsManager);
        move_b(D(0), m68k_rd8(SSTrack_duration_timer));
        sub_w(D(0), 1);
    } while (!f_eq());
    call_routine(S2_Obj5A_CreateRingsToGoText);
    call_routine(S2_SS_ScrollBG);
    call_routine(S2_RunObjects);
    call_routine(S2_BuildSprites);
    call_routine(S2_RunPLC_RAM);
    wait_vint(VintID_SSResults);
    move_w(D(0), 0x92);                                 /* MusID_SpecStage */
    call_routine(S2_PlayMusic);
    display_on();
    call_routine(S2_Pal_FadeFromWhite);
}

static bool still_here(void)
{
    cmp_m8(Game_Mode, GameModeID_SpecialStage);
    return f_eq();
}
static void both_pads(void)
{
    mv16(Ctrl_1_Logical, m68k_rd16(Ctrl_1));
    mv16(Ctrl_2_Logical, m68k_rd16(Ctrl_2));
}
static void track_frame(void)
{
    wait_vint(VintID_S2SS);
    call_routine(S2_SSTrack_Draw);
    call_routine(S2_SSSetGeometryOffsets);
    call_routine(S2_SSLoadCurrentPerspective);
    call_routine(S2_SSObjectsManager);
    call_routine(S2_SS_ScrollBG);
}

static void to_2p_results(void)
{
    mv16(Results_Screen_2P, 3);                         /* the special stage's */
    mv8(Game_Mode, 0x18);                               /* GameModeID_2PResults */
}

static void results(void)
{
    andi_m8(Emerald_count, 7);
    if (tst8(SS_2p_Flag)) {
        A[0] = SS2p_RingBuffer;
        move_w(D(0), m68k_rd16(A[0]));
        A[0] += 2;
        for (int i = 0; i < 5; i++) { add_w(D(0), m68k_rd16(A[0])); A[0] += 2; }
    } else {
        move_w(D(0), m68k_rd16(Ring_count));
        add_w(D(0), m68k_rd16(Ring_count_2P));
    }
    cmp_w(M68K.d[0], m68k_rd16(SS_Perfect_rings_left));
    if (f_eq()) st8(Perfect_rings_flag);
    call_routine(S2_Pal_FadeToWhite);
    if (tst16(Two_player_mode_copy)) { to_2p_results(); return; }
    M68K.sr = 0x2700;
    A[6] = VDP_CTRL;
    mv16(A[6], 0x8230);
    mv16(A[6], 0x8407);
    mv16(A[6], 0x9001);
    mv16(A[6], 0x8C81);
    call_routine(S2_ClearScreen);
    call_routine(S2_Hud_Base);
    clr16(VDP_Command_Buffer);
    mv32(VDP_Command_Buffer_Slot, VDP_Command_Buffer);
    M68K.sr = 0x2300;
    moveq(D(0), 0x27);                                  /* PalID_Result */
    call_routine(S2_PalLoad_Now);
    moveq(D(0), 0);                                     /* PLCID_Std1 */
    call_routine(S2_LoadPLC2);
    M68K.d[0] = 0x40400000u;
    ccr_logic(M68K.d[0], 32);
    A[0] = Text_SpecialStageOver;
    call_routine(S2_LoadTitleCardSS);
    nem_dec(0x72000002u, ArtNem_SpecialStageResults);
    move_w(D(0), m68k_rd16(Player_mode));               /* the other player's rings do not count */
    if (!f_eq()) {
        sub_w(D(0), 1);
        if (f_eq()) clr16(Ring_count_2P);
        else clr16(Ring_count);
    }
    mv16(Bonus_Countdown_1, m68k_rd16(Ring_count));
    mv16(Bonus_Countdown_2, m68k_rd16(Ring_count_2P));
    clr16(Total_Bonus_Countdown);
    if (tst8(Got_Emerald)) mv16(Total_Bonus_Countdown, 1000);
    mv8(Update_HUD_score, 1);
    mv8(Update_Bonus_score, 1);
    move_w(D(0), 0x9A);                                 /* MusID_EndLevel */
    call_routine(S2_PlaySound);
    clear_ram(Object_Display_Lists, 0x100);
    clear_ram(Object_RAM, 0x800);
    mv8(SpecialStageResults, 0x6F);
    do {
        wait_vint(VintID_Level);
        call_routine(S2_RunObjects);
        call_routine(S2_BuildSprites);
        call_routine(S2_RunPLC_RAM);
    } while (!tst16(Level_Inactive_flag) || tst32(Plc_Buffer));
    move_w(D(0), 0xCA);
    call_routine(S2_PlaySound);
    call_routine(S2_Pal_FadeToWhite);
    if (tst16(Two_player_mode_copy)) { to_2p_results(); return; }
    mv8(Game_Mode, 0x0C);                               /* GameModeID_Level */
}

static void unpause(void)                               /* A while paused: out of here */
{
    mv8(Sound_Queue, 0xFF);                             /* MusID_Unpause */
    mv8(S2_Vint_routine, VintID_Level);
    jump_routine(S2_WaitForVint);
}

void abi_SpecialStage(void)
{
    setup();
    do {                                                /* until the start banner breaks */
        call_routine(S2_PauseGame);
        both_pads();
        if (!still_here()) { unpause(); return; }
        track_frame();
        call_routine(S2_RunObjects);
        call_routine(S2_BuildSprites);
        call_routine(S2_RunPLC_RAM);
    } while (!tst8(SpecialStage_Started));
    moveq(D(0), 0x3D);                                  /* PLCID_SpecStageBombs */
    call_routine(S2_LoadPLC);
    for (;;) {
        call_routine(S2_PauseGame);
        if (!still_here()) { unpause(); return; }
        track_frame();
        call_routine(S2_PalCycle_SS);
        if (tst8(SS_Pause_Only_flag)) {                 /* only START and A */
            move_w(D(0), m68k_rd16(Ctrl_1));
            and_w(D(0), 0x8080);
            mv16(Ctrl_1_Logical, lo_w(M68K.d[0]));
            move_w(D(0), m68k_rd16(Ctrl_2));
            and_w(D(0), 0x8080);
            mv16(Ctrl_2_Logical, lo_w(M68K.d[0]));
        } else both_pads();
        call_routine(S2_RunObjects);
        if (tst8(SS_Check_Rings_flag)) break;
        call_routine(S2_BuildSprites);
        call_routine(S2_RunPLC_RAM);
    }
    results();
}
