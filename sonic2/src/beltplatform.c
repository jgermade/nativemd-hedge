/*
 * beltplatform.c - Sonic 2's object BD: Wing Fortress's small metal platforms on their belts
 * (s2disasm ObjBD; REV01, fixBugs = 0). The spawner (one platform every $40 frames) and the
 * platform: Init, opening, moving up or down for its time carrying the players, closing,
 * letting them go and deleting itself (MarkObjGone then runs on the freed slot, as the
 * original does).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3BC1C-3BD2E). The original keeps the platform's old x
 * on the stack; a C local here.
 */
#include "objops.h"

#define ObjBD_Index                 0x03BC2Au
#define ObjBD_Modes                 0x03BC62u
#define ObjBD_Speeds                0x03BCA8u
#define Ani_objBD                   0x03BD2Eu
#define loc_3B7BC                   0x03B7BCu
#define JmpTo65_DeleteObject        0x03EA48u
#define JmpTo39_MarkObjGone         0x03EA54u
#define JmpTo25_AllocateObjectAfterCurrent 0x03EA66u
#define JmpTo25_AnimateSprite       0x03EA6Cu
#define JmpTo8_MarkObjGone3         0x03EA96u
#define JmpTo9_PlatformObject       0x03EAAEu
#define JmpTo26_ObjectMove          0x03EAC0u

enum { o_timer = 0x2A };

static void spawner(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (f_eq()) {
        mv16(a0 + o_timer, 0x40);
        call_routine(JmpTo25_AllocateObjectAfterCurrent);
        if (f_eq()) {
            a0 = A[0];
            uint32_t a1 = A[1];
            mv8(a1 + o_id, 0xBD);
            mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
            mv8(a1 + o_routine, 4);
            mv8(a1 + o_subtype, m68k_rd8(a0 + o_subtype));
            mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        }
    }
    jump_routine(JmpTo8_MarkObjGone3);
}

static void platform_init(void)
{
    call_routine(LoadSubObject);
    uint32_t a0 = A[0];
    mv8(a0 + o_mapping_frame, 2);
    subi_m8(a0 + o_routine, 2);
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_timer, 0xC7);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) mv16(a0 + o_timer, 0x1C7);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    sub_b(D(0), 0x7E);
    mv8(a0 + o_subtype, lo_b(M68K.d[0]));
    mv16(a0 + o_y_vel, m68k_rd16(ObjBD_Speeds + idx(M68K.d[0])));
}

static void mode(uint32_t t)
{
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03BC6C: platform_init(); break;
    case 0x03BCAC:                                  /* opening */
    case 0x03BCCC:                                  /* closing */
        A[1] = Ani_objBD;
        jump_routine(JmpTo25_AnimateSprite);
        break;
    case 0x03BCB6:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv8(a0 + o_anim, 1);
        } else {
            uint16_t x = m68k_rd16(a0 + o_x_pos);
            call_routine(JmpTo26_ObjectMove);
            move_w(D(1), 0x23);
            move_w(D(2), 4);
            move_w(D(3), 5);
            move_w(D(4), x);
            jump_routine(JmpTo9_PlatformObject);
        }
        break;
    case 0x03BCD6:
        call_routine(loc_3B7BC);
        jump_routine(JmpTo65_DeleteObject);
        break;
    default: call_routine(t); break;
    }
}

void abi_ObjBD(void)
{
    uint32_t t = indexed(ObjBD_Index, A[0] + o_routine);
    switch (t) {
    case 0x03BC30:
        addi_m8(A[0] + o_routine, 2);
        mv16(A[0] + o_timer, 1);
        break;
    case 0x03BC3C: spawner(); break;
    case 0x03BC50:
        mode(indexed(ObjBD_Modes, A[0] + o_routine_secondary));
        jump_routine(JmpTo39_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
