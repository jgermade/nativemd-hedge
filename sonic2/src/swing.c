/*
 * swing.c - Sonic 2's object 15: the platforms hanging from a chain in Oil Ocean, Mystic Cave
 * and Aquatic Ruin (s2disasm Obj15; REV01): swinging, stopped at one side, a trap that
 * springs, and Aquatic Ruin's, which breaks off and floats away.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm FC9C-101E8).
 */
#include "objops.h"

#define Obj15_Index             0x00FCBCu
#define Obj15_MapUnc_101E8      0x0101E8u
#define Obj15_Obj83_MapUnc_1021E 0x01021Eu
#define Obj15_Obj7A_MapUnc_10256 0x010256u
#define Obj15_Obj7A_MapUnc_102DE 0x0102DEu
#define Water_Level_2           W(0xF648)
#define Oscillating_14          W(0xFE74)
#define Oscillating_18          W(0xFE78)

enum { m_x = 8, m_x_vel = 0x0B, m_y = 0x0C, m_width = 0x0E, m_children = 0x0F, m_sub2 = 0x10, m_height = 0x14,
       o_swing = 0x26, o_at = 0x2E, o_chain = 0x30, o_sprung = 0x34, o_wait = 0x36, o_y_home = 0x38,
       o_x_home = 0x3A, o_back = 0x3D, o_speed = 0x3E, p_interact = 0x3D };

/* The trap's angle, to d0: out when Sonic is under it, back, and again after a second */
static void spring(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_wait) != 0) {
        sub_m16(a0 + o_wait, 1);
    } else {
        bool on = tst8(a0 + o_sprung) != 0;
        if (!on) {
            move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
            sub_w(D(0), m68k_rd16(a0 + o_x_home));
            add_w(D(0), 0x20);
            cmp_w(M68K.d[0], 0x40);
            if (f_cs() && tst16(Debug_placement_mode) == 0) {
                mv8(a0 + o_sprung, 1);
                on = true;
            }
        }
        if (on) {
            bool back = tst8(a0 + o_back) != 0;
            move_w(D(0), m68k_rd16(a0 + o_speed));
            if (back) add_w(D(0), 8);
            else sub_w(D(0), 8);
            mv16(a0 + o_speed, lo_w(M68K.d[0]));
            add_m16(a0 + o_swing, lo_w(M68K.d[0]));
            cmp_w(M68K.d[0], back ? 0x200 : 0xFE00);
            if (f_eq()) {
                mv16(a0 + o_speed, 0);
                mv16(a0 + o_swing, back ? 0x8000 : 0x4000);
                mv8(a0 + o_back, back ? 0 : 1);
                mv16(a0 + o_wait, 0x3C);
            }
        }
    }
    move_b(D(0), m68k_rd8(a0 + o_swing));
}

/* Held at the bottom, with a sound as it gets there */
static void hold(bool there)
{
    if (there) {
        move_w(D(0), 0xD7);
        call_routine(S2_PlaySoundLocal);
    }
    moveq(D(0), 0x40);
}

/* sub_FE70: the angle by the subtype, then the chain's links and the platform */
static void swing(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    moveq(D(1), 0);
    move_b(D(0), m68k_rd8(Oscillating_18));
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    if (!f_eq()) {
        cmp_b(M68K.d[1], 0x10);
        if (f_eq()) {
            cmp_b(M68K.d[0], 0x3F);
            if (f_eq()) hold(true);
            else if (f_cs()) hold(false);
        } else {
            cmp_b(M68K.d[1], 0x20);
            if (f_eq()) return;
            cmp_b(M68K.d[1], 0x30);
            if (f_eq()) {
                cmp_b(M68K.d[0], 0x41);
                if (f_eq()) hold(true);
                else if (!f_cs()) hold(false);
            } else {
                cmp_b(M68K.d[1], 0x40);
                if (f_eq()) spring();
            }
        }
    }
    move_b(D(1), m68k_rd8(a0 + o_at));
    cmp_b(M68K.d[1], M68K.d[0]);
    if (f_eq()) return;
    mv8(a0 + o_at, lo_b(M68K.d[0]));
    move_w(D(1), 0x80);
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        neg_w(D(0));
        add_w(D(0), M68K.d[1]);
    }
    call_routine(S2_CalcSine);
    move_w(D(2), m68k_rd16(a0 + o_y_home));
    move_w(D(3), m68k_rd16(a0 + o_x_home));
    moveq(D(6), 0);
    uint32_t a1 = A[1] = m68k_rd32(a0 + o_chain);
    move_b(D(6), m68k_rd8(a1 + m_children));
    sub_w(D(6), 1);
    if (f_cs()) return;
    swap_l(D(0));
    swap_l(D(1));
    asr_l(D(0), 4);
    asr_l(D(1), 4);
    moveq(D(4), 0);
    moveq(D(5), 0);
    A[2] = a1 + m_sub2;
    uint32_t y, x;
    do {
        y = M68K.d[4];
        x = M68K.d[5];
        swap_l(D(4));
        swap_l(D(5));
        add_w(D(4), M68K.d[2]);
        add_w(D(5), M68K.d[3]);
        mv16(A[2], lo_w(M68K.d[5]));
        mv16(A[2] + 2, lo_w(M68K.d[4]));
        M68K.d[4] = y;
        M68K.d[5] = x;
        add_l(D(4), M68K.d[0]);
        add_l(D(5), M68K.d[1]);
        A[2] += 6;
    } while (dbra(D(6)));
    y = M68K.d[4];
    x = M68K.d[5];
    swap_l(D(4));
    swap_l(D(5));
    add_w(D(4), M68K.d[2]);
    add_w(D(5), M68K.d[3]);
    move_w(D(2), m68k_rd16(a1 + 0x28));             /* the last two change places */
    move_w(D(3), m68k_rd16(a1 + 0x2A));
    mv16(a1 + 0x28, lo_w(M68K.d[5]));
    mv16(a1 + 0x2A, lo_w(M68K.d[4]));
    mv16(a1 + m_x, lo_w(M68K.d[2]));
    mv16(a1 + m_y, lo_w(M68K.d[3]));
    M68K.d[4] = y;
    M68K.d[5] = x;
    asr_l(D(0), 1);
    asr_l(D(1), 1);
    add_l(D(4), M68K.d[0]);
    add_l(D(5), M68K.d[1]);
    swap_l(D(4));
    swap_l(D(5));
    add_w(D(4), m68k_rd16(a0 + o_y_home));
    add_w(D(5), m68k_rd16(a0 + o_x_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[4]));
    mv16(a0 + o_x_pos, lo_w(M68K.d[5]));
}

