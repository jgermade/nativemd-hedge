/*
 * levelsetup.c - what a level loads once, at its start: the tiles, the blocks, the chunks and
 * the layout, the camera's limits and start, the whole background (s2disasm: s2.asm
 * LoadZoneTiles, LevelSizeLoad, InitCameraValues, DrawInitialBG, loadZoneBlockMaps,
 * loadLevelLayout, LoadAnimatedBlocks, PatchHTZTiles; REV01, fixBugs = 0).
 *
 * LoadZoneTiles waits for frames, a hybrid-run check; the others have suites. Every register
 * and flag as the original leaves them. Every address and immediate checked against the ROM's
 * bytes (nmd-disasm 4E98-4F4A, BFBC-C3D0, E300-E482, 402D4-40350, 407C0-407FA).
 */
#include "objops.h"

#define Chunk_Table             0xFFFF0000u
#define Level_Layout            W(0x8000)
#define Block_Table             W(0x9000)
#define Block_Table_HTZ         W(0x9980)
#define TempArray_LayerDef      W(0xA800)
#define HTZ_cliffs_frame        W(0xA820)               /* TempArray_LayerDef+$20 */
#define Object_RAM_scratch      W(0xB800)
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Camera_BG_X_pos         W(0xEE08)
#define Camera_BG_Y_pos         W(0xEE0C)
#define Camera_BG2_X_pos        W(0xEE10)
#define Camera_BG2_Y_pos        W(0xEE14)
#define Camera_BG3_X_pos        W(0xEE18)
#define Camera_BG3_Y_pos        W(0xEE1C)
#define Camera_X_pos_P2         W(0xEE20)
#define Camera_Y_pos_P2         W(0xEE24)
#define Camera_BG_X_pos_P2      W(0xEE28)
#define Camera_BG_Y_pos_P2      W(0xEE2C)
#define Camera_BG2_X_pos_P2     W(0xEE30)
#define Camera_BG2_Y_pos_P2     W(0xEE34)
#define Camera_BG3_X_pos_P2     W(0xEE38)
#define Camera_BG3_Y_pos_P2     W(0xEE3C)
#define Block_crossed_flags     W(0xEE40)
#define Scroll_flags            W(0xEE50)
#define Scroll_flags_copy       W(0xEEA0)
#define Camera_Y_pos_bias       W(0xEED8)
#define Camera_Y_pos_bias_P2    W(0xEEDA)
#define Screen_Shaking_flags    W(0xEEBC)               /* two flags; then the scroll locks' two */
#define Camera_Target_limits    W(0xEEC0)
#define Camera_limits           W(0xEEC8)               /* min x, max x, min y, max y */
#define Camera_Max_X_pos        W(0xEECA)
#define Camera_Max_Y_pos        W(0xEECE)
#define Tails_limits            W(0xEEF8)
#define Deform_lock             W(0xEEDC)
#define Dynamic_Resize_Routine  W(0xEEDF)
#define Camera_ARZ_BG_X_pos     W(0xF672)
#define Anim_Counters_1         W(0xF7F1)               /* Anim_Counters+1 */
#define Current_ZoneAndAct      W(0xFE10)
#define Current_Act             W(0xFE11)
#define Last_star_pole_hit      W(0xFE30)

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

/* ROM */
#define LevelArtPointers        0x042594u
#define ArtKos_HTZ              0x098AB4u
#define ArtKos_WFZ              0x0C7EC4u
#define BM16_HTZ                0x0985A4u
#define Off_Level               0x045A80u
#define LevelSize               0x00C054u
#define StartLocations          0x00C1D0u
#define InitCam_Index           0x00C296u
#define InitCam_EHZ             0x00C2B8u
#define InitCam_Std             0x00C2E4u
#define InitCam_HTZ             0x00C2F4u
#define InitCam_OOZ             0x00C322u
#define InitCam_MCZ             0x00C332u
#define InitCam_CNZ             0x00C364u
#define InitCam_CPZ             0x00C372u
#define InitCam_ARZ             0x00C38Cu
#define InitCam_SCZ             0x00C3C6u
#define AnimPatMaps             0x040350u
#define APM_CNZ2P               0x0406BEu
#define ArtNem_HTZCliffs        0x049A14u
#define word_3FD9C              0x03FD9Cu

