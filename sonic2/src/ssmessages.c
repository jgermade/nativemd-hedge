/*
 * ssmessages.c - Sonic 2's object 5A: the special stage's checkpoints and messages (s2disasm
 * Obj5A; REV01): the rainbow of rings, the result (the hand, "cool", "not enough rings"...),
 * the rings to go, and the text flying out.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 35554-35DDE).
 */
#include "objops.h"
#include "ssobjects.h"

#define Obj5A_Index             0x035562u
#define Obj5A_RingsToGoText     0x035604u
#define Obj5A_ToGoOffsets       0x035612u
#define Obj5A_Rainbow_Frames    0x0357F4u
#define Obj5A_Rainbow_Positions 0x035846u
#define Obj5A_TextFrames        0x035C62u
#define byte_35DD6              0x035DD6u
#define Obj5A_Phrases           0x035DDEu
#define Obj5A_MapUnc_35E1E      0x035E1Eu
#define Obj5A_Obj5B_Obj60_MapUnc_3632A 0x03632Au
#define Obj5F_MapUnc_72D2       0x0072D2u
#define MapSpec_Straight4          0x0D1400u
#define MapSpec_Drop1           0x0D19FCu
#define CalcAngle               0x00364Eu
#define SSAllocateObject        0x006F8Eu
#define SSAllocateObjectAfterCurrent 0x006FA4u
#define SSStartNewAct           0x0076FAu
#define SSRainbowPaletteColors  0x035534u
#define SSClearObjs             0x0361CCu
#define SSTrack_drawing_index   W(0xDB0D)
#define SSTrack_last_mappings_copy W(0xDB28)
#define SS_Check_Rings_flag     W(0xDB86)
#define SS_Ring_Requirement     W(0xDB8C)
#define SS_2P_BCD_Score         W(0xDB93)
#define SS_NoCheckpoint_flag    W(0xDB95)
#define SS_Checkpoint_Rainbow_flag W(0xDB98)
#define SS_NoCheckpointMsg_flag W(0xDBA0)
#define SS_NoRingsTogoLifetime  W(0xDBA2)
#define SS_RingsToGoBCD         W(0xDBA4)
#define SS_HideRingsToGo        W(0xDBA6)
#define SS_TriggerRingsToGo     W(0xDBA7)
#define Two_player_flag         W(0xFE00)
#define Current_Special_Act     W(0xFE17)
#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)
#define Player_mode             W(0xFF70)
#define SS2p_RingBuffer         W(0xFFA0)
#define Graphics_Flags          W(0xFFF8)

enum { m_children = 0x0F, m_sub2 = 0x10, o_timer = 0x2A, o_rainbow = 0x2C, o_going_down = 0x2E,
       o_last = 0x2F, o_base = 0x30, p_digits = 0x3C };

/* Init_Obj5A */
static void init_text(void)
{
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x5A);
    mv32(a1 + o_mappings, Obj5A_MapUnc_35E1E);
    mv16(a1 + o_art_tile, 0x41A2);
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 1);
}

/* The rainbow's seven rings; or nothing at all once a checkpoint is passed without it */
static void init(void)
{
    if (tst8(SS_NoCheckpoint_flag) != 0) {
        sf8(SS_NoCheckpoint_flag);
        if (tst8(Two_player_flag) == 0) {
            sf8(SS_HideRingsToGo);
            sf8(SS_TriggerRingsToGo);
            mv16(SS_NoRingsTogoLifetime, 0);
            mv8(A[0] + 0x3A, 0);
        }
        jump_routine(S2_DeleteObject);
        return;
    }
    A[1] = m68k_rd32(SSTrack_last_mappings_copy);
    ccr_cmp(A[1], MapSpec_Straight4, 32);
    if (f_lt()) return;
    ccr_cmp(A[1], MapSpec_Drop1, 32);
    if (!f_lt()) return;
    moveq(D(0), 6);
    call_routine(SSRainbowPaletteColors);
    st8(SS_Checkpoint_Rainbow_flag);
    moveq(D(0), 6);
    do {
        call_routine(SSAllocateObject);
        if (!f_eq()) continue;
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x5A);
        mv8(a1 + o_routine, 2);
        mv32(a1 + o_mappings, Obj5A_Obj5B_Obj60_MapUnc_3632A);
        mv16(a1 + o_art_tile, 0x6322);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 5);
        mv8(a1 + o_timer, lo_b(M68K.d[0]));
        mv16(a1 + o_base, 0);
        mv8(a1 + o_mapping_frame, 0xFF);
    } while (dbra(D(0)));
    jump_routine(S2_DeleteObject);
}

