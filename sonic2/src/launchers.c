/*
 * launchers.c - Oil Ocean's launchers in Sonic 2: the striped block a rolling player breaks,
 * which leaves an invisible launcher (object 3D), and the balls that shoot the players from one
 * to the next (48) (s2disasm Obj3D, Obj48; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 24DD0-250BA, 25244-254FE).
 */
#include "objops.h"

#define Obj3D_Index             0x024DDEu
#define Obj3D_Launcher_States   0x024F80u
#define Obj3D_FragmentVelocities 0x02507Au
#define Obj3D_MapUnc_250BA      0x0250BAu
#define Obj48_Index             0x025262u
#define Obj48_Properties        0x025266u
#define Obj48_States            0x0252E8u
#define Obj48_Speeds            0x025464u
#define Obj48_MapUnc_254FE      0x0254FEu
#define Tails_CPU_routine       W(0xF708)

enum { o_anim_sonic = 0x32, o_anim_tails = 0x33, o_y_vel_sonic = 0x34, o_y_vel_tails = 0x36,
       o_state_sonic = 0x2C, o_state_tails = 0x36, o_wait = 0x3C, o_opens = 0x3E, o_first = 0x3F,
       p_jumping = 0x3C, p_interact = 0x3D };

/* The state's routine, by the word at `table`; its offset in d0 */
static uint32_t state(uint32_t table)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[4]));
    move_w(D(0), m68k_rd16(table + idx(M68K.d[0])));
    return table + idx(M68K.d[0]);
}

/* The player at a1 is this object's: its slot in the player's interact field */
static void slot(void)
{
    move_w(D(0), A[0]);
    sub_w(D(0), 0xB000);
    lsr_w(D(0), 6);
    and_w(D(0), 0x7F);
    mv8(A[1] + p_interact, lo_b(M68K.d[0]));
}

/* The other player, unless the CPU flies Tails back */
static bool away(void)
{
    cmpa_w(1, 0xB040);
    if (!f_eq()) return false;
    cmp_m16(Tails_CPU_routine, 4);
    return f_eq();
}

static void in_the_air(void)
{
    uint32_t a1 = A[1];
    bclr_m8(A[0] + o_status, 5);
    bclr_m8(a1 + o_status, 5);
    bset_m8(a1 + o_status, 1);
    bset_m8(a1 + o_status, 3);
}

static void launch_sound(void)
{
    move_w(D(0), 0xBE);
    call_routine(S2_PlaySound);
}

/* Out of the screen: the player's own again */
static void release(void)
{
    uint32_t a1 = A[1];
    mv8(a1 + o_obj_control, 0);
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(A[4], 0);
}

static void move_character(void) { move_by_speed(A[1] + o_x_pos, A[1] + o_y_pos, A[1] + o_x_vel); }

/* ---- Object 3D ---- */

static void fragment(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_ObjectMove);
    add_m16(a0 + o_y_vel, 0x18);
    if (on_screen(a0)) jump_routine(S2_DisplaySprite);
    else jump_routine(S2_DeleteObject);
}

/* The player at a1 falls through; rolling, at the speed it came */
static void fall_through(bool rolls)
{
    uint32_t a1 = A[1];
    if (rolls) {
        bset_m8(a1 + o_status, 2);
        mv8(a1 + o_y_radius, 0x0E);
        mv8(a1 + o_x_radius, 7);
        mv8(a1 + o_anim, 2);
        mv16(a1 + o_y_vel, lo_w(M68K.d[1]));
    }
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_routine, 2);
}

/* Broken by the rolling players on it */
static bool broken(void)
{
    uint32_t a0 = A[0];
    cmp_b(M68K.d[0], 0x18);
    if (f_eq()) {
        cmp_m8(a0 + o_anim_sonic, 2);
        if (!f_eq()) {
            cmp_m8(a0 + o_anim_tails, 2);
            if (!f_eq()) return false;
        }
        A[1] = MainCharacter;
        move_b(D(0), m68k_rd8(a0 + o_anim_sonic));
        move_w(D(1), m68k_rd16(a0 + o_y_vel_sonic));
        cmp_b(M68K.d[0], 2);
        fall_through(f_eq());
        A[1] = Sidekick;
        move_b(D(0), m68k_rd8(a0 + o_anim_tails));
        move_w(D(1), m68k_rd16(a0 + o_y_vel_tails));
        cmp_b(M68K.d[0], 2);
        fall_through(f_eq());
        return true;
    }
    move_b(D(1), M68K.d[0]);
    and_b(D(1), 8);
    bool sonic = !f_eq();
    if (!sonic) and_b(D(0), 0x10);
    cmp_m8(a0 + (sonic ? o_anim_sonic : o_anim_tails), 2);
    if (!f_eq()) return false;
    A[1] = sonic ? MainCharacter : Sidekick;
    move_w(D(1), m68k_rd16(a0 + (sonic ? o_y_vel_sonic : o_y_vel_tails)));
    fall_through(true);
    return true;
}