enum { wing_fortress_zone = 0x06, hill_top_zone = 0x07, mystic_cave_zone = 0x0B,
       casino_night_zone = 0x0C, chemical_plant_zone = 0x0D, death_egg_zone = 0x0E,
       VintID_TitleCard = 0x0C };

/* a2 = the zone's entry of LevelArtPointers (12 bytes) */
static void level_art_entry(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    A[2] = LevelArtPointers;
    A[2] += idx(M68K.d[0]);
}
/* The next pointer of the entry (its high byte is something else) in d0, unpacked to a1 */
static void unpack_next(uint32_t to)
{
    M68K.d[0] = m68k_rd32(A[2]);
    A[2] += 4;
    M68K.d[0] &= 0xFFFFFF;
    ccr_logic(M68K.d[0], 32);
    A[0] = M68K.d[0];
    A[1] = to;
    call_routine(S2_KosDec);
}
static void unpack(uint32_t from, uint32_t to)
{
    A[0] = from;
    A[1] = to;
    call_routine(S2_KosDec);
}
static bool zone(uint8_t id) { cmp_m8(Current_Zone, id); return f_eq(); }

/* ---- LoadZoneTiles: unpacked into the chunk table, then $1000 bytes a frame to VRAM, the
 *      end first ------------------------------------------------------------------------- */
void abi_LoadZoneTiles(void)
{
    level_art_entry();
    unpack_next(Chunk_Table);
    move_w(D(3), A[1]);                                 /* bytes */
    if (zone(hill_top_zone)) {                          /* EHZ's tiles with some of its own on top */
        unpack(ArtKos_HTZ, Chunk_Table + 0x3F80);
        move_w(D(3), 0x6FC0);
    }
    if (zone(wing_fortress_zone)) {                     /* SCZ's, the same */
        unpack(ArtKos_WFZ, Chunk_Table + 0x60E0);
        move_w(D(3), 0x6F20);
    }
    if (zone(death_egg_zone)) move_w(D(3), 0x64C0);
    move_w(D(7), M68K.d[3]);
    and_w(D(3), 0xFFF);
    lsr_w(D(3), 1);
    rol_w(D(7), 4);
    and_w(D(7), 0x0F);
    do {
        move_w(D(2), M68K.d[7]);
        lsl_w(D(2), 7);
        lsl_w(D(2), 5);
        M68K.d[1] = 0xFFFFFF;
        move_w(D(1), M68K.d[2]);
        call_routine(S2_QueueDMATransfer);
        uint16_t left = lo_w(M68K.d[7]);
        mv8(S2_Vint_routine, VintID_TitleCard);
        call_routine(S2_WaitForVint);
        call_routine(S2_RunPLC_RAM);
        move_w(D(7), left);
        move_w(D(3), 0x800);
    } while (dbra(D(7)));
}

/* ---- LevelSizeLoad ------------------------------------------------------------------------ */

/* clr.l of the backgrounds' positions (EHZ, HTZ) */
static void clear_bg_positions(void)
{
    clr32(Camera_BG_X_pos);
    clr32(Camera_BG_Y_pos);
    clr32(Camera_BG2_Y_pos);
    clr32(Camera_BG3_Y_pos);
    A[2] = TempArray_LayerDef;
    for (int i = 0; i < 3; i++) { clr32(A[2]); A[2] += 4; }
    clr32(Camera_BG_X_pos_P2);
    clr32(Camera_BG_Y_pos_P2);
    clr32(Camera_BG2_Y_pos_P2);
    clr32(Camera_BG3_Y_pos_P2);
}

