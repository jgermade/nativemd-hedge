/*
 * ssstart.c - Sonic 2's special stage's start and score: object 5F, the "START" banner that
 * breaks into letters; object 87, the ring counters; the free objects' search
 * (SSAllocateObject and AfterCurrent), an act's required rings (SSStartNewAct), the track's
 * place on the screen (SSSetGeometryOffsets) and the first act's data (SSInitPalAndData);
 * s2disasm, REV01.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 6F8E-6FC0, 70F0-7240, 7356-7756, 77A2-7822).
 */
#include "objops.h"

#define Obj5F_Index             0x0070FEu
#define Obj5F_MapUnc_7240       0x007240u
#define Obj5F_Letters           0x00728Cu
#define Obj5F_MapUnc_72D2       0x0072D2u
#define Obj87_Index             0x007364u
#define SSCurveOffsets          0x00768Au
#define SpecialStage_RingReq_Team  0x007756u
#define SpecialStage_RingReq_Alone 0x007772u
#define SpecialStage_Palettes   0x00778Eu
#define PalLoad_ForFade         0x002712u
#define CalcAngle               0x00364Eu
#define Obj5A_CreateRingReqMessage 0x035CE2u
#define Obj5A_PrintPhrase       0x035DAAu
#define SSRAM_MiscKoz_SpecialObjectLocations W(0x8778)
#define SSRAM_MiscNem_SpecialLevelLayout     W(0x855C)
#define SSTrack_drawing_index   W(0xDB0D)
#define SSTrack_Orientation     W(0xDB0E)
#define SSTrack_mapping_frame   W(0xDB10)
#define SS_player_anim_frame_timer W(0xDB21)
#define SpecialStage_Started    W(0xDB23)
#define SpecialStage_LastSegment2 W(0xDB4C)
#define SS_CurrentLevelObjectLocations W(0xDB88)
#define SS_Ring_Requirement     W(0xDB8C)
#define SS_CurrentLevelLayout   W(0xDB8E)
#define SS_2P_BCD_Score         W(0xDB93)
#define SS_Star_color_2         W(0xDB9F)
#define SS_Offset_X             W(0xF73E)
#define SS_Offset_Y             W(0xF740)
#define Two_player_flag         W(0xFE00)
#define Current_Special_Stage   W(0xFE16)
#define Current_Special_Act     W(0xFE17)
#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)
#define Perfect_rings_flag      W(0xFF42)
#define Player_mode             W(0xFF70)
#define SS2p_RingBuffer         W(0xFFA0)
#define Got_Emerald             W(0xFFB0)

enum { m_routine = 0x0A, m_children = 0x0F, m_sub2 = 0x10, o_timer = 0x2A, p_hundreds = 0x3C,
       p_tens = 0x3D, p_units = 0x3E };

/* The free object from a1 on, d5 + 1 looked at; Z when found */
static void look_for_free(void)
{
    do {
        if (tst8(A[1]) == 0) return;
        A[1] += 0x40;
    } while (dbra(D(5)));
}

void abi_SSAllocateObject(void)
{
    A[1] = W(0xB200);
    move_w(D(5), 0x76);
    look_for_free();
}

void abi_SSAllocateObjectAfterCurrent(void)
{
    A[1] = A[0];
    move_w(D(5), 0xCFC0);
    sub_w(D(5), A[0]);
    lsr_w(D(5), 6);
    sub_w(D(5), 1);
    if (!f_cs()) look_for_free();
}

/* The letters flying out: loc_710A */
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

/* loc_71B4: into its seven pieces, each away from the middle */
static void break_up(void)
{
    uint32_t a0 = A[0];
    moveq(D(6), 6);
    A[2] = Obj5F_Letters;
    moveq(D(3), 2);
    mv16(a0 + o_inertia, 8);
    mv8(a0 + o_routine, 6);
    do {
        call_routine(S2_SSAllocateObject);
        if (!f_eq()) continue;
        moveq(D(0), 0);
        move_w(D(1), 0x0F);
        do {
            mv32(A[1] + idx(M68K.d[0]), m68k_rd32(a0 + idx(M68K.d[0])));
            add_w(D(0), 4);
        } while (dbra(D(1)));
        mv8(A[1] + o_mapping_frame, lo_b(M68K.d[3]));
        add_w(D(3), 1);
        move_w(D(2), 0xFFD8);
        move_w(D(1), m68k_rd16(A[2] + 8));
        call_routine(CalcAngle);
        mv8(A[1] + o_angle, lo_b(M68K.d[0]));
        A[2] += 0x0A;
    } while (dbra(D(6)));
    mv8(a0 + o_routine, 0x0A);
    mv16(a0 + o_timer, 0x1E);
}