/* Obj5A_CreateRingsToGoText: the number, "ring", "s", "to go" */
void abi_Obj5A_CreateRingsToGoText(void)
{
    st8(SS_TriggerRingsToGo);
    call_routine(SSAllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv32(a1 + o_mappings, Obj5F_MapUnc_72D2);
    mv16(a1 + o_art_tile, 0x41FA);
    mv8(a1 + o_id, 0x5A);
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 1);
    bset_m8(a1 + o_render_flags, 6);
    mv8(a1 + m_children, 0);
    mv8(a1 + o_routine, 0x0E);
    A[2] = a1 + m_sub2;
    move_w(D(1), 0x5A);
    move_w(D(2), 0x38);
    moveq(D(0), 0);
    moveq(D(3), 2);
    do {
        mv16(A[2], lo_w(M68K.d[1]));
        mv16(A[2] + 2, lo_w(M68K.d[2]));
        mv16(A[2] + 4, lo_w(M68K.d[0]));
        A[2] += 6;
        sub_w(D(1), 8);
    } while (dbra(D(3)));
    A[3] = Obj5A_RingsToGoText;
    move_w(D(1), 0x68);
    move_w(D(2), 0x38);
    for (;;) {
        move_b(D(0), m68k_rd8(A[3]));
        A[3] += 1;
        if (f_mi()) break;
        call_routine(SSAllocateObject);
        if (!f_eq()) return;
        init_text();
        mv8(A[1] + o_routine, 0x10);
        mv16(A[1] + o_x_pos, lo_w(M68K.d[1]));
        mv16(A[1] + o_y_pos, lo_w(M68K.d[2]));
        mv8(A[1] + o_mapping_frame, lo_b(M68K.d[0]));
        add_w(D(1), 8);
    }
    A[2] = Obj5A_ToGoOffsets;
    for (;;) {
        move_b(D(0), m68k_rd8(A[3]));
        A[3] += 1;
        if (f_mi()) break;
        call_routine(SSAllocateObject);
        if (!f_eq()) return;
        init_text();
        mv8(A[1] + o_routine, 0x12);
        mv16(A[1] + o_timer, next_word());
        mv16(A[1] + o_y_pos, lo_w(M68K.d[2]));
        mv8(A[1] + o_mapping_frame, lo_b(M68K.d[0]));
    }
    move_b(D(0), m68k_rd8(A[3]));
    A[3] += 1;
    call_routine(SSAllocateObject);
    if (!f_eq()) return;
    init_text();
    mv8(A[1] + o_routine, 0x14);
    mv16(A[1] + o_x_pos, next_word());
    mv16(A[1] + o_y_pos, lo_w(M68K.d[2]));
    mv8(A[1] + o_mapping_frame, lo_b(M68K.d[0]));
}

/* Obj5A_FlashMessage: six frames of every eight */
static void flash(void)
{
    if (tst8(SS_NoCheckpointMsg_flag) != 0) return;
    if (tst8(SS_HideRingsToGo) != 0) return;
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 7);
    cmp_b(M68K.d[0], 6);
    if (f_cs()) jump_routine(S2_DisplaySprite);
}

