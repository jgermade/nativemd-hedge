/*
 * objman2p.c - the two players' objects manager (s2disasm: s2.asm ObjectsManager_2P_*,
 * ObjMan2P_GoingForward, ChkLoadObj_2P; REV01): each player keeps the objects of three 256
 * pixel blocks around his camera, each block in twelve slots of its own (six blocks from
 * BE00), so that a block both see is loaded once and leaves whole.
 *
 * Every register and flag as the original leaves them; its pushes are C locals. Every address
 * and immediate checked against the ROM's bytes (nmd-disasm 17C50-17F36, 17F80-17FDA).
 */
#include "objops.h"
#include "objman.h"

#define Obj_load_last_block     W(0xF76E)   /* the player's camera x / $100 */
#define Obj_load_addrs          W(0xF770)   /* the next object to the right, and to the left */
#define Obj_load_addrs_P2       W(0xF778)
#define Object_RAM_block_ids    W(0xF780)   /* the block in each twelve slots, FF: none */
#define Player_blocks           W(0xF786)   /* the three blocks of player 1, left to right */
#define Player_blocks_P2        W(0xF789)
#define Obj_load_last_block_P2  W(0xF78C)
#define Obj_respawn_index_P2    W(0xF78E)   /* his next respawn numbers: right, left */
#define Camera_X_pos_coarse     W(0xF7DA)
#define Camera_X_pos_coarse_P2  W(0xF7DC)
#define Obj_respawn_index       W(0xFC00)   /* player 1's, then the table */
#define Camera_X_pos            W(0xEE00)
#define Camera_X_pos_P2         W(0xEE20)
#define Object_blocks           W(0xBE00)   /* the slots: 6 times 12 */

/* a1 past the first block id that d2 is (or a free one: FF), a3 = its slots; at the last
 * block's if none */
static void find_block(bool a_free_one)
{
    A[1] = Object_RAM_block_ids;
    for (int i = 0; i < 6; i++) {
        A[3] = Object_blocks + 0x300u * (uint32_t)i;
        uint8_t id = m68k_rd8(A[1]);
        A[1] += 1;
        if (a_free_one) ccr_logic(id, 8);
        else cmp_b(M68K.d[2], id);
        if (a_free_one ? f_mi() : f_eq()) return;
    }
}

static void unload_block(void)                          /* d2's: its slots cleared, a1 = its id */
{
    find_block(false);
    A[1] -= 1;
    mv8(A[1], 0xFF);
    uint32_t id = A[1], slots = A[3];
    moveq(D(1), 0);
    moveq(D(2), 11);
    do {
        if (tst8(A[3])) {
            A[1] = A[3];
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(A[1] + o_respawn_index));
            if (!f_eq()) bclr_m8(A[2] + 2 + idx(M68K.d[0]), 7);  /* it may load again */
            moveq(D(0), 15);
            do { mv32(A[1], M68K.d[1]); A[1] += 4; } while (dbra(D(0)));
        }
        A[3] += 0x40;
    } while (dbra(D(2)));
    moveq(D(2), 0);
    A[1] = id;
    A[3] = slots;
}

/* The slots for the block d6: the ones d2 leaves, unless the other player (a6) keeps it.
 * False: d6 is loaded already, for him. */
static bool block_to_load(void)
{
    bool kept = false;
    for (uint32_t i = 0; i < 3 && !kept; i++) {
        cmp_b(M68K.d[2], m68k_rd8(A[6] + i));
        kept = f_eq();
    }
    if (kept) { find_block(true); A[1] -= 1; }
    else unload_block();
    for (uint32_t i = 0; i < 6; i++) {
        cmp_b(M68K.d[6], m68k_rd8(Object_RAM_block_ids + i));
        if (f_eq()) return false;
    }
    moveq(D(0), 1);
    return true;
}

/* The object at a0 into a slot of the block a3 (or any, bit 12 of its y word), unless its
 * respawn bit is set. False: no slot. */
static bool load_object(void)
{
    abi_ChkLoadObj_2P();
    return f_eq();
}
void abi_ChkLoadObj_2P(void)
{
    if (tst8(A[0] + 2), f_mi()) {
        if (bset_m8(A[2] + 2 + idx(M68K.d[2]), 7)) {
            A[0] += 6;
            moveq(D(0), 0);
            return;
        }
    }
    if (btst(m68k_rd8(A[0] + 2), 4)) abi_AllocateObject();
    else abi_AllocateObject_2P();
    if (f_eq()) objman_load_data();
}

static bool object_at(uint32_t a)                       /* in the block d6 */
{
    cmp_b(M68K.d[6], m68k_rd8(a));
    return f_eq();
}
static bool remembered(uint32_t object) { tst8(object + 2); return f_mi(); }

/* An end of the player's objects over those of the block d6, not loaded: their respawn numbers */
static void skip_right(uint32_t end, uint32_t number)
{
    for (; object_at(A[0]); A[0] += 6)
        if (remembered(A[0])) addi_m8(number, 1);
    mv32(end, A[0]);
}
static void skip_left(uint32_t end, uint32_t number)
{
    for (; object_at(A[0] - 6); A[0] -= 6)
        if (remembered(A[0] - 6)) subi_m8(number, 1);
    mv32(end, A[0]);
}