static void block(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_anim_sonic, m68k_rd8(MainCharacter + o_anim));
    mv8(a0 + o_anim_tails, m68k_rd8(Sidekick + o_anim));
    mv16(a0 + o_y_vel_sonic, m68k_rd16(MainCharacter + o_y_vel));
    mv16(a0 + o_y_vel_tails, m68k_rd16(Sidekick + o_y_vel));
    move_w(D(1), 0x1B);
    move_w(D(2), 0x10);
    move_w(D(3), 0x11);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (f_eq() || !broken()) {
        jump_routine(S2_MarkObjGone);
        return;
    }
    andi_m8(a0 + o_status, 0xE7);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) {                                   /* the launcher it hid */
        uint32_t a1 = A[1];
        moveq(D(0), 0);
        move_w(D(1), 0x0A);
        do {
            mv32(a1 + idx(M68K.d[0]), m68k_rd32(a0 + idx(M68K.d[0])));
            add_w(D(0), 4);
        } while (dbra(D(1)));
        mv8(a1 + o_routine, 6);
    }
    A[4] = Obj3D_FragmentVelocities;
    addi_m8(a0 + o_mapping_frame, 1);
    moveq(D(1), 0x0F);
    move_w(D(2), 0x18);
    call_routine(S2_BreakObjectToPieces);
    fragment();
}

static void take(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0x10);
    cmp_w(M68K.d[0], 0x20);
    if (!f_cs()) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    if (tst8(a0 + o_subtype) != 0) add_w(D(1), 0x10);
    cmp_w(M68K.d[1], 0x10);
    if (!f_cs()) return;
    if (away()) return;
    addi_m8(A[4], 2);
    mv8(a1 + o_obj_control, 0x81);
    mv8(a1 + o_anim, 2);
    mv16(a1 + o_inertia, 0x800);
    if (tst8(a0 + o_subtype) != 0) {
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_x_vel, 0);
        mv16(a1 + o_y_vel, 0xF800);
    } else {
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv16(a1 + o_x_vel, 0x800);
        mv16(a1 + o_y_vel, 0);
    }
    in_the_air();
    slot();
    launch_sound();
}

static void launcher(uint32_t player, uint32_t field)
{
    A[1] = player;
    A[4] = A[0] + field;
    uint32_t t = state(Obj3D_Launcher_States);
    switch (t) {
    case 0x024F84: take(); break;
    case 0x025036:
        if (on_screen(player)) move_character();
        else release();
        break;
    default: call_routine(t); break;
    }
}

void abi_Obj3D(void)
{
    uint32_t t = indexed(Obj3D_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x024DE6:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj3D_MapUnc_250BA);
        mv16(a0 + o_art_tile, 0x6332);
        if (tst8(a0 + o_subtype) != 0) {
            mv16(a0 + o_art_tile, 0x63FF);
            mv8(a0 + o_mapping_frame, 2);
        }
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        bset_m8(a0 + o_status, 7);
        mv8(a0 + o_priority, 4);
        /* fall through */
    case 0x024E26: block(); break;
    case 0x024F3C: fragment(); break;
    case 0x024F52:
        launcher(MainCharacter, o_state_sonic);
        launcher(Sidekick, o_state_tails);
        move_b(D(0), m68k_rd8(a0 + o_state_sonic));
        add_b(D(0), m68k_rd8(a0 + o_state_tails));
        if (f_eq()) jump_routine(S2_MarkObjGone3);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 48 ---- */

/* A player comes into the ball */
static void into(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (tst16(Debug_placement_mode) != 0) return;
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0x10);
    cmp_w(M68K.d[0], 0x20);
    if (!f_cs()) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    add_w(D(1), 0x10);
    cmp_w(M68K.d[1], 0x20);
    if (!f_cs()) return;
    if (away()) return;
    cmp_m8(a1 + o_routine, 6);
    if (!f_cs()) return;
    if (tst16(Debug_placement_mode) != 0) return;
    if (btst(m68k_rd8(a1 + o_status), 3)) {         /* from another ball: that one lets go */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a1 + p_interact));
        lsl_w(D(0), 6);
        add_l(D(0), 0xFFFFB000);
        A[3] = M68K.d[0];
        mv8(A[3] + idx(M68K.d[2]), 0);
    }
    slot();
    addi_m8(A[4], 2);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_obj_control, 0x81);
    mv8(a1 + o_anim, 2);
    mv16(a1 + o_inertia, 0x1000);
    mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_y_vel, 0);
    in_the_air();
    mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_first));
    launch_sound();
}