/* The rings the players still need, to its digits */
static void count_rings(void)
{
    move_w(D(0), m68k_rd16(Ring_count));
    cmp_m16(Player_mode, 1);
    if (f_lt()) add_w(D(0), m68k_rd16(Ring_count_2P));
    else if (!f_eq()) move_w(D(0), m68k_rd16(Ring_count_2P));
    sub_w(D(0), m68k_rd16(SS_Ring_Requirement));
    neg_w(D(0));
    if (!f_gt()) {
        moveq(D(0), 0);
        moveq(D(2), 1);
        add_m16(SS_NoRingsTogoLifetime, 1);
        cmp_m16(SS_NoRingsTogoLifetime, 0x0C);
        if (!f_cs()) st8(SS_HideRingsToGo);
    } else {
        moveq(D(1), 0);
        move_w(D(1), M68K.d[0]);
        moveq(D(0), 0);
        cmp_w(M68K.d[1], 0x64);
        if (!f_lt()) {
            do {
                add_w(D(0), 0x100);
                sub_w(D(1), 0x64);
            } while (f_gt());
        }
        divu_w(D(1), 0x0A);
        lsl_w(D(1), 4);
        or_b(D(0), M68K.d[1]);
        swap_l(D(1));
        or_b(D(0), M68K.d[1]);
        mv16(SS_NoRingsTogoLifetime, 0);
        sf8(SS_HideRingsToGo);
    }
    moveq(D(2), 1);
    A[1] = A[0] + m_sub2;
    mv16(SS_RingsToGoBCD, lo_w(M68K.d[0]));
    move_w(D(1), M68K.d[0]);
    and_w(D(1), 0x0F);
    mv8(A[1] + 5, lo_b(M68K.d[1]));
    lsr_w(D(0), 4);
    if (!f_eq()) {
        add_w(D(2), 1);
        move_w(D(1), M68K.d[0]);
        and_w(D(1), 0x0F);
        mv8(A[1] + 0x0B, lo_b(M68K.d[1]));
        lsr_w(D(0), 4);
        if (!f_eq()) {
            add_w(D(2), 1);
            and_w(D(0), 0x0F);
            mv8(A[1] + 0x11, lo_b(M68K.d[0]));
        }
    }
    mv8(A[0] + m_children, lo_b(M68K.d[2]));
}

/* Obj5A_VSReset: the act's rings kept, both counts and the players' digits at 0 */
static void vs_reset(void)
{
    A[3] = SS2p_RingBuffer;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Special_Act));
    sub_w(D(0), 1);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    uint32_t buffer = A[3] + idx(M68K.d[0]);
    mv16(buffer, m68k_rd16(Ring_count));
    mv16(buffer + 2, m68k_rd16(Ring_count_2P));
    mv16(Ring_count, 0);
    mv16(Ring_count_2P, 0);
    moveq(D(0), 0);
    mv16(MainCharacter + p_digits, lo_w(M68K.d[0]));
    mv8(MainCharacter + p_digits + 2, lo_b(M68K.d[0]));
    mv16(Sidekick + p_digits, lo_w(M68K.d[0]));
    mv8(Sidekick + p_digits + 2, lo_b(M68K.d[0]));
}

/* A piece of the hand at d3, d4 */
static void init_hand(uint8_t priority)
{
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x5A);
    mv8(a1 + o_routine, 6);
    mv32(a1 + o_mappings, Obj5A_MapUnc_35E1E);
    mv16(a1 + o_art_tile, 0x21A2);
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, priority);
    mv16(a1 + o_x_pos, lo_w(M68K.d[3]));
    mv16(a1 + o_y_pos, lo_w(M68K.d[4]));
}

/* Obj5A_CreateCheckpointWingedHand: the wings to a2, the hand to a1, down for the phrase 6 */
static void make_hand(void)
{
    move_w(D(4), 0x48);
    if (tst8(Two_player_flag) != 0) move_w(D(4), 0x1C);
    call_routine(SSAllocateObject);
    if (!f_eq()) return;
    init_hand(1);
    mv16(A[1] + o_timer, 0x46);
    mv8(A[1] + o_mapping_frame, 0x14);
    A[2] = A[1];
    call_routine(SSAllocateObject);
    if (!f_eq()) return;
    init_hand(0);
    mv16(A[1] + o_base, lo_w(M68K.d[4]));
    mv16(A[1] + o_timer, 0x46);
    mv8(A[1] + o_mapping_frame, 0x15);
    cmp_w(M68K.d[0], 6);
    if (!f_eq()) return;
    st8(A[1] + o_last);
    bset_m8(A[1] + o_render_flags, 1);
}

/* A letter or digit d0 at d1, d2 */
static void init_letter(uint32_t mappings, uint16_t tile)
{
    uint32_t a1 = A[1];
    mv8(a1 + o_mapping_frame, lo_b(M68K.d[0]));
    mv32(a1 + o_mappings, mappings);
    mv16(a1 + o_art_tile, tile);
    mv8(a1 + o_id, 0x5A);
    mv8(a1 + o_routine, 4);
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 1);
    mv16(a1 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a1 + o_y_pos, lo_w(M68K.d[2]));
    mv16(a1 + o_timer, 0x46);
}

