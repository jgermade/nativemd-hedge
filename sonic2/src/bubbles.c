/*
 * bubbles.c - Sonic 2's object 24: Aquatic Ruin's bubbles (s2disasm Obj24; REV01). The maker
 * (subtype $80 up: groups of up to six at random moments, one large at every so many) and the
 * bubbles: swinging up to the surface, the large one breathed by a player touching its lower
 * half, then bursting.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1F8A8-1FCC2).
 */
#include "objops.h"

#define Obj24_Index             0x01F8B6u
#define Obj0A_WobbleData        0x01D4C0u
#define byte_1FAF0              0x01FAF0u
#define Ani_obj24               0x01FBCCu
#define Obj24_MapUnc_1FBF6      0x01FBF6u
#define Water_Level_1           W(0xF646)

enum { o_large = 0x2E, o_base_x = 0x30, o_groups = 0x32, o_groups_reset = 0x33, o_left = 0x34,
       o_active = 0x36, o_wait = 0x38, o_sizes = 0x3C };

/* loc_1FB0C: the player at a1 */
static void breathe(uint32_t p)
{
    A[1] = p;
    uint32_t a0 = A[0], a1 = A[1];
    tst8(a1 + o_obj_control);
    if (f_mi()) return;
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    sub_w(D(1), 0x10);
    cmp_w(M68K.d[1], M68K.d[0]);
    if (!f_cs()) return;
    add_w(D(1), 0x20);
    cmp_w(M68K.d[1], M68K.d[0]);
    if (f_cs()) return;
    move_w(D(0), m68k_rd16(a1 + o_y_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    cmp_w(M68K.d[1], M68K.d[0]);
    if (!f_cs()) return;
    add_w(D(1), 0x10);
    cmp_w(M68K.d[1], M68K.d[0]);
    if (f_cs()) return;
    call_routine(S2_ResumeMusic);
    move_w(D(0), 0xAD);
    call_routine(S2_PlaySound);
    a0 = A[0];
    a1 = A[1];
    clr16(a1 + o_x_vel);
    clr16(a1 + o_y_vel);
    clr16(a1 + o_inertia);
    mv8(a1 + o_anim, 0x15);
    mv16(a1 + 0x2E, 0x23);                          /* move_lock */
    mv8(a1 + o_jumping, 0);
    bclr_m8(a1 + o_status, 5);
    bclr_m8(a1 + o_status, 4);
    if (btst(m68k_rd8(a1 + o_status), 2)) {
        cmp_m8(a1 + o_id, 1);
        if (f_eq()) {
            bclr_m8(a1 + o_status, 2);
            mv8(a1 + o_y_radius, 0x13);
            mv8(a1 + o_x_radius, 9);
            sub_m16(a1 + o_y_pos, 5);
        } else {                                    /* Tails stays rolling */
            mv8(a1 + o_y_radius, 0x0F);
            mv8(a1 + o_x_radius, 9);
            sub_m16(a1 + o_y_pos, 1);
        }
    }
    cmp_m8(a0 + o_routine, 6);
    if (f_eq()) return;
    mv8(a0 + o_routine, 6);
    addi_m8(a0 + o_anim, 3);
}

/* loc_1F99E: bursting */
static void burst(void)
{
    animate(Ani_obj24);
    display_on_screen();
}

static void rise(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(Water_Level_1));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (!f_cs()) {
        mv8(a0 + o_routine, 6);
        addi_m8(a0 + o_anim, 3);
        burst();
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_angle));
    addi_m8(a0 + o_angle, 1);
    and_w(D(0), 0x7F);
    A[1] = Obj0A_WobbleData;
    move_b(D(0), m68k_rd8(A[1] + idx(M68K.d[0])));
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_base_x));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    if (tst8(a0 + o_large) != 0) {
        breathe(MainCharacter);
        breathe(Sidekick);
        cmp_m8(A[0] + o_routine, 6);
        if (f_eq()) {
            burst();
            return;
        }
    }
    call_routine(S2_ObjectMove);
    display_on_screen();
}

static void grow(void)
{
    animate(Ani_obj24);
    cmp_m8(A[0] + o_mapping_frame, 6);
    if (f_eq()) mv8(A[0] + o_large, 1);
    rise();
}