void abi_Obj5F(void)
{
    uint32_t t = indexed(Obj5F_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x00714A:
        if (tst8(Two_player_flag) != 0) {
            move_w(D(0), 8);
            call_routine(Obj5A_PrintPhrase);
        }
        mv16(a0 + o_x_pos, 0x80);
        mv16(a0 + o_y_pos, 0xFFC0);
        mv16(a0 + o_y_vel, 0x100);
        mv32(a0 + o_mappings, Obj5F_MapUnc_7240);
        mv16(a0 + o_art_tile, 0x038A);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 1);
        mv8(a0 + o_routine, 2);
        /* fall through */
    case 0x00718A:
        call_routine(S2_ObjectMove);
        cmp_m16(a0 + o_y_pos, 0x48);
        if (!f_lt()) {
            mv16(a0 + o_y_vel, 0);
            mv16(a0 + o_y_pos, 0x48);
            mv8(a0 + o_routine, 4);
            mv8(a0 + o_timer, 0x0F);
        }
        jump_routine(S2_DisplaySprite);
        break;
    case 0x0071B4:
        subi_m8(a0 + o_timer, 1);
        if (f_eq()) break_up();
        else jump_routine(S2_DisplaySprite);
        break;
    case 0x00710A: flyout(); break;
    case 0x00723E: break;
    case 0x007218:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        if (tst8(Two_player_flag) != 0) {
            move_w(D(0), 0x0A);
            call_routine(Obj5A_PrintPhrase);
        } else {
            call_routine(Obj5A_CreateRingReqMessage);
        }
        st8(SpecialStage_Started);
        jump_routine(S2_DeleteObject);
        break;
    default: jump_routine(t); break;
    }
}

/* An object 87 of another kind, n of its pieces shown */
static bool make_counter(uint8_t kind, uint8_t n)
{
    call_routine(S2_SSAllocateObject);
    if (!f_eq()) return false;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x87);
    mv8(a1 + m_routine, kind);
    mv32(a1 + o_mappings, Obj5F_MapUnc_72D2);
    mv16(a1 + o_art_tile, 0x41FA);
    mv8(a1 + o_render_flags, 4);
    bset_m8(a1 + o_render_flags, 6);
    mv8(a1 + m_children, n);
    A[2] = a1 + m_sub2;
    return true;
}

static void init_counters(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + m_routine, 2);
    mv32(a0 + o_mappings, Obj5F_MapUnc_72D2);
    mv16(a0 + o_art_tile, 0x41FA);
    mv8(a0 + o_render_flags, 4);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + m_children, 2);
    move_w(D(0), 0x20);
    moveq(D(1), 0);
    A[1] = a0 + m_sub2;
    mv16(A[1], 0x48);
    mv16(A[1] + 2, lo_w(M68K.d[0]));
    mv16(A[1] + 4, lo_w(M68K.d[1]));
    mv16(A[1] + 6, 0xE0);
    mv16(A[1] + 8, lo_w(M68K.d[0]));
    mv16(A[1] + 0x0A, lo_w(M68K.d[1]));
    mv16(A[1] + 0x0E, lo_w(M68K.d[0]));
    mv16(A[1] + 0x14, lo_w(M68K.d[0]));
    mv16(A[1] + 0x1A, lo_w(M68K.d[0]));
    mv16(A[1] + 0x20, lo_w(M68K.d[0]));
    if (tst8(Two_player_flag) == 0) {
        cmp_m16(Player_mode, 0);
        if (!f_eq()) {                              /* alone: one counter in the middle */
            subi_m8(a0 + m_children, 1);
            mv16(A[1], 0x94);
            return;
        }
        if (!make_counter(4, 1)) return;            /* both players' */
        mv16(A[2], 0x80);
        mv16(A[2] + 2, lo_w(M68K.d[0]));
        mv16(A[2] + 4, lo_w(M68K.d[1]));
        mv16(A[2] + 8, lo_w(M68K.d[0]));
        mv16(A[2] + 0x0E, lo_w(M68K.d[0]));
        return;
    }
    if (!make_counter(6, 0)) return;                /* the acts won */
    move_w(D(0), 0x2C);
    move_w(D(1), 0x0A);
    for (unsigned n = 0; n < 3; n++) {
        mv16(A[2] + 2 + 6 * n, lo_w(M68K.d[0]));
        mv16(A[2] + 4 + 6 * n, lo_w(M68K.d[1]));
    }
}

/* A digit, and one more in the count n */
static void put_digit(unsigned n)
{
    add_w(D(n), 1);
    mv8(A[2], lo_b(M68K.d[0]));
    A[2] += 6;
}