/* Obj5A_PrintWord: the word d0 from d1, d2 on */
static void print_word(void)
{
    A[3] = Obj5A_TextFrames;
    A[3] += sext_w(m68k_rd16(A[3] + idx(M68K.d[0])));
    for (;;) {
        move_b(D(0), m68k_rd8(A[3]));
        A[3] += 1;
        if (f_mi()) return;
        call_routine(SSAllocateObjectAfterCurrent);
        if (!f_eq()) return;
        init_letter(Obj5A_MapUnc_35E1E, 0x41A2);
        add_w(D(1), 8);
    }
}

/* The next word of the phrase at a2: false at its end */
static bool phrase_word(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[2]));
    A[2] += 1;
    return !f_mi();
}

static void phrase(void)
{
    A[2] = Obj5A_Phrases;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
}

/* Obj5A_CreateRingReqMessage: "get n rings" */
void abi_Obj5A_CreateRingReqMessage(void)
{
    moveq(D(0), 0);
    move_w(D(1), 0x54);
    move_w(D(2), 0x6C);
    print_word();
    call_routine(SSStartNewAct);
    move_w(D(4), M68K.d[1]);
    move_w(D(5), M68K.d[2]);
    movea_w(3, lo_w(M68K.d[2]));
    move_w(D(1), 0x80);
    cmp_w(M68K.d[2], 2);
    if (!f_eq()) sub_w(D(1), 8);
    move_w(D(2), 0x6C);
    do {
        move_w(D(6), M68K.d[4]);
        lsr_w(D(4), 4);
        and_w(D(6), 0x0F);
        move_b(D(0), M68K.d[6]);
        swap_l(D(5));
        call_routine(SSAllocateObjectAfterCurrent); /* Obj5A_PrintNumber */
        if (f_eq()) init_letter(Obj5F_MapUnc_72D2, 0x41FA);
        sub_w(D(1), 8);
        swap_l(D(5));
    } while (dbra(D(5)));
    moveq(D(0), 2);
    phrase();
    move_w(D(2), 0x6C);
    move_w(D(1), 0x84);
    cmpa_w(3, 2);
    if (f_eq()) add_w(D(1), 8);
    while (phrase_word()) print_word();
}

/* loc_35D6E */
void ss_print_message(void)
{
    move_w(D(1), 0x74);
    move_w(D(2), 0x68);
    phrase();
    cmp_b(M68K.d[0], 4);
    if (!f_eq()) move_w(D(1), 0x5E);
    while (phrase_word()) {
        cmp_b(M68K.d[0], 2);
        if (f_eq()) {
            move_w(D(1), 0x5E);
            move_w(D(2), 0x7E);
        }
        print_word();
        add_w(D(1), 8);
    }
}

/* Obj5A_PrintCheckpointMessage */
static void print_checkpoint_message(void)
{
    move_w(D(3), 0x80);
    make_hand();
    cmp_m16(Player_mode, 1);
    if (f_gt()) {
        add_m16(A[1] + o_art_tile, 0x2000);
        add_m16(A[2] + o_art_tile, 0x2000);
    }
    ss_print_message();
}

/* Obj5A_PrintPhrase: d0 = 8 on, in the middle */
void abi_Obj5A_PrintPhrase(void)
{
    move_w(D(3), M68K.d[0]);
    sub_w(D(3), 8);
    lsr_w(D(3), 1);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(byte_35DD6 + idx(M68K.d[3])));
    move_w(D(2), 0x48);
    phrase();
    while (phrase_word()) {
        print_word();
        add_w(D(1), 8);
    }
}

