/*
 * levelframe.c - small parts of a level's loop and of its start: the oscillating numbers, the
 * rings' frame, the end of the act, the collision indexes (s2disasm: s2.asm
 * LoadCollisionIndexes, OscillateNumInit, OscillateNumDo, ChangeRingFrame, SetLevelEndType,
 * CheckLoadSignpostArt; REV01, fixBugs = 0).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 49BC-4CA8).
 */
#include "objops.h"

#define Primary_Collision       W(0xD600)
#define Secondary_Collision     W(0xD900)
#define Collision_addr          W(0xF796)
#define Camera_X_pos            W(0xEE00)
#define Camera_X_pos_P2         W(0xEE20)
#define Camera_Min_X_pos        W(0xEEC8)
#define Camera_Max_X_pos        W(0xEECA)
#define Tails_Min_X_pos         W(0xEEF8)
#define Tails_Max_X_pos         W(0xEEFA)
#define Current_ZoneAndAct      W(0xFE10)
#define Update_HUD_timer        W(0xFE1E)
#define Update_HUD_timer_2P     W(0xFECA)
#define Oscillating_Numbers     W(0xFE5E)
#define Logspike_anim_counter   W(0xFEA0)
#define Logspike_anim_frame     W(0xFEA1)
#define Rings_anim_counter      W(0xFEA2)
#define Rings_anim_frame        W(0xFEA3)
#define Unknown_anim_counter    W(0xFEA4)
#define Unknown_anim_frame      W(0xFEA5)
#define Ring_spill_anim_counter W(0xFEA6)
#define Ring_spill_anim_frame   W(0xFEA7)
#define Ring_spill_anim_accum   W(0xFEA8)
#define Level_Has_Signpost      W(0xFFC8)

#define Off_ColP                0x0049E8u
#define Off_ColS                0x004A2Cu
#define Osc_Data                0x004A84u
#define Osc_Data2               0x004B24u

enum { PLCID_Signpost = 0x27 };

/* The zone's two collision indexes, unpacked */
void abi_LoadCollisionIndexes(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    lsl_w(D(0), 2);
    mv32(Collision_addr, Primary_Collision);
    uint16_t zone = lo_w(M68K.d[0]);
    A[0] = m68k_rd32(Off_ColP + idx(M68K.d[0]));
    A[1] = Primary_Collision;
    call_routine(S2_KosDec);
    move_w(D(0), zone);
    A[0] = m68k_rd32(Off_ColS + idx(M68K.d[0]));
    A[1] = Secondary_Collision;
    call_routine(S2_KosDec);
}

void abi_OscillateNumInit(void)
{
    A[1] = Oscillating_Numbers;
    A[2] = Osc_Data;
    moveq(D(1), 0x20);
    do {
        uint16_t v = next_word();
        mv16(A[1], v);
        A[1] += 2;
    } while (dbra(D(1)));
}

/* 16 numbers (value, speed), each up and down by its step to its limit; d3 has a bit for each,
 * set on the way down */
void abi_OscillateNumDo(void)
{
    if (!tst16(Two_player_mode)) {
        cmp_m8(MainCharacter + o_routine, 6);
        if (!f_cs()) return;
    }
    A[1] = Oscillating_Numbers;
    A[2] = Osc_Data2;
    move_w(D(3), m68k_rd16(A[1]));
    A[1] += 2;
    moveq(D(1), 0x0F);
    do {
        move_w(D(2), next_word());
        move_w(D(4), next_word());
        uint32_t bit = 1u << (M68K.d[1] & 31);
        if (!(M68K.d[3] & bit)) {
            move_w(D(0), m68k_rd16(A[1] + 2));
            add_w(D(0), M68K.d[2]);
            mv16(A[1] + 2, lo_w(M68K.d[0]));
            add_m16(A[1], lo_w(M68K.d[0]));
            cmp_b(M68K.d[4], m68k_rd8(A[1]));
            if (!f_hi()) M68K.d[3] |= bit;
        } else {
            move_w(D(0), m68k_rd16(A[1] + 2));
            sub_w(D(0), M68K.d[2]);
            mv16(A[1] + 2, lo_w(M68K.d[0]));
            add_m16(A[1], lo_w(M68K.d[0]));
            cmp_b(M68K.d[4], m68k_rd8(A[1]));
            if (f_hi()) M68K.d[3] &= ~bit;
        }
        A[1] += 4;
    } while (dbra(D(1)));
    mv16(Oscillating_Numbers, lo_w(M68K.d[3]));
}

