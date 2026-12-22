/*
 * oil.c - Sonic 2's object 07: Oil Ocean's oil (s2disasm Obj07; REV01). A platform at y $758
 * moved under each player in turn, sinking a pixel a frame while the player stands on it (its
 * surface from $30 down to 0) and rising back when not; at 0 the player drowns.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 24020-240F8). The original keeps a0 on the stack around
 * KillCharacter; a C local here.
 */
#include "objops.h"

#define Obj07_Index                             0x02402Eu
#define JmpTo3_KillCharacter                    0x0240ECu
#define JmpTo_PlatformObject_SingleCharacter    0x0240F2u

enum { o_base_y = 0x30, o_depth1 = 0x38, o_depth2 = 0x3A };

/* The player at p, its standing bit and its depth's field: false when it drowned */
static bool player(uint32_t p, unsigned bit, uint32_t depth)
{
    uint32_t a0 = A[0];
    A[1] = p;
    moveq(D(1), (int8_t)(1 << bit));
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), lo_b(M68K.d[1]));
    if (f_eq()) {
        cmp_m8(a0 + depth, 0x30);
        if (!f_eq()) addi_m8(a0 + depth, 1);
    } else {
        if (tst8(a0 + depth) == 0) {                /* Obj07_SuffocateCharacter */
            move_b(D(1), (uint8_t)~M68K.d[1]);
            andi_m8(a0 + o_status, lo_b(M68K.d[1]));
            A[2] = a0;
            A[0] = A[1];
            call_routine(JmpTo3_KillCharacter);
            A[0] = a0;
            return false;
        }
        subi_m8(a0 + depth, 1);
    }
    moveq(D(1), 0x20);
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + depth));
    moveq(D(6), (int8_t)bit);
    move_w(D(4), m68k_rd16(A[1] + o_x_pos));
    mv16(a0 + o_x_pos, lo_w(M68K.d[4]));
    call_routine(JmpTo_PlatformObject_SingleCharacter);
    return true;
}

static void oil(void)
{
    if (tst16(Debug_placement_mode) != 0) return;
    if (player(MainCharacter, 3, o_depth1)) player(Sidekick, 4, o_depth2);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_y_pos, 0x758);
    mv8(a0 + o_width_pixels, 0x20);
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + o_depth1, 0x30);
    bset_m8(a0 + o_status, 7);
    oil();
}

void abi_Obj07(void)
{
    uint32_t t = indexed(Obj07_Index, A[0] + o_routine);
    switch (t) {
    case 0x024032: init(); break;
    case 0x024054: oil(); break;
    default: jump_routine(t); break;
    }
}