/* loc_358C4: the first of the rainbow's rings at its end tells the result */
static void checkpoint(void)
{
    uint32_t a0 = A[0];
    cmp_m16(a0 + o_x_pos, 0xE8);
    if (!f_eq()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    moveq(D(0), 0);
    call_routine(SSRainbowPaletteColors);
    sf8(SS_Checkpoint_Rainbow_flag);
    st8(SS_NoCheckpointMsg_flag);
    if (tst8(Two_player_flag) == 0) {
        move_w(D(1), 6);
        move_w(D(0), 0xED);
        move_w(D(2), m68k_rd16(Ring_count));
        add_w(D(2), m68k_rd16(Ring_count_2P));
        cmp_w(M68K.d[2], m68k_rd16(SS_Ring_Requirement));
        if (!f_lt()) {
            move_w(D(1), 4);
            move_w(D(0), 0xA1);
        }
        call_routine(S2_PlaySound);
        move_w(D(0), M68K.d[1]);
        print_checkpoint_message();
        jump_routine(S2_DeleteObject);
        return;
    }
    move_w(D(0), 0xA1);
    call_routine(S2_PlaySound);
    addi_m8(SS_2P_BCD_Score, 0x10);
    moveq(D(6), 0);
    addi_m8(Current_Special_Act, 1);
    move_w(D(0), 0x0C);
    move_w(D(2), m68k_rd16(Ring_count));
    cmp_w(M68K.d[2], m68k_rd16(Ring_count_2P));
    if (f_eq()) {                                   /* a tie */
        subi_m8(SS_2P_BCD_Score, 0x10);
        move_w(D(0), 0x10);
        abi_Obj5A_PrintPhrase();
        cmp_m8(Current_Special_Act, 3);
        if (!f_eq()) {
            mv16(a0 + o_timer, 0x46);
            mv8(a0 + o_routine, 0x0A);
        } else {
            vs_reset();
            mv16(a0 + o_timer, 0x46);
            mv8(a0 + o_routine, 0x0C);
        }
        return;
    }
    if (!f_gt()) {                                  /* the second player */
        subi_m8(SS_2P_BCD_Score, 0x10);
        addi_m8(SS_2P_BCD_Score, 1);
        move_w(D(0), 0x0E);
        tst8(Graphics_Flags);
        if (f_mi()) move_w(D(0), 0x14);
        move_w(D(6), 0x2000);
    }
    move_w(D(3), 0x80);
    make_hand();
    add_m16(A[1] + o_art_tile, lo_w(M68K.d[6]));
    add_m16(A[2] + o_art_tile, lo_w(M68K.d[6]));
    abi_Obj5A_PrintPhrase();
    jump_routine(S2_DeleteObject);
}

static void rainbow(void)
{
    uint32_t a0 = A[0];
    cmp_m8(SSTrack_drawing_index, 4);
    if (!f_eq()) {
        tst8(a0 + o_mapping_frame);
        if (!f_mi()) jump_routine(S2_DisplaySprite);
        return;
    }
    move_w(D(0), m68k_rd16(a0 + o_rainbow));
    mv8(a0 + o_mapping_frame, m68k_rd8(Obj5A_Rainbow_Frames + idx(M68K.d[0])));
    if (f_mi()) {
        checkpoint();
        return;
    }
    add_m16(a0 + o_rainbow, 1);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_timer));
    add_w(D(0), M68K.d[0]);
    add_w(D(0), m68k_rd16(a0 + o_base));
    mv8(a0 + o_x_pos + 1, m68k_rd8(Obj5A_Rainbow_Positions + idx(M68K.d[0])));
    mv8(a0 + o_y_pos + 1, m68k_rd8(Obj5A_Rainbow_Positions + 1 + idx(M68K.d[0])));
    add_m16(a0 + o_base, 0x0E);
    jump_routine(S2_DisplaySprite);
}

/* The stage's end after its music, by routine $C */
static void stage_over(void)
{
    move_w(D(0), 0xF9);
    call_routine(S2_PlayMusic);
    mv16(A[0] + o_timer, 0x30);
    mv8(A[0] + o_routine, 0x0C);
}

/* The hand to and fro, four pixels up; at its time's end, the next act */
static void handshake(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_mapping_frame, 0x15);
    if (f_eq()) {
        move_w(D(0), m68k_rd16(a0 + o_base));
        if (tst8(a0 + o_going_down) == 0) {
            sub_m16(a0 + o_y_pos, 1);
            sub_w(D(0), 4);
            cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
            if (!f_lt()) {
                add_w(D(0), 1);
                mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
                st8(a0 + o_going_down);
            }
        } else {
            add_m16(a0 + o_y_pos, 1);
            add_w(D(0), 4);
            cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
            if (!f_gt()) {
                sub_w(D(0), 1);
                mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
                sf8(a0 + o_going_down);
            }
        }
    }
    sub_m16(a0 + o_timer, 1);
    if (!f_eq()) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    if (tst8(a0 + o_last) != 0) {
        stage_over();
        return;
    }
    cmp_m8(a0 + o_mapping_frame, 0x15);
    if (f_eq() && tst16(a0 + o_base) != 0) {
        if (tst8(Two_player_flag) == 0) {
            abi_Obj5A_CreateRingReqMessage();
        } else {
            vs_reset();
            cmp_m8(Current_Special_Act, 3);
            if (f_eq()) {
                stage_over();
                return;
            }
            move_w(D(0), 0x0A);
            abi_Obj5A_PrintPhrase();
        }
    }
    jump_routine(S2_DeleteObject);
}