/* Its top solid, from where it was */
static void stand(uint16_t x)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + o_y_radius));
    add_b(D(3), 1);
    move_w(D(4), x);
    call_routine(S2_PlatformObject2);
}

/* loc_1000C: shown, or deleted with its chain */
static void finish(void)
{
    if (tst16(Two_player_mode) == 0 && out_of_range(A[0] + o_x_home)) {
        A[1] = m68k_rd32(A[0] + o_chain);
        call_routine(S2_DeleteObject2);
        jump_routine(S2_DeleteObject);
        return;
    }
    jump_routine(S2_DisplaySprite);
}

static void swinging(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    swing();
    stand(x);
    finish();
}

static void look(uint32_t mappings, uint16_t tile, uint8_t width, uint8_t height)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, mappings);
    mv16(a0 + o_art_tile, tile);
    mv8(a0 + o_width_pixels, width);
    mv8(a0 + o_y_radius, height);
}

/* The chain: one object of several sprites, or one long sprite */
static void make_chain(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
    mv8(a1 + o_render_flags, 4);
    cmp_b(M68K.d[4], 0x20);
    if (f_eq()) {
        mv8(a1 + o_routine, 4);
        mv8(a1 + o_priority, 4);
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_y_radius, 0x50);
        bset_m8(a1 + o_render_flags, 4);
        mv8(a1 + o_mapping_frame, 3);
        mv16(a1 + o_x_pos, lo_w(M68K.d[2]));
        add_w(D(3), 0x40);
        mv16(a1 + o_y_pos, lo_w(M68K.d[3]));
        add_w(D(3), 0x48);
        mv16(a0 + o_y_pos, lo_w(M68K.d[3]));
    } else {
        bset_m8(a1 + o_render_flags, 6);
        mv8(a1 + m_width, 0x48);
        mv8(a1 + m_children, lo_b(M68K.d[1]));
        sub_b(D(1), 1);
        A[2] = a1 + m_sub2;
        do {
            mv16(A[2], lo_w(M68K.d[2]));
            mv16(A[2] + 2, lo_w(M68K.d[3]));
            mv16(A[2] + 4, 1);
            A[2] += 6;
            add_w(D(3), 0x10);
        } while (dbra(D(1)));
        mv8(a1 + 0x15, 2);
        mv16(a1 + m_x, m68k_rd16(a1 + 0x28));
        mv16(a1 + m_y, m68k_rd16(a1 + 0x2A));
        mv16(a1 + 0x28, lo_w(M68K.d[2]));
        mv16(a1 + 0x2A, lo_w(M68K.d[3]));
        mv8(a1 + m_x_vel, 1);
        add_w(D(3), 8);
        mv16(a0 + o_y_pos, lo_w(M68K.d[3]));
        mv8(a1 + m_height, 0x50);
        bset_m8(a1 + o_render_flags, 4);
    }
    mv32(a0 + o_chain, a1);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj15_MapUnc_101E8);
    mv16(a0 + o_art_tile, 0x43E3);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_width_pixels, 0x20);
    mv8(a0 + o_y_radius, 0x10);
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
    cmp_m8(Current_Zone, 0x0B);
    if (f_eq()) look(Obj15_Obj7A_MapUnc_10256, 0, 0x18, 8);
    cmp_m8(Current_Zone, 0x0F);
    if (f_eq()) look(Obj15_Obj83_MapUnc_1021E, 0, 0x20, 8);
    call_routine(Adjust2PArtPointer);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    if (f_mi()) addi_m8(a0 + o_routine, 4);
    move_b(D(4), M68K.d[1]);
    and_b(D(4), 0x70);
    and_w(D(1), 0x0F);
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) make_chain();
    mv16(a0 + o_swing, 0x8000);
    mv16(a0 + o_speed, 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    and_w(D(1), 0x70);
    mv8(a0 + o_subtype, lo_b(M68K.d[1]));
    cmp_b(M68K.d[1], 0x40);
    if (f_eq()) {
        mv32(a0 + o_mappings, Obj15_Obj7A_MapUnc_102DE);
        mv8(a0 + o_collision_flags, 0xA7);
    }
    swinging();
}

