/*
 * rock.c - Sonic 2's object 32: the breakable rock of Hill Top and block of Chemical Plant
 * (s2disasm Obj32; REV01), and SmashableObject_LoadPoints, the points of what is smashed in a
 * chain. Init by zone; solid, broken by a player rolling onto it (thrown up), its pieces
 * falling.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2351A-236FA).
 */
#include "objops.h"

#define Obj32_Index                 0x023528u
#define Obj32_VelArray1             0x023680u
#define Obj32_VelArray2             0x023698u
#define SmashableObject_ScoreBonus  0x0236F2u
#define Obj32_MapUnc_23852          0x023852u
#define Obj32_MapUnc_23886          0x023886u
#define AddPoints                   0x040D06u
#define Chain_Bonus_counter         W(0xF7D0)

enum { o_anim1 = 0x32, o_anim2 = 0x33, o_chain = 0x38, o_speeds = 0x3C };

void abi_SmashableObject_LoadPoints(void)
{
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    mv8(A[1] + o_id, 0x29);
    mv16(A[1] + o_x_pos, m68k_rd16(A[0] + o_x_pos));
    mv16(A[1] + o_y_pos, m68k_rd16(A[0] + o_y_pos));
    move_w(D(2), m68k_rd16(Chain_Bonus_counter));
    add_m16(Chain_Bonus_counter, 2);
    cmp_w(M68K.d[2], 6);
    if (!f_cs()) moveq(D(2), 6);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(SmashableObject_ScoreBonus + idx(M68K.d[2])));
    cmp_m16(Chain_Bonus_counter, 0x20);
    if (!f_cs()) {
        move_w(D(0), 1000);
        moveq(D(2), 0x0A);
    }
    call_routine(AddPoints);
    lsr_w(D(2), 1);
    mv8(A[1] + o_mapping_frame, lo_b(M68K.d[2]));
}

static void fragment(void)
{
    call_routine(S2_ObjectMove);
    add_m16(A[0] + o_y_vel, 0x18);
    display_on_screen();
}

/* The player at a1 off it; bounced (rolling) if it was */
static void let_go(bool bounce)
{
    uint32_t a1 = A[1];
    if (bounce) {
        bset_m8(a1 + o_status, 2);
        mv8(a1 + o_y_radius, 0x0E);
        mv8(a1 + o_x_radius, 7);
        mv8(a1 + o_anim, 2);
        mv16(a1 + o_y_vel, 0xFD00);
    }
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_routine, 2);
}

static void let_go_if_rolling(uint32_t p, uint32_t anim)
{
    A[1] = p;
    move_b(D(0), m68k_rd8(anim));
    cmp_b(M68K.d[0], 2);
    let_go(f_eq());
}

/* What the players on it do to it: false when it stays */
static bool smashed(void)
{
    uint32_t a0 = A[0];
    cmp_b(M68K.d[0], 0x18);
    if (f_eq()) {                                   /* both on it */
        cmp_m8(a0 + o_anim1, 2);
        if (!f_eq()) {
            cmp_m8(a0 + o_anim2, 2);
            if (!f_eq()) return false;
        }
        let_go_if_rolling(MainCharacter, a0 + o_anim1);
        let_go_if_rolling(Sidekick, a0 + o_anim2);
        return true;
    }
    move_b(D(1), M68K.d[0]);
    and_b(D(1), 8);
    if (!f_eq()) {
        cmp_m8(a0 + o_anim1, 2);
        if (!f_eq()) return false;
        A[1] = MainCharacter;
    } else {
        and_b(D(0), 0x10);
        if (f_eq()) return false;
        cmp_m8(a0 + o_anim2, 2);
        if (!f_eq()) return false;
        A[1] = Sidekick;
    }
    let_go(true);
    return true;
}

static void block(void)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_chain, m68k_rd16(Chain_Bonus_counter));
    mv8(a0 + o_anim1, m68k_rd8(MainCharacter + o_anim));
    mv8(a0 + o_anim2, m68k_rd8(Sidekick + o_anim));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    move_w(D(2), 0x10);
    move_w(D(3), 0x11);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    move_b(D(0), m68k_rd8(A[0] + o_status));
    and_b(D(0), 0x18);
    if (f_eq() || !smashed()) {
        jump_routine(S2_MarkObjGone);
        return;
    }
    mv16(Chain_Bonus_counter, m68k_rd16(A[0] + o_chain));   /* Obj32_Destroy */
    andi_m8(A[0] + o_status, 0xE7);
    A[4] = m68k_rd32(A[0] + o_speeds);
    call_routine(S2_BreakObjectToPieces);
    abi_SmashableObject_LoadPoints();
    fragment();
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj32_MapUnc_23852);
    mv16(a0 + o_art_tile, 0x43B2);
    mv8(a0 + o_width_pixels, 0x18);
    mv32(a0 + o_speeds, Obj32_VelArray1);
    cmp_m8(Current_Zone, 0x0D);
    if (f_eq()) {
        mv32(a0 + o_mappings, Obj32_MapUnc_23886);
        mv16(a0 + o_art_tile, 0x6430);
        mv8(a0 + o_width_pixels, 0x10);
        mv32(a0 + o_speeds, Obj32_VelArray2);
    }
    call_routine(Adjust2PArtPointer);
    mv8(A[0] + o_render_flags, 4);
    mv8(A[0] + o_priority, 4);
    block();
}

void abi_Obj32(void)
{
    uint32_t t = indexed(Obj32_Index, A[0] + o_routine);
    switch (t) {
    case 0x02352E: init(); break;
    case 0x023582: block(); break;
    case 0x02366A: fragment(); break;
    default: jump_routine(t); break;
    }
}
