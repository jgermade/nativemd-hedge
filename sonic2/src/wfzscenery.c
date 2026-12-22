/*
 * wfzscenery.c - Sonic 2's small objects of Sky Chase and Wing Fortress: B9, the laser that
 * shoots the Tornado down; BA, a conveyor's wheel; BB, unused; BC, the exhaust behind the
 * ship; BF, a rotating stick; and C3 (and C4), the Tornado's smoke (s2disasm; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3BABA-3BB0E, 3BB4C-3BB66, 3BB7C-3BB96, 3BBBC-3BBFE,
 * 3BEAA-3BECE, 3C3D6-3C438).
 */
#include "objops.h"

#define ObjB9_Index             0x03BAC8u
#define ObjBA_Index             0x03BB5Au
#define ObjBB_Index             0x03BB8Au
#define ObjBC_Index             0x03BBCAu
#define ObjBF_Index             0x03BEB8u
#define Ani_objBF               0x03BED8u
#define ObjC3_Index             0x03C3E4u
#define Camera_X_pos            W(0xEE00)
#define Camera_BG_X_offset      W(0xEEE2)
#define RNG_seed                W(0xF636)

enum { o_blink = 0x2A, o_base_x = 0x2C };

void abi_ObjB9(void)
{
    uint32_t t = indexed(ObjB9_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03BACE: jump_routine(LoadSubObject); return;
    case 0x03BAD2:
        if (on_screen(a0)) {
            addi_m8(a0 + o_routine, 2);
            mv16(a0 + o_x_vel, 0xF000);
            moveq(D(0), -0x11);
            call_routine(S2_PlaySound);
        }
        break;
    case 0x03BAF0: call_routine(S2_ObjectMove); break;
    default: jump_routine(t); return;
    }
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), m68k_rd16(Camera_X_pos));
    sub_w(D(1), 0x40);
    cmp_w(M68K.d[0], M68K.d[1]);
    jump_routine(f_lt() ? S2_DeleteObject : S2_DisplaySprite);
}

void abi_ObjBA(void)
{
    uint32_t t = indexed(ObjBA_Index, A[0] + o_routine);
    switch (t) {
    case 0x03BB5E: jump_routine(LoadSubObject); break;
    case 0x03BB62: jump_routine(S2_MarkObjGone); break;
    default: jump_routine(t); break;
    }
}

void abi_ObjBB(void)
{
    uint32_t t = indexed(ObjBB_Index, A[0] + o_routine);
    switch (t) {
    case 0x03BB8E: jump_routine(LoadSubObject); break;
    case 0x03BB92: jump_routine(S2_MarkObjGone); break;
    default: jump_routine(t); break;
    }
}

void abi_ObjBC(void)
{
    uint32_t t = indexed(ObjBC_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03BBCE:
        call_routine(LoadSubObject);
        mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
        break;
    case 0x03BBDA:
        move_w(D(0), m68k_rd16(a0 + o_base_x));
        move_w(D(1), m68k_rd16(Camera_BG_X_offset));
        cmp_w(M68K.d[1], 0x380);
        if (!f_cs()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        add_w(D(0), M68K.d[1]);
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        if (bchg_m8(a0 + o_blink, 0)) jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}

void abi_ObjBF(void)
{
    uint32_t t = indexed(ObjBF_Index, A[0] + o_routine);
    switch (t) {
    case 0x03BEBC: jump_routine(LoadSubObject); break;
    case 0x03BEC0:
        animate(Ani_objBF);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}

void abi_ObjC3(void)
{
    uint32_t t = indexed(ObjC3_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C3E8:
        call_routine(LoadSubObject);
        mv8(a0 + o_anim_frame_duration, 7);
        call_routine(S2_RandomNumber);
        move_w(D(0), m68k_rd16(RNG_seed));
        and_w(D(0), 0x1C);
        sub_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        add_m16(a0 + o_y_pos, 0x10);
        mv16(a0 + o_y_vel, 0xFF00);
        mv16(a0 + o_x_vel, 0xFF00);
        break;
    case 0x03C416:
        call_routine(S2_ObjectMove);
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) {
            mv8(a0 + o_anim_frame_duration, 7);
            addi_m8(a0 + o_mapping_frame, 1);
            cmp_m8(a0 + o_mapping_frame, 5);
            if (f_eq()) {
                jump_routine(S2_DeleteObject);
                break;
            }
        }
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