/* loc_1FA2A: one bubble, and the wait to the next */
static void make_one(void)
{
    call_routine(S2_RandomNumber);
    and_w(D(0), 0x1F);
    mv16(A[0] + o_wait, lo_w(M68K.d[0]));
    call_routine(S2_AllocateObject);
    if (f_eq()) {
        mv8(A[1] + o_id, m68k_rd8(A[0] + o_id));
        mv16(A[1] + o_x_pos, m68k_rd16(A[0] + o_x_pos));
        call_routine(S2_RandomNumber);
        and_w(D(0), 0x0F);
        sub_w(D(0), 8);
        add_m16(A[1] + o_x_pos, lo_w(M68K.d[0]));
        mv16(A[1] + o_y_pos, m68k_rd16(A[0] + o_y_pos));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0] + o_left));
        A[2] = m68k_rd32(A[0] + o_sizes);
        mv8(A[1] + o_subtype, m68k_rd8(A[2] + idx(M68K.d[0])));
        if (btst(m68k_rd8(A[0] + o_active), 7)) {   /* one large in this group */
            call_routine(S2_RandomNumber);
            and_w(D(0), 3);
            bool done = false;
            if (f_eq()) {
                done = bset_m8(A[0] + o_active, 6);
                if (!done) mv8(A[1] + o_subtype, 2);
            }
            if (!done && tst8(A[0] + o_left) == 0 && !bset_m8(A[0] + o_active, 6))
                mv8(A[1] + o_subtype, 2);
        }
    }
    subi_m8(A[0] + o_left, 1);
    if (!f_mi()) return;
    call_routine(S2_RandomNumber);
    and_w(D(0), 0x7F);
    add_w(D(0), 0x80);
    add_m16(A[0] + o_wait, lo_w(M68K.d[0]));
    clr16(A[0] + o_active);
}

/* loc_1F9C0 */
static void maker(void)
{
    uint32_t a0 = A[0];
    bool shown = true;
    if (tst16(a0 + o_active) != 0) {
        sub_m16(a0 + o_wait, 1);
        if (f_mi()) make_one();
    } else {
        move_w(D(0), m68k_rd16(Water_Level_1));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
        shown = f_cs() && on_screen(a0);
        if (shown) {
            sub_m16(a0 + o_wait, 1);
            if (f_mi()) {
                mv16(a0 + o_active, 1);
                do {
                    call_routine(S2_RandomNumber);
                    move_w(D(1), M68K.d[0]);
                    and_w(D(0), 7);
                    cmp_w(M68K.d[0], 6);
                } while (!f_cs());
                a0 = A[0];
                mv8(a0 + o_left, lo_b(M68K.d[0]));
                and_w(D(1), 0x0C);
                A[1] = byte_1FAF0;
                A[1] += sext_w(M68K.d[1]);
                mv32(a0 + o_sizes, A[1]);
                subi_m8(a0 + o_groups, 1);
                if (f_mi()) {
                    mv8(a0 + o_groups, m68k_rd8(a0 + o_groups_reset));
                    bset_m8(a0 + o_active, 7);
                }
                make_one();
            }
        }
    }
    if (shown) animate(Ani_obj24);
    a0 = A[0];                                      /* loc_1FACE */
    if (out_of_range(a0 + o_x_pos)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    move_w(D(0), m68k_rd16(Water_Level_1));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (f_cs()) jump_routine(S2_DisplaySprite);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj24_MapUnc_1FBF6);
    mv16(a0 + o_art_tile, 0x855B);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 0x84);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 1);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (f_mi()) {
        addi_m8(a0 + o_routine, 8);
        and_w(D(0), 0x7F);
        mv8(a0 + o_groups, lo_b(M68K.d[0]));
        mv8(a0 + o_groups_reset, lo_b(M68K.d[0]));
        mv8(a0 + o_anim, 6);
        maker();
        return;
    }
    mv8(a0 + o_anim, lo_b(M68K.d[0]));
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y_vel, 0xFF78);
    call_routine(S2_RandomNumber);
    mv8(A[0] + o_angle, lo_b(M68K.d[0]));
    grow();
}

void abi_Obj24(void)
{
    uint32_t t = indexed(Obj24_Index, A[0] + o_routine);
    switch (t) {
    case 0x01F8C2: init(); break;
    case 0x01F924: grow(); break;
    case 0x01F93E: rise(); break;
    case 0x01F99E: burst(); break;
    case 0x01F9BC: jump_routine(S2_DeleteObject); break;
    case 0x01F9C0: maker(); break;
    default: jump_routine(t); break;
    }
}
