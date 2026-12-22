/*
 * risinglava.c - Sonic 2's object 30: the solid ground and lava of Hill Top's earthquakes,
 * moving with the layer (s2disasm Obj30; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 238DC-23A04).
 */
#include "objops.h"

#define Obj30_Index             0x0238EAu
#define Obj30_Widths            0x0238EEu
#define Obj30_Modes             0x023968u
#define Obj30_SlopeData         0x023A04u
#define Camera_Y_pos            W(0xEE04)
#define Screen_Shaking_Flag_HTZ W(0xEEBC)
#define Camera_BG_Y_offset      W(0xEEE4)

enum { o_x_home = 0x30, o_y_home = 0x32 };

static void solid(uint16_t width, uint16_t height)
{
    move_w(D(1), width);
    move_w(D(2), height);
    move_w(D(3), (uint16_t)(height + 1));
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    call_routine(S2_SolidObject_Always);
    call_routine(S2_DropOnFloor);
}

static void hurt(unsigned bit, uint32_t player)
{
    uint32_t a0 = A[0];
    if (!btst(m68k_rd8(a0 + o_status), bit)) return;
    A[1] = a0;
    A[0] = player;
    call_routine(S2_Touch_ChkHurt);
    A[0] = a0;
}

static void main_routine(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_y_home));
    add_w(D(0), m68k_rd16(Camera_BG_Y_offset));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    uint32_t t = indexed(Obj30_Modes, a0 + o_subtype);
    switch (t) {
    case 0x023972: solid(0xCB, 0x80); break;
    case 0x02398A: case 0x0239D0:
        solid(t == 0x02398A ? 0xCB : 0xEB, 0x78);
        hurt(3, MainCharacter);
        hurt(4, Sidekick);
        break;
    case 0x0239EA:
        move_w(D(1), 0xCB);
        move_w(D(2), 0x2E);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        A[2] = Obj30_SlopeData;
        call_routine(S2_SlopedSolid);
        call_routine(S2_DropOnFloor);
        break;
    default: call_routine(t); break;
    }
    if (tst8(Screen_Shaking_Flag_HTZ) == 0) jump_routine(S2_MarkObjGone3);
}

void abi_Obj30(void)
{
    uint32_t t = indexed(Obj30_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0238F8:
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        mv8(a0 + o_width_pixels, m68k_rd8(Obj30_Widths + idx(M68K.d[0])));
        cmp_b(M68K.d[0], 6);
        if (!f_cs()) {                              /* only above or below y 380 */
            bool above = f_eq();
            cmp_m16(Camera_Y_pos, 0x380);
            if (above == f_cs()) {
                clear_respawn();
                jump_routine(S2_DeleteObject);
                break;
            }
        }
        /* fall through */
    case 0x023944: main_routine(); break;
    default: jump_routine(t); break;
    }
}