/* The hundreds and tens of the player at p from a2 on, counted in dn, no leading 0 */
static void two_digits(uint32_t p, unsigned n)
{
    move_b(D(0), m68k_rd8(p + p_hundreds));
    if (!f_eq()) put_digit(n);
    move_b(D(0), m68k_rd8(p + p_tens));
    move_b(D(n), M68K.d[n]);
    if (f_eq()) {
        move_b(D(0), M68K.d[0]);
        if (f_eq()) return;
    }
    put_digit(n);
}

/* The places of d4 + 1 digits from d1 on */
static void put_places(void)
{
    do {
        mv16(A[1] + idx(M68K.d[5]), lo_w(M68K.d[1]));
        add_w(D(1), 8);
        add_w(D(5), 6);
    } while (dbra(D(4)));
}

/* loc_7480: the players' counters, or the only one's */
static void counters(void)
{
    moveq(D(0), 0);
    moveq(D(3), 0);
    moveq(D(5), 0);
    A[1] = A[0] + m_sub2;
    A[2] = A[1];
    A[2] += 5;
    cmp_m16(Player_mode, 2);
    bool sonic = !f_eq();
    if (sonic) {
        two_digits(MainCharacter, 3);
        add_w(D(3), 1);
        mv8(A[2], m68k_rd8(MainCharacter + p_units));
        A[2] += 6;
        move_w(D(4), M68K.d[3]);
        sub_w(D(4), 1);
        move_w(D(1), 0x48);
        if (tst16(Player_mode) != 0) add_w(D(1), 0x54);
        put_places();
        cmp_m16(Player_mode, 1);
    }
    if (!sonic || !f_eq()) {
        moveq(D(0), 0);
        moveq(D(4), 0);
        two_digits(Sidekick, 4);
        mv8(A[2], m68k_rd8(Sidekick + p_units));
        add_w(D(4), 1);
        add_w(D(3), M68K.d[4]);
        sub_w(D(4), 1);
        move_w(D(1), 0xE0);
        if (tst16(Player_mode) != 0) sub_w(D(1), 0x44);
        put_places();
    }
    mv8(A[0] + m_children, lo_b(M68K.d[3]));
    jump_routine(S2_DisplaySprite);
}

/* loc_753E: both players' rings together */
static void total(void)
{
    moveq(D(0), 0);
    moveq(D(1), 0);
    moveq(D(2), 0);
    moveq(D(3), 1);
    move_b(D(0), m68k_rd8(MainCharacter + p_units));
    add_b(D(0), m68k_rd8(Sidekick + p_units));
    move_b(D(1), m68k_rd8(MainCharacter + p_tens));
    add_b(D(1), m68k_rd8(Sidekick + p_tens));
    move_b(D(2), m68k_rd8(MainCharacter + p_hundreds));
    add_b(D(2), m68k_rd8(Sidekick + p_hundreds));
    cmp_b(M68K.d[0], 0x0A);
    if (!f_cs()) {
        add_w(D(1), 1);
        sub_b(D(0), 0x0A);
    }
    move_b(D(1), M68K.d[1]);
    if (!f_eq()) {
        cmp_b(M68K.d[1], 0x0A);
        if (!f_cs()) {
            add_b(D(2), 1);
            sub_b(D(1), 0x0A);
        }
        add_w(D(3), 1);
        move_b(D(2), M68K.d[2]);
        if (!f_eq()) add_w(D(3), 1);
    } else {
        move_b(D(2), M68K.d[2]);
        if (!f_eq()) add_w(D(3), 2);
    }
    uint32_t a1 = A[1] = A[0] + m_sub2;
    mv8(A[0] + m_children, lo_b(M68K.d[3]));
    cmp_b(M68K.d[3], 2);
    if (f_lt()) {
        mv16(a1, 0x80);
        mv8(a1 + 5, lo_b(M68K.d[0]));
    } else if (f_eq()) {
        mv16(a1, 0x7C);
        mv8(a1 + 5, lo_b(M68K.d[1]));
        mv16(a1 + 6, 0x84);
        mv8(a1 + 0x0B, lo_b(M68K.d[0]));
    } else {
        mv16(a1, 0x78);
        mv8(a1 + 5, lo_b(M68K.d[2]));
        mv16(a1 + 6, 0x80);
        mv8(a1 + 0x0B, lo_b(M68K.d[1]));
        mv16(a1 + 0x0C, 0x88);
        mv8(a1 + 0x11, lo_b(M68K.d[0]));
    }
    jump_routine(S2_DisplaySprite);
}

/* Up to three marks from x on, 16 pixels apart, for the n in d; false after the third */
static bool marks(uint32_t *d, uint8_t mask, uint8_t one, uint16_t x)
{
    and_b(d, mask);
    if (f_eq()) return true;
    for (unsigned n = 0; ; n++) {
        add_w(D(2), 1);
        mv16(A[1], (uint16_t)(x + 0x10 * n));
        if (n == 2) return false;
        A[1] += 6;
        sub_b(d, one);
        if (f_eq()) return true;
    }
}