/* To the block d6, on the right: the block two further right comes, the leftmost leaves */
static void going_right(void)
{
    add_w(D(6), 2);
    move_b(D(2), m68k_rd8(A[1]));
    mv8(A[1], m68k_rd8(A[1] + 1));
    mv8(A[1] + 1, m68k_rd8(A[1] + 2));
    mv8(A[1] + 2, lo_b(M68K.d[6]));
    if (block_to_load()) {
        A[0] = m68k_rd32(A[4]);
        mv8(A[1], lo_b(M68K.d[6]));
        while (object_at(A[0])) {
            if (remembered(A[0])) {
                move_b(D(2), m68k_rd8(A[5]));
                addi_m8(A[5], 1);
            }
            if (!load_object()) break;
        }
        mv32(A[4], A[0]);
    } else {
        A[0] = m68k_rd32(A[4]);
        skip_right(A[4], A[5]);
    }
    A[0] = m68k_rd32(A[4] + 4);
    sub_w(D(6), 3);
    if (!f_cs()) skip_right(A[4] + 4, A[5] + 1);
    else mv32(A[4] + 4, A[0]);
}

static void going_left(void)
{
    move_b(D(2), m68k_rd8(A[1] + 2));
    mv8(A[1] + 2, m68k_rd8(A[1] + 1));
    mv8(A[1] + 1, m68k_rd8(A[1]));
    mv8(A[1], lo_b(M68K.d[6]));
    if (block_to_load()) {
        A[0] = m68k_rd32(A[4] + 4);
        mv8(A[1], lo_b(M68K.d[6]));
        while (object_at(A[0] - 6)) {
            A[0] -= 6;
            if (remembered(A[0])) {
                subi_m8(A[5] + 1, 1);
                move_b(D(2), m68k_rd8(A[5] + 1));
            }
            if (load_object()) { A[0] -= 6; continue; }
            if (remembered(A[0])) addi_m8(A[5] + 1, 1); /* no slot: again next time */
            A[0] += 6;
            break;
        }
        mv32(A[4] + 4, A[0]);
    } else {
        A[0] = m68k_rd32(A[4] + 4);
        skip_left(A[4] + 4, A[5] + 1);
    }
    A[0] = m68k_rd32(A[4]);
    add_w(D(6), 3);
    skip_left(A[4], A[5]);
}

/* ObjectsManager_2P_Run: a player's camera moved from the block d0 to d6 */
static void run(void)
{
    A[2] = Obj_respawn_index;
    moveq(D(2), 0);
    cmp_w(M68K.d[6], M68K.d[0]);
    if (f_eq()) return;
    if (f_lt()) going_left();
    else going_right();
}

typedef struct { uint32_t numbers, addrs, blocks, others, last, camera; } player;
static const player p1 = { Obj_respawn_index, Obj_load_addrs, Player_blocks, Player_blocks_P2,
                           Obj_load_last_block, Camera_X_pos },
                    p2 = { Obj_respawn_index_P2, Obj_load_addrs_P2, Player_blocks_P2, Player_blocks,
                           Obj_load_last_block_P2, Camera_X_pos_P2 };

static void first_blocks(const player *p)               /* blocks 0, 1 and 2 */
{
    A[5] = p->numbers;
    A[4] = p->addrs;
    A[1] = p->blocks;
    A[6] = p->others;
    for (int8_t i = -2; i <= 0; i++) {
        A[1] = p->blocks;
        moveq(D(6), i);
        going_right();
    }
}
static void player_moves(const player *p)
{
    move_b(D(6), m68k_rd8(p->camera));
    and_w(D(6), 0xFF);
    move_w(D(0), m68k_rd16(p->last));
    cmp_w(M68K.d[6], m68k_rd16(p->last));
    if (f_eq()) return;
    mv16(p->last, lo_w(M68K.d[6]));
    A[5] = p->numbers;
    A[4] = p->addrs;
    A[1] = p->blocks;
    A[6] = p->others;
    run();
}

void abi_ObjectsManager_2P_Main(void)
{
    move_w(D(1), m68k_rd16(Camera_X_pos));
    and_w(D(1), 0xFF00);
    mv16(Camera_X_pos_coarse, lo_w(M68K.d[1]));
    move_w(D(1), m68k_rd16(Camera_X_pos_P2));
    and_w(D(1), 0xFF00);
    mv16(Camera_X_pos_coarse_P2, lo_w(M68K.d[1]));
    player_moves(&p1);
    player_moves(&p2);
}

void abi_ObjectsManager_2P_Init(void)                   /* after ObjectsManager_Init */
{
    moveq(D(0), -1);
    for (uint32_t i = 0; i < 4; i++) mv32(Object_RAM_block_ids + 4 * i, M68K.d[0]);
    mv16(Obj_load_last_block, 0);
    mv16(Obj_load_last_block_P2, 0);
    A[2] = Obj_respawn_index;
    mv16(Obj_respawn_index_P2, m68k_rd16(A[2]));
    moveq(D(2), 0);
    first_blocks(&p1);
    first_blocks(&p2);
    abi_ObjectsManager_2P_Main();
}