/* dn: the object's slot */
static void slot(unsigned n, uint32_t a)
{
    move_w(D(n), a);
    sub_w(D(n), 0xB000);
    lsr_w(D(n), 6);
    and_w(D(n), 0x7F);
}

static void moves_to(uint32_t player)
{
    A[1] = player;
    cmp_b(M68K.d[0], m68k_rd8(player + p_interact));
    if (f_eq()) mv8(player + p_interact, lo_b(M68K.d[1]));
}

/* Stood on at the middle: the platform breaks off, a new object, with who is on it */
static void breaks_off(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    swing();
    stand(x);
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!f_eq() && tst8(Oscillating_18) == 0) {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (f_eq()) {
            uint32_t a1 = A[1];
            moveq(D(0), 0);
            move_w(D(1), 0x0F);
            do {
                mv32(a1 + idx(M68K.d[0]), m68k_rd32(a0 + idx(M68K.d[0])));
                add_w(D(0), 4);
            } while (dbra(D(1)));
            mv8(a1 + o_routine, 0x0A);
            cmp_m8(Current_Zone, 0x0F);
            if (f_eq()) addi_m8(a1 + o_routine, 2);
            mv16(a1 + o_x_vel, 0x200);
            if (btst(m68k_rd8(a0 + o_status), 0)) neg_m16(a1 + o_x_vel);
            bset_m8(a1 + o_status, 1);
            slot(0, a0);
            slot(1, a1);
            moves_to(MainCharacter);
            moves_to(Sidekick);
        }
        mv8(a0 + o_mapping_frame, 3);
        addi_m8(a0 + o_routine, 2);
        andi_m8(a0 + o_status, 0xE7);
    }
    finish();
}

/* On the water, up and down */
static void bob(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Oscillating_14));
    lsr_w(D(0), 1);
    add_w(D(0), m68k_rd16(A[0] + o_y_home));
    mv16(A[0] + o_y_pos, lo_w(M68K.d[0]));
}

/* Fallen to y 720 */
static void fallen(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    if (btst(m68k_rd8(a0 + o_status), 1)) {
        call_routine(S2_ObjectMove);
        add_m16(a0 + o_y_vel, 0x18);
        cmp_m16(a0 + o_y_pos, 0x720);
        if (!f_cs()) {
            mv16(a0 + o_y_pos, 0x720);
            bclr_m8(a0 + o_status, 1);
            mv16(a0 + o_x_vel, 0);
            mv16(a0 + o_y_vel, 0);
            mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        }
    } else {
        bob();
    }
    stand(x);
    jump_routine(S2_MarkObjGone);
}

/* Aquatic Ruin's: into the water, then away until a wall */
static void floating(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    call_routine(S2_ObjectMove);
    if (btst(m68k_rd8(a0 + o_status), 1)) {
        add_m16(a0 + o_y_vel, 0x18);
        move_w(D(0), m68k_rd16(Water_Level_2));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
        if (!f_hi()) {
            mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
            mv16(a0 + o_y_home, lo_w(M68K.d[0]));
            bclr_m8(a0 + o_status, 1);
            mv16(a0 + o_x_vel, 0x100);
            mv16(a0 + o_y_vel, 0);
        }
    } else {
        bob();
        if (tst16(a0 + o_x_vel) != 0) {
            moveq(D(3), 0);
            move_b(D(3), m68k_rd8(a0 + o_width_pixels));
            call_routine(S2_ObjCheckRightWallDist);
            tst_w(M68K.d[1]);
            if (f_mi()) {
                add_m16(a0 + o_x_pos, lo_w(M68K.d[1]));
                mv16(a0 + o_x_vel, 0);
            }
        }
    }
    stand(x);
    jump_routine(S2_MarkObjGone);
}

void abi_Obj15(void)
{
    if (btst(m68k_rd8(A[0] + o_render_flags), 6)) { /* the chain */
        move_w(D(0), 0x200);
        jump_routine(S2_DisplaySprite3);
        return;
    }
    uint32_t t = indexed(Obj15_Index, A[0] + o_routine);
    switch (t) {
    case 0x00FCCA: init(); break;
    case 0x00FE50: swinging(); break;
    case 0x01003A: jump_routine(S2_DisplaySprite); break;
    case 0x01003E: breaks_off(); break;
    case 0x0100F8:
        swing();
        finish();
        break;
    case 0x010100: fallen(); break;
    case 0x010166: floating(); break;
    default: jump_routine(t); break;
    }
}