/* loc_75DE: the acts each player won */
static void acts_won(void)
{
    move_b(D(0), m68k_rd8(SS_2P_BCD_Score));
    if (f_eq()) return;
    A[1] = A[0] + m_sub2;
    moveq(D(2), 0);
    move_b(D(1), M68K.d[0]);
    if (marks(D(0), 0xF0, 0x10, 0x20)) marks(D(1), 0x0F, 1, 0xB8);
    mv8(A[0] + m_children, lo_b(M68K.d[2]));
    jump_routine(S2_DisplaySprite);
}

void abi_Obj87(void)
{
    uint32_t t = indexed(Obj87_Index, A[0] + m_routine);
    switch (t) {
    case 0x00736C: init_counters(); break;
    case 0x007480: counters(); break;
    case 0x00753E: total(); break;
    case 0x0075DE: acts_won(); break;
    default: jump_routine(t); break;
    }
}

/* SSSetGeometryOffsets: where the players' tube is, by the track's frame */
void abi_SSSetGeometryOffsets(void)
{
    move_b(D(0), m68k_rd8(SSTrack_drawing_index));
    cmp_b(M68K.d[0], m68k_rd8(SS_player_anim_frame_timer));
    if (!f_eq()) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(SSTrack_mapping_frame));
    add_w(D(0), M68K.d[0]);
    A[2] = SSCurveOffsets + idx(M68K.d[0]);
    move_b(D(0), m68k_rd8(A[2]));
    A[2] += 1;
    tst8(SSTrack_Orientation);
    if (!f_eq()) neg_b(D(0));
    ext_w(D(0));
    add_w(D(0), 0x80);
    mv16(SS_Offset_X, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(A[2]));
    ext_w(D(0));
    add_w(D(0), 0x36);
    mv16(SS_Offset_Y, lo_w(M68K.d[0]));
}

/* SSStartNewAct: the act's rings, in decimal to d1, its digits less one in d2 */
void abi_SSStartNewAct(void)
{
    moveq(D(1), 0);
    moveq(D(2), 1);
    move_w(D(0), m68k_rd16(Current_Special_Stage));
    move_b(D(1), M68K.d[0]);
    lsr_w(D(0), 8);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    uint32_t table = tst16(Player_mode) != 0 ? SpecialStage_RingReq_Alone : SpecialStage_RingReq_Team;
    move_b(D(1), m68k_rd8(table + idx(M68K.d[0])));
    mv16(SS_Ring_Requirement, lo_w(M68K.d[1]));
    moveq(D(0), 0);
    cmp_w(M68K.d[1], 0x64);
    if (!f_lt()) {
        add_w(D(2), 1);
        sub_w(D(1), 0x64);
        move_w(D(0), 0x100);
        cmp_w(M68K.d[1], 0x64);
        if (!f_lt()) {
            sub_w(D(1), 0x64);
            add_w(D(0), 0x100);
        }
    }
    divu_w(D(1), 0x0A);
    lsl_w(D(1), 4);
    or_b(D(0), M68K.d[1]);
    swap_l(D(1));
    or_b(D(0), M68K.d[1]);
    move_w(D(1), M68K.d[0]);
    add_m16(Current_Special_Stage, 1);
}

void abi_SSInitPalAndData(void)
{
    clr8(Current_Special_Act);
    mv8(SpecialStage_LastSegment2, 0xFF);
    mv16(Ring_count, 0);
    mv16(Ring_count_2P, 0);
    mv8(Perfect_rings_flag, 0);
    mv8(Got_Emerald, 0);
    mv8(SS_Star_color_2, 4);
    A[2] = SS2p_RingBuffer;
    moveq(D(0), 0);
    for (unsigned n = 0; n < 6; n++) {
        mv16(A[2], lo_w(M68K.d[0]));
        A[2] += 2;
    }
    moveq(D(0), 0x18);
    call_routine(PalLoad_ForFade);
    A[1] = SpecialStage_Palettes;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Special_Stage));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    if (tst8(Two_player_flag) != 0) {
        cmp_b(M68K.d[0], 4);
        if (!f_cs()) add_w(D(0), 6);
    }
    move_w(D(0), m68k_rd16(A[1] + idx(M68K.d[0])));
    call_routine(PalLoad_ForFade);
    A[0] = SSRAM_MiscKoz_SpecialObjectLocations;
    A[0] += sext_w(m68k_rd16(A[0] + idx(M68K.d[1])));
    mv32(SS_CurrentLevelObjectLocations, A[0]);
    A[0] = SSRAM_MiscNem_SpecialLevelLayout;
    A[0] += sext_w(m68k_rd16(A[0] + idx(M68K.d[1])));
    mv32(SS_CurrentLevelLayout, A[0]);
}