/* d1, d0 = the camera's position: the backgrounds', as each zone moves them */
static void init_camera_values(void)
{
    if (!tst8(Last_star_pole_hit)) {
        mv16(Camera_BG_Y_pos, lo_w(M68K.d[0]));
        mv16(Camera_BG2_Y_pos, lo_w(M68K.d[0]));
        mv16(Camera_BG_X_pos, lo_w(M68K.d[1]));
        mv16(Camera_BG2_X_pos, lo_w(M68K.d[1]));
        mv16(Camera_BG3_X_pos, lo_w(M68K.d[1]));
        mv16(Camera_BG_Y_pos_P2, lo_w(M68K.d[0]));
        mv16(Camera_BG2_Y_pos_P2, lo_w(M68K.d[0]));
        mv16(Camera_BG_X_pos_P2, lo_w(M68K.d[1]));
        mv16(Camera_BG2_X_pos_P2, lo_w(M68K.d[1]));
        mv16(Camera_BG3_X_pos_P2, lo_w(M68K.d[1]));
    }
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(Current_Zone));
    add_w(D(2), M68K.d[2]);
    move_w(D(2), m68k_rd16(InitCam_Index + idx(M68K.d[2])));
    switch (InitCam_Index + idx(M68K.d[2])) {
    case InitCam_EHZ: case InitCam_HTZ:
        clear_bg_positions();
        return;
    case InitCam_Std:                                   /* WZ, MTZ and the unused ones */
        asr_w(D(0), 2);
        mv16(Camera_BG_Y_pos, lo_w(M68K.d[0]));
        asr_w(D(1), 3);
        mv16(Camera_BG_X_pos, lo_w(M68K.d[1]));
        return;
    case InitCam_OOZ:
        lsr_w(D(0), 3);
        add_w(D(0), 0x50);
        mv16(Camera_BG_Y_pos, lo_w(M68K.d[0]));
        clr32(Camera_BG_X_pos);
        return;
    case InitCam_MCZ:
        clr32(Camera_BG_X_pos);
        clr32(Camera_BG_X_pos_P2);
        if (!tst8(Current_Act)) {
            divu_w(D(0), 3);
            sub_w(D(0), 0x140);
        } else {
            divu_w(D(0), 6);
            sub_w(D(0), 0x10);
        }
        mv16(Camera_BG_Y_pos, lo_w(M68K.d[0]));
        mv16(Camera_BG_Y_pos_P2, lo_w(M68K.d[0]));
        return;
    case InitCam_CNZ:
        clr32(Camera_BG_X_pos);
        clr32(Camera_BG_Y_pos);
        clr32(Camera_BG_Y_pos_P2);
        return;
    case InitCam_CPZ:
        lsr_w(D(0), 2);
        mv16(Camera_BG_Y_pos, lo_w(M68K.d[0]));
        mv16(Camera_BG_Y_pos_P2, lo_w(M68K.d[0]));
        lsr_w(D(1), 1);
        mv16(Camera_BG2_X_pos, lo_w(M68K.d[1]));
        lsr_w(D(1), 2);
        mv16(Camera_BG_X_pos, lo_w(M68K.d[1]));
        return;
    case InitCam_ARZ:
        if (tst8(Current_Act)) {
            sub_w(D(0), 0xE0);
            lsr_w(D(0), 1);
        } else sub_w(D(0), 0x180);
        mv16(Camera_BG_Y_pos, lo_w(M68K.d[0]));
        muls_w(D(1), 0x119);
        asr_l(D(1), 8);
        mv16(Camera_BG_X_pos, lo_w(M68K.d[1]));
        mv16(Camera_ARZ_BG_X_pos, lo_w(M68K.d[1]));
        clr16(Camera_BG_X_pos + 2);
        clr16(Camera_ARZ_BG_X_pos + 2);
        clr32(Camera_BG2_Y_pos);
        clr32(Camera_BG3_Y_pos);
        return;
    case InitCam_SCZ:
        clr32(Camera_BG_X_pos);
        clr32(Camera_BG_Y_pos);
        return;
    default:                                            /* the empty ones (HPZ, WFZ, DEZ) */
        return;
    }
}

