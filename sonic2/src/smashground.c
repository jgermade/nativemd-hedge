/*
 * smashground.c - Sonic 2's object 2F: Hill Top's ground that a rolling player breaks
 * (s2disasm Obj2F; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 23300-234F2).
 */
#include "objops.h"

#define Obj2F_Index             0x02330Eu
#define Obj2F_Properties        0x023314u
#define Obj2F_FragmentVelocities 0x0234F2u
#define Obj2F_MapUnc_236FA      0x0236FAu
#define Chain_Bonus_counter     W(0xF7D0)

enum { o_anim_sonic = 0x32, o_anim_tails = 0x33, o_chain = 0x38, p_top_solid_bit = 0x3E,
       p_lrb_solid_bit = 0x3F };

/* The player falls through, rolling */
static void through_rolling(void)
{
    uint32_t a1 = A[1];
    bset_m8(a1 + o_status, 2);
    mv8(a1 + o_y_radius, 0x0E);
    mv8(a1 + o_x_radius, 7);
    mv8(a1 + o_anim, 2);
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_routine, 2);
}

static void through(uint32_t player, uint32_t anim)
{
    A[1] = player;
    move_b(D(0), m68k_rd8(anim));
    cmp_b(M68K.d[0], 2);
    if (f_eq()) {
        through_rolling();
        return;
    }
    bset_m8(player + o_status, 1);
    bclr_m8(player + o_status, 3);
    mv8(player + o_routine, 2);
}

/* The player was rolling when it landed, and on the high path (or the subtype doesn't mind);
 * else the path back to the low one */
static bool breaks(uint32_t player, uint32_t anim)
{
    cmp_m8(anim, 2);
    if (f_eq()) {
        tst8(A[0] + o_subtype);
        if (f_mi()) return true;
        cmp_m8(player + p_top_solid_bit, 0x0E);
        if (f_eq()) return true;
    }
    mv8(player + p_top_solid_bit, 0x0C);
    mv8(player + p_lrb_solid_bit, 0x0D);
    return false;
}

static void fragment(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_ObjectMove);
    add_m16(a0 + o_y_vel, 0x18);
    if (on_screen(a0)) jump_routine(S2_DisplaySprite);
    else jump_routine(S2_DeleteObject);
}

static void break_up(void)
{
    uint32_t a0 = A[0];
    mv16(Chain_Bonus_counter, m68k_rd16(a0 + o_chain));
    andi_m8(a0 + o_status, 0xE7);
    A[4] = Obj2F_FragmentVelocities;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    addi_m8(a0 + o_mapping_frame, 1);
    M68K.d[1] = M68K.d[0];
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    A[4] += idx(M68K.d[0]);
    neg_w(D(1));
    add_w(D(1), 9);
    move_w(D(2), 0x18);
    call_routine(S2_BreakObjectToPieces);
    call_routine(S2_SmashableObject_LoadPoints);
    fragment();
}

static void ground(void)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_chain, m68k_rd16(Chain_Bonus_counter));
    mv8(a0 + o_anim_sonic, m68k_rd8(MainCharacter + o_anim));
    mv8(a0 + o_anim_tails, m68k_rd8(Sidekick + o_anim));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!f_eq()) {
        cmp_b(M68K.d[0], 0x18);
        if (f_eq()) {                               /* both on it */
            if (breaks(MainCharacter, a0 + o_anim_sonic) || breaks(Sidekick, a0 + o_anim_tails)) {
                through(MainCharacter, a0 + o_anim_sonic);
                through(Sidekick, a0 + o_anim_tails);
                break_up();
                return;
            }
        } else {
            move_b(D(1), M68K.d[0]);
            and_b(D(1), 8);
            uint32_t player = MainCharacter, anim = a0 + o_anim_sonic;
            if (f_eq()) {
                and_b(D(0), 0x10);
                player = Sidekick;
                anim = a0 + o_anim_tails;
            }
            if (breaks(player, anim)) {
                A[1] = player;
                through_rolling();
                break_up();
                return;
            }
        }
    }
    jump_routine(S2_MarkObjGone);
}

void abi_Obj2F(void)
{
    uint32_t t = indexed(Obj2F_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02331E:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj2F_MapUnc_236FA);
        mv16(a0 + o_art_tile, 0xC000);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 4);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0x1E);
        A[2] = Obj2F_Properties + idx(M68K.d[0]);
        mv8(a0 + o_y_radius, m68k_rd8(A[2]));
        A[2] += 1;
        mv8(a0 + o_mapping_frame, m68k_rd8(A[2]));
        A[2] += 1;
        mv8(a0 + o_y_radius, 0x20);
        bset_m8(a0 + o_render_flags, 4);
        /* fall through */
    case 0x023368: ground(); break;
    case 0x0234DC: fragment(); break;
    default: jump_routine(t); break;
    }
}
