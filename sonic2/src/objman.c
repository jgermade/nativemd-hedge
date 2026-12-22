/*
 * objman.c - the objects manager (s2disasm: s2.asm ObjectsManager, ChkLoadObj, AllocateObject*;
 * REV01, fixBugs = 0): it loads the level's objects (the layout at Off_Objects) as the camera
 * moves, in 128-pixel chunks, and keeps the respawn table (Obj_respawn_index, FC00).
 *
 * One player's; the two players' manager is objman2p.c. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 17AA4-17C50, 17F36-18030).
 */
#include "sonic2.h"

#include "ops.h"
#include "objman.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Obj_load_routine        W(0xF76C)
#define Obj_load_last_chunk     W(0xF76E)   /* Camera_X_pos_last (in chunks), player 1 */
#define Obj_load_addr_right     W(0xF770)
#define Obj_load_addr_left      W(0xF774)
#define Obj_load_addr_2         W(0xF778)
#define Obj_load_addr_3         W(0xF77C)
#define Obj_load_last_chunk_P2  W(0xF78C)
#define Camera_X_pos_coarse     W(0xF7DA)
#define Obj_respawn_index       W(0xFC00)
#define Camera_X_pos            W(0xEE00)
#define Current_ZoneAndAct      W(0xFE10)
#define Current_Act             W(0xFE11)
#define Dynamic_Object_RAM      W(0xB400)
#define Off_Objects             0x0E6800u
#define Objects_CNZ1_2P         0x01802Au
#define Objects_CNZ2_2P         0x018492u
#define ObjectsManager_States   0x017AB2u
#define ObjectsManager_2P_Init  0x017C50u