void abi_LevelSizeLoad(void)
{
    for (int i = 0; i < 16; i += 2) clr16(Scroll_flags + i);
    for (int i = 0; i < 16; i += 2) clr16(Scroll_flags_copy + i);
    clr8(Deform_lock);
    for (int i = 0; i < 4; i++) clr8(Screen_Shaking_flags + i);
    moveq(D(0), 0);
    mv8(Dynamic_Resize_Routine, lo_b(M68K.d[0]));
    move_w(D(0), m68k_rd16(Current_ZoneAndAct));
    ror_b(D(0), 1);
    lsr_w(D(0), 4);
    A[0] = LevelSize + idx(M68K.d[0]);
    M68K.d[0] = m68k_rd32(A[0]);
    A[0] += 4;
    mv32(Camera_limits, M68K.d[0]);
    mv32(Camera_Target_limits, M68K.d[0]);
    mv32(Tails_limits, M68K.d[0]);
    M68K.d[0] = m68k_rd32(A[0]);
    A[0] += 4;
    mv32(Camera_limits + 4, M68K.d[0]);
    mv32(Camera_Target_limits + 4, M68K.d[0]);
    mv32(Tails_limits + 4, M68K.d[0]);
    mv16(Block_crossed_flags, 0x1010);
    mv16(Camera_Y_pos_bias, 0x60);
    mv16(Camera_Y_pos_bias_P2, 0x60);
    if (tst8(Last_star_pole_hit)) {                     /* from a star post: what it saved */
        call_routine(S2_Obj79_LoadData);
        move_w(D(1), m68k_rd16(MainCharacter + o_x_pos));
        move_w(D(0), m68k_rd16(MainCharacter + o_y_pos));
    } else {
        move_w(D(0), m68k_rd16(Current_ZoneAndAct));
        ror_b(D(0), 1);
        lsr_w(D(0), 5);
        A[1] = StartLocations + idx(M68K.d[0]);
        moveq(D(1), 0);
        move_w(D(1), m68k_rd16(A[1]));
        A[1] += 2;
        mv16(MainCharacter + o_x_pos, lo_w(M68K.d[1]));
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(A[1]));
        mv16(MainCharacter + o_y_pos, lo_w(M68K.d[0]));
    }
    sub_w(D(1), 0xA0);                                  /* the camera on him, within its limits */
    if (f_cs()) moveq(D(1), 0);
    move_w(D(2), m68k_rd16(Camera_Max_X_pos));
    cmp_w(M68K.d[1], M68K.d[2]);
    if (!f_cs()) move_w(D(1), M68K.d[2]);
    mv16(Camera_X_pos, lo_w(M68K.d[1]));
    mv16(Camera_X_pos_P2, lo_w(M68K.d[1]));
    sub_w(D(0), 0x60);
    if (f_cs()) moveq(D(0), 0);
    cmp_w(M68K.d[0], m68k_rd16(Camera_Max_Y_pos));
    if (!f_lt()) move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
    mv16(Camera_Y_pos, lo_w(M68K.d[0]));
    mv16(Camera_Y_pos_P2, lo_w(M68K.d[0]));
    init_camera_values();
}

/* ---- DrawInitialBG: d6 + 1 rows of 32 blocks of the background, from y = d4 down ---------- */
static void draw_rows(uint32_t address, uint32_t draw)
{
    do {
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5], d6 = M68K.d[6];
        moveq(D(5), (int8_t)-s2_wide_side);                 /* MOD(widescreen); 0 with it off */
        move_w(D(1), M68K.d[4]);
        call_routine(address);
        move_w(D(4), M68K.d[1]);
        moveq(D(5), (int8_t)-s2_wide_side);                 /* MOD(widescreen); 0 with it off */
        moveq(D(6), 0x1F);
        M68K.sr = 0x2700;
        call_routine(draw);
        M68K.sr = 0x2300;
        M68K.d[4] = d4;
        M68K.d[5] = d5;
        M68K.d[6] = d6;
        add_w(D(4), 0x10);
    } while (dbra(D(6)));
}

void abi_DrawInitialBG(void)
{
    A[5] = VDP_CTRL;
    A[6] = VDP_DATA;
    A[3] = Camera_BG_X_pos;
    A[4] = Level_Layout + 0x80;
    move_w(D(2), 0x6000);
    moveq(D(4), 0);
    if (!zone(casino_night_zone)) {
        if (tst16(Two_player_mode) && zone(mystic_cave_zone)) {     /* the whole of it */
            moveq(D(4), 0);
            moveq(D(6), 0x1F);
            draw_rows(S2_CalcVRAM_P1_AbsXAbsY_DoubleResolution,
                      S2_DrawBlockRow_AbsoluteXAbsoluteYCustomWidth);
            return;
        }
        moveq(D(4), -0x10);
    }
    moveq(D(6), 0x0F);
    draw_rows(S2_CalculateVRAMAddressOfBlockForPlayer1, S2_DrawBlockRow_CustomWidth);
}

/* ---- loadZoneBlockMaps: blocks, chunks, layout, the zone's second PLC and its palette ------ */