static void flyout_init(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (f_eq()) {
        cmp_m8(a0 + o_mapping_frame, 0x13);
        if (f_gt()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        mv8(a0 + o_routine, 8);
        mv16(a0 + o_inertia, 8);
        move_w(D(1), m68k_rd16(a0 + o_x_pos));
        sub_w(D(1), 0x80);
        move_w(D(2), m68k_rd16(a0 + o_y_pos));
        sub_w(D(2), 0x70);
        call_routine(CalcAngle);
        mv8(a0 + o_angle, lo_b(M68K.d[0]));
    }
    jump_routine(S2_DisplaySprite);
}

static void flyout(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(S2_CalcSine);
    muls_w(D(0), (int16_t)m68k_rd16(a0 + o_inertia));
    muls_w(D(1), (int16_t)m68k_rd16(a0 + o_inertia));
    asr_w(D(0), 8);
    asr_w(D(1), 8);
    add_m16(a0 + o_x_pos, lo_w(M68K.d[1]));
    add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
    cmp_m16(a0 + o_x_pos, 0);
    if (!f_lt()) {
        cmp_m16(a0 + o_x_pos, 0x100);
        if (!f_gt()) {
            cmp_m16(a0 + o_y_pos, 0);
            if (!f_lt()) {
                jump_routine(S2_DisplaySprite);
                return;
            }
        }
    }
    jump_routine(S2_DeleteObject);
}

void abi_Obj5A(void)
{
    uint32_t t = indexed(Obj5A_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x035578: init(); break;
    case 0x0357FE: rainbow(); break;
    case 0x035B5A: flyout_init(); break;
    case 0x0359CE: handshake(); break;
    case 0x035B96: flyout(); break;
    case 0x0359A6:
        sub_m16(a0 + o_timer, 1);
        if (!f_eq()) break;
        move_w(D(0), 0x0A);
        abi_Obj5A_PrintPhrase();
        jump_routine(S2_DeleteObject);
        break;
    case 0x0359BC:
        sub_m16(a0 + o_timer, 1);
        if (!f_eq()) break;
        st8(SS_Check_Rings_flag);
        jump_routine(SSClearObjs);
        break;
    case 0x035706:
        mv8(SS_HideRingsToGo, m68k_rd8(SS_TriggerRingsToGo));
        if (!f_eq()) break;
        count_rings();
        flash();
        break;
    case 0x0357B2: flash(); break;
    case 0x0357D2:                                  /* "to go", nearer without the "s" */
        moveq(D(0), 0);
        cmp_m16(SS_RingsToGoBCD, 2);
        if (f_cs()) moveq(D(0), -8);
        add_w(D(0), m68k_rd16(a0 + o_timer));
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        flash();
        break;
    case 0x0357E8:                                  /* the "s" */
        moveq(D(0), 0);
        cmp_m16(SS_RingsToGoBCD, 2);
        if (!f_cs()) flash();
        break;
    default: jump_routine(t); break;
    }
}

/* SSClearObjs: every object, and the sprite table */
void abi_SSClearObjs(void)
{
    A[1] = 0x00FFB000u;
    move_w(D(0), 0x1FF);
    moveq(D(1), 0);
    do {
        for (unsigned n = 0; n < 4; n++) {
            mv32(A[1], M68K.d[1]);
            A[1] += 4;
        }
    } while (dbra(D(0)));
    A[1] = W(0xF800);
    moveq(D(0), 0);
    move_w(D(1), 0xA0);
    do {
        mv32(A[1], M68K.d[0]);
        A[1] += 4;
    } while (dbra(D(1)));
}