enum { o_id = 0x00, o_render_flags = 0x01, o_x = 0x08, o_y = 0x0C, o_respawn = 0x23, o_subtype = 0x28,
       o_status = 0x22 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void wr8_flags(uint32_t a, uint32_t v) { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void tst_m8(uint32_t a) { ccr_logic(m68k_rd8(a), 8); }
static bool bls(void) { return flag(M68K_SR_C) || flag(M68K_SR_Z); }
static bool bge(void) { return flag(M68K_SR_N) == flag(M68K_SR_V); }
static bool bgt(void) { return !flag(M68K_SR_Z) && bge(); }

/* A free slot (id 0) from a1 for d0 + 1 slots: Z when found (the last tst.b's flags). */
static void find_free(void)
{
    do {
        tst_m8(A[1]);
        if (flag(M68K_SR_Z)) return;
        A[1] += 0x40;
    } while (dbf(0));
}
void abi_AllocateObject(void)                           /* the dynamic slots ($70, or $28 with two players) */
{
    A[1] = Dynamic_Object_RAM;
    move_w(D(0), 0x6F);
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) move_w(D(0), 0x27);
    find_free();
}
void abi_AllocateObjectAfterCurrent(void)               /* from a0 to the end of object RAM (D000) */
{
    A[1] = A[0];
    move_w(D(0), 0xD000);
    sub_w(D(0), A[0]);
    lsr_w(D(0), 6);
    sub_w(D(0), 1);
    if (flag(M68K_SR_C)) return;
    find_free();
}
void abi_AllocateObject_2P(void)                        /* the player's block of 12 (a3) */
{
    A[1] = A[3];
    move_w(D(0), 0x0B);
    find_free();
}

/* ChkLoadObj: the object at a0 (6 bytes: x, flags | y, id, subtype). One that remembers its
 * state and is already loaded (its respawn bit, d2) is skipped; otherwise a free slot gets it.
 * Z: loaded or skipped (a0 past it); NZ: no free slot (a0 unchanged). */
void abi_ChkLoadObj(void)
{
    tst_m8(A[0] + 2);
    if (flag(M68K_SR_N)) {
        bool was = bset_m8(A[2] + 2 + sext_w(lo_w(M68K.d[2])), 7);
        if (was) { A[0] += 6; moveq(D(0), 0); return; }
    }
    abi_AllocateObject();
    if (flag(M68K_SR_Z)) objman_load_data();
}
void objman_load_data(void)                             /* the layout's object at a0 into a1 */
{
    wr16_flags(A[1] + o_x, m68k_rd16(A[0]));            /* move.w (a0)+,x(a1) */
    A[0] += 2;
    move_w(D(0), m68k_rd16(A[0])); A[0] += 2;
    if (flag(M68K_SR_N)) wr8_flags(A[1] + o_respawn, M68K.d[2]);
    move_w(D(1), M68K.d[0]);
    and_w(D(0), 0x0FFF);
    wr16_flags(A[1] + o_y, M68K.d[0]);
    rol_w(D(1), 3);
    and_b(D(1), 3);
    wr8_flags(A[1] + o_render_flags, M68K.d[1]);
    wr8_flags(A[1] + o_status, M68K.d[1]);
    wr8_flags(A[1] + o_id, m68k_rd8(A[0])); A[0] += 1;
    wr8_flags(A[1] + o_subtype, m68k_rd8(A[0])); A[0] += 1;
    moveq(D(0), 0);
}

/* The chunk of the camera x (and the one behind) the camera is in; the objects from there. */
static void manager_main(void)
{
    move_w(D(1), m68k_rd16(Camera_X_pos));
    sub_w(D(1), 0x80);
    and_w(D(1), 0xFF80);
    wr16_flags(Camera_X_pos_coarse, M68K.d[1]);
    A[2] = Obj_respawn_index;
    moveq(D(2), 0);
    move_w(D(6), m68k_rd16(Camera_X_pos));
    and_w(D(6), 0xFF80);
    cmp_w(M68K.d[6], m68k_rd16(Obj_load_last_chunk));
    if (flag(M68K_SR_Z)) return;
    if (bge()) {                                        /* ObjectsManager_GoingForward */
        wr16_flags(Obj_load_last_chunk, M68K.d[6]);
        A[0] = m68k_rd32(Obj_load_addr_right);
        add_w(D(6), 0x280);
        for (;;) {                                      /* load the objects coming in on the right */
            cmp_w(M68K.d[6], m68k_rd16(A[0]));
            if (bls()) break;
            tst_m8(A[0] + 2);
            if (flag(M68K_SR_N)) {
                move_b(D(2), m68k_rd8(A[2]));
                addi_m8(A[2], 1);
            }
            abi_ChkLoadObj();
            if (!flag(M68K_SR_Z)) break;
        }
        wr32_flags(Obj_load_addr_right, A[0]);
        A[0] = m68k_rd32(Obj_load_addr_left);
        sub_w(D(6), 0x300);
        if (!flag(M68K_SR_C)) {
            for (;;) {                                  /* the left edge follows */
                cmp_w(M68K.d[6], m68k_rd16(A[0]));
                if (bls()) break;
                tst_m8(A[0] + 2);
                if (flag(M68K_SR_N)) addi_m8(A[2] + 1, 1);
                A[0] += 6;
            }
        }
        wr32_flags(Obj_load_addr_left, A[0]);
        return;
    }
    wr16_flags(Obj_load_last_chunk, M68K.d[6]);         /* going back */
    A[0] = m68k_rd32(Obj_load_addr_left);
    sub_w(D(6), 0x80);
    if (!flag(M68K_SR_C)) {
        for (;;) {                                      /* load the objects coming in on the left */
            cmp_w(M68K.d[6], m68k_rd16(A[0] - 6));
            if (bge()) break;
            A[0] -= 6;
            tst_m8(A[0] + 2);
            if (flag(M68K_SR_N)) {
                subi_m8(A[2] + 1, 1);
                move_b(D(2), m68k_rd8(A[2] + 1));
            }
            abi_ChkLoadObj();
            if (!flag(M68K_SR_Z)) {                     /* fullSST */
                tst_m8(A[0] + 2);
                if (flag(M68K_SR_N)) addi_m8(A[2] + 1, 1);
                A[0] += 6;
                break;
            }
            A[0] -= 6;
        }
    }
    wr32_flags(Obj_load_addr_left, A[0]);
    A[0] = m68k_rd32(Obj_load_addr_right);
    add_w(D(6), 0x300);
    for (;;) {                                          /* the right edge follows */
        cmp_w(M68K.d[6], m68k_rd16(A[0] - 6));
        if (bgt()) break;
        tst_m8(A[0] - 4);
        if (flag(M68K_SR_N)) subi_m8(A[2], 1);
        A[0] -= 6;
    }
    wr32_flags(Obj_load_addr_right, A[0]);
}

/* ObjectsManager_Init: the zone's layout (CNZ's own with two players), the respawn table
 * cleared, the pointers moved past the objects behind the camera (counting the ones that
 * remember their state). */
static void manager_init(void)
{
    addi_m8(Obj_load_routine, 2);
    move_w(D(0), m68k_rd16(Current_ZoneAndAct));
    {                                                   /* ror.b #1,d0 */
        uint8_t b = lo_b(M68K.d[0]), r = (uint8_t)((b >> 1) | (b << 7));
        move_b(D(0), r);
        ccr_set(M68K_SR_C, (b & 1) != 0);
    }
    lsr_w(D(0), 6);
    A[0] = Off_Objects;
    A[1] = A[0];
    A[0] += sext_w(m68k_rd16(A[0] + sext_w(lo_w(M68K.d[0]))));
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) {
        uint8_t zone = m68k_rd8(Current_ZoneAndAct);
        ccr_cmp(zone, 0x0C, 8);
        if (zone == 0x0C) {
            A[0] = Objects_CNZ1_2P;
            uint8_t act = m68k_rd8(Current_Act);
            ccr_logic(act, 8);
            if (act) A[0] = Objects_CNZ2_2P;
        }
    }
    wr32_flags(Obj_load_addr_right, A[0]);
    wr32_flags(Obj_load_addr_left, A[0]);
    wr32_flags(Obj_load_addr_2, A[0]);
    wr32_flags(Obj_load_addr_3, A[0]);
    A[2] = Obj_respawn_index;
    wr16_flags(A[2], 0x0101); A[2] += 2;
    move_w(D(0), 0x5E);
    do {                                                /* clr.l (a2)+ (read, then 0 written) */
        (void)m68k_rd32(A[2]);
        wr32_flags(A[2], 0); A[2] += 4;
    } while (dbf(0));
    A[2] = Obj_respawn_index;
    moveq(D(2), 0);
    move_w(D(6), m68k_rd16(Camera_X_pos));
    sub_w(D(6), 0x80);
    if (flag(M68K_SR_C)) moveq(D(6), 0);
    and_w(D(6), 0xFF80);
    A[0] = m68k_rd32(Obj_load_addr_right);
    for (;;) {
        cmp_w(M68K.d[6], m68k_rd16(A[0]));
        if (bls()) break;
        tst_m8(A[0] + 2);
        if (flag(M68K_SR_N)) {
            move_b(D(2), m68k_rd8(A[2]));
            addi_m8(A[2], 1);
        }
        A[0] += 6;
    }
    wr32_flags(Obj_load_addr_right, A[0]);
    wr32_flags(Obj_load_addr_2, A[0]);
    A[0] = m68k_rd32(Obj_load_addr_left);
    sub_w(D(6), 0x80);
    if (!flag(M68K_SR_C)) {
        for (;;) {
            cmp_w(M68K.d[6], m68k_rd16(A[0]));
            if (bls()) break;
            tst_m8(A[0] + 2);
            if (flag(M68K_SR_N)) addi_m8(A[2] + 1, 1);
            A[0] += 6;
        }
    }
    wr32_flags(Obj_load_addr_left, A[0]);
    wr32_flags(Obj_load_addr_3, A[0]);
    wr16_flags(Obj_load_last_chunk, 0xFFFF);
    wr16_flags(Obj_load_last_chunk_P2, 0xFFFF);
    two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) {
        addi_m8(Obj_load_routine, 2);
        jump_routine(ObjectsManager_2P_Init);
        return;
    }
    manager_main();
}

void abi_ObjectsManager(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Obj_load_routine));
    move_w(D(0), m68k_rd16(ObjectsManager_States + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = ObjectsManager_States + sext_w(lo_w(M68K.d[0]));
    if (target == S2_ObjectsManager_Init) manager_init();
    else if (target == S2_ObjectsManager_Main) manager_main();
    else jump_routine(target);                          /* ObjectsManager_2P_Main */
}
void abi_ObjectsManager_Init(void) { manager_init(); }
void abi_ObjectsManager_Main(void) { manager_main(); }