/* In two players a tile is two halves of 8x8: half its number */
static void halve_tile(void)
{
    move_w(D(1), M68K.d[0]);
    and_w(D(0), 0xF800);
    and_w(D(1), 0x7FF);
    lsr_w(D(1), 1);
    move_w(D(0), M68K.d[0] | M68K.d[1]);
}

void abi_loadLevelLayout(void)
{
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(Current_ZoneAndAct));
    ror_b(D(0), 1);
    lsr_w(D(0), 6);
    A[0] = Off_Level;
    move_w(D(0), m68k_rd16(A[0] + idx(M68K.d[0])));
    A[0] += M68K.d[0];                                  /* d0.l: the offset without sign */
    A[1] = Level_Layout;
    call_routine(S2_KosDec);
}

void abi_loadZoneBlockMaps(void)
{
    level_art_entry();
    uint32_t entry = A[2];
    A[2] += 4;
    unpack_next(Block_Table);
    if (zone(hill_top_zone)) {                          /* over EHZ's */
        A[1] = Block_Table_HTZ;
        A[0] = BM16_HTZ;
        call_routine(S2_KosDec);
    }
    if (tst16(Two_player_mode)) {
        A[1] = Block_Table;
        move_w(D(2), 0xBFF);
        do {
            move_w(D(0), m68k_rd16(A[1]));
            halve_tile();
            mv16(A[1], lo_w(M68K.d[0]));
            A[1] += 2;
        } while (dbra(D(2)));
    }
    unpack_next(Chunk_Table);
    call_routine(S2_loadLevelLayout);
    A[2] = entry + 4;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[2]));
    if (!f_eq()) call_routine(S2_LoadPLC);
    A[2] += 4;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[2]));
    call_routine(S2_PalLoad_Now);
}

/* ---- LoadAnimatedBlocks: the zone's blocks of animated tiles, over the last of its own ----- */

/* Hill Top's cliffs, whose tiles change with the camera: unpacked to where they are patched from */
void abi_PatchHTZTiles(void)
{
    A[0] = ArtNem_HTZCliffs;
    A[4] = Object_RAM_scratch;
    call_routine(S2_NemDecToRAM);
    A[1] = Object_RAM_scratch;
    A[4] = word_3FD9C;
    moveq(D(2), 0);
    moveq(D(4), 7);
    do {
        moveq(D(3), 5);
        do {
            moveq(D(0), -1);
            move_w(D(0), m68k_rd16(A[4]));
            A[4] += 2;
            A[2] = M68K.d[0];
            moveq(D(1), 0x1F);
            do {
                uint32_t v = m68k_rd32(A[1]);
                mv32(A[2], v);
                A[2] += 4;
                mv32(A[1], M68K.d[2]);
                A[1] += 4;
            } while (dbra(D(1)));
        } while (dbra(D(3)));
        A[4] += 0x0C;
    } while (dbra(D(4)));
}

void abi_LoadAnimatedBlocks(void)
{
    if (zone(hill_top_zone)) {
        call_routine(S2_PatchHTZTiles);
        mv8(Anim_Counters_1, 0xFF);
        mv16(HTZ_cliffs_frame, 0xFFFF);
    }
    if (zone(chemical_plant_zone)) mv8(Anim_Counters_1, 0xFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(AnimPatMaps + idx(M68K.d[0])));
    A[0] = AnimPatMaps + idx(M68K.d[0]);
    if (tst16(Two_player_mode) && zone(casino_night_zone)) A[0] = APM_CNZ2P;
    if (!tst16(A[0])) return;                           /* none */
    A[1] = Block_Table;
    A[1] += idx(m68k_rd16(A[0]));
    A[0] += 2;
    move_w(D(1), m68k_rd16(A[0]));
    A[0] += 2;
    if (!tst16(Two_player_mode)) {
        do {
            uint16_t v = m68k_rd16(A[0]);
            A[0] += 2;
            mv16(A[1], v);
            A[1] += 2;
        } while (dbra(D(1)));
        return;
    }
    do {                                                /* LoadLevelBlocks_2P: d1, the count, is
                                                         * lost to the tile (the original's bug) */
        move_w(D(0), m68k_rd16(A[0]));
        A[0] += 2;
        halve_tile();
        mv16(A[1], lo_w(M68K.d[0]));
        A[1] += 2;
    } while (dbra(D(1)));
}