/* The ball turns, to frame 7 or 0; then the player goes */
static void turn(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    bool down = tst8(a0 + o_opens) != 0;
    if (down) tst8(a0 + o_mapping_frame);
    else cmp_m8(a0 + o_mapping_frame, 7);
    if (!f_eq()) {
        sub_m16(a0 + o_anim_frame_duration, 1);
        if (!f_mi()) return;
        mv16(a0 + o_anim_frame_duration, 7);
        if (down) {
            subi_m8(a0 + o_mapping_frame, 1);
        } else {
            addi_m8(a0 + o_mapping_frame, 1);
            cmp_m8(a0 + o_mapping_frame, 7);
        }
        if (!f_eq()) return;
    }
    addi_m8(A[4], 2);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    add_b(D(0), 1);
    if (btst(m68k_rd8(a0 + o_status), 0)) sub_b(D(0), 2);
    and_w(D(0), 3);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    mv16(a1 + o_x_vel, m68k_rd16(Obj48_Speeds + idx(M68K.d[0])));
    mv16(a1 + o_y_vel, m68k_rd16(Obj48_Speeds + 2 + idx(M68K.d[0])));
    mv16(a0 + o_anim_frame_duration, 3);
    tst8(a0 + o_subtype);
    if (!f_mi()) return;
    mv8(a1 + o_obj_control, 0);                     /* the last: into the air */
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + p_jumping, 0);
    mv8(a1 + o_routine, 2);
    mv8(A[4], 6);
    mv16(a0 + o_wait, 7);
}

/* The player flies; the ball turns back, when no other is in it */
static void flying(void)
{
    uint32_t a0 = A[0];
    if (!on_screen(A[1])) {
        release();
        return;
    }
    cmp_m8(a0 + o_state_sonic, 2);
    if (!f_eq()) {
        cmp_m8(a0 + o_state_tails, 2);
        if (!f_eq()) {
            sub_m16(a0 + o_anim_frame_duration, 1);
            if (f_mi()) {
                mv16(a0 + o_anim_frame_duration, 1);
                if (tst8(a0 + o_opens) != 0) {
                    cmp_m8(a0 + o_mapping_frame, 7);
                    if (!f_eq()) addi_m8(a0 + o_mapping_frame, 1);
                } else if (tst8(a0 + o_mapping_frame) != 0) {
                    subi_m8(a0 + o_mapping_frame, 1);
                }
            }
        }
    }
    move_character();
}

static void ball(uint32_t player, uint32_t field)
{
    A[1] = player;
    A[4] = A[0] + field;
    moveq(D(2), (int8_t)field);
    uint32_t t = state(Obj48_States);
    switch (t) {
    case 0x0252F0: into(); break;
    case 0x0253C6: turn(); break;
    case 0x025474: flying(); break;
    case 0x0254F2:
        sub_m16(A[0] + o_wait, 1);
        if (f_mi()) mv8(A[4], 0);
        break;
    default: call_routine(t); break;
    }
}

void abi_Obj48(void)
{
    uint32_t t = indexed(Obj48_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x025276:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj48_MapUnc_254FE);
        mv16(a0 + o_art_tile, 0x6368);
        call_routine(Adjust2PArtPointer);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0x0F);
        if (btst(m68k_rd8(a0 + o_status), 0)) add_w(D(0), 4);
        add_w(D(0), M68K.d[0]);
        mv8(a0 + o_render_flags, m68k_rd8(Obj48_Properties + idx(M68K.d[0])));
        mv8(a0 + o_first, m68k_rd8(Obj48_Properties + 1 + idx(M68K.d[0])));
        if (!f_eq()) mv8(a0 + o_opens, 1);
        mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_first));
        mv8(a0 + o_width_pixels, 0x28);
        mv8(a0 + o_priority, 1);
        /* fall through */
    case 0x0252C6:
        ball(MainCharacter, o_state_sonic);
        ball(Sidekick, o_state_tails);
        break;
    default: call_routine(t); break;
    }
    move_b(D(0), m68k_rd8(A[0] + o_state_sonic));
    add_b(D(0), m68k_rd8(A[0] + o_state_tails));
    if (f_eq()) jump_routine(S2_MarkObjGone);
    else jump_routine(S2_DisplaySprite);
}