void abi_ChangeRingFrame(void)
{
    subi_m8(Logspike_anim_counter, 1);
    if (f_mi()) {
        mv8(Logspike_anim_counter, 0x0B);
        subi_m8(Logspike_anim_frame, 1);
        andi_m8(Logspike_anim_frame, 7);
    }
    subi_m8(Rings_anim_counter, 1);
    if (f_mi()) {
        mv8(Rings_anim_counter, 7);
        addi_m8(Rings_anim_frame, 1);
        andi_m8(Rings_anim_frame, 3);
    }
    subi_m8(Unknown_anim_counter, 1);
    if (f_mi()) {
        mv8(Unknown_anim_counter, 7);
        addi_m8(Unknown_anim_frame, 1);
        cmp_m8(Unknown_anim_frame, 6);
        if (!f_cs()) mv8(Unknown_anim_frame, 0);
    }
    if (!tst8(Ring_spill_anim_counter)) return;         /* the lost rings: slower and slower */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Ring_spill_anim_counter));
    add_w(D(0), m68k_rd16(Ring_spill_anim_accum));
    mv16(Ring_spill_anim_accum, lo_w(M68K.d[0]));
    rol_w(D(0), 7);
    and_w(D(0), 3);
    mv8(Ring_spill_anim_frame, lo_b(M68K.d[0]));
    subi_m8(Ring_spill_anim_counter, 1);
}

/* A signpost at the end of the act: in two players always, else not where it ends otherwise */
void abi_SetLevelEndType(void)
{
    static const uint16_t without[] = { 0x0001, 0x0500, 0x0600, 0x0701, 0x0A01, 0x0B01, 0x0C01,
                                        0x0D01, 0x0E00, 0x0F01, 0x1000 };
    mv16(Level_Has_Signpost, 0);
    if (!tst16(Two_player_mode)) {
        for (unsigned i = 0; i < sizeof without / sizeof *without; i++) {
            cmp_m16(Current_ZoneAndAct, without[i]);
            if (f_eq()) return;
        }
    }
    mv16(Level_Has_Signpost, 1);
}

/* Near the end of the act: the camera cannot go back, and the signpost's art */
void abi_CheckLoadSignpostArt(void)
{
    if (!tst16(Level_Has_Signpost)) return;
    if (tst16(Debug_placement_mode)) return;
    move_w(D(0), m68k_rd16(Camera_X_pos));
    move_w(D(1), m68k_rd16(Camera_Max_X_pos));
    sub_w(D(1), 0x100);
    cmp_w(M68K.d[0], M68K.d[1]);
    if (!f_lt() && tst8(Update_HUD_timer)) {
        cmp_w(M68K.d[1], m68k_rd16(Camera_Min_X_pos));
        if (!f_eq()) {
            mv16(Camera_Min_X_pos, lo_w(M68K.d[1]));
            if (tst16(Two_player_mode)) return;
            moveq(D(0), PLCID_Signpost);
            jump_routine(S2_LoadPLC2);
            return;
        }
    }
    if (!tst16(Two_player_mode)) return;                /* SignpostUpdateTailsBounds */
    move_w(D(0), m68k_rd16(Camera_X_pos_P2));
    move_w(D(1), m68k_rd16(Tails_Max_X_pos));
    sub_w(D(1), 0x100);
    cmp_w(M68K.d[0], M68K.d[1]);
    if (f_lt()) return;
    if (!tst8(Update_HUD_timer_2P)) return;
    cmp_w(M68K.d[1], m68k_rd16(Tails_Min_X_pos));
    if (f_eq()) return;
    mv16(Tails_Min_X_pos, lo_w(M68K.d[1]));
}
