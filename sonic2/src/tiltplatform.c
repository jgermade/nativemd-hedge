/*
 * tiltplatform.c - Sonic 2's objects B6, B7 and BE: Wing Fortress' tilting platforms, the
 * laser some of them fire, and the retracting platform (s2disasm ObjB6 / ObjB7 / ObjBE;
 * REV01). Object B6 has four kinds by its subtype: turning by the clock, firing the laser,
 * turning after being stepped on, and starting upright.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3B5D0-3B818, 3B8A6-3B8DA, 3BD7A-3BE2C).
 */
#include "objops.h"

#define ObjB6_Index             0x03B5DEu
#define off_3B614               0x03B614u
#define off_3B66E               0x03B66Eu
#define off_3B6DA               0x03B6DAu
#define off_3B74E               0x03B74Eu
#define Ani_objB6               0x03B822u
#define ObjB7_Index             0x03B8B4u
#define ObjBE_Index             0x03BD88u
#define Ani_objBE               0x03BE36u

enum { o_timer = 0x2A, o_blink = 0x2B };

/* loc_3B77E: the time from the subtype's high nibble */
static void set_time(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0xF0);
    mv8(a0 + o_subtype, lo_b(M68K.d[0]));
    mv16(a0 + o_timer, lo_w(M68K.d[0]));
}

static void solid(uint32_t routine, uint16_t w, uint16_t h, uint16_t h2)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    move_w(D(1), w);
    move_w(D(2), h);
    move_w(D(3), h2);
    move_w(D(4), x);
    call_routine(routine);
}

static void drop(uint32_t p, unsigned bit)
{
    if (!bclr_m8(A[0] + o_status, bit)) return;
    A[1] = p;
    bclr_m8(p + o_status, bit);
    bset_m8(p + o_status, 1);
}

/* loc_3B7BC: the players on it off (the platforms', the Tornado's, the belt's and the WFZ boss') */
void abi_loc_3B7BC(void)
{
    move_b(D(0), m68k_rd8(A[0] + o_status));
    and_b(D(0), 0x18);
    if (f_eq()) return;
    drop(MainCharacter, 3);
    drop(Sidekick, 4);
}

/* loc_3B7F8 */
static void make_laser(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0xB7);
    mv8(a1 + o_subtype, 0x72);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
}

/* The clock at the subtype's sixteenth */
static bool its_time(void)
{
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 0xF0);
    cmp_b(M68K.d[0], m68k_rd8(A[0] + o_subtype));
    return f_eq();
}

static void mode(uint32_t table)
{
    uint32_t t = indexed(table, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03B61C:
        addi_m8(a0 + o_routine_secondary, 2);
        set_time();
        break;
    case 0x03B624:
        solid(S2_SolidObject, 0x23, 4, 4);
        if (!its_time()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        clr8(a0 + o_anim);
        abi_loc_3B7BC();
        break;
    case 0x03B644: case 0x03B72C: animate(Ani_objB6); break;
    case 0x03B64E:
        mv8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0xC0);
        break;
    case 0x03B674:                                  /* the laser's */
        solid(S2_SolidObject, 0x23, 4, 4);
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_timer, 0x20);
        mv8(a0 + o_anim, 3);
        clr8(a0 + o_anim_frame);
        clr8(a0 + o_anim_frame_duration);
        abi_loc_3B7BC();
        make_laser();
        moveq(D(0), -0x24);
        call_routine(S2_PlaySound);
        break;
    case 0x03B6A6:
        subi_m8(a0 + o_timer, 1);
        if (!f_mi()) {
            animate(Ani_objB6);
            break;
        }
        mv8(a0 + o_routine_secondary, 2);
        clr8(a0 + o_mapping_frame);
        mv16(a0 + o_timer, 0xC0);
        break;
    case 0x03B6E2:                                  /* stepped on */
        solid(S2_SolidObject, 0x23, 4, 4);
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_b(D(0), 0x18);
        if (f_eq()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x10);
        break;
    case 0x03B6FE:
        solid(S2_SolidObject, 0x23, 4, 4);
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim, 0);
        call_routine(Obj_GetOrientationToPlayer);
        bclr_m8(a0 + o_status, 0);
        tst_w(M68K.d[0]);
        if (f_eq()) bset_m8(a0 + o_status, 0);
        abi_loc_3B7BC();
        break;
    case 0x03B736: clr8(a0 + o_routine_secondary); break;
    case 0x03B756:                                  /* upright */
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 2);
        set_time();
        break;
    case 0x03B764:
        solid(S2_SolidObject, 0x0F, 0x18, 0x18);
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim, 4);
        abi_loc_3B7BC();
        break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone);
}

void abi_ObjB6(void)
{
    uint32_t t = indexed(ObjB6_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03B5E8:
        moveq(D(0), 0);
        move_b(D(0), 0x6A);
        call_routine(LoadSubObject_Part2);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_b(D(0), 6);
        add_b(D(0), 2);
        mv8(a0 + o_routine, lo_b(M68K.d[0]));
        break;
    case 0x03B602: mode(off_3B614); break;
    case 0x03B65C: mode(off_3B66E); break;
    case 0x03B6C8: mode(off_3B6DA); break;
    case 0x03B73C: mode(off_3B74E); break;
    default: jump_routine(t); break;
    }
}

void abi_ObjB7(void)
{
    uint32_t t = indexed(ObjB7_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03B8B8:
        call_routine(LoadSubObject);
        mv8(a0 + o_timer, 0x20);
        break;
    case 0x03B8C4:
        subi_m8(a0 + o_timer, 1);
        if (f_eq()) jump_routine(S2_DeleteObject);
        else if (bchg_m8(a0 + o_blink, 0)) jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}

/* loc_3BE04: a platform when out, nobody on it otherwise */
static void retracting(void)
{
    move_b(D(0), m68k_rd8(A[0] + o_mapping_frame));
    cmp_b(M68K.d[0], 3);
    if (!f_eq()) {
        cmp_b(M68K.d[0], 4);
        if (!f_eq()) {
            abi_loc_3B7BC();
            return;
        }
    }
    solid(S2_PlatformObject, 0x23, 0x18, 0x19);
}

void abi_ObjBE(void)
{
    uint32_t t = indexed(ObjBE_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03BD94:
        moveq(D(0), 0);
        move_b(D(0), 0x82);
        call_routine(LoadSubObject_Part2);
        set_time();
        return;
    case 0x03BDA2:
        if (its_time()) {
            addi_m8(a0 + o_routine, 2);
            clr8(a0 + o_anim);
            mv16(a0 + o_timer, 0xA0);
        }
        break;
    case 0x03BDC6: animate(Ani_objBE); break;
    case 0x03BDD4:
        sub_m16(a0 + o_timer, 1);
        if (!f_eq()) {
            retracting();
        } else {
            addi_m8(a0 + o_routine, 2);
            mv8(a0 + o_anim, 1);
            abi_loc_3B7BC();
        }
        break;
    case 0x03BDF4:
        mv8(a0 + o_routine, 2);
        mv16(a0 + o_timer, 0x40);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
